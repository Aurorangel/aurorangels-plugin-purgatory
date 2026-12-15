#include "pch.h"

#include "prisma.h"

#include "refund.h"

// windows.h after commonlib: VirtualProtect, and the prisma ui header needs it too.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

// prisma ui api header (third party, by the prisma ui team), same copy nsm uses.
#include "PrismaUI_API.h"

namespace nsmperkrefund::prisma
{
    namespace
    {
        using api_t = PRISMA_UI_API::IVPrismaUI1;
        using dom_ready_t = PRISMA_UI_API::OnDomReadyCallback;

        // CreateView is the first function of the prisma ui interface (slot 0 of its vtable).
        // a member function on x64 receives "this" as its first argument, so a plain function
        // with the same arguments can stand in for it.
        using create_view_t = PrismaView (*)(api_t*, const char*, dom_ready_t);
        constexpr std::size_t create_view_slot = 0;

        // name of the function the script calls to reach this dll.
        constexpr auto listener_name = "nsmRefundPerk";
        constexpr auto log_listener_name = "nsmRefundPerkLog";

        api_t*        g_api = nullptr;
        create_view_t g_original_create_view = nullptr;
        dom_ready_t   g_nsm_dom_ready = nullptr;
        std::atomic<PrismaView> g_nsm_view{ 0 };

        // the script added to the nsm page.
        //  - keeps the latest data nsm sends to the page ("updateSkills" event).
        //  - right click on a perk you own: removes it (with the perks that need it).
        //  - perk with 2 or more tiers owned: shows a small box to remove one tier or the whole perk.
        //  - does nothing in the nsm editor or in the tree preview.
        // the perk data comes from the props react keeps on each perk element.
        constexpr auto page_script = R"js(
(() => {
  if (window.__nsmPerkRefund) return;
  const state = window.__nsmPerkRefund = { data: null, popup: null };
  const log = (text) => { try { if (typeof window.nsmRefundPerkLog === 'function') window.nsmRefundPerkLog(String(text)); } catch (e) {} };

  window.addEventListener('updateSkills', (e) => { state.data = e && e.detail ? e.detail : null; });

  // the perk data (node, treeName, ...) is a prop of the react component that draws the perk,
  // not of the html element. so: find the element's react fiber and walk up to that component.
  const reactProps = (el) => {
    let fiber = null;
    for (const key in el) if (key.startsWith('__reactFiber$')) { fiber = el[key]; break; }
    for (let i = 0; fiber && i < 12; i++, fiber = fiber.return) {
      const p = fiber.memoizedProps;
      if (p && p.node && p.node.perk !== undefined && p.treeName !== undefined) return p;
    }
    return null;
  };

  // every tier of a perk, base first.
  const ranksOf = (node) => [node, ...(node.nextRanks || [])].map((r) => ({
    perk: r.perk, cost: r.perkCost || 0, customCosts: r.customCosts || [], owned: !!r.isUnlocked
  }));

  // the whole perk, plus every owned perk below it that has no other owned perk leading to it.
  // perks below come first, and higher tiers before lower ones.
  const collectWhole = (tree, node, removed, out) => {
    removed.add(node.id);
    for (const childId of node.links || []) {
      const child = (tree.nodes || []).find((n) => n.id === childId);
      if (!child || removed.has(child.id) || !child.isUnlocked) continue;
      const otherParent = (tree.nodes || []).some((p) =>
        p.id !== node.id && !removed.has(p.id) && p.isUnlocked && (p.links || []).includes(child.id));
      if (!otherParent) collectWhole(tree, child, removed, out);
    }
    ranksOf(node).filter((r) => r.owned).reverse().forEach((r) => out.push(r));
  };

  const send = (items) => {
    if (!items.length) return;
    const actor = state.data && state.data.player ? String(state.data.player.id || '') : '';
    const lines = [actor].concat(items.map((r) => [
      r.perk,
      r.cost,
      r.customCosts.filter((c) => c && c.resourceId && (c.amount || 0) >= 1).map((c) => c.resourceId + '=' + c.amount).join(',')
    ].join('\t')));
    if (typeof window.nsmRefundPerk !== 'function') { log('nsmRefundPerk is missing'); return; }
    window.nsmRefundPerk(lines.join('\n'));
  };

  const closePopup = () => {
    if (state.popup) { state.popup.remove(); state.popup = null; }
  };

  const openPopup = (x, y, onTier, onWhole) => {
    closePopup();
    const box = document.createElement('div');
    box.style.cssText = 'position:fixed;z-index:2147483647;display:flex;flex-direction:column;gap:6px;' +
      'padding:10px;background:rgba(8,8,8,0.94);border:1px solid rgba(255,255,255,0.35);border-radius:4px;' +
      'font-family:inherit;font-size:16px;color:#fff;';
    const addButton = (label, action) => {
      const b = document.createElement('button');
      b.textContent = label;
      b.style.cssText = 'font:inherit;color:inherit;background:rgba(255,255,255,0.08);' +
        'border:1px solid rgba(255,255,255,0.25);padding:6px 14px;cursor:pointer;text-align:left;';
      b.addEventListener('mouseenter', () => { b.style.background = 'rgba(255,255,255,0.22)'; });
      b.addEventListener('mouseleave', () => { b.style.background = 'rgba(255,255,255,0.08)'; });
      b.addEventListener('click', (ev) => { ev.stopPropagation(); closePopup(); if (action) action(); });
      box.appendChild(b);
    };
    addButton('remove one tier', onTier);
    addButton('remove whole perk', onWhole);
    addButton('cancel', null);
    ['mousedown', 'mouseup', 'click', 'wheel', 'contextmenu'].forEach((t) =>
      box.addEventListener(t, (ev) => { ev.stopPropagation(); if (t === 'contextmenu') ev.preventDefault(); }));
    document.body.appendChild(box);
    const left = Math.max(0, Math.min(x, window.innerWidth - box.offsetWidth - 4));
    const top = Math.max(0, Math.min(y, window.innerHeight - box.offsetHeight - 4));
    box.style.left = left + 'px';
    box.style.top = top + 'px';
    state.popup = box;
  };

  document.addEventListener('mousedown', (ev) => {
    if (state.popup && !state.popup.contains(ev.target)) closePopup();
  }, true);
  document.addEventListener('keydown', (ev) => { if (ev.key === 'Escape') closePopup(); }, true);

  document.addEventListener('mouseup', (ev) => {
    if (ev.button !== 2) return;
    const el = ev.target && ev.target.closest ? ev.target.closest('.perk-node-container') : null;
    if (!el) { log('right click, but not on a perk'); return; }
    const props = reactProps(el);
    if (!props || !props.node) {
      log('right click on a perk, but its data was not found (element keys: ' + Object.keys(el).join(',') + ')');
      return;
    }
    if (props.isEditorMode || props.isPreview) { log('right click ignored (editor or preview)'); return; }

    const trees = state.data && Array.isArray(state.data.trees) ? state.data.trees : [];
    const tree = trees.find((t) => t.name === props.treeName) || { nodes: [props.node] };
    const node = (tree.nodes || []).find((n) => n.id === props.node.id) || props.node;
    const owned = ranksOf(node).filter((r) => r.owned);
    log('right click on ' + node.perk + ', tiers owned: ' + owned.length + ', data: ' + (state.data ? 'yes' : 'no'));
    if (!owned.length) return;
    ev.preventDefault();

    const whole = () => { const out = []; collectWhole(tree, node, new Set(), out); send(out); };
    if (owned.length < 2) { whole(); return; }
    openPopup(ev.clientX, ev.clientY, () => send([owned[owned.length - 1]]), whole);
  }, true);

  // nsm sent its data before this script existed: ask for it again (also gives us the selected actor).
  if (typeof window.requestSkills === 'function') window.requestSkills();

  log('script ready');
  return 'ok';
})();
)js";

