#include "pch.h"

#include "refund.h"

#include "nsm.h"
#include "prisma.h"

#include <thread>

namespace nsmperkrefund::refund
{
    namespace
    {
        // the most points one rank can give back. only guards against broken data.
        constexpr int max_points_per_rank = 100;

        std::vector<std::string> split(std::string_view a_text, char a_separator)
        {
            std::vector<std::string> parts;
            std::size_t start = 0;
            while (true) {
                const auto end = a_text.find(a_separator, start);
                parts.emplace_back(a_text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
                if (end == std::string_view::npos) {
                    break;
                }
                start = end + 1;
            }
            return parts;
        }

        std::string trim(std::string a_text)
        {
            const auto not_space = [](unsigned char c) { return !std::isspace(c); };
            a_text.erase(a_text.begin(), std::find_if(a_text.begin(), a_text.end(), not_space));
            a_text.erase(std::find_if(a_text.rbegin(), a_text.rend(), not_space).base(), a_text.end());
            return a_text;
        }

        RE::FormID parse_actor(const std::string& a_text)
        {
            if (!a_text.empty()) {
                try {
                    return static_cast<RE::FormID>(std::stoul(a_text, nullptr, 16));
                } catch (...) {
                }
            }
            const auto player = RE::PlayerCharacter::GetSingleton();
            return player ? player->GetFormID() : 0;
        }

        int parse_points(const std::string& a_text)
        {
            try {
                return std::clamp(std::stoi(a_text), 0, max_points_per_rank);
            } catch (...) {
                return 0;
            }
        }
    }

    namespace
    {
        // one perk rank waiting to be confirmed as removed.
        struct pending_rank
        {
            std::string perk;
            int         points = 0;
            std::vector<std::pair<std::string, float>> resources;
        };

        // the game takes a moment to show the perk as removed (the log shows it is still there in the
        // same frame), so the result is checked every 50 ms, for up to 3 seconds.
        // only a perk that is really gone is refunded.
        constexpr int max_checks = 60;
        constexpr auto check_delay = 50ms;

        void finish(RE::FormID a_actor, std::vector<pending_rank> a_pending, int a_checks, int a_removed, int a_points)
        {
            const auto api = nsm::api();
            if (!api) {
                return;
            }

            std::vector<pending_rank> still_waiting;
            for (auto& rank : a_pending) {
                if (api->HasCustomPerkForActor(a_actor, rank.perk.c_str())) {
                    still_waiting.push_back(std::move(rank));
                    continue;
                }

                // the perk is gone. this second call only makes nsm forget the purchase
                // (otherwise nsm gives the perk back when a save is loaded).
                api->RemoveCustomPerkForActor(a_actor, rank.perk.c_str());

                for (const auto& [resource, amount] : rank.resources) {
                    api->ModActorResource(a_actor, resource.c_str(), amount);
                }
                a_points += rank.points;
                ++a_removed;
                SKSE::log::info("removed {} from {:08X} ({} perk points back)", rank.perk, a_actor, rank.points);
            }

            if (!still_waiting.empty() && a_checks < max_checks) {
                // wait on a helper thread, then check again on the game thread.
                std::thread([=, pending = std::move(still_waiting)]() mutable {
                    std::this_thread::sleep_for(check_delay);
                    SKSE::GetTaskInterface()->AddTask([=, pending = std::move(pending)]() mutable {
                        finish(a_actor, std::move(pending), a_checks + 1, a_removed, a_points);
                    });
                }).detach();
                return;
            }

            for (const auto& rank : still_waiting) {
                SKSE::log::warn("could not remove {} after {} checks (it may come from the character itself, not from a purchase)",
                    rank.perk, a_checks);
            }

            if (a_points > 0) {
                const int balance = api->ModActorPerkPoints(a_actor, a_points);
                SKSE::log::info("{} perk(s) removed, {} perk point(s) back, balance now {}", a_removed, a_points, balance);
            }
            if (a_removed > 0) {
                prisma::refresh_nsm();
            }
        }
    }

    void handle_request(const char* a_text)
    {
        SKSE::log::info("refund request received");
        const auto api = nsm::api();
        if (!api || !a_text) {
            SKSE::log::error("refund request ignored: {}", api ? "empty request" : "not connected to the nsm api");
            return;
        }

        const auto lines = split(a_text, '\n');
        if (lines.size() < 2) {
            return;
        }

        const auto actor = parse_actor(trim(lines[0]));
        if (actor == 0) {
            return;
        }

        std::vector<pending_rank> pending;

        for (std::size_t i = 1; i < lines.size(); ++i) {
            const auto fields = split(lines[i], '\t');
            pending_rank rank;
            rank.perk = trim(fields[0]);
            if (rank.perk.empty()) {
                continue;
            }

            // only perks the actor really has. this also stops a refund for a perk that was never bought.
            if (!api->HasCustomPerkForActor(actor, rank.perk.c_str())) {
                SKSE::log::info("skipped {}: the actor does not have it", rank.perk);
                continue;
            }

            rank.points = fields.size() > 1 ? parse_points(trim(fields[1])) : 0;

            // custom resources the rank cost (nsm "custom costs"): resource=amount,resource=amount
            if (fields.size() > 2) {
                for (const auto& entry : split(fields[2], ',')) {
                    const auto eq = entry.find('=');
                    if (eq == std::string::npos) {
                        continue;
                    }
                    const auto resource = trim(entry.substr(0, eq));
                    float amount = 0.0f;
                    try {
                        amount = std::stof(entry.substr(eq + 1));
                    } catch (...) {
                    }
                    if (!resource.empty() && amount > 0.0f && amount < 1.0e6f) {
                        rank.resources.emplace_back(resource, amount);
                    }
                }
            }

            // removes the perk from the actor (same as the console's removeperk). nsm keeps its
            // purchase record until finish() confirms the perk is gone.
            const bool removed_now = api->RemoveCustomPerkForActor(actor, rank.perk.c_str());
            SKSE::log::info("asked nsm to remove {} (answer: {}, still has it: {})", rank.perk,
                removed_now ? "yes" : "no", api->HasCustomPerkForActor(actor, rank.perk.c_str()));
            pending.push_back(std::move(rank));
        }

        if (pending.empty()) {
            return;
        }

        if (const auto tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([actor, pending = std::move(pending)]() mutable {
                finish(actor, std::move(pending), 0, 0, 0);
            });
        }
    }
}
