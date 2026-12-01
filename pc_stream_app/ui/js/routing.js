/**
 * HT306 Digital DDC - Exact Prototype Routing & Delay Module (Vantage 3D Top-Down + Matrix)
 */
(function () {
  "use strict";

  const H = window.HT306;
  const S3D = H.stage3d;
  const st = H.state;

  let rtZoom = 1.0, rtDragIdx = -1, rtHits = [], rtStatic = null;
  let rtRaf = 0, rtWave = 0, rtLast = 0;
  const rtCache = S3D.makeCache();
  const RT_TILT = 0.34, RT_COS = Math.cos(RT_TILT), RT_SIN = Math.sin(RT_TILT);

  function projRt(wx, wy, wz, cw, ch) {
    const dCam = 11.8 / rtZoom, sf = Math.min(cw * 0.88, ch * 1.06);
    const vy = wz * RT_COS + wy * RT_SIN, depth = dCam + wz * RT_SIN - wy * RT_COS;
    if (depth < 1) return null;
    const s = sf / depth;
    return { x: cw * 0.5 + wx * s, y: ch * 0.51 - vy * s, z: depth, scale: s };
  }

  function unprojRt(sx, sy, wy, cw, ch) {
    const dCam = 11.8 / rtZoom, sf = Math.min(cw * 0.88, ch * 1.06);
    const u = (sx - cw * 0.5) / sf, v = (ch * 0.51 - sy) / sf, den = RT_COS - v * RT_SIN;
    if (Math.abs(den) < 0.05) return { wx: 0, wz: 2.5 };
    const wz = (v * (dCam - wy * RT_COS) - wy * RT_SIN) / den;
    return { wx: u * (dCam + wz * RT_SIN - wy * RT_COS), wz };
  }

  function calcDelaysMs() {
    if (!st.timeAlignOn || H.isDirectLocked()) return [0, 0, 0, 0, 0, 0];
    let maxD = 0.5;
    for (let i = 0; i < 6; i++) {
      if (H.isChActive(i) && st.distancesM[i] > maxD) maxD = st.distancesM[i];
    }
    return st.distancesM.map((d, i) => (H.isChActive(i) ? Math.min(25.0, Math.max(0.0, ((maxD - d) / 343.0) * 1000)) : 0));
  }

  function renderDistRows() {
    const host = document.getElementById("rt-dist-rows");
    if (!host) return;
    const delays = calcDelaysMs();
    const activeDists = st.distancesM.filter((_, i) => H.isChActive(i));
    const mx = activeDists.length ? Math.max(...activeDists) : 2.5;
    const maxEl = document.getElementById("rt-maxdist-readout");
    if (maxEl) {
      maxEl.textContent = (st.timeAlignOn && !H.isDirectLocked()) ? H.tr("rt_max_fmt", mx.toFixed(2)) : H.tr("rt_align_off_hud");
    }

    if (!host.children.length) {
      H.CH_CODES.forEach((code, idx) => {
        const cell = document.createElement("div");
        cell.className = "dist-cell";
        cell.setAttribute("data-rt-row", idx);
        cell.innerHTML = `
          <span class="swiss-meta" style="width:28px; color:var(--color-text-primary); font-weight:700;">${code}</span>
          <span class="swiss-meta" data-rt-ang="${idx}" style="width:36px;">0°</span>
          <input type="range" min="0.5" max="8" step="0.05" value="${st.distancesM[idx]}" data-rt-sl="${idx}" class="swiss-slider" style="flex:1;" aria-label="Jarak ${code}"/>
          <span class="swiss-meta" data-rt-dst="${idx}" style="width:46px; text-align:right; color:var(--color-text-primary);">2.50m</span>
          <span class="swiss-meta" data-rt-dly="${idx}" style="width:52px; text-align:right;">0.0ms</span>
        `;
        host.appendChild(cell);
      });
    }

    H.CH_CODES.forEach((_, idx) => {
      const on = H.isChActive(idx);
      const rowEl = host.querySelector(`[data-rt-row="${idx}"]`);
      if (rowEl) {
        rowEl.classList.toggle("is-selected", on && idx === st.selectedRouteIdx);
        rowEl.style.opacity = on ? "1" : "0.35";
      }
      const angEl = host.querySelector(`[data-rt-ang="${idx}"]`);
      const dstEl = host.querySelector(`[data-rt-dst="${idx}"]`);
      const sl = host.querySelector(`[data-rt-sl="${idx}"]`);
      const dEl = host.querySelector(`[data-rt-dly="${idx}"]`);
      if (angEl) angEl.textContent = `${Math.round(st.anglesDeg[idx])}°`;
      if (dstEl) dstEl.textContent = on ? `${st.distancesM[idx].toFixed(2)}m` : "--";
      if (sl) {
        sl.value = st.distancesM[idx];
        sl.disabled = !on || !st.timeAlignOn || H.isDirectLocked();
      }
      if (dEl) {
        if (!on) {
          dEl.textContent = H.tr("rt_off");
          dEl.style.color = "var(--color-text-muted)";
        } else if (!st.timeAlignOn || H.isDirectLocked()) {
          dEl.textContent = "0.0ms";
          dEl.style.color = "var(--color-text-muted)";
        } else {
          dEl.textContent = delays[idx] < 0.05 ? "0.0ms" : `+${delays[idx].toFixed(1)}ms`;
          dEl.style.color = delays[idx] < 0.05 ? "var(--color-status-ok)" : "var(--color-status-warn)";
        }
      }
    });
  }

  function renderMatrix() {
    const tbody = document.getElementById("rt-matrix-tbody");
    if (!tbody) return;
    const off = !st.timeAlignOn || H.isDirectLocked();
    tbody.innerHTML = "";
    H.CH_CODES.forEach((outC, outIdx) => {
      const on = H.isChActive(outIdx);
      const trEl = document.createElement("tr");
      trEl.style.opacity = on ? "1" : "0.35";
      let tds = `<td><strong style="color:var(--color-text-primary);">${outC}</strong> <span class="swiss-meta">${H.CH_PINS[outIdx]}</span></td>`;
      H.CH_CODES.forEach((_, inIdx) => {
        const isSel = on && st.routeMap[outIdx] === inIdx;
        tds += `<td><button type="button" class="mx-btn${isSel ? " is-on" : ""}" data-mx="${outIdx},${inIdx}" ${(on && !off) ? "" : "disabled"}>${isSel ? "1" : "0"}</button></td>`;
      });
      trEl.innerHTML = tds;
      tbody.appendChild(trEl);
    });

    const isSwapped = st.routeMap[4] === 5 && st.routeMap[5] === 4;
    const isIdentity = st.routeMap.every((v, i) => v === i);
    const activeCount = (H.LAYOUT_MASKS[st.speakerLayout] || H.LAYOUT_MASKS["5.1"]).filter(Boolean).length;
    const msEl = document.getElementById("rt-matrix-status");
    if (msEl) {
      if (off) {
        msEl.textContent = H.tr("rt_mx_off");
        msEl.style.color = "var(--color-text-muted)";
      } else if (st.routingPreset === 1) {
        msEl.textContent = H.tr("rt_mx_upmix");
        msEl.style.color = "var(--color-status-ok)";
      } else if (!isIdentity) {
        msEl.textContent = isSwapped ? H.tr("rt_mx_swap") : H.tr("rt_mx_cust");
        msEl.style.color = "var(--color-status-warn)";
      } else if (st.speakerLayout !== "5.1") {
        msEl.textContent = H.tr("rt_mx_topo", st.speakerLayout, activeCount);
        msEl.style.color = "var(--color-status-warn)";
      } else {
        msEl.textContent = H.tr("rt_mx_norm");
        msEl.style.color = "var(--color-status-ok)";
      }
    }
  }

  function renderCustomPresets() {
    const host = document.getElementById("rt-custom-presets");
    if (!host) return;
    host.innerHTML = `<span class="swiss-meta" data-i18n="rt_saved_lbl">${H.tr("rt_saved_lbl")}</span>`;
    const dis = !st.timeAlignOn || H.isDirectLocked();
    st.customPresets.forEach((p, idx) => {
      const grp = document.createElement("div");
      grp.className = "seg-group";
      grp.innerHTML = `<button type="button" class="seg-btn" data-ap-cust="${idx}" ${dis ? "disabled" : ""}>${p.name}</button><button type="button" class="seg-btn" data-del-cust="${idx}" ${dis ? "disabled" : ""} aria-label="Hapus">×</button>`;
      host.appendChild(grp);
    });
  }

  function drawRt() {
    const cv = document.getElementById("rt-canvas");
    if (!cv) return;
    const rc = cv.getBoundingClientRect();
    if (rc.width < 20 || rc.height < 20) return;
    const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
    const w = Math.round(rc.width * dpr), h = Math.round(rc.height * dpr);
    if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
    const ctx = cv.getContext("2d");
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, rc.width, rc.height);
    const floorY = -0.45;
    if (!rtStatic) rtStatic = S3D.createStaticCloud({ radiusMax: 6.2, floorY, step: 0.16, screenZ: 5.0, screenW: 2.0, screenH: 1.35, rings: [2, 4, 6] });

    const delays = calcDelaysMs();
    const spks = [];
    H.CH_CODES.forEach((code, idx) => {
      if (!H.isChActive(idx)) return;
      const dist = st.distancesM[idx], rad = (st.anglesDeg[idx] * Math.PI) / 180;
      const wx = Math.sin(rad) * dist, wz = Math.cos(rad) * dist, wy = code === "LFE" ? -0.10 : 0.48;
      const p = projRt(wx, wy, wz, rc.width, rc.height);
      if (p) spks.push({ code, idx, dist, wx, wy, wz, proj: p, delay: delays[idx], isAct: idx === st.selectedRouteIdx, isHover: false });
    });

    const spatialOn = !!st.timeAlignOn && !H.isDirectLocked();
    const pal = S3D.renderCloud(ctx, rc.width, rc.height, dpr, projRt, rtStatic, spks, {
      cache: rtCache, camKey: `z${rtZoom.toFixed(2)}`, floorY, cabScale: 1.42,
      wavePhase: spatialOn ? rtWave : 0, waveMaxR: 6.5, waveBand: spatialOn ? 0.65 : 0
    });

    [2, 4, 6].forEach((meters) => {
      const lbl = projRt(0.28, floorY, meters, rc.width, rc.height);
      if (lbl && lbl.y > 16 && lbl.y < rc.height - 16) {
        ctx.fillStyle = pal.muted; ctx.font = "11px 'JetBrains Mono', monospace"; ctx.textAlign = "left";
        ctx.fillText(`${meters}m`, lbl.x, lbl.y + 10);
      }
    });

    rtHits = [];
    spks.forEach((sp) => {
      const lp = projRt(sp.wx, sp.wy + 0.64, sp.wz, rc.width, rc.height) || sp.proj;
      const mapped = st.routeMap[sp.idx];
      const remapped = mapped !== undefined && mapped !== sp.idx;
      const spLbl = remapped ? `${sp.code} ← ${H.CH_CODES[mapped]}` : sp.code;
      ctx.fillStyle = sp.isAct ? (sp.code === "LFE" ? pal.warn : pal.acc) : (remapped ? pal.warn : pal.text);
      ctx.font = "600 11px 'JetBrains Mono', monospace"; ctx.textAlign = "center"; ctx.textBaseline = "middle";
      ctx.fillText(spLbl, lp.x, lp.y - 4);
      if (sp.isAct) {
        ctx.fillStyle = sp.code === "LFE" ? pal.warn : pal.ok;
        ctx.font = "11px 'JetBrains Mono', monospace";
        ctx.fillText(`${sp.dist.toFixed(2)}m / ${sp.delay.toFixed(1)}ms`, sp.proj.x, sp.proj.y + 26);
      }
      rtHits.push({ idx: sp.idx, x: sp.proj.x, y: sp.proj.y, wy: sp.wy, r: Math.max(24, Math.min(38, sp.proj.scale * 0.50)) });
    });
  }

  function syncTimeAlignUI() {
    const locked = H.isDirectLocked();
    const active = st.timeAlignOn && !locked;
    const chk = document.getElementById("rt-align-toggle");
    if (chk) {
      chk.checked = active;
      chk.disabled = locked;
      if (chk.closest("label")) chk.closest("label").style.opacity = locked ? "0.42" : "1";
    }
    const statEl = document.getElementById("rt-align-stat");
    if (statEl) {
      statEl.textContent = active ? H.tr("dash_align_val") : H.tr("dash_align_off");
      statEl.style.color = active ? "var(--color-status-ok)" : "var(--color-text-muted)";
    }
    const spatialBody = document.getElementById("rt-spatial-body");
    if (spatialBody) { spatialBody.style.opacity = active ? "1" : "0.42"; spatialBody.style.pointerEvents = active ? "auto" : "none"; }
    const mxBox = document.getElementById("rt-matrix-box");
    if (mxBox) { mxBox.style.opacity = active ? "1" : "0.42"; mxBox.style.pointerEvents = active ? "auto" : "none"; }
    const preGrp = document.getElementById("rt-preset-group");
    if (preGrp) {
      preGrp.style.opacity = active ? "1" : "0.42";
      preGrp.querySelectorAll("button").forEach((b) => { b.disabled = !active; });
    }
    const swapBtn = document.getElementById("rt-swap-btn");
    if (swapBtn) { swapBtn.disabled = !active; swapBtn.style.opacity = active ? "1" : "0.42"; }
    const cv = document.getElementById("rt-canvas");
    if (cv) cv.style.cursor = active ? "grab" : "default";
  }

  function syncTopologyUI() {
    document.querySelectorAll("#rt-layout-group [data-layout]").forEach((b) => {
      b.classList.toggle("is-active", b.getAttribute("data-layout") === st.speakerLayout);
    });
    const activeCount = (H.LAYOUT_MASKS[st.speakerLayout] || H.LAYOUT_MASKS["5.1"]).filter(Boolean).length;
    const tStat = document.getElementById("rt-topo-stat");
    if (tStat) tStat.textContent = H.tr("rt_topo_fmt", activeCount, st.speakerLayout);
    if (!H.isChActive(st.selectedRouteIdx)) st.selectedRouteIdx = 0;
  }

  function tickRt(now) {
    if (document.hidden || st.activeTab !== "routing" || !st.timeAlignOn || H.isDirectLocked()) { rtRaf = 0; rtLast = 0; return; }
    const ts = typeof now === "number" ? now : performance.now();
    if (!rtLast || ts - rtLast >= 33) {
      const dt = rtLast ? Math.min(100, ts - rtLast) : 33;
      rtLast = ts;
      rtWave = (rtWave + 0.00027 * dt) % 1;
      drawRt();
    }
    rtRaf = requestAnimationFrame(tickRt);
  }

  function startAnimation() {
    if (rtRaf) cancelAnimationFrame(rtRaf);
    rtLast = 0;
    requestAnimationFrame(() => { renderDistRows(); drawRt(); if (st.timeAlignOn && !H.isDirectLocked()) tickRt(); });
  }
  function stopAnimation() {
    if (rtRaf) { cancelAnimationFrame(rtRaf); rtRaf = 0; rtLast = 0; }
    S3D.releaseCache(rtCache);
  }

  function refresh() {
    syncTopologyUI();
    syncTimeAlignUI();
    renderDistRows();
    renderCustomPresets();
    renderMatrix();
    if (st.activeTab === "routing") drawRt();
  }

  function emitSpeakerLayout() {
    if (typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("set_speaker_layout", {
        distances_m: st.distancesM.map((v) => Number(v.toFixed(2))),
        angles_deg: st.anglesDeg.map((v) => Number(v.toFixed(1)))
      });
    }
  }

  function init() {
    refresh();

    document.querySelectorAll("#rt-layout-group [data-layout]").forEach((b) => {
      b.addEventListener("click", () => {
        st.speakerLayout = b.getAttribute("data-layout");
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("set_output_topology", { topology: st.speakerLayout });
        }
        const activeCount = (H.LAYOUT_MASKS[st.speakerLayout] || H.LAYOUT_MASKS["5.1"]).filter(Boolean).length;
        if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
        H.showToast(H.tr("t_topo", st.speakerLayout, activeCount));
      });
    });

    const alignChk = document.getElementById("rt-align-toggle");
    if (alignChk) {
      alignChk.addEventListener("change", (e) => {
        st.timeAlignOn = e.target.checked;
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("set_time_alignment", { enabled: st.timeAlignOn });
        }
        if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
        if (st.timeAlignOn && st.activeTab === "routing") startAnimation();
        else if (!st.timeAlignOn) { if (rtRaf) { cancelAnimationFrame(rtRaf); rtRaf = 0; } rtLast = 0; drawRt(); }
        H.showToast(H.tr(st.timeAlignOn ? "t_align_on" : "t_align_off"));
      });
    }

    const rtCv = document.getElementById("rt-canvas");
    if (rtCv) {
      rtCv.addEventListener("pointerdown", (e) => {
        if (!st.timeAlignOn || H.isDirectLocked()) return;
        const r = rtCv.getBoundingClientRect(), x = e.clientX - r.left, y = e.clientY - r.top;
        for (let i = rtHits.length - 1; i >= 0; i--) {
          if (Math.hypot(x - rtHits[i].x, y - rtHits[i].y) <= rtHits[i].r) {
            rtDragIdx = rtHits[i].idx; st.selectedRouteIdx = rtDragIdx;
            rtCv.setPointerCapture(e.pointerId); rtCv.style.cursor = "grabbing";
            renderDistRows(); drawRt(); break;
          }
        }
      });
      rtCv.addEventListener("pointermove", (e) => {
        const r = rtCv.getBoundingClientRect();
        if (rtDragIdx >= 0) {
          const wy = H.CH_CODES[rtDragIdx] === "LFE" ? -0.10 : 0.48;
          const wpt = unprojRt(e.clientX - r.left, e.clientY - r.top, wy, r.width, r.height);
          st.distancesM[rtDragIdx] = Math.round(Math.min(8.0, Math.max(0.5, Math.hypot(wpt.wx, wpt.wz))) * 20) / 20;
          st.anglesDeg[rtDragIdx] = Math.max(-180, Math.min(180, Math.round((Math.atan2(wpt.wx, wpt.wz) * 180) / Math.PI)));
          renderDistRows(); drawRt();
        } else {
          const x = e.clientX - r.left, y = e.clientY - r.top;
          let over = false;
          for (const h of rtHits) { if (Math.hypot(x - h.x, y - h.y) <= h.r) { over = true; break; } }
          rtCv.style.cursor = (st.timeAlignOn && !H.isDirectLocked() && over) ? "grab" : "default";
        }
      });
      rtCv.addEventListener("wheel", (e) => {
        if (!st.timeAlignOn || H.isDirectLocked()) return;
        e.preventDefault();
        rtZoom = Math.max(0.55, Math.min(1.85, rtZoom + (e.deltaY < 0 ? 0.1 : -0.1)));
        const zRstEl = document.getElementById("rt-z-rst");
        if (zRstEl) zRstEl.textContent = `${rtZoom.toFixed(1)}x`;
        drawRt();
      }, { passive: false });
      const endDrag = () => {
        if (rtDragIdx >= 0) { rtDragIdx = -1; rtCv.style.cursor = st.timeAlignOn ? "grab" : "default"; emitSpeakerLayout(); }
      };
      rtCv.addEventListener("pointerup", endDrag);
      rtCv.addEventListener("pointercancel", endDrag);
    }

    const zIn = document.getElementById("rt-z-in");
    const zOut = document.getElementById("rt-z-out");
    const zRst = document.getElementById("rt-z-rst");
    const setZ = (z) => { rtZoom = Math.min(1.85, Math.max(0.55, z)); if (zRst) zRst.textContent = `${rtZoom.toFixed(1)}x`; drawRt(); };
    if (zIn) zIn.addEventListener("click", () => setZ(rtZoom + 0.15));
    if (zOut) zOut.addEventListener("click", () => setZ(rtZoom - 0.15));
    if (zRst) zRst.addEventListener("click", () => setZ(1.0));

    const distHost = document.getElementById("rt-dist-rows");
    if (distHost) {
      distHost.addEventListener("input", (e) => {
        const s = e.target.getAttribute("data-rt-sl");
        if (s === null) return;
        const i = parseInt(s, 10);
        st.distancesM[i] = parseFloat(e.target.value);
        st.selectedRouteIdx = i;
        renderDistRows(); drawRt();
      });
      distHost.addEventListener("change", (e) => {
        if (e.target.getAttribute("data-rt-sl") !== null) emitSpeakerLayout();
      });
      distHost.addEventListener("click", (e) => {
        const row = e.target.closest("[data-rt-row]");
        if (row && !e.target.matches("input")) {
          const idx = parseInt(row.getAttribute("data-rt-row"), 10);
          if (!H.isChActive(idx)) return;
          st.selectedRouteIdx = idx;
          renderDistRows(); drawRt();
        }
      });
    }

    document.querySelectorAll("#rt-preset-group [data-room-preset]").forEach((b) => {
      b.addEventListener("click", () => {
        const p = H.ROOM_PRESETS[b.getAttribute("data-room-preset")];
        if (!p) return;
        document.querySelectorAll("#rt-preset-group .seg-btn").forEach((x) => x.classList.toggle("is-active-alt", x === b));
        st.distancesM = p.dist.slice();
        st.anglesDeg = p.ang.slice();
        emitSpeakerLayout();
        renderDistRows(); drawRt();
      });
    });

    const savePreBtn = document.getElementById("rt-save-preset");
    if (savePreBtn) {
      savePreBtn.addEventListener("click", () => {
        const inp = document.getElementById("rt-preset-name");
        const nm = inp ? inp.value.trim() : "";
        if (!nm) return;
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("save_speaker_preset", {
            name: nm,
            distances_m: st.distancesM.map((v) => Number(v.toFixed(2))),
            angles_deg: st.anglesDeg.map((v) => Number(v.toFixed(1)))
          });
        }
        const ex = st.customPresets.find((x) => x.name === nm);
        if (ex) { ex.dist = st.distancesM.slice(); ex.ang = st.anglesDeg.slice(); }
        else st.customPresets.push({ name: nm, dist: st.distancesM.slice(), ang: st.anglesDeg.slice() });
        if (inp) inp.value = "";
        renderCustomPresets();
        H.showToast(H.tr("t_pre_sv", nm));
      });
    }

    const custHost = document.getElementById("rt-custom-presets");
    if (custHost) {
      custHost.addEventListener("click", (e) => {
        const ap = e.target.getAttribute("data-ap-cust");
        const dl = e.target.getAttribute("data-del-cust");
        if (ap !== null) {
          const p = st.customPresets[parseInt(ap, 10)];
          if (!p) return;
          st.distancesM = p.dist.slice();
          st.anglesDeg = p.ang.slice();
          emitSpeakerLayout();
          renderDistRows(); drawRt();
          H.showToast(H.tr("t_pre_ap", p.name));
        } else if (dl !== null) {
          const idx = parseInt(dl, 10);
          const p = st.customPresets[idx];
          if (p && typeof window.sendNativeCommand === "function") {
            window.sendNativeCommand("delete_speaker_preset", { name: p.name });
          }
          st.customPresets.splice(idx, 1);
          renderCustomPresets();
        }
      });
    }

    const mxTbody = document.getElementById("rt-matrix-tbody");
    if (mxTbody) {
      mxTbody.addEventListener("click", (e) => {
        const cell = e.target.getAttribute("data-mx");
        if (!cell) return;
        const [outI, inI] = cell.split(",").map(Number);
        st.routeMap[outI] = inI;
        if (typeof window.sendNativeCommand === "function") {
          window.sendNativeCommand("set_routing", { routing_map: st.routeMap });
        }
        renderMatrix(); drawRt();
        if (window.HT306.test) window.HT306.test.refresh();
      });
    }

    const swpBtn = document.getElementById("rt-swap-btn");
    if (swpBtn) {
      swpBtn.addEventListener("click", () => {
        const tmp = st.routeMap[4]; st.routeMap[4] = st.routeMap[5]; st.routeMap[5] = tmp;
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("swap_surround_channels", {});
        renderMatrix(); drawRt();
        if (window.HT306.test) window.HT306.test.refresh();
        H.showToast(H.tr("t_swap"));
      });
    }

    const rstBtn = document.getElementById("rt-reset-btn");
    if (rstBtn) {
      rstBtn.addEventListener("click", () => {
        st.speakerLayout = "5.1";
        st.timeAlignOn = false;
        st.distancesM = [2.5, 2.5, 2.5, 2.5, 2.5, 2.5];
        st.anglesDeg = [-45, 45, 0, -25, -135, 135];
        st.routeMap = [0, 1, 2, 3, 4, 5];
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("reset_routing_layout", {});
        if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
      });
    }

    const dirBtn = document.getElementById("rt-direct-btn");
    if (dirBtn) {
      dirBtn.addEventListener("click", () => {
        if (window.HT306.profiles) window.HT306.profiles.selectBuiltin("Direct Studio", true);
      });
    }
  }

  window.HT306.routing = { init, refresh, startAnimation, stopAnimation, drawRt };
})();
