/**
 * HT306 Digital DDC - 5.1 Acoustic Sweep, 3D Orbit Stage & Bit-Depth Quantization Lab
 */
(function () {
  "use strict";

  const H = window.HT306;
  const S3D = H.stage3d;
  const st = H.state;

  const cam = { yaw: -0.35, pitch: 0.54, zoom: 1.05, wave: 0, dragging: false, moved: false, lx: 0, ly: 0, hover: null, raf: 0, last: 0 };
  const tstCache = S3D.makeCache();
  let tstStatic = null, tstHits = [];

  function projTst(wx, wy, wz, cw, ch) {
    const cy = Math.cos(cam.yaw), sy = Math.sin(cam.yaw), x1 = wx * cy - wz * sy, z1 = wx * sy + wz * cy;
    const cp = Math.cos(cam.pitch), sp = Math.sin(cam.pitch), y2 = wy * cp + z1 * sp, d = (11.5 / cam.zoom) + z1 * cp - wy * sp;
    if (d < 0.8) return null;
    const sc = (Math.min(cw, ch) * 1.08) / d;
    return { x: cw * 0.5 + x1 * sc, y: ch * 0.55 - y2 * sc, z: d, scale: sc };
  }

  function renderTestPills() {
    const host = document.getElementById("tst-speaker-pills");
    if (!host) return;
    host.innerHTML = "";
    H.CH_CODES.forEach((code, idx) => {
      const on = H.isChActive(idx);
      const act = on && code === st.activeTestCh;
      const mapped = st.routeMap[idx];
      const remapped = on && mapped !== undefined && mapped !== idx && !H.isDirectLocked();
      const b = document.createElement("button");
      b.type = "button";
      b.className = "col-cell";
      b.disabled = !on;
      b.style.cssText = `background:${act ? "var(--color-bg-elevated)" : "var(--color-bg-surface)"}; border:none; border-left:1px solid var(--color-border-subtle); text-align:left; opacity:${on ? "1" : "0.35"}; ${act ? "box-shadow:inset 0 -2px 0 var(--color-accent-solid);" : ""}`;
      b.setAttribute("data-tst-ch", code);
      b.innerHTML = `
        <div style="display:flex; justify-content:space-between; width:100%;">
          <span class="swiss-meta" style="color:${act ? "var(--color-accent-solid)" : (remapped ? "var(--color-status-warn)" : "var(--color-text-primary)")}; font-weight:700;">${code}${remapped ? `←${H.CH_CODES[mapped]}` : ""}</span>
          <span class="swiss-meta">${on ? `${st.distancesM[idx].toFixed(2)}m` : H.tr("rt_off")}</span>
        </div>
        <span class="swiss-meta">${on ? H.CH_PINS[idx] : "--"}</span>
      `;
      host.appendChild(b);
    });
  }

  function drawTst() {
    const cv = document.getElementById("tst-canvas");
    if (!cv) return;
    const rc = cv.getBoundingClientRect();
    if (rc.width < 20 || rc.height < 20) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
    const w = Math.round(rc.width * dpr), h = Math.round(rc.height * dpr);
    if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
    const ctx = cv.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, rc.width, rc.height);
    const floorY = -0.55;
    if (!tstStatic) tstStatic = S3D.createStaticCloud({ radiusMax: 5.5, floorY, step: 0.16, screenZ: 4.6, screenW: 1.5, screenH: 1.35, rings: [2, 4] });

    const spks = [];
    H.CH_CODES.forEach((code, idx) => {
      if (!H.isChActive(idx)) return;
      const dist = st.distancesM[idx], rad = (st.anglesDeg[idx] * Math.PI) / 180;
      const wx = Math.sin(rad) * dist, wz = Math.cos(rad) * dist, wy = code === "LFE" ? -0.20 : 0.48;
      const p = projTst(wx, wy, wz, rc.width, rc.height);
      if (p) spks.push({ code, idx, dist, deg: st.anglesDeg[idx], wx, wy, wz, proj: p, isAct: code === st.activeTestCh, isHover: cam.hover === code });
    });

    const pal = S3D.renderCloud(ctx, rc.width, rc.height, dpr, projTst, tstStatic, spks, {
      cache: tstCache, camKey: `${cam.yaw.toFixed(3)}|${cam.pitch.toFixed(3)}|${cam.zoom.toFixed(2)}`,
      floorY, cabScale: 1.08, wavePhase: cam.wave, waveMaxR: 6.2, waveBand: 0.55
    });

    const tvTop = projTst(0, 1.52, 4.6, rc.width, rc.height);
    if (tvTop) { ctx.fillStyle = pal.sec; ctx.font = "11px 'JetBrains Mono', monospace"; ctx.textAlign = "center"; ctx.fillText(H.tr("tst_screen_lbl"), tvTop.x, tvTop.y); }
    const seatLbl = projTst(0, floorY - 0.15, 0, rc.width, rc.height);
    if (seatLbl) { ctx.fillStyle = pal.sec; ctx.font = "600 11px 'JetBrains Mono', monospace"; ctx.textAlign = "center"; ctx.fillText(H.tr("tst_listener_lbl"), seatLbl.x, seatLbl.y); }

    tstHits = [];
    spks.forEach((sp) => {
      const isLfe = sp.code === "LFE";
      const lp = projTst(sp.wx, sp.wy + (isLfe ? 0.58 : 0.54), sp.wz, rc.width, rc.height);
      const mapped = st.routeMap[sp.idx];
      const remapped = mapped !== undefined && mapped !== sp.idx && !H.isDirectLocked();
      if (lp) {
        ctx.fillStyle = sp.isAct ? (isLfe ? pal.warn : pal.acc) : (remapped ? pal.warn : pal.text);
        ctx.font = "600 11px 'JetBrains Mono', monospace"; ctx.textAlign = "center";
        ctx.fillText(`${remapped ? `${sp.code} ← ${H.CH_CODES[mapped]}` : sp.code} (${sp.dist.toFixed(1)}m)`, lp.x, lp.y);
      }
      tstHits.push({ code: sp.code, x: sp.proj.x, y: sp.proj.y, r: Math.max(22, sp.proj.scale * 0.34) });
    });

    const actI = H.CH_CODES.indexOf(st.activeTestCh);
    const infoEl = document.getElementById("tst-active-info");
    if (infoEl && actI >= 0) {
      infoEl.textContent = H.tr("tst_act_fmt", st.activeTestCh, Math.round(st.anglesDeg[actI]), st.distancesM[actI].toFixed(2), H.CH_PINS[actI]);
    }
  }

  function syncBitLabUI() {
    const locked = H.isDirectLocked();
    const guard = document.getElementById("exp-bitperfect-guard");
    if (guard) guard.classList.toggle("is-visible", locked);

    const expChk = document.getElementById("tst-exp-toggle");
    const ditChk = document.getElementById("tst-dither-toggle");
    if (expChk) {
      expChk.disabled = locked;
      expChk.checked = !locked && st.expMode;
      if (expChk.closest("label")) expChk.closest("label").style.opacity = locked ? "0.42" : "1";
    }
    if (ditChk) {
      ditChk.disabled = locked;
      ditChk.checked = st.ditherOn;
      if (ditChk.closest("label")) ditChk.closest("label").style.opacity = locked ? "0.42" : "1";
    }

    const disCtrl = locked || !st.expMode;
    const bitSl = document.getElementById("tst-bit-slider");
    const bitDec = document.getElementById("tst-bit-dec");
    const bitInc = document.getElementById("tst-bit-inc");
    if (bitSl) { bitSl.value = st.expBits; bitSl.disabled = disCtrl; }
    if (bitDec) bitDec.disabled = disCtrl;
    if (bitInc) bitInc.disabled = disCtrl;
    document.querySelectorAll("#tst-bit-presets [data-bits]").forEach((b) => {
      b.disabled = disCtrl;
      b.classList.toggle("is-active", parseInt(b.getAttribute("data-bits"), 10) === st.expBits);
    });

    const br = document.getElementById("tst-bit-readout");
    const sr = document.getElementById("tst-snr-readout");
    const ls = document.getElementById("tst-lab-status");
    const ds = document.getElementById("tst-dither-status");
    if (br) br.textContent = `${st.expBits}-bit`;
    if (sr) sr.textContent = `~${(st.expBits * 6.02 + 1.76).toFixed(1)} dB DR`;
    if (ls) {
      ls.textContent = (!locked && st.expMode) ? H.tr("tst_lab_exp", st.expBits) : H.tr("tst_lab_auto");
      ls.style.color = (!locked && st.expMode) ? "var(--color-accent-solid)" : "var(--color-status-ok)";
    }
    if (ds) {
      ds.textContent = st.ditherOn ? H.tr("tst_on") : H.tr("tst_off_trunc");
      ds.style.color = st.ditherOn ? "var(--color-status-ok)" : "var(--color-status-warn)";
    }
  }

  function refresh() {
    if (!H.isChActive(H.CH_CODES.indexOf(st.activeTestCh))) st.activeTestCh = "FL";
    renderTestPills();
    syncBitLabUI();

    const sigNames = ["CHIRP SWEEP", "PINK NOISE", "1kHz SINE", "IMD 60Hz+7kHz", "POLARITY"];
    st.testSignalName = sigNames[st.testSignal] || "PINK NOISE";
    document.querySelectorAll("#tst-signal-group [data-sig]").forEach((b) => {
      b.classList.toggle("is-active", parseInt(b.getAttribute("data-sig"), 10) === st.testSignal);
    });

    const lvlEl = document.getElementById("tst-lvl-val");
    if (lvlEl) lvlEl.textContent = `${st.testLevelDb}.0 dBFS`;

    const stTxt = document.getElementById("tst-status-txt");
    if (stTxt) {
      if (st.sweepRunning) {
        stTxt.textContent = `${H.tr("tst_sweeping")} (${st.activeTestCh} · ${st.testSignalName} @ ${st.testLevelDb} dBFS)`;
        stTxt.style.color = "var(--color-status-warn)";
      } else {
        stTxt.textContent = `${H.tr("tst_ready")} (${st.testSignalName})`;
        stTxt.style.color = "var(--color-status-ok)";
      }
    }

    if (st.activeTab === "test") drawTst();
  }

  function sendSweep(subAction, autoLoop) {
    if (typeof window.sendNativeCommand !== "function") return;
    window.sendNativeCommand("test_sweep", {
      sweep_action: subAction,
      channel: st.activeTestCh,
      level_db: st.testLevelDb,
      signal_type: st.testSignal,
      auto_loop: !!autoLoop
    });
  }

  function fireSingleSpeaker(ch) {
    if (!H.isChActive(H.CH_CODES.indexOf(ch))) return;
    st.activeTestCh = ch;
    st.sweepRunning = true;
    st.sweepAutoLoop = false;
    cam.wave = 0.01;
    sendSweep("start", false);
    refresh();
    H.showToast(H.tr("t_test_ch", ch, st.testSignalName));
  }

  function sendExperiment() {
    if (typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("set_experiment", {
        experiment_mode: st.expMode,
        experiment_bit_depth: st.expBits,
        experiment_dither: st.ditherOn
      });
    }
  }

  function tickTst(now) {
    if (document.hidden || st.activeTab !== "test") { cam.raf = 0; cam.last = 0; return; }
    const ts = typeof now === "number" ? now : performance.now();
    if (!cam.last || ts - cam.last >= 33) {
      const dt = cam.last ? Math.min(100, ts - cam.last) : 33;
      cam.last = ts;
      cam.wave = (cam.wave + 0.00029 * dt) % 1;
      drawTst();
    }
    cam.raf = requestAnimationFrame(tickTst);
  }

  function startAnimation() {
    if (cam.raf) cancelAnimationFrame(cam.raf);
    cam.last = 0;
    requestAnimationFrame(() => { drawTst(); tickTst(); });
  }
  function stopAnimation() {
    if (cam.raf) { cancelAnimationFrame(cam.raf); cam.raf = 0; cam.last = 0; }
    S3D.releaseCache(tstCache);
  }

  function init() {
    refresh();

    const cv = document.getElementById("tst-canvas");
    if (cv) {
      cv.addEventListener("pointerdown", (e) => {
        const r = cv.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
        for (const h of tstHits) { if (Math.hypot(x - h.x, y - h.y) <= h.r) { fireSingleSpeaker(h.code); return; } }
        cam.dragging = true; cam.lx = e.clientX; cam.ly = e.clientY; cv.setPointerCapture(e.pointerId); cv.style.cursor = "grabbing";
      });
      cv.addEventListener("pointermove", (e) => {
        const r = cv.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
        if (cam.dragging) {
          cam.yaw += (e.clientX - cam.lx) * 0.008;
          cam.pitch = Math.max(0.14, Math.min(1.48, cam.pitch + (e.clientY - cam.ly) * 0.008));
          cam.lx = e.clientX; cam.ly = e.clientY;
          drawTst();
        } else {
          let hv = null;
          for (const h of tstHits) { if (Math.hypot(x - h.x, y - h.y) <= h.r) { hv = h.code; break; } }
          if (hv !== cam.hover) { cam.hover = hv; cv.style.cursor = hv ? "pointer" : "grab"; }
        }
      });
      cv.addEventListener("wheel", (e) => {
        e.preventDefault();
        cam.zoom = Math.max(0.65, Math.min(1.75, cam.zoom + (e.deltaY < 0 ? 0.08 : -0.08)));
        drawTst();
      }, { passive: false });
      const endOrb = () => { cam.dragging = false; cv.style.cursor = "grab"; };
      cv.addEventListener("pointerup", endOrb);
      cv.addEventListener("pointercancel", endOrb);
    }

    document.querySelectorAll("#tst-cam-group [data-cam]").forEach((b) => {
      b.addEventListener("click", () => {
        document.querySelectorAll("#tst-cam-group .seg-btn").forEach((x) => x.classList.toggle("is-active", x === b));
        const m = b.getAttribute("data-cam");
        if (m === "top") { cam.yaw = 0; cam.pitch = 1.48; cam.zoom = 1.02; }
        else if (m === "ear") { cam.yaw = 0; cam.pitch = 0.2; cam.zoom = 1.12; }
        else { cam.yaw = -0.35; cam.pitch = 0.54; cam.zoom = 1.05; }
        drawTst();
      });
    });

    const zIn = document.getElementById("tst-z-in");
    const zOut = document.getElementById("tst-z-out");
    if (zIn) zIn.addEventListener("click", () => { cam.zoom = Math.min(1.75, cam.zoom + 0.15); });
    if (zOut) zOut.addEventListener("click", () => { cam.zoom = Math.max(0.65, cam.zoom - 0.15); });

    const pills = document.getElementById("tst-speaker-pills");
    if (pills) {
      pills.addEventListener("click", (e) => {
        const b = e.target.closest("[data-tst-ch]");
        if (b && !b.disabled) fireSingleSpeaker(b.getAttribute("data-tst-ch"));
      });
    }

    const swpBtn = document.getElementById("tst-sweep-btn");
    if (swpBtn) {
      swpBtn.addEventListener("click", () => {
        st.activeTestCh = "FL";
        st.sweepRunning = true;
        st.sweepAutoLoop = true;
        cam.wave = 0.01;
        sendSweep("start", true);
        refresh();
      });
    }

    const stpBtn = document.getElementById("tst-stop-btn");
    if (stpBtn) {
      stpBtn.addEventListener("click", () => {
        st.sweepRunning = false;
        st.sweepAutoLoop = false;
        sendSweep("stop", false);
        refresh();
      });
    }

    document.querySelectorAll("#tst-signal-group [data-sig]").forEach((b) => {
      b.addEventListener("click", () => {
        st.testSignal = parseInt(b.getAttribute("data-sig"), 10);
        if (st.sweepRunning) sendSweep("start", st.sweepAutoLoop);
        refresh();
      });
    });

    const lvlDec = document.getElementById("tst-lvl-dec");
    const lvlInc = document.getElementById("tst-lvl-inc");
    if (lvlDec) lvlDec.addEventListener("click", () => {
      st.testLevelDb = Math.max(-60, st.testLevelDb - 1);
      if (st.sweepRunning) sendSweep("start", st.sweepAutoLoop);
      refresh();
    });
    if (lvlInc) lvlInc.addEventListener("click", () => {
      st.testLevelDb = Math.min(-12, st.testLevelDb + 1);
      if (st.sweepRunning) sendSweep("start", st.sweepAutoLoop);
      refresh();
    });

    const expChk = document.getElementById("tst-exp-toggle");
    const ditChk = document.getElementById("tst-dither-toggle");
    const bitSl = document.getElementById("tst-bit-slider");
    const bitDec = document.getElementById("tst-bit-dec");
    const bitInc = document.getElementById("tst-bit-inc");

    if (expChk) expChk.addEventListener("change", (e) => {
      st.expMode = e.target.checked;
      syncBitLabUI();
      sendExperiment();
      if (window.HT306.profiles) window.HT306.profiles.markDirty();
    });
    if (ditChk) ditChk.addEventListener("change", (e) => {
      st.ditherOn = e.target.checked;
      syncBitLabUI();
      sendExperiment();
      if (window.HT306.profiles) window.HT306.profiles.markDirty();
    });
    const setBits = (v) => {
      st.expBits = Math.max(1, Math.min(24, v));
      syncBitLabUI();
      sendExperiment();
      if (window.HT306.profiles) window.HT306.profiles.markDirty();
    };
    if (bitSl) bitSl.addEventListener("input", (e) => setBits(parseInt(e.target.value, 10)));
    if (bitDec) bitDec.addEventListener("click", () => setBits(st.expBits - 1));
    if (bitInc) bitInc.addEventListener("click", () => setBits(st.expBits + 1));
    document.querySelectorAll("#tst-bit-presets [data-bits]").forEach((b) => {
      b.addEventListener("click", () => setBits(parseInt(b.getAttribute("data-bits"), 10)));
    });
  }

  window.HT306.test = { init, refresh, startAnimation, stopAnimation };
})();
