/**
 * HT306 Digital DDC - Built-in Profiles, Direct Studio Lock & Persistent Custom Profiles (config.json)
 */
(function () {
  "use strict";

  const H = window.HT306;
  const st = H.state;

  const BUILTIN_SPECS = [
    { name: "Cinema 5.1", num: "01", tag: "Desktop DSP", descKey: "p_desc_0", mode: "dsp", lim: true, delay: 24, trims: [0, 0, 1.5, 1.5, 0, 0], upmix: false, specs: [["Center & LFE", "+1.5 dB"], ["Routing", "1:1 Discrete 5.1"], ["Lip-Sync / Limiter", "24 ms / On"]] },
    { name: "Direct Studio", num: "02", tag: "Bit-Perfect", descKey: "p_desc_1", mode: "bitperfect", lim: false, delay: 0, trims: [0, 0, 0, 0, 0, 0], upmix: false, specs: [["DSP", "Bypass (Bit-Exact)"], ["Clock", "Hardware PLL RP2350"], ["Lip-Sync / Lock", "0 ms / Mixer+Routing"]] },
    { name: "Gaming", num: "03", tag: "Low Latency", descKey: "p_desc_2", mode: "dsp", lim: true, delay: 0, trims: [0, 0, 1, 1, 1, 1], upmix: false, specs: [["C / LFE / SL / SR", "+1.0 dB"], ["Routing", "1:1 Discrete 5.1"], ["Lip-Sync / Limiter", "0 ms / On"]] },
    { name: "Music", num: "04", tag: "Stereo Upmix", descKey: "p_desc_3", mode: "dsp", lim: true, delay: 0, trims: [0, 0, 0, 0, 0, 0], upmix: true, specs: [["Trim", "0.0 dB (Flat)"], ["Routing", "Stereo 2.0 → 5.1"], ["Lip-Sync / Limiter", "0 ms / On"]] },
    { name: "Flat", num: "05", tag: "Zero Baseline", descKey: "p_desc_4", mode: "dsp", lim: false, delay: 0, trims: [0, 0, 0, 0, 0, 0], upmix: false, specs: [["Master & Trim", "0.0 dB (Nol)"], ["Routing & Delay", "5.1 Discrete / 0.0 ms"], ["Lip-Sync / Limiter", "0 ms / Off"]] }
  ];

  function escHtml(s) {
    return String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", "\"": "&quot;" }[c]));
  }

  function syncProfileIndicators() {
    const isCustom = st.activeProfile === "Custom";
    const hdrName = document.getElementById("hdr-profile-name");
    const profRead = document.getElementById("prof-active-readout");
    let display = isCustom ? H.tr("dash_cust_opt") : st.activeProfile;
    if (isCustom && st.activeCustomId) {
      const hit = st.savedCustomProfiles.find((x) => x.id === st.activeCustomId);
      if (hit) display = `${hit.name}${st.customDirty ? "*" : ""}`;
    } else if (isCustom && st.customDirty) {
      display = `${H.tr("dash_cust_opt")}*`;
    }
    if (hdrName) {
      hdrName.textContent = display;
      hdrName.style.color = st.customDirty ? "var(--color-status-warn)" : "var(--color-text-primary)";
    }
    if (profRead) {
      profRead.textContent = `${H.tr("prof_act_pre")} ${display}`;
      profRead.style.color = isCustom ? "var(--color-status-warn)" : "var(--color-status-ok)";
    }

    document.querySelectorAll("#dash-prof-group [data-prof]").forEach((b) => {
      b.classList.toggle("is-active-alt", b.getAttribute("data-prof") === st.activeProfile);
    });

    const dashSel = document.getElementById("dash-custom-select");
    if (dashSel) {
      let opts = `<option value="__draft__">${isCustom ? H.tr("prof_cust_draft") : H.tr("dash_cust_opt")}</option>`;
      st.savedCustomProfiles.forEach((p) => {
        opts += `<option value="${escHtml(p.id)}">${escHtml(p.name)}</option>`;
      });
      dashSel.innerHTML = opts;
      if (isCustom && st.activeCustomId && st.savedCustomProfiles.some((x) => x.id === st.activeCustomId)) {
        dashSel.value = st.activeCustomId;
      } else {
        dashSel.value = "__draft__";
      }
      dashSel.classList.toggle("is-active-alt", isCustom);
    }
  }

  function syncDirectLockUI() {
    const locked = H.isDirectLocked();
    ["mixer", "routing"].forEach((tab) => {
      const btn = document.querySelector(`[data-tab-btn="${tab}"]`);
      if (!btn) return;
      btn.classList.toggle("is-locked", locked);
      btn.setAttribute("aria-disabled", locked ? "true" : "false");
      const tip = btn.querySelector(".nav-tooltip");
      if (tip) {
        const base = H.tr(`nav_${tab}`);
        tip.textContent = locked ? `${base} (${H.tr("lock_lbl")})` : base;
      }
    });
    document.querySelectorAll('[data-switch-tab="mixer"], [data-switch-tab="routing"]').forEach((el) => {
      el.disabled = locked;
      el.style.opacity = locked ? "0.38" : "1";
      el.style.cursor = locked ? "not-allowed" : "pointer";
    });
    if (locked && (st.activeTab === "mixer" || st.activeTab === "routing") && window.HT306.switchTab) {
      window.HT306.switchTab("profiles");
      H.showToast(H.tr("t_lock_tab"));
    }
  }

  function renderProfileCards() {
    const host = document.getElementById("prof-cards-host");
    if (!host) return;
    const prevInp = document.getElementById("prof-save-name");
    const prevFocused = prevInp && document.activeElement === prevInp;
    const prevDraft = prevInp ? prevInp.value : "";
    host.innerHTML = "";

    BUILTIN_SPECS.forEach((pr) => {
      const act = pr.name === st.activeProfile;
      const card = document.createElement("div");
      card.className = `prof-card${act ? " is-selected" : ""}`;
      card.innerHTML = `
        <div>
          <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:10px;">
            <span class="swiss-meta" style="color:${act ? "var(--color-status-ok)" : "var(--color-text-muted)"}; font-weight:${act ? "600" : "400"};">Preset ${pr.num}</span>
            <span class="hair-badge">${pr.tag}</span>
          </div>
          <h2 style="margin:0 0 6px; font-size:15px; font-weight:600; color:var(--color-text-primary);">${pr.name}</h2>
          <p style="margin:0; font-size:12px; color:var(--color-text-secondary); line-height:1.55;">${H.tr(pr.descKey)}</p>
        </div>
        <div>
          <div class="spec-kv" style="margin-bottom:14px;">
            ${pr.specs.map(([k, v]) => `<div class="spec-kv-row"><span style="color:var(--color-text-muted);">${k}</span><span>${v}</span></div>`).join("")}
          </div>
          <button type="button" class="btn-swiss${act ? " is-primary" : ""}" style="width:100%;" data-prof-card="${pr.name}">
            ${act ? H.tr("prof_cur") : H.tr("prof_enable", pr.name)}
          </button>
        </div>
      `;
      host.appendChild(card);
    });

    // Card 06: Custom Profile
    const isCustom = st.activeProfile === "Custom";
    const activeCust = isCustom && st.activeCustomId ? st.savedCustomProfiles.find((x) => x.id === st.activeCustomId) : null;
    const canOverwrite = isCustom && !!activeCust && st.customDirty;
    const cCard = document.createElement("div");
    cCard.className = `prof-card${isCustom ? " is-selected" : ""}`;
    cCard.innerHTML = `
      <div>
        <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:10px;">
          <span class="swiss-meta" style="color:${isCustom ? "var(--color-status-warn)" : "var(--color-text-muted)"}; font-weight:${isCustom ? "600" : "400"};">Preset 06${st.customDirty ? " · DRAFT*" : ""}</span>
          <span class="hair-badge">User Modified</span>
        </div>
        <h2 style="margin:0 0 6px; font-size:15px; font-weight:600; color:var(--color-text-primary);">Custom${activeCust ? ` · ${escHtml(activeCust.name)}` : ""}</h2>
        <p style="margin:0; font-size:12px; color:var(--color-text-secondary); line-height:1.55;">${H.tr("p_desc_5")}</p>
      </div>
      <div>
        <div class="spec-kv" style="margin-bottom:12px;">
          <div class="spec-kv-row"><span style="color:var(--color-text-muted);">DSP &amp; Trim</span><span>${isCustom ? H.tr("p_cust_edit") : H.tr("p_cust_none")}</span></div>
          <div class="spec-kv-row"><span style="color:var(--color-text-muted);">Soft Limiter</span><span>${st.limiterOn ? `${H.tr("p_spec_on")} (−0.1 dBFS)` : H.tr("p_spec_off")}</span></div>
          <div class="spec-kv-row"><span style="color:var(--color-text-muted);">Lip-Sync Delay</span><span>${st.delayMs > 0 ? `${st.delayMs} ms` : H.tr("p_spec_zero_dly")}</span></div>
        </div>
        <div style="display:flex; flex-direction:column; gap:6px;">
          <input id="prof-save-name" type="text" maxlength="28" class="swiss-input" style="width:100%;" placeholder="${H.tr("prof_save_ph")}" value="${escHtml(prevDraft || (activeCust ? activeCust.name : ""))}"/>
          <div style="display:flex; gap:6px;">
            <button type="button" class="btn-swiss is-primary" style="flex:1;" id="prof-save-new-btn">${H.tr("prof_save_new")}</button>
            <button type="button" class="btn-swiss" id="prof-overwrite-btn" style="flex:1;" ${canOverwrite ? "" : "disabled"}>${H.tr("prof_overwrite")}</button>
          </div>
        </div>
      </div>
    `;
    host.appendChild(cCard);
    if (prevFocused) {
      const nextInp = document.getElementById("prof-save-name");
      if (nextInp) nextInp.focus();
    }

    // Saved custom profiles 2x2 grid
    const sList = document.getElementById("prof-saved-list");
    const sCnt = document.getElementById("prof-saved-count");
    if (sCnt) sCnt.textContent = H.tr("prof_cnt_fmt", st.savedCustomProfiles.length);
    if (sList) {
      if (st.savedCustomProfiles.length === 0) {
        sList.innerHTML = `<div style="grid-column:1 / -1; padding:20px; text-align:center;" class="swiss-meta">${H.tr("prof_saved_empty")}</div>`;
      } else {
        sList.innerHTML = "";
        st.savedCustomProfiles.forEach((p, idx) => {
          const isAct = isCustom && st.activeCustomId === p.id;
          const trims = Array.isArray(p.trims_db) ? p.trims_db : [0, 0, 0, 0, 0, 0];
          const card = document.createElement("div");
          card.className = `prof-card${isAct ? " is-selected" : ""}`;
          card.innerHTML = `
            <div>
              <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:8px;">
                <span class="swiss-meta" style="color:${isAct ? "var(--color-status-ok)" : "var(--color-text-muted)"}; font-weight:${isAct ? "600" : "400"};">Custom #${idx + 1}</span>
                <span class="hair-badge">${escHtml(p.speaker_layout || st.speakerLayout || "5.1")}</span>
              </div>
              <h2 style="margin:0 0 6px; font-size:15px; font-weight:600; color:var(--color-text-primary);">${escHtml(p.name)}</h2>
            </div>
            <div>
              <div class="spec-kv" style="margin-bottom:12px;">
                <div class="spec-kv-row"><span style="color:var(--color-text-muted);">Master / Limiter</span><span>${Number(p.master_db ?? 0).toFixed(1)} dB / ${p.limiter_enabled ? H.tr("p_spec_on") : H.tr("p_spec_off")}</span></div>
                <div class="spec-kv-row"><span style="color:var(--color-text-muted);">Lip-Sync / Align</span><span>${p.lip_sync_delay_ms ?? 0} ms / ${p.time_alignment_enabled ? H.tr("p_spec_on") : H.tr("p_spec_off")}</span></div>
                <div class="spec-kv-row"><span style="color:var(--color-text-muted);">Trims</span><span>${trims.map((v) => (v > 0 ? `+${v}` : `${v}`)).join(" / ")}</span></div>
              </div>
              <div style="display:flex; gap:6px;">
                <button type="button" class="btn-swiss${isAct ? " is-primary" : ""}" style="flex:1;" data-apply-cust="${escHtml(p.id)}">${isAct ? H.tr("prof_cur") : H.tr("prof_enable", escHtml(p.name))}</button>
                <button type="button" class="btn-swiss" style="color:var(--color-status-danger); border-color:rgba(248,113,113,0.4);" data-del-cust="${escHtml(p.id)}">${H.tr("prof_del")}</button>
              </div>
            </div>
          `;
          sList.appendChild(card);
        });
      }
    }
  }

  function selectBuiltin(name, sendIpc) {
    const spec = BUILTIN_SPECS.find((x) => x.name === name) || BUILTIN_SPECS[0];
    st.activeProfile = spec.name;
    st.activeCustomId = null;
    st.customDirty = false;
    st.dspMode = spec.mode;
    st.limiterOn = spec.lim;
    st.delayMs = spec.delay;
    st.trimsDb = spec.trims.slice();
    st.mutes = [false, false, false, false, false, false];
    st.solos = [false, false, false, false, false, false];
    st.phases = [false, false, false, false, false, false];
    st.routeMap = [0, 1, 2, 3, 4, 5];
    st.routingPreset = spec.upmix ? 1 : 0;
    if (spec.mode === "bitperfect") {
      st.masterDb = 0.0; st.muted = false; st.expMode = false; st.timeAlignOn = false;
    } else if (spec.name === "Flat") {
      st.masterDb = 0.0; st.muted = false; st.timeAlignOn = false;
    }
    if (sendIpc && typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("set_profile", { profile: spec.name });
    }
    if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
    H.showToast(H.tr("t_prof", spec.name));
  }

  function markDirty() {
    if (H.isDirectLocked()) return;
    st.activeProfile = "Custom";
    st.customDirty = true;
    refresh();
  }

  function refresh() {
    syncProfileIndicators();
    syncDirectLockUI();
    renderProfileCards();
  }

  function init() {
    refresh();

    document.querySelectorAll("#dash-prof-group [data-prof]").forEach((b) => {
      b.addEventListener("click", () => selectBuiltin(b.getAttribute("data-prof"), true));
    });

    const dashSel = document.getElementById("dash-custom-select");
    if (dashSel) {
      dashSel.addEventListener("change", (e) => {
        const val = e.target.value;
        if (val === "__draft__") {
          markDirty();
        } else {
          const hit = st.savedCustomProfiles.find((x) => x.id === val);
          const sent = typeof window.sendNativeCommand === "function" && window.sendNativeCommand("apply_custom_profile", { id: val });
          if (!sent && hit) {
            st.masterDb = Number(hit.master_db ?? 0);
            st.limiterOn = !!hit.limiter_enabled;
            st.delayMs = Number(hit.lip_sync_delay_ms ?? 0);
            st.timeAlignOn = !!hit.time_alignment_enabled;
            if (Array.isArray(hit.trims_db)) st.trimsDb = hit.trims_db.slice();
            if (hit.speaker_layout) st.speakerLayout = hit.speaker_layout;
          }
          st.activeProfile = "Custom"; st.activeCustomId = val; st.customDirty = false;
          if (hit) H.showToast(H.tr("t_prof", hit.name));
          if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
          else refresh();
        }
      });
    }

    const cardsHost = document.getElementById("prof-cards-host");
    if (cardsHost) {
      cardsHost.addEventListener("click", (e) => {
        const btn = e.target.closest("[data-prof-card]");
        if (btn) { selectBuiltin(btn.getAttribute("data-prof-card"), true); return; }
        if (e.target.id === "prof-save-new-btn") {
          const inp = document.getElementById("prof-save-name");
          const nm = inp ? inp.value.trim() : "";
          if (!nm) return;
          const sent = typeof window.sendNativeCommand === "function" && window.sendNativeCommand("save_custom_profile", { name: nm });
          if (!sent) {
            const lid = "cust_" + Date.now();
            st.savedCustomProfiles.push({ id: lid, name: nm, speaker_layout: st.speakerLayout, master_db: st.masterDb, limiter_enabled: st.limiterOn, lip_sync_delay_ms: st.delayMs, time_alignment_enabled: st.timeAlignOn, trims_db: st.trimsDb.slice() });
            st.activeCustomId = lid;
          }
          if (inp) inp.value = "";
          st.activeProfile = "Custom"; st.customDirty = false;
          H.showToast(H.tr("t_cust_sv", nm));
          refresh();
        } else if (e.target.id === "prof-overwrite-btn") {
          if (!st.activeCustomId) return;
          const inp = document.getElementById("prof-save-name");
          const hit = st.savedCustomProfiles.find((x) => x.id === st.activeCustomId);
          const nm = (inp && inp.value.trim()) || (hit ? hit.name : "Custom");
          const sent = typeof window.sendNativeCommand === "function" && window.sendNativeCommand("save_custom_profile", { id: st.activeCustomId, name: nm });
          if (!sent && hit) {
            hit.name = nm;
            hit.master_db = st.masterDb;
            hit.limiter_enabled = st.limiterOn;
            hit.lip_sync_delay_ms = st.delayMs;
            hit.time_alignment_enabled = st.timeAlignOn;
            hit.trims_db = st.trimsDb.slice();
          }
          st.customDirty = false;
          H.showToast(H.tr("t_cust_upd", nm));
          refresh();
        }
      });
    }

    const savedList = document.getElementById("prof-saved-list");
    if (savedList) {
      savedList.addEventListener("click", (e) => {
        const apBtn = e.target.closest("[data-apply-cust]");
        const dlBtn = e.target.closest("[data-del-cust]");
        if (apBtn) {
          const ap = apBtn.getAttribute("data-apply-cust");
          const hit = st.savedCustomProfiles.find((x) => x.id === ap);
          const sent = typeof window.sendNativeCommand === "function" && window.sendNativeCommand("apply_custom_profile", { id: ap });
          if (!sent && hit) {
            st.masterDb = Number(hit.master_db ?? 0);
            st.limiterOn = !!hit.limiter_enabled;
            st.delayMs = Number(hit.lip_sync_delay_ms ?? 0);
            st.timeAlignOn = !!hit.time_alignment_enabled;
            if (Array.isArray(hit.trims_db)) st.trimsDb = hit.trims_db.slice();
            if (hit.speaker_layout) st.speakerLayout = hit.speaker_layout;
          }
          st.activeProfile = "Custom"; st.activeCustomId = ap; st.customDirty = false;
          if (hit) H.showToast(H.tr("t_prof", hit.name));
          if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
          else refresh();
        } else if (dlBtn) {
          const dl = dlBtn.getAttribute("data-del-cust");
          const hit = st.savedCustomProfiles.find((x) => x.id === dl);
          if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("delete_custom_profile", { id: dl });
          st.savedCustomProfiles = st.savedCustomProfiles.filter((x) => x.id !== dl);
          if (st.activeCustomId === dl) { st.activeCustomId = null; st.customDirty = true; }
          if (hit) H.showToast(H.tr("t_cust_del", hit.name));
          refresh();
        }
      });
    }
  }

  window.HT306.profiles = { init, refresh, selectBuiltin, markDirty, syncDirectLockUI };
})();
