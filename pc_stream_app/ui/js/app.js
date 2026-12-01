/**
 * HT306 Digital DDC - Application Boot, 6-Tab Navigation, Titlebar Drag & Window Controls
 */
(function () {
  "use strict";

  const H = window.HT306;
  const st = H.state;

  function refreshAll() {
    if (H.profiles) H.profiles.refresh();
    if (H.mixer) H.mixer.refresh();
    if (H.routing) H.routing.refresh();
    if (H.test) H.test.refresh();
    if (H.settings) H.settings.refresh();
    if (H.telemetry) H.telemetry.updateVuBars(null, null, null);
  }

  function switchTab(tab) {
    if (H.isDirectLocked() && (tab === "mixer" || tab === "routing")) {
      H.showToast(H.tr("t_lock_tab"));
      return;
    }
    st.activeTab = tab;
    document.querySelectorAll(".tab-panel").forEach((p) => p.classList.toggle("is-active", p.id === `tab-${tab}`));
    document.querySelectorAll("[data-tab-btn]").forEach((b) => b.classList.toggle("is-active", b.getAttribute("data-tab-btn") === tab));

    if (H.routing) {
      if (tab === "routing") H.routing.startAnimation();
      else H.routing.stopAnimation();
    }
    if (H.test) {
      if (tab === "test") H.test.startAnimation();
      else H.test.stopAnimation();
    }
    if ((tab === "dashboard" || tab === "mixer") && H.telemetry && H.telemetry.onTabShow) {
      requestAnimationFrame(() => H.telemetry.onTabShow());
    }
    if (tab === "system" && H.settings && st.sysSub === "log") {
      H.settings.switchSysSub("log");
    }
    if (typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("tab_switched", { tab });
    }
  }

  function boot() {
    H.onRefreshAll = refreshAll;
    H.switchTab = switchTab;

    H.applyTranslations();
    if (H.telemetry) H.telemetry.init();
    if (H.mixer) H.mixer.init();
    if (H.routing) H.routing.init();
    if (H.test) H.test.init();
    if (H.profiles) H.profiles.init();
    if (H.settings) H.settings.init();

    document.querySelectorAll("[data-tab-btn]").forEach((b) => {
      b.addEventListener("click", () => switchTab(b.getAttribute("data-tab-btn")));
    });
    document.querySelectorAll("[data-switch-tab]").forEach((b) => {
      b.addEventListener("click", () => switchTab(b.getAttribute("data-switch-tab")));
    });

    document.querySelectorAll("#lang-grp [data-lang]").forEach((b) => {
      b.addEventListener("click", () => H.setLang(b.getAttribute("data-lang"), true));
    });

    // Native WebView2 window dragging & chrome controls
    const tb = document.getElementById("app-titlebar");
    if (tb) {
      tb.addEventListener("mousedown", (e) => {
        if (e.button !== 0 || e.target.closest("button, input, select, a, label")) return;
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("window_drag", {});
      });
    }
    const minB = document.getElementById("win-min-btn");
    const maxB = document.getElementById("win-max-btn");
    const clsB = document.getElementById("win-close-btn");
    if (minB) minB.addEventListener("click", () => window.sendNativeCommand && window.sendNativeCommand("window_minimize", {}));
    if (maxB) maxB.addEventListener("click", () => window.sendNativeCommand && window.sendNativeCommand("window_maximize", {}));
    if (clsB) clsB.addEventListener("click", () => window.sendNativeCommand && window.sendNativeCommand("window_close", {}));

    window.addEventListener("resize", () => {
      if ((st.activeTab === "dashboard" || st.activeTab === "mixer") && H.telemetry && H.telemetry.onTabShow) {
        H.telemetry.onTabShow();
      }
      if (st.activeTab === "routing" && H.routing) H.routing.drawRt();
    });

    refreshAll();
    if (typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("app_ready", {});
    }
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", boot);
  } else {
    boot();
  }
})();
