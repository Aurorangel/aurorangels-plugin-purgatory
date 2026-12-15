#include "pch.h"

#include "refund.h"

#include "nsm.h"
#include "prisma.h"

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

        int points = 0;
        int removed = 0;

        for (std::size_t i = 1; i < lines.size(); ++i) {
            const auto fields = split(lines[i], '\t');
            const auto perk = trim(fields[0]);
            if (perk.empty()) {
                continue;
            }

            // only perks the actor really has. this also stops a refund for a perk that was never bought.
            if (!api->HasCustomPerkForActor(actor, perk.c_str())) {
                SKSE::log::info("skipped {}: the actor does not have it", perk);
                continue;
            }

            // nsm removes the perk from the actor (same as removeperk) and forgets the purchase,
            // so it does not come back when a save is loaded.
            if (!api->RemoveCustomPerkForActor(actor, perk.c_str()) || api->HasCustomPerkForActor(actor, perk.c_str())) {
                SKSE::log::warn("could not remove {} (it may come from the character itself, not from a purchase)", perk);
                continue;
            }

            ++removed;
            const int rank_points = fields.size() > 1 ? parse_points(trim(fields[1])) : 0;
            points += rank_points;

            // custom resources the rank cost (nsm "custom costs").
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
                        api->ModActorResource(actor, resource.c_str(), amount);
                    }
                }
            }

            SKSE::log::info("removed {} from {:08X} ({} perk points back)", perk, actor, rank_points);
        }

        if (points > 0) {
            const int balance = api->ModActorPerkPoints(actor, points);
            SKSE::log::info("{} perk(s) removed, {} perk point(s) back, balance now {}", removed, points, balance);
        }

        if (removed > 0) {
            prisma::refresh_nsm();
        }
    }
}