        void on_refund_request(const char* a_text)
        {
            refund::handle_request(a_text);
        }

        // messages from the script, only for the log (helps to find out what went wrong).
        void on_script_log(const char* a_text)
        {
            SKSE::log::info("page: {}", a_text ? a_text : "");
        }

        void on_script_result(const char* a_result)
        {
            SKSE::log::info("script added to the nsm page, result: \"{}\"", a_result ? a_result : "");
        }

        // nsm's page is ready: let nsm set it up first, then add the script.
        void on_nsm_dom_ready(PrismaView a_view)
        {
            if (g_nsm_dom_ready) {
                g_nsm_dom_ready(a_view);
            }
            SKSE::log::info("nsm page ready (view {})", a_view);
            if (!g_api || a_view == 0) {
                return;
            }
            g_nsm_view = a_view;
            g_api->RegisterJSListener(a_view, listener_name, on_refund_request);
            g_api->RegisterJSListener(a_view, log_listener_name, on_script_log);
            g_api->Invoke(a_view, page_script, on_script_result);
        }

        // "SkillMenu/index.html" is the nsm page (the folder in Data/PrismaUI/views).
        bool is_nsm_page(const char* a_path)
        {
            if (!a_path) {
                return false;
            }
            std::string path{ a_path };
            for (auto& c : path) {
                c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return path.ends_with("skillmenu/index.html"sv);
        }

        PrismaView hooked_create_view(api_t* a_self, const char* a_path, dom_ready_t a_on_dom_ready)
        {
            const bool nsm = is_nsm_page(a_path);
            SKSE::log::info("prisma ui page created: {}{}", a_path ? a_path : "(none)", nsm ? " (nsm)" : "");
            if (nsm) {
                g_nsm_dom_ready = a_on_dom_ready;
                a_on_dom_ready = on_nsm_dom_ready;
            }

            const auto view = g_original_create_view(a_self, a_path, a_on_dom_ready);

            if (nsm) {
                g_nsm_view = view;
                SKSE::log::info("nsm page created (view {})", view);
            }
            return view;
        }
    }

    bool install()
    {
        g_api = static_cast<api_t*>(PRISMA_UI_API::RequestPluginAPI(PRISMA_UI_API::InterfaceVersion::V1));
        if (!g_api) {
            SKSE::log::error("prisma ui not found. is prisma ui installed?");
            return false;
        }

        auto vtable = *reinterpret_cast<std::uintptr_t**>(g_api);
        auto slot = &vtable[create_view_slot];

        DWORD old_protect = 0;
        if (!VirtualProtect(slot, sizeof(*slot), PAGE_EXECUTE_READWRITE, &old_protect)) {
            SKSE::log::error("could not hook prisma ui (error {})", GetLastError());
            return false;
        }
        g_original_create_view = reinterpret_cast<create_view_t>(*slot);
        *slot = reinterpret_cast<std::uintptr_t>(&hooked_create_view);
        VirtualProtect(slot, sizeof(*slot), old_protect, &old_protect);

        SKSE::log::info("watching prisma ui for the nsm page (CreateView {:X} -> {:X})",
            reinterpret_cast<std::uintptr_t>(g_original_create_view), reinterpret_cast<std::uintptr_t>(&hooked_create_view));
        return true;
    }

    void refresh_nsm()
    {
        const auto view = g_nsm_view.load();
        if (!g_api || view == 0) {
            return;
        }
        // requestSkills is nsm's own call: nsm sends the page fresh data.
        g_api->Invoke(view, "if (typeof window.requestSkills === 'function') window.requestSkills();");
    }
}
