#include "pch.h"

#include "barter_ui.h"

namespace infinitemerchantgold::barter_ui
{
    namespace
    {
        constexpr auto bar_path = "_root.Menu_mc.bottomBar";
        constexpr auto menu_path = "_root.Menu_mc";
        constexpr auto function_name = "updateBarterPriceInfo";
        constexpr auto original_name = "_imgOriginal_updateBarterPriceInfo";

        std::atomic_bool g_show{ false };

        // runs instead of bottomBar.updateBarterPriceInfo(playerGold, vendorGold, ...).
        // swaps the vendor gold argument for the text "infinite" and calls the original.
        // the original only turns that argument into text, so the layout code measures
        // "infinite" and places the labels around it correctly. the menu's own gold
        // count (used to check what the merchant can pay) is not touched.
        class wrapper final : public RE::GFxFunctionHandler
        {
        public:
            void Call(Params& a_params) override
            {
                if (!a_params.thisPtr) {
                    return;
                }
                std::vector<RE::GFxValue> args(a_params.args, a_params.args + a_params.argCount);
                if (g_show && args.size() >= 2) {
                    args[1] = "infinite";
                }
                a_params.thisPtr->Invoke(original_name, a_params.retVal, args.data(), args.size());
            }
        };

        wrapper& handler()
        {
            static wrapper singleton;  // kept alive by this reference, never freed
            return singleton;
        }

        // wraps the function once per barter menu (the menu is made again every time it opens).
        bool install(RE::GFxMovieView* a_movie, RE::GFxValue& a_bar)
        {
            if (a_bar.HasMember(original_name)) {
                return true;  // already wrapped
            }
            RE::GFxValue original;
            if (!a_bar.GetMember(function_name, &original) || original.IsUndefined()) {
                return false;
            }
            RE::GFxValue replacement;
            a_movie->CreateFunction(&replacement, &handler());
            a_bar.SetMember(original_name, original);
            a_bar.SetMember(function_name, replacement);
            SKSE::log::info("barter menu: wrapped {} to show \"infinite\".", function_name);
            return true;
        }

        // the numbers are already on screen when the menu opens: draw them again, the same
        // call the menu itself makes (bottomBar.updateBarterPriceInfo(_playerGold, _vendorGold)).
        void redraw(RE::GFxMovieView* a_movie, RE::GFxValue& a_bar)
        {
            RE::GFxValue menu;
            if (!a_movie->GetVariable(&menu, menu_path)) {
                return;
            }
            std::array<RE::GFxValue, 2> args;
            if (menu.GetMember("_playerGold", &args[0]) && menu.GetMember("_vendorGold", &args[1]) &&
                args[0].IsNumber() && args[1].IsNumber()) {
                a_bar.Invoke(function_name, nullptr, args.data(), args.size());
            }
        }
    }

    void apply(bool a_show)
    {
        const bool changed = g_show.exchange(a_show) != a_show;
        if (!a_show && !changed) {
            return;
        }
        // flash must be touched on the ui thread.
        SKSE::GetTaskInterface()->AddUITask([a_show] {
            auto* ui = RE::UI::GetSingleton();
            auto menu = ui ? ui->GetMenu<RE::BarterMenu>() : RE::GPtr<RE::BarterMenu>{};
            auto* movie = menu ? menu->uiMovie.get() : nullptr;
            if (!movie) {
                return;
            }
            RE::GFxValue bar;
            if (!movie->GetVariable(&bar, bar_path) || !bar.IsDisplayObject()) {
                SKSE::log::warn("barter menu: bottom bar not found (not skyui / edge ui?), the gold number stays visible.");
                return;
            }
            if (a_show && !install(movie, bar)) {
                SKSE::log::warn("barter menu: {} not found, the gold number stays visible.", function_name);
                return;
            }
            redraw(movie, bar);
        });
    }
}
