/**
 * HT306 Digital DDC - Live Native Telemetry Bridge & Real-Time Waveform (Prototype-Matched Layout)
 */
(function () {
  "use strict";

  const H = window.HT306;
  const st = H.state;

  const rtmHist = new Array(60).fill(0);
  let vuBuilt = false;
  let lastConfigHash = "";
  let cachedAccent = "";
  let rtmW = 0;
  let rtmH = 0;
  const vuCache = [];
  const lastPct = new Float64Array(6);
  const lastPeak = new Float64Array(6);
  const lastDb = new Float64Array(6);
  const lastClip = [false, false, false, false, false, false];
  lastDb.fill(-60);

  function ensureVuRows() {
    const host = document.getElementById("dash-vu-rows");
    if (!host || vuBuilt) return;
    vuBuilt = true;
    host.innerHTML = "";
    H.CH_CODES.forEach((c, idx) => {
      const row = document.createElement("div");
      row.className = "vu-row";
      row.setAttribute("data-vu-row", idx);
      row.innerHTML = `
        <span id="d-ch-lbl-${idx}" class="swiss-meta" style="text-align:right; color:var(--color-text-primary); font-weight:600; white-space:nowrap;">${c}</span>
        <div class="vu-bar-shell"><div id="d-vuf-${idx}" class="vu-fill"></div><div id="d-vup-${idx}" class="vu-peak"></div></div>
        <span id="d-vud-${idx}" class="swiss-meta" style="text-align:right;">−∞ dB</span>
      `;
      host.appendChild(row);
      vuCache[idx] = {
        row,
        lbl: document.getElementById(`d-ch-lbl-${idx}`),
        shell: row.querySelector(".vu-bar-shell"),
        fill: document.getElementById(`d-vuf-${idx}`),
        peak: document.getElementById(`d-vup-${idx}`),
        val: document.getElementById(`d-vud-${idx}`),
        mFill: null,
        shellW: 0,
        peakPxMode: false,
        prevOp: "",
        prevLblTxt: c,
        prevLblCol: "",
        prevValTxt: "",
        prevValCol: "",
        prevClip: null
      };
    });
  }

  function measureDashLayout() {
    ensureVuRows();
    for (let i = 0; i < 6; i++) {
      const vc = vuCache[i];
      if (vc && vc.shell) {
        const w = vc.shell.clientWidth;
        if (w > 20) vc.shellW = w;
      }
    }
    const cv = document.getElementById("dash-rtm-canvas");
    if (cv) {
      const rc = cv.getBoundingClientRect();
      if (rc.width >= 20 && rc.height >= 20) {
        rtmW = rc.width;
        rtmH = rc.height;
      }
    }
  }

  function renderRtmCanvas() {
    const cv = document.getElementById("dash-rtm-canvas");
    if (!cv) return;
    if (rtmW < 20 || rtmH < 20) {
      const rc = cv.getBoundingClientRect();
      if (rc.width < 20) return;
      rtmW = rc.width;
      rtmH = rc.height;
    }
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.round(rtmW * dpr), h = Math.round(rtmH * dpr);
    if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
    const ctx = cv.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, rtmW, rtmH);

    ctx.strokeStyle = "rgba(255,255,255,0.06)";
    ctx.lineWidth = 1;
    [0.25, 0.5, 0.75].forEach((f) => {
      ctx.beginPath(); ctx.moveTo(0, rtmH * f); ctx.lineTo(rtmW, rtmH * f); ctx.stroke();
    });

    if (!cachedAccent) {
      cachedAccent = getComputedStyle(document.documentElement).getPropertyValue("--color-accent-solid").trim() || "#d94668";
    }
    const stepX = rtmW / (rtmHist.length - 1);
    ctx.beginPath();
    rtmHist.forEach((v, i) => {
      const x = i * stepX;
      const y = rtmH - (v * (rtmH - 6)) - 3;
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    });
    ctx.strokeStyle = cachedAccent;
    ctx.lineWidth = 1.6;
    ctx.stroke();

    ctx.lineTo(rtmW, rtmH);
    ctx.lineTo(0, rtmH);
    ctx.closePath();
    ctx.fillStyle = "rgba(220, 60, 100, 0.12)";
    ctx.fill();
  }

  function applyVuDomFrame() {
    const onDash = st.activeTab === "dashboard";
    const onMixer = st.activeTab === "mixer";
    if (!onDash && !onMixer) return;

    for (let i = 0; i < 6; i++) {
      const vc = vuCache[i];
      if (!vc) continue;
      const active = H.isChActive(i);
      const p = lastPct[i];
      const pk = lastPeak[i];
      const db = lastDb[i];
      const clp = lastClip[i];

      if (onDash) {
        const op = active ? "1" : "0.35";
        if (vc.prevOp !== op) { vc.prevOp = op; vc.row.style.opacity = op; }

        const mapped = st.routeMap[i];
        const remapped = active && mapped !== undefined && mapped !== i && !H.isDirectLocked();
        const lblTxt = remapped ? `${H.CH_CODES[i]}←${H.CH_CODES[mapped]}` : H.CH_CODES[i];
        const lblCol = remapped ? "var(--color-status-warn)" : "var(--color-text-primary)";
        if (vc.prevLblTxt !== lblTxt) { vc.prevLblTxt = lblTxt; vc.lbl.textContent = lblTxt; }
        if (vc.prevLblCol !== lblCol) { vc.prevLblCol = lblCol; vc.lbl.style.color = lblCol; }

        if (vc.fill) vc.fill.style.transform = `scaleX(${p.toFixed(3)})`;
        if (vc.peak) {
          if (vc.shellW > 20) {
            if (!vc.peakPxMode) { vc.peak.style.left = "0"; vc.peakPxMode = true; }
            const px = Math.max(0, Math.min(vc.shellW - 2, pk * vc.shellW));
            vc.peak.style.transform = `translate3d(${px.toFixed(1)}px, 0, 0)`;
          } else {
            vc.peakPxMode = false;
            vc.peak.style.left = `${(pk * 100).toFixed(1)}%`;
          }
        }
        if (vc.val) {
          let txt, col;
          if (!active) {
            txt = H.tr("rt_off");
            col = "var(--color-text-muted)";
          } else {
            txt = db <= -59.5 ? "−∞ dB" : `${db.toFixed(1)} dB`;
            col = clp ? "var(--color-status-danger)" : (db > -6 ? "var(--color-status-warn)" : "var(--color-text-muted)");
          }
          if (vc.prevValTxt !== txt) { vc.prevValTxt = txt; vc.val.textContent = txt; }
          if (vc.prevValCol !== col) { vc.prevValCol = col; vc.val.style.color = col; }
        }
      }

      if (onMixer) {
        if (!vc.mFill || !vc.mFill.isConnected) vc.mFill = document.getElementById(`m-vm-${i}`);
        if (vc.mFill) {
          vc.mFill.style.transform = `scaleY(${p.toFixed(3)})`;
          if (vc.prevClip !== clp) {
            vc.prevClip = clp;
            vc.mFill.style.background = clp ? "var(--color-status-danger)" : "var(--color-status-ok)";
          }
        }
      }
    }
  }

  function onTabShow() {
    measureDashLayout();
    if (st.activeTab === "dashboard") renderRtmCanvas();
    applyVuDomFrame();
  }

  function updateVuBars(dBFS, peakHoldDb, clipped) {
    ensureVuRows();
    if (st.activeTab === "dashboard" && vuCache[0] && vuCache[0].shellW < 20) {
      measureDashLayout();
    }

    let maxNorm = 0;
    const activeAnySolo = st.solos.some(Boolean);
    for (let i = 0; i < 6; i++) {
      const active = H.isChActive(i);
      const rawDb = Array.isArray(dBFS) && typeof dBFS[i] === "number" ? dBFS[i] : -60;
      const holdDb = Array.isArray(peakHoldDb) && typeof peakHoldDb[i] === "number" ? peakHoldDb[i] : rawDb;
      const isSilenced = !active || st.muted || (!H.isDirectLocked() && (st.mutes[i] || (activeAnySolo && !st.solos[i])));

      const db = isSilenced ? -60.0 : Math.max(-60.0, Math.min(0.0, rawDb));
      const hDb = isSilenced ? -60.0 : Math.max(-60.0, Math.min(0.0, holdDb));
      const pct = Math.max(0, Math.min(1, (db + 60) / 60));
      const hpct = Math.max(0, Math.min(1, (hDb + 60) / 60));

      if (pct > maxNorm) maxNorm = pct;
      lastDb[i] = db;
      lastPct[i] = pct;
      lastPeak[i] = hpct;
      lastClip[i] = !isSilenced && !!(clipped && clipped[i]);
    }

    rtmHist.push(maxNorm);
    rtmHist.shift();
    if (st.activeTab === "dashboard") {
      renderRtmCanvas();
    }
    applyVuDomFrame();
  }

  function applySampleRateUi(mode, activeRate, bitDepth, kbps, capturePath) {
    const normMode = (mode === "48k") ? "48k" : "96k";
    st.sampleRateMode = normMode;
    document.querySelectorAll("#dash-rate-group [data-rate]").forEach((b) => {
      b.classList.toggle("is-active", b.getAttribute("data-rate") === normMode);
    });

    const rr = document.getElementById("dash-rate-readout");
    const wr = document.getElementById("dash-word-readout");
    const kr = document.getElementById("dash-kbps-readout");
    const cb = document.getElementById("dash-capture-badge");

    if (rr) rr.textContent = (activeRate > 0) ? `${(activeRate / 1000).toFixed(1)} kHz` : "Standby";
    if (wr) wr.textContent = `${bitDepth || 24}-bit`;
    if (kr) kr.textContent = `${Math.round(kbps || 0)} KB/s`;
    if (cb) {
      if (capturePath === "vbcable_capture") {
        cb.textContent = H.tr("dash_vu_meta");
        cb.style.color = "var(--color-text-muted)";
      } else if (capturePath === "loopback") {
        cb.textContent = "Skala linier -60.0 s.d. 0.0 dBFS · Loopback Fallback";
        cb.style.color = "var(--color-status-warn)";
      } else {
        cb.textContent = H.tr("dash_vu_meta");
        cb.style.color = "var(--color-text-muted)";
      }
    }
  }

  function formatUptime(sec) {
    const s = Math.max(0, parseInt(sec, 10) || 0);
    const hh = String(Math.floor(s / 3600)).padStart(2, "0");
    const mm = String(Math.floor((s % 3600) / 60)).padStart(2, "0");
    const ss = String(s % 60).padStart(2, "0");
    return `${hh}:${mm}:${ss}`;
  }

  function syncTelemetryUi(data) {
    if (!data || typeof data !== "object") return;
    if (typeof data === "string") {
      try { data = JSON.parse(data); } catch (e) { return; }
    }

    const hw = data.hw_info || {};
    const tel = data.telemetry || {};
    const fmt = data.format || {};

    st.hwDetected = data.state === "READY" || data.state === "STREAMING";
    const connDot = document.getElementById("hdr-conn-dot");
    const connTxt = document.getElementById("hdr-conn-text");
    if (connDot && connTxt) {
      if (st.hwDetected) {
        connDot.style.background = "var(--color-status-ok)";
        connTxt.textContent = hw.com_port ? `${H.tr("top_connected")} (${hw.com_port})` : H.tr("top_connected");
        connTxt.style.color = "var(--color-status-ok)";
      } else {
        connDot.style.background = "var(--color-status-warn)";
        connTxt.textContent = H.tr("top_disconnected");
        connTxt.style.color = "var(--color-status-warn)";
      }
    }

    const activeRate = tel.sample_rate || fmt.rate || 0;
    const bitDepth = tel.bit_depth || fmt.bits || 24;
    const srMode = tel.sample_rate_mode || st.sampleRateMode || "96k";
    const kbps = tel.throughput_kbs || 0;
    const capPath = tel.capture_path || "disconnected";
    Object.assign(st.telemetry, tel);
    if (fmt.rate) st.telemetry.sample_rate = fmt.rate;
    if (fmt.bits) st.telemetry.bit_depth = fmt.bits;

    applySampleRateUi(srMode, activeRate, bitDepth, kbps, capPath);

    const qBlk = tel.usb_queued_blocks || 0;
    const capBlk = tel.usb_ring_capacity || 128;
    const asrcPpm = typeof tel.asrc_drift_ppm === "number" ? tel.asrc_drift_ppm : 0;
    const compPct = typeof tel.codec_compression_pct === "number" ? tel.codec_compression_pct : 100;
    const rtmStat = document.getElementById("dash-rtm-stat");
    if (rtmStat) {
      const sign = asrcPpm >= 0 ? "+" : "";
      rtmStat.textContent = `DMA ${qBlk}/${capBlk} Blok · ASRC ${sign}${asrcPpm.toFixed(1)} ppm · Codec ${compPct.toFixed(0)}%`;
    }

    const hwDma = document.getElementById("set-hw-dma");
    if (hwDma) hwDma.textContent = `${qBlk} / ${capBlk} Blok (48 frm/blok)`;
    const hwPll = document.getElementById("set-hw-pll");
    if (hwPll && hw.pll_freq_hz) hwPll.textContent = `${(hw.pll_freq_hz / 1e6).toFixed(2)} MHz PLL`;
    const hwFw = document.getElementById("set-hw-fw");
    if (hwFw && hw.fw_version) hwFw.textContent = hw.fw_version;

    const serEl = document.getElementById("log-serial-txt");
    if (serEl) {
      const vid = hw.vid ? `0x${hw.vid.toString(16).toUpperCase()}` : "0x2E8A";
      const pid = hw.pid ? `0x${hw.pid.toString(16).toUpperCase()}` : "0x4306";
      serEl.textContent = `${hw.com_port || "USB"} · ${vid}:${pid}`;
    }
    const upEl = document.getElementById("log-uptime");
    if (upEl) upEl.textContent = `Uptime: ${formatUptime(hw.uptime_sec)}`;
    const pioEl = document.getElementById("log-pio-txt");
    if (pioEl) {
      pioEl.textContent = hw.pio_ready ? "PIO0 Lock · PS9850 OK" : "PIO0 Standby";
      pioEl.style.color = hw.pio_ready ? "var(--color-status-ok)" : "var(--color-text-muted)";
    }
    const muxEl = document.getElementById("log-mux-txt");
    if (muxEl) muxEl.textContent = hw.mux_high ? "MUX Active · 3-Lane Direct-I2S" : "MUX Standby";
    const urEl = document.getElementById("log-underrun-txt");
    const hrEl = document.getElementById("log-headroom-txt");
    const usbUr = tel.underrun_count || 0;
    const i2sUr = tel.i2s_underrun_count || 0;
    if (urEl) urEl.textContent = `USB: ${usbUr} · I2S: ${i2sUr}`;
    if (hrEl) {
      const ok = usbUr === 0 && i2sUr === 0;
      hrEl.textContent = ok ? H.tr("log_headroom") : `Drop/Underrun (${usbUr + i2sUr})`;
      hrEl.style.color = ok ? "var(--color-status-ok)" : "var(--color-status-warn)";
    }
    const hbEl = document.getElementById("log-hb-txt");
    if (hbEl) hbEl.textContent = hw.heartbeat_text || "Waiting RP2350…";
    const srcEl = document.getElementById("log-src-txt");
    if (srcEl) {
      srcEl.textContent = tel.input_sample_rate
        ? `In ${Math.round(tel.input_sample_rate / 1000)}kHz (${tel.channels || 6}ch) · ${capPath}`
        : H.tr("log_src");
    }

    const liveFmt = document.getElementById("tst-live-format");
    if (liveFmt) {
      liveFmt.textContent = `(Live: ${bitDepth}-bit @ ${activeRate ? (activeRate / 1000).toFixed(1) + " kHz" : "Standby"})`;
    }

    if (data.audio_driver) {
      st.driver = data.audio_driver;
      if (window.HT306.settings && window.HT306.settings.syncDriverUi) {
        window.HT306.settings.syncDriverUi(data.audio_driver);
      }
    }

    if (data.config) {
      const c = data.config;
      const hash = JSON.stringify(c);
      if (hash !== lastConfigHash) {
        lastConfigHash = hash;
        st.dspMode = c.mode === "bitperfect" ? "bitperfect" : "dsp";
        st.activeProfile = c.profile || "Cinema 5.1";
        st.activeCustomId = c.active_custom_profile_id || null;
        st.customDirty = false;
        if (c.ui_language && c.ui_language !== st.lang && H.I18N[c.ui_language]) {
          st.lang = c.ui_language;
          H.applyTranslations();
        }
        if (c.output_topology && H.LAYOUT_MASKS[c.output_topology]) {
          st.speakerLayout = c.output_topology;
        }
        st.timeAlignOn = !!c.time_alignment_enabled;
        if (typeof c.routing_preset === "number") st.routingPreset = c.routing_preset;
        if (typeof c.master_volume_db === "number") st.masterDb = c.master_volume_db;
        st.muted = !!c.mute_master;
        st.limiterOn = c.limiter_enabled !== false;
        if (typeof c.lip_sync_delay_ms === "number") st.delayMs = c.lip_sync_delay_ms;
        st.expMode = !!c.experiment_mode;
        if (typeof c.experiment_bit_depth === "number") st.expBits = c.experiment_bit_depth;
        st.ditherOn = c.experiment_dither !== false;
        if (Array.isArray(c.trims_db) && c.trims_db.length === 6) st.trimsDb = c.trims_db.slice();
        if (Array.isArray(c.mutes) && c.mutes.length === 6) st.mutes = c.mutes.slice();
        if (Array.isArray(c.solos) && c.solos.length === 6) st.solos = c.solos.slice();
        if (Array.isArray(c.phase_inverts) && c.phase_inverts.length === 6) st.phases = c.phase_inverts.slice();
        if (Array.isArray(c.routing_map) && c.routing_map.length === 6) st.routeMap = c.routing_map.slice();
        if (Array.isArray(c.speaker_distances_m) && c.speaker_distances_m.length === 6) st.distancesM = c.speaker_distances_m.slice();
        if (Array.isArray(c.speaker_angles_deg) && c.speaker_angles_deg.length === 6) st.anglesDeg = c.speaker_angles_deg.slice();
        if (Array.isArray(c.custom_speaker_presets)) {
          st.customPresets = c.custom_speaker_presets.map((p) => ({
            name: p.name, dist: p.distances_m.slice(), ang: p.angles_deg.slice()
          }));
        }
        if (Array.isArray(c.custom_dsp_profiles)) {
          st.savedCustomProfiles = c.custom_dsp_profiles.slice();
        }
        if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
      }
    }

    if (typeof tel.sweep_running === "boolean") {
      const nextCh = (typeof tel.sweep_active_channel === "number" && tel.sweep_active_channel >= 0 && tel.sweep_active_channel < 6)
        ? H.CH_CODES[tel.sweep_active_channel]
        : st.activeTestCh;
      const changed = (st.sweepRunning !== tel.sweep_running) ||
                      (tel.sweep_running && st.activeTestCh !== nextCh) ||
                      (st.sweepAutoLoop !== !!tel.sweep_auto_loop);
      st.sweepRunning = tel.sweep_running;
      st.sweepAutoLoop = !!tel.sweep_auto_loop;
      if (tel.sweep_running && nextCh) st.activeTestCh = nextCh;
      if (typeof tel.test_signal_type === "number") st.testSignal = tel.test_signal_type;
      if (typeof tel.test_level_dbfs === "number") st.testLevelDb = Math.round(tel.test_level_dbfs);
      if (changed && window.HT306.test && window.HT306.test.refresh) {
        window.HT306.test.refresh();
      }
    }

    if (typeof data.live_vu_line === "string" && window.HT306.settings && window.HT306.settings.syncLiveVu) {
      window.HT306.settings.syncLiveVu(data.live_vu_line);
    }

    if (Array.isArray(data.logs) && window.HT306.settings && window.HT306.settings.ingestLogs) {
      window.HT306.settings.ingestLogs(data.logs);
    }

    updateVuBars(data.dBFS, data.peak_hold_db, data.clipped);
  }

  function initTelemetry() {
    ensureVuRows();
    updateVuBars([-60, -60, -60, -60, -60, -60], [-60, -60, -60, -60, -60, -60], [false, false, false, false, false, false]);
    requestAnimationFrame(() => onTabShow());

    document.querySelectorAll("#dash-rate-group [data-rate]").forEach((b) => {
      b.addEventListener("click", () => {
        const mode = b.getAttribute("data-rate");
        const rate = mode === "48k" ? 48000 : 96000;
        applySampleRateUi(mode, rate, st.telemetry.bit_depth, st.telemetry.throughput_kbs, st.telemetry.capture_path);
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("select_sample_rate", { mode, rate });
        }
      });
    });
  }

  window.handleNativeTelemetry = syncTelemetryUi;
  window.updateTelemetry = syncTelemetryUi;
  window.HT306.telemetry = { init: initTelemetry, renderRtmCanvas, updateVuBars, onTabShow };
})();
