/**
 * HT306 Digital DDC - Optimized Vantage 3D Point Cloud Engine (Cached + 30 FPS Spherical Wave)
 * Exact port of the production/prototype Vantage 3D engine for Routing & Speaker Test stages.
 */
(function () {
  "use strict";

  let _pal = null;
  function getPal() {
    if (_pal) return _pal;
    const css = getComputedStyle(document.documentElement);
    const t = (k) => css.getPropertyValue(k).trim();
    _pal = {
      lo: t("--point-lo"),
      mid: t("--point-mid"),
      hi: t("--point-hi"),
      acc: t("--color-accent-solid"),
      warn: t("--color-status-warn"),
      ok: t("--color-status-ok"),
      sec: t("--color-text-secondary"),
      muted: t("--color-text-muted"),
      text: t("--color-text-primary")
    };
    return _pal;
  }

  function hash2(a, b) {
    const x = Math.sin(a * 12.9898 + b * 78.233) * 43758.5453;
    return x - Math.floor(x);
  }

  function createStaticCloud(opts) {
    const pts = [];
    const rMax = opts.radiusMax || 6.2;
    const floorY = opts.floorY !== undefined ? opts.floorY : -0.45;
    const step = opts.step || 0.16;
    const screenZ = opts.screenZ || 5.0;
    const screenW = opts.screenW || 2.0;

    // 1. High-density floor terrain point cloud with deterministic micro-jitter
    for (let gx = -rMax; gx <= rMax; gx += step) {
      for (let gz = -rMax; gz <= rMax; gz += step) {
        const jx = (hash2(gx, gz) - 0.5) * step * 0.56;
        const jz = (hash2(gz + 3.1, gx - 1.7) - 0.5) * step * 0.56;
        const wx = gx + jx, wz = gz + jz;
        const r = Math.hypot(wx, wz);
        if (r > rMax) continue;
        const fade = Math.max(0.10, 1.0 - Math.pow(r / rMax, 1.7));
        const hy = floorY + (hash2(wx * 2.1, wz * 3.7) - 0.5) * 0.02;
        pts.push({ x: wx, y: hy, z: wz, tier: 0, size: 0.72, alpha: 0.54 * fade });
      }
    }

    // 2. Dotted measurement rings on floor
    (opts.rings || [2, 4, 6]).forEach((rm) => {
      const segs = Math.round(rm * 36);
      for (let s = 0; s < segs; s++) {
        const a = (s / segs) * Math.PI * 2;
        pts.push({ x: Math.sin(a) * rm, y: floorY + 0.01, z: Math.cos(a) * rm, tier: 1, size: 0.78, alpha: 0.48 });
      }
    });

    // 3. Front TV / Screen point plane
    const syMin = 0.05, syMax = opts.screenH || 1.35;
    const nx = Math.max(18, Math.round(screenW * 12)), ny = 11;
    for (let ix = 0; ix <= nx; ix++) {
      const wx = -screenW + (ix / nx) * (screenW * 2);
      for (let iy = 0; iy <= ny; iy++) {
        const wy = syMin + (iy / ny) * (syMax - syMin);
        const onBezel = ix === 0 || ix === nx || iy === 0 || iy === ny;
        pts.push({ x: wx, y: wy, z: screenZ, tier: onBezel ? 2 : 1, size: onBezel ? 0.98 : 0.74, alpha: onBezel ? 0.82 : 0.45 });
      }
    }

    // 4. Listener Sweet Spot chair, backrest, stand & head point cloud at (0, 0, 0)
    for (let sx = -6; sx <= 6; sx++) {
      for (let sz = -4; sz <= 4; sz++) {
        pts.push({ x: sx * 0.045, y: floorY + 0.44, z: sz * 0.045, tier: 1, size: 0.82, alpha: 0.66 });
      }
    }
    for (let bx = -6; bx <= 6; bx++) {
      for (let by = 0; by <= 8; by++) {
        pts.push({ x: bx * 0.045, y: floorY + 0.48 + by * 0.055, z: -0.22, tier: 2, size: 0.86, alpha: 0.74 });
      }
    }
    for (let k = 0; k < 28; k++) {
      const a = (k / 28) * Math.PI * 2;
      pts.push({ x: Math.cos(a) * 0.14, y: 0.45, z: Math.sin(a) * 0.14, tier: 2, size: 0.96, alpha: 0.92 });
    }
    for (let k = 0; k < 10; k++) {
      pts.push({ x: 0, y: floorY + (k / 9) * 0.44, z: 0, tier: 1, size: 0.78, alpha: 0.6 });
    }
    return pts;
  }

  function makeCache() {
    return {
      key: "", bg: document.createElement("canvas"), bctx: null,
      count: 0, sx: null, sy: null, sz: null, wx: null, wy: null, wz: null,
      wMid: null, wHi: null, pool: [], list: []
    };
  }

  function releaseCache(c) {
    if (!c) return;
    c.key = "";
    c.count = 0;
    if (c.bg) { c.bg.width = 0; c.bg.height = 0; }
    c.pool.length = 0;
    c.list.length = 0;
  }

  function pushDynDot(c, idxRef, projFn, cw, ch, wx, wy, wz, tier, baseSize, alpha, isAct, isHover, isLfe, waveCtx) {
    const pr = projFn(wx, wy, wz, cw, ch);
    if (!pr) return idxRef;
    let sweepLift = 0;
    if (waveCtx.animate) {
      const dx = wx - waveCtx.cx, dy = wy - waveCtx.cy, dz = wz - waveCtx.cz;
      if (Math.abs(dx) <= waveCtx.outer && Math.abs(dz) <= waveCtx.outer) {
        const diff = Math.abs(Math.hypot(dx, dy, dz) - waveCtx.radius);
        if (diff < waveCtx.band) sweepLift = 1.0 - diff / waveCtx.band;
      }
    }
    let slot = c.pool[idxRef];
    if (!slot) {
      slot = { sx: 0, sy: 0, d: 0, s: 1, a: 1, tier: 0, sweepLift: 0, act: false, hover: false, lfe: false };
      c.pool[idxRef] = slot;
    }
    slot.sx = pr.x;
    slot.sy = pr.y;
    slot.d = pr.z !== undefined ? pr.z : pr.depth;
    slot.s = baseSize * Math.min(1.18, Math.max(0.55, (pr.scale || 30) / 36)) + sweepLift * 0.42;
    slot.a = Math.min(1.0, alpha + sweepLift * 0.36);
    slot.tier = tier;
    slot.sweepLift = sweepLift;
    slot.act = isAct;
    slot.hover = isHover;
    slot.lfe = isLfe;
    return idxRef + 1;
  }

  function renderCloud(ctx, cw, ch, dpr, projFn, staticPts, speakers, opts) {
    const pal = getPal();
    const c = opts.cache;
    const key = `${cw}x${ch}@${dpr}|${opts.camKey}|${staticPts.length}`;
    if (c.key !== key) {
      c.key = key;
      const bw = Math.max(1, Math.round(cw * dpr)), bh = Math.max(1, Math.round(ch * dpr));
      if (c.bg.width !== bw || c.bg.height !== bh) { c.bg.width = bw; c.bg.height = bh; }
      if (!c.bctx) c.bctx = c.bg.getContext("2d");
      c.bctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      c.bctx.clearRect(0, 0, cw, ch);

      const tmp = [];
      for (let i = 0; i < staticPts.length; i++) {
        const p = staticPts[i];
        const pr = projFn(p.x, p.y, p.z, cw, ch);
        if (pr) {
          tmp.push({
            sx: pr.x, sy: pr.y, d: pr.z !== undefined ? pr.z : pr.depth,
            s: p.size * Math.min(1.18, Math.max(0.55, (pr.scale || 30) / 36)),
            a: p.alpha, tier: p.tier, wx: p.x, wy: p.y, wz: p.z
          });
        }
      }
      tmp.sort((a, b) => b.d - a.d);
      const n = tmp.length;
      c.count = n;
      if (!c.sx || c.sx.length < n) {
        c.sx = new Float32Array(n); c.sy = new Float32Array(n); c.sz = new Float32Array(n);
        c.wx = new Float32Array(n); c.wy = new Float32Array(n); c.wz = new Float32Array(n);
        c.wMid = new Uint16Array(n); c.wHi = new Uint16Array(n);
      }
      const buckets = [];
      for (let b = 0; b < 12; b++) buckets.push([]);
      for (let i = 0; i < n; i++) {
        const pt = tmp[i];
        c.sx[i] = pt.sx; c.sy[i] = pt.sy; c.sz[i] = pt.s; c.wx[i] = pt.wx; c.wy[i] = pt.wy; c.wz[i] = pt.wz;
        const aIdx = pt.a < 0.25 ? 0 : (pt.a < 0.48 ? 1 : (pt.a < 0.72 ? 2 : 3));
        buckets[(pt.tier === 2 ? 2 : (pt.tier === 1 ? 1 : 0)) * 4 + aIdx].push(i);
      }
      const colors = [pal.lo, pal.mid, pal.hi], alphas = [0.18, 0.38, 0.60, 0.84];
      for (let t = 0; t < 3; t++) {
        c.bctx.fillStyle = colors[t];
        for (let a = 0; a < 4; a++) {
          const arr = buckets[t * 4 + a];
          if (!arr.length) continue;
          c.bctx.globalAlpha = alphas[a];
          c.bctx.beginPath();
          for (let k = 0; k < arr.length; k++) {
            const id = arr[k], sz = c.sz[id];
            c.bctx.rect(c.sx[id] - sz * 0.5, c.sy[id] - sz * 0.5, sz, sz);
          }
          c.bctx.fill();
        }
      }
      c.bctx.globalAlpha = 1.0;
    }

    ctx.drawImage(c.bg, 0, 0, cw, ch);

    const floorY = opts.floorY !== undefined ? opts.floorY : -0.45;
    let wcx = 0, wcy = 0.45, wcz = 0;
    for (let i = 0; i < speakers.length; i++) {
      if (speakers[i].isAct) { wcx = speakers[i].wx; wcy = speakers[i].wy; wcz = speakers[i].wz; break; }
    }
    const wR = (opts.wavePhase || 0) * (opts.waveMaxR || 6.5), wB = opts.waveBand || 0.60;
    const innerR = Math.max(0, wR - wB), outerR = wR + wB, innerR2 = innerR * innerR, outerR2 = outerR * outerR;
    const reduced = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
    const waveAnim = !reduced && wB > 0 && (opts.wavePhase || 0) > 0;

    if (waveAnim && c.count > 0) {
      let mLen = 0, hLen = 0;
      for (let i = 0; i < c.count; i++) {
        const dx = c.wx[i] - wcx; if (dx < -outerR || dx > outerR) continue;
        const dz = c.wz[i] - wcz; if (dz < -outerR || dz > outerR) continue;
        const dy = c.wy[i] - wcy, d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < innerR2 || d2 > outerR2) continue;
        const lift = 1 - Math.abs(Math.sqrt(d2) - wR) / wB;
        if (lift > 0.68) c.wHi[hLen++] = i; else if (lift > 0.25) c.wMid[mLen++] = i;
      }
      if (mLen) {
        ctx.fillStyle = pal.mid; ctx.globalAlpha = 0.72; ctx.beginPath();
        for (let k = 0; k < mLen; k++) { const i = c.wMid[k], s = c.sz[i] + 0.24; ctx.rect(c.sx[i] - s * 0.5, c.sy[i] - s * 0.5, s, s); }
        ctx.fill();
      }
      if (hLen) {
        ctx.fillStyle = pal.hi; ctx.globalAlpha = 0.92; ctx.beginPath();
        for (let k = 0; k < hLen; k++) { const i = c.wHi[k], s = c.sz[i] + 0.42; ctx.rect(c.sx[i] - s * 0.5, c.sy[i] - s * 0.5, s, s); }
        ctx.fill();
      }
    }

    const waveCtx = { animate: waveAnim, cx: wcx, cy: wcy, cz: wcz, radius: wR, band: wB, outer: outerR };
    let dynLen = 0;
    const scaleMult = opts.cabScale || 1.0;

    for (let sIdx = 0; sIdx < speakers.length; sIdx++) {
      const sp = speakers[sIdx], isAct = !!sp.isAct, isHover = !!sp.isHover, isLfe = sp.code === "LFE";
      const raySteps = isAct ? 22 : 9;
      for (let i = 1; i < raySteps; i++) {
        const t = i / raySteps;
        dynLen = pushDynDot(c, dynLen, projFn, cw, ch, sp.wx * (1 - t), sp.wy * (1 - t) + 0.45 * t, sp.wz * (1 - t), isAct ? 2 : 0, isAct ? 0.96 : 0.66, isAct ? 0.78 : 0.24, isAct, false, isLfe, waveCtx);
      }

      const hw = (isLfe ? 0.27 : 0.17) * scaleMult, hd = (isLfe ? 0.27 : 0.16) * scaleMult, hh = (isLfe ? 0.34 : 0.30) * scaleMult;
      const dirLen = Math.hypot(sp.wx, sp.wz) || 1, fx = -sp.wx / dirLen, fz = -sp.wz / dirLen, rx = -fz, rz = fx;
      const pushLocal = (lf, lr, ly, tier, ptSz, al) => {
        dynLen = pushDynDot(c, dynLen, projFn, cw, ch, sp.wx + fx * lf + rx * lr, ly, sp.wz + fz * lf + rz * lr, tier, ptSz, al, isAct, isHover, isLfe, waveCtx);
      };

      const postTop = sp.wy - hh;
      for (let k = 0; k < 16; k++) { const a = (k / 16) * Math.PI * 2; pushLocal(Math.cos(a) * hd * 0.85, Math.sin(a) * hw * 0.85, floorY + 0.02, 0, 0.82, 0.72); }
      for (let py = floorY + 0.04; py < postTop; py += 0.065) { pushLocal(0, 0, py, 1, 0.86, 0.78); }

      const stepsF = 4, stepsR = 4, stepsY = 6;
      for (let iy = 0; iy <= stepsY; iy++) {
        const ly = sp.wy - hh + (iy / stepsY) * (hh * 2), hTier = iy >= stepsY ? 2 : (iy >= 3 ? 1 : 0);
        for (let ir = 0; ir <= stepsR; ir++) {
          const lr = -hw + (ir / stepsR) * (hw * 2);
          for (let inf = 0; inf <= stepsF; inf++) {
            if (!(ir === 0 || ir === stepsR || inf === 0 || inf === stepsF || iy === 0 || iy === stepsY)) continue;
            const isCorner = ((ir === 0 || ir === stepsR) && (inf === 0 || inf === stepsF)) || (iy === stepsY);
            const ptSz = (isAct ? 1.18 : (isHover ? 1.04 : 0.88)) * (isCorner ? 1.10 : 0.88);
            pushLocal(-hd + (inf / stepsF) * (hd * 2), lr, ly, hTier, ptSz, isAct ? 0.95 : 0.82);
          }
        }
      }

      const conePts = 18, coneR = hw * 0.56, coneY = sp.wy - hh * 0.15;
      for (let k = 0; k < conePts; k++) {
        const a = (k / conePts) * Math.PI * 2;
        pushLocal(hd * 1.04, Math.cos(a) * coneR, coneY + Math.sin(a) * coneR, 2, isAct ? 1.24 : 0.94, isAct ? 1.0 : 0.88);
        if (k % 2 === 0) pushLocal(hd * 1.04, Math.cos(a) * coneR * 0.5, coneY + Math.sin(a) * coneR * 0.5, 2, isAct ? 1.12 : 0.84, isAct ? 0.95 : 0.82);
      }
      if (!isLfe) {
        for (let k = 0; k < 10; k++) {
          const a = (k / 10) * Math.PI * 2;
          pushLocal(hd * 1.05, Math.cos(a) * (hw * 0.26), sp.wy + hh * 0.52 + Math.sin(a) * (hw * 0.26), 2, isAct ? 1.16 : 0.88, 0.95);
        }
      }
      pushLocal(hd * 1.06, 0, coneY, 2, isAct ? 1.32 : 0.98, 1.0);
    }

    c.list.length = dynLen;
    for (let i = 0; i < dynLen; i++) c.list[i] = c.pool[i];
    c.list.sort((a, b) => b.d - a.d);

    let curFill = "", curAlpha = -1, pathOpen = false;
    for (let i = 0; i < dynLen; i++) {
      const pt = c.list[i];
      let fill = pt.tier === 0 ? pal.lo : (pt.tier === 1 ? pal.mid : pal.hi);
      if (pt.act) fill = pt.sweepLift > 0.65 ? pal.hi : (pt.lfe ? pal.warn : pal.acc);
      else if (pt.hover) fill = pal.hi;
      else if (pt.sweepLift > 0.35) fill = pt.sweepLift > 0.72 ? pal.hi : pal.mid;

      const qAlpha = pt.a < 0.32 ? 0.24 : (pt.a < 0.62 ? 0.52 : (pt.a < 0.86 ? 0.78 : 0.96));
      if (fill !== curFill || qAlpha !== curAlpha) {
        if (pathOpen) ctx.fill();
        curFill = fill; curAlpha = qAlpha; ctx.fillStyle = fill; ctx.globalAlpha = qAlpha; ctx.beginPath(); pathOpen = true;
      }
      const d = pt.s;
      ctx.rect(pt.sx - d * 0.5, pt.sy - d * 0.5, d, d);
    }
    if (pathOpen) ctx.fill();
    ctx.globalAlpha = 1.0;
    return pal;
  }

  window.HT306.stage3d = {
    getPal, createStaticCloud, makeCache, releaseCache, renderCloud
  };
})();
