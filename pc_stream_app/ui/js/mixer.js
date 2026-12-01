/**
 * HT306 Digital DDC - Exact Prototype Mixer Strip Layout, Master Volume Sync, Limiter & Lip-Sync Delay
 */
(function () {
  "use strict";

  const H = window.HT306;
  const st = H.state;

  function renderMixerStrips() {
    const host = document.getElementById("mix-faders-host");
    if (!host) return;
    host.innerHTML = "";
    H.CH_CODES.forEach((code, idx) => {
      const strip = document.createElement("div");
      strip.className = "ch-strip";
      strip.setAttribute("data-mix-strip", idx);
      strip.innerHTML = `
        <div style="width:100%; display:flex; justify-content:space-between; align-items:center; gap:4px;">
          <span class="swiss-meta" style="color:var(--color-text-primary); font-weight:700;">${code}</span>
          <span class="swiss-meta" style="white-space:nowrap;">${H.CH_PINS[idx]}</span>
        </div>
        <div style="width:100%; font-size:11px; color:var(--color-text-secondary); white-space:nowrap; overflow:hidden; text-overflow:ellipsis;">${H.CH_FULL_NAMES[idx]}</div>
        <div class="ch-fader-well">
          <div class="ch-vmeter"><div id="m-vm-${idx}" class="ch-vmeter-fill"></div></div>
          <div class="ch-vslider-wrap"><input type="range" min="-12" max="12" step="0.5" value="${st.trimsDb[idx]}" data-mix-fader="${idx}" class="ch-vslider" aria-label="Trim gain ${code}"/></div>
        </div>
        <div class="swiss-meta" id="m-val-${idx}" style="color:var(--color-text-primary); font-weight:600;">${st.trimsDb[idx] > 0 ? "+" : ""}${st.trimsDb[idx].toFixed(1)} dB</div>
        <div class="seg-group" style="width:100%; display:grid; grid-template-columns:repeat(3,minmax(0,1fr));">
          <button type="button" class="seg-btn" data-mix-solo="${idx}" style="padding:5px 0;">S</button>
          <button type="button" class="seg-btn" data-mix-mute="${idx}" style="padding:5px 0;">M</button>
          <button type="button" class="seg-btn" data-mix-phase="${idx}" style="padding:5px 0;">O</button>
        </div>
        <button type="button" class="btn-swiss" data-mix-rst="${idx}" data-i18n="mix_rst_0" style="width:100%; padding:4px;">${H.tr("mix_rst_0")}</button>
      `;
      host.appendChild(strip);
    });
  }

  function syncMasterUI() {
    const numTxt = st.muted ? "MUTE" : `${st.masterDb > 0 ? "+" : ""}${st.masterDb.toFixed(1)}`;
    const dNum = document.getElementById("dash-master-num");
    const mNum = document.getElementById("mix-master-num");
    const dSl = document.getElementById("dash-master-slider");
    const mSl = document.getElementById("mix-master-slider");
    const dMute = document.getElementById("dash-mute-btn");
    const dMuteTxt = document.getElementById("dash-mute-txt");
    const mMute = document.getElementById("mix-mute-btn");
    const badge = document.getElementById("dash-master-badge");

    if (dNum) {
      dNum.textContent = numTxt;
      dNum.style.color = st.muted ? "var(--color-status-danger)" : "var(--color-text-primary)";
    }
    if (mNum) mNum.textContent = st.muted ? "MUTE" : `${st.masterDb > 0 ? "+" : ""}${st.masterDb.toFixed(1)} dB`;
    if (dSl) dSl.value = st.masterDb;
    if (mSl) mSl.value = st.masterDb;

    document.querySelectorAll("[data-master-snap]").forEach((b) => {
      b.classList.toggle("is-active", !st.muted && Math.abs(parseFloat(b.getAttribute("data-master-snap")) - st.masterDb) < 0.05);
    });
    if (dMute) dMute.classList.toggle("is-warn", st.muted);
    if (dMuteTxt) dMuteTxt.textContent = st.muted ? H.tr("dash_muted") : H.tr("dash_act");
    if (mMute) {
      mMute.classList.toggle("is-warn", st.muted);
      mMute.textContent = st.muted ? H.tr("mix_unmute_btn") : H.tr("mix_mute_btn");
    }
    if (badge) {
      if (st.muted) {
        badge.textContent = H.tr("dash_mute_lbl");
        badge.style.color = "var(--color-status-danger)";
      } else if (st.masterDb === 0) {
        badge.textContent = H.tr("dash_unity");
        badge.style.color = "var(--color-status-ok)";
      } else if (st.masterDb > 0) {
        badge.textContent = H.tr("dash_boost", st.masterDb.toFixed(1));
        badge.style.color = "var(--color-status-warn)";
      } else {
        badge.textContent = H.tr("dash_atten", Math.round(Math.pow(10, st.masterDb / 20) * 100));
        badge.style.color = "var(--color-text-secondary)";
      }
    }
  }

  function syncLimiterAndDelayUI() {
    const locked = H.isDirectLocked();
    const chk = document.getElementById("mix-limiter-toggle");
    const badge = document.getElementById("mix-limiter-badge");
    const engine = document.getElementById("dash-dsp-engine");
    const alignEl = document.getElementById("dash-align-val");

    if (chk) {
      chk.checked = !locked && st.limiterOn;
      chk.disabled = locked;
      if (chk.closest("label")) chk.closest("label").style.opacity = locked ? "0.42" : "1";
    }
    if (badge) {
      badge.textContent = locked ? "Bypass" : (st.limiterOn ? "-0.1 dBFS" : "OFF");
      badge.style.color = (!locked && st.limiterOn) ? "var(--color-status-ok)" : "var(--color-text-muted)";
    }
    if (engine) {
      engine.textContent = locked
        ? "Direct Pass-Through"
        : (st.limiterOn ? "SIMD Biquad + Limiter" : "SIMD Biquad (No Limiter)");
    }
    if (alignEl) {
      alignEl.textContent = locked ? H.tr("dash_align_bp") : (st.timeAlignOn ? H.tr("dash_align_val") : H.tr("dash_align_off"));
      alignEl.style.color = locked ? "var(--color-status-warn)" : (st.timeAlignOn ? "var(--color-status-ok)" : "var(--color-text-muted)");
    }

    const dNum = document.getElementById("mix-delay-num");
    const dSub = document.getElementById("mix-delay-sub");
    const dSl = document.getElementById("mix-delay-slider");
    if (dNum) dNum.textContent = `${st.delayMs} ms`;
    if (dSub) dSub.textContent = `${(st.delayMs * 0.06).toFixed(2)} frames @ 60Hz`;
    if (dSl) dSl.value = st.delayMs;
    document.querySelectorAll("#mix-delay-presets [data-delay-set]").forEach((b) => {
      b.classList.toggle("is-active", parseInt(b.getAttribute("data-delay-set"), 10) === st.delayMs);
    });
  }

  function syncMixerStripsUI() {
    const locked = H.isDirectLocked();
    for (let i = 0; i < 6; i++) {
      const active = H.isChActive(i);
      const v = st.trimsDb[i] || 0;
      const vl = document.getElementById(`m-val-${i}`);
      if (vl) {
        vl.textContent = `${v > 0 ? "+" : ""}${v.toFixed(1)} dB`;
        vl.style.color = v > 0 ? "var(--color-status-warn)" : "var(--color-text-primary)";
      }
      const sl = document.querySelector(`[data-mix-fader="${i}"]`);
      if (sl) { sl.value = v; sl.disabled = !active || locked; }

      const sb = document.querySelector(`[data-mix-solo="${i}"]`);
      if (sb) {
        sb.disabled = !active || locked;
        sb.classList.toggle("is-active", st.solos[i]);
      }
      const mb = document.querySelector(`[data-mix-mute="${i}"]`);
      if (mb) {
        mb.disabled = !active || locked;
        mb.classList.toggle("is-active", st.mutes[i]);
      }
      const pb = document.querySelector(`[data-mix-phase="${i}"]`);
      if (pb) {
        pb.disabled = !active || locked;
        pb.textContent = st.phases[i] ? "180°" : "O";
        pb.classList.toggle("is-active-alt", st.phases[i]);
      }
      const rb = document.querySelector(`[data-mix-rst="${i}"]`);
      if (rb) {
        rb.disabled = !active || locked;
        rb.textContent = H.tr("mix_rst_0");
      }
      const strip = document.querySelector(`[data-mix-strip="${i}"]`);
      if (strip) strip.style.opacity = active ? "1" : "0.35";
    }
  }

  function setMasterDb(val, sendIpc) {
    st.masterDb = Math.max(-60, Math.min(6, Math.round(val * 2) / 2));
    st.muted = false;
    syncMasterUI();
    if (sendIpc && typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("set_volume", { volume_db: st.masterDb, muted: st.muted });
    }
  }

  function setLipSyncMs(ms, sendIpc) {
    st.delayMs = Math.max(0, Math.min(200, Math.round(ms)));
    syncLimiterAndDelayUI();
    if (sendIpc && typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("set_lipsync", { lip_sync_delay_ms: st.delayMs });
    }
    if (window.HT306.profiles && sendIpc) window.HT306.profiles.markDirty();
  }

  function refresh() {
    syncMasterUI();
    syncLimiterAndDelayUI();
    syncMixerStripsUI();
  }

  function init() {
    renderMixerStrips();
    refresh();

    const dSl = document.getElementById("dash-master-slider");
    const mSl = document.getElementById("mix-master-slider");
    if (dSl) dSl.addEventListener("input", (e) => setMasterDb(parseFloat(e.target.value), true));
    if (mSl) mSl.addEventListener("input", (e) => setMasterDb(parseFloat(e.target.value), true));

    document.querySelectorAll("[data-master-snap]").forEach((b) => {
      b.addEventListener("click", () => setMasterDb(parseFloat(b.getAttribute("data-master-snap")), true));
    });

    const toggleMute = () => {
      st.muted = !st.muted;
      syncMasterUI();
      if (typeof window.sendNativeCommand === "function") {
        window.sendNativeCommand("set_volume", { volume_db: st.masterDb, muted: st.muted });
      }
    };
    const dmBtn = document.getElementById("dash-mute-btn");
    const mmBtn = document.getElementById("mix-mute-btn");
    if (dmBtn) dmBtn.addEventListener("click", toggleMute);
    if (mmBtn) mmBtn.addEventListener("click", toggleMute);

    const limChk = document.getElementById("mix-limiter-toggle");
    if (limChk) {
      limChk.addEventListener("change", (e) => {
        st.limiterOn = e.target.checked;
        syncLimiterAndDelayUI();
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("set_limiter", { enabled: st.limiterOn });
        }
        if (window.HT306.profiles) window.HT306.profiles.markDirty();
      });
    }

    const delSl = document.getElementById("mix-delay-slider");
    if (delSl) delSl.addEventListener("input", (e) => setLipSyncMs(parseInt(e.target.value, 10), true));
    document.querySelectorAll("[data-delay-adj]").forEach((b) => {
      b.addEventListener("click", () => setLipSyncMs(st.delayMs + parseInt(b.getAttribute("data-delay-adj"), 10), true));
    });
    document.querySelectorAll("#mix-delay-presets [data-delay-set]").forEach((b) => {
      b.addEventListener("click", () => setLipSyncMs(parseInt(b.getAttribute("data-delay-set"), 10), true));
    });

    const host = document.getElementById("mix-faders-host");
    if (host) {
      host.addEventListener("input", (e) => {
        const idx = e.target.getAttribute("data-mix-fader");
        if (idx === null) return;
        const i = parseInt(idx, 10);
        st.trimsDb[i] = parseFloat(e.target.value);
        syncMixerStripsUI();
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("set_trim", { channel: H.CH_CODES[i], trim_db: st.trimsDb[i] });
        }
        if (window.HT306.profiles) window.HT306.profiles.markDirty();
      });

      host.addEventListener("click", (e) => {
        const s = e.target.getAttribute("data-mix-solo");
        const m = e.target.getAttribute("data-mix-mute");
        const p = e.target.getAttribute("data-mix-phase");
        const r = e.target.getAttribute("data-mix-rst");
        if (s !== null) {
          const i = parseInt(s, 10);
          st.solos[i] = !st.solos[i];
          syncMixerStripsUI();
          if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("set_solo", { channel: H.CH_CODES[i], solo: st.solos[i] });
          if (window.HT306.profiles) window.HT306.profiles.markDirty();
        } else if (m !== null) {
          const i = parseInt(m, 10);
          st.mutes[i] = !st.mutes[i];
          syncMixerStripsUI();
          if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("set_mute", { channel: H.CH_CODES[i], muted: st.mutes[i] });
          if (window.HT306.profiles) window.HT306.profiles.markDirty();
        } else if (p !== null) {
          const i = parseInt(p, 10);
          st.phases[i] = !st.phases[i];
          syncMixerStripsUI();
          if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("set_phase", { channel: H.CH_CODES[i], invert: st.phases[i] });
          if (window.HT306.profiles) window.HT306.profiles.markDirty();
        } else if (r !== null) {
          const i = parseInt(r, 10);
          st.trimsDb[i] = 0.0;
          syncMixerStripsUI();
          if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("set_trim", { channel: H.CH_CODES[i], trim_db: 0.0 });
          if (window.HT306.profiles) window.HT306.profiles.markDirty();
        }
      });
    }

    const rstTrims = document.getElementById("mix-reset-trims");
    if (rstTrims) {
      rstTrims.addEventListener("click", () => {
        st.trimsDb = [0, 0, 0, 0, 0, 0];
        syncMixerStripsUI();
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("set_trim", { reset: true });
        if (window.HT306.profiles) window.HT306.profiles.markDirty();
        H.showToast(H.tr("t_rst_trim"));
      });
    }
    const rstPeaks = document.getElementById("mix-reset-peaks");
    if (rstPeaks) {
      rstPeaks.addEventListener("click", () => {
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("reset_peaks", {});
        H.showToast(H.tr("t_rst_pk"));
      });
    }
  }

  window.HT306.mixer = { init, refresh };
})();
