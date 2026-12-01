/**
 * HT306 Digital DDC - System Sub-Tabs, VB-CABLE Driver Controls, Hardware Actions & Logs
 */
(function () {
  "use strict";

  const H = window.HT306;
  const st = H.state;
  let driverActionBusy = false;
  let fallbackSeq = 1;
  let prevFilterKey = "";
  let prevSubsSig = "";

  function escHtml(s) {
    return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  function parseLogItem(raw) {
    if (raw && typeof raw === "object") {
      return {
        seq: Number(raw.seq) || (fallbackSeq++),
        t: String(raw.t || "--:--:--"),
        ft: String(raw.ft || raw.t || ""),
        lvl: String(raw.lvl || "info").toLowerCase(),
        sub: String(raw.sub || "SYS"),
        msg: String(raw.msg || ""),
        rep: Math.max(1, Number(raw.rep) || 1)
      };
    }
    const line = String(raw);
    const m = /^\[([^\]]+)\]\s+\[([A-Z]+)\]\s+(?:\[([^\]]+)\]\s+)?(.*)$/.exec(line);
    if (m) {
      return { seq: fallbackSeq++, t: m[1], ft: m[1], lvl: m[2].toLowerCase(), sub: m[3] || "SYS", msg: m[4] || "", rep: 1 };
    }
    return { seq: fallbackSeq++, t: "--:--:--", ft: "--:--:--", lvl: "info", sub: "SYS", msg: line, rep: 1 };
  }

  function levelColor(lvl) {
    if (lvl === "error") return "var(--color-status-danger)";
    if (lvl === "warn") return "var(--color-status-warn)";
    if (lvl === "debug") return "var(--color-status-info)";
    return "var(--color-status-ok)";
  }

  function buildLogRowEl(x) {
    const div = document.createElement("div");
    div.setAttribute("data-seq", String(x.seq));
    div.setAttribute("data-rep", String(x.rep));
    if (x.msg.startsWith("[VU 5.1]")) div.style.whiteSpace = "pre";
    div.innerHTML = `<span style="color:var(--color-text-muted);">${escHtml(x.t)}</span> <span style="color:${levelColor(x.lvl)}; font-weight:600;">[${x.lvl.toUpperCase()}]</span> <span style="color:var(--color-text-secondary);">[${escHtml(x.sub)}]</span> ${escHtml(x.msg)}${x.rep > 1 ? `<span class="log-rep-badge">×${x.rep}</span>` : ""}`;
    return div;
  }

  function updateUnreadPill() {
    const pill = document.getElementById("sys-unread-pill");
    if (!pill) return;
    if (st.unreadLogs > 0) {
      pill.textContent = `+${st.unreadLogs}`;
      pill.classList.remove("is-idle");
    } else {
      pill.textContent = String(st.logs.length);
      pill.classList.add("is-idle");
    }
  }

  function syncLiveVu(line) {
    if (typeof line === "string") st.liveVuLine = line;
    const vuEl = document.getElementById("log-hw-vu-line");
    const vuDot = document.getElementById("log-vu-dot");
    const vuChk = document.getElementById("log-vu-stream-toggle");
    if (vuChk) vuChk.checked = !!st.recordVuInLog;
    if (vuEl) {
      if (st.liveVuLine) {
        vuEl.textContent = st.liveVuLine;
        vuEl.style.color = "var(--color-status-ok)";
      } else {
        vuEl.textContent = H.tr("log_vu_idle");
        vuEl.style.color = "var(--color-text-muted)";
      }
    }
    if (vuDot) {
      vuDot.style.background = st.liveVuLine ? "var(--color-status-ok)" : "var(--color-text-muted)";
    }
  }

  function updateFilterBadgesAndSubs() {
    const counts = { all: st.logs.length, debug: 0, info: 0, warn: 0, error: 0 };
    const subSet = new Set();
    for (let i = 0; i < st.logs.length; i++) {
      const item = st.logs[i];
      if (counts[item.lvl] !== undefined) counts[item.lvl]++;
      if (item.sub) subSet.add(item.sub);
    }
    ["all", "debug", "info", "warn", "error"].forEach((k) => {
      const el = document.getElementById(`log-cnt-${k}`);
      if (el) el.textContent = String(counts[k] || 0);
    });

    const subSel = document.getElementById("log-sub-filter");
    if (subSel) {
      const subs = Array.from(subSet).sort();
      const sig = `${st.lang}|${subs.join(",")}`;
      if (sig !== prevSubsSig) {
        prevSubsSig = sig;
        let opts = `<option value="all">${escHtml(H.tr("log_sub_all"))}</option>`;
        subs.forEach((s) => { opts += `<option value="${escHtml(s)}">${escHtml(s)}</option>`; });
        subSel.innerHTML = opts;
        if (st.logSubFilter !== "all" && !subSet.has(st.logSubFilter)) st.logSubFilter = "all";
        subSel.value = st.logSubFilter;
      }
    }
  }

  function updateJumpBtn() {
    const btn = document.getElementById("log-jump-latest");
    if (btn) {
      btn.classList.toggle("is-visible", !!(st.autoScrollLog && st.logPausedByScroll && st.logs.length > 0));
    }
  }

  function renderLogs() {
    updateFilterBadgesAndSubs();
    const term = document.getElementById("log-terminal");
    if (!term) return;

    const filtered = st.logs.filter((x) =>
      (st.logFilter === "all" || x.lvl === st.logFilter) &&
      (st.logSubFilter === "all" || x.sub === st.logSubFilter) &&
      (!st.logSearch || x.sub.toLowerCase().includes(st.logSearch) || x.msg.toLowerCase().includes(st.logSearch))
    );
    const cnt = document.getElementById("log-count");
    if (cnt) cnt.textContent = String(filtered.length);

    if (filtered.length === 0) {
      prevFilterKey = "empty";
      term.innerHTML = `<div class="swiss-meta" data-empty="1" style="padding:12px;">${escHtml(H.tr("log_empty"))}</div>`;
      st.logPausedByScroll = false;
      updateJumpBtn();
      return;
    }

    const slice = filtered.slice(-250);
    const filterKey = `${st.logFilter}|${st.logSubFilter}|${st.logSearch}`;
    const hasPlaceholder = !!(term.firstElementChild && term.firstElementChild.getAttribute("data-empty") === "1");
    const lastDom = term.lastElementChild;
    const lastDomSeq = lastDom ? Number(lastDom.getAttribute("data-seq") || 0) : 0;
    const firstSliceSeq = slice[0].seq;
    const needRebuild = (filterKey !== prevFilterKey) || hasPlaceholder || !lastDom || (lastDomSeq > slice[slice.length - 1].seq) || (firstSliceSeq > lastDomSeq + 1);

    if (needRebuild) {
      prevFilterKey = filterKey;
      const frag = document.createDocumentFragment();
      for (let i = 0; i < slice.length; i++) frag.appendChild(buildLogRowEl(slice[i]));
      term.textContent = "";
      term.appendChild(frag);
    } else {
      // Update last existing row if deduplication counter/timestamp incremented in-place
      for (let i = 0; i < slice.length; i++) {
        if (slice[i].seq === lastDomSeq) {
          const prevRep = Number(lastDom.getAttribute("data-rep") || 1);
          if (slice[i].rep !== prevRep) {
            term.replaceChild(buildLogRowEl(slice[i]), lastDom);
          }
          break;
        }
      }
      const frag = document.createDocumentFragment();
      let appended = false;
      for (let i = 0; i < slice.length; i++) {
        if (slice[i].seq > lastDomSeq) {
          frag.appendChild(buildLogRowEl(slice[i]));
          appended = true;
        }
      }
      if (appended) term.appendChild(frag);
      while (term.childElementCount > 250) {
        term.removeChild(term.firstElementChild);
      }
    }

    if (st.autoScrollLog && !st.logPausedByScroll) {
      term.scrollTop = term.scrollHeight;
    }
    updateJumpBtn();
  }

  function ingestLogs(rawList) {
    const prevLastSeq = st.logs.length > 0 ? st.logs[st.logs.length - 1].seq : 0;
    st.logs = rawList.map(parseLogItem);
    const nextLastSeq = st.logs.length > 0 ? st.logs[st.logs.length - 1].seq : 0;
    const inLogView = st.activeTab === "system" && st.sysSub === "log";
    if (!inLogView && nextLastSeq > prevLastSeq && prevLastSeq > 0) {
      let added = 0;
      for (let i = st.logs.length - 1; i >= 0; i--) {
        if (st.logs[i].seq > prevLastSeq) added++; else break;
      }
      st.unreadLogs += added;
    } else if (inLogView) {
      st.unreadLogs = 0;
    }
    updateUnreadPill();
    if (inLogView) renderLogs();
  }

  function switchSysSub(sub) {
    st.sysSub = sub;
    if (sub === "log") st.unreadLogs = 0;
    document.querySelectorAll("#sys-subtab-nav .subtab-btn").forEach((b) => {
      const act = b.getAttribute("data-sys-sub") === sub;
      b.classList.toggle("is-active", act);
      b.setAttribute("aria-selected", act ? "true" : "false");
    });
    const cfgView = document.getElementById("sys-sub-cfg");
    const logView = document.getElementById("sys-sub-log");
    if (cfgView) cfgView.classList.toggle("is-active", sub === "cfg");
    if (logView) logView.classList.toggle("is-active", sub === "log");
    updateUnreadPill();
    if (sub === "log") renderLogs();
  }

  function syncDriverUi(drv) {
    if (!drv) return;
    const hdrDot = document.getElementById("hdr-audio-dot");
    const hdrTxt = document.getElementById("hdr-audio-text");
    const setStat = document.getElementById("setting-driver-status");
    const drvBtn = document.getElementById("btn-install-vbcable");
    const srcVal = document.getElementById("set-kv-src-val");
    const epVal = document.getElementById("set-kv-ep-val");

    if (hdrDot && hdrTxt) {
      if (!drv.installed) {
        hdrDot.style.background = "var(--color-status-danger)";
        hdrTxt.textContent = "VB-CABLE Missing";
      } else if (drv.is_default) {
        hdrDot.style.background = "var(--color-status-ok)";
        hdrTxt.textContent = "Taskbar: LG HT306 5.1";
      } else {
        hdrDot.style.background = "var(--color-status-warn)";
        hdrTxt.textContent = drv.visible ? "HT306 Ready (Standby)" : "HT306 Hidden";
      }
    }

    if (setStat) {
      if (!drv.installed) {
        setStat.textContent = H.tr("set_ep_miss");
        setStat.style.color = "var(--color-status-danger)";
      } else if (drv.name && drv.name.includes("CABLE")) {
        setStat.textContent = H.tr("set_ep_sync");
        setStat.style.color = "var(--color-status-warn)";
      } else if (drv.is_default) {
        setStat.textContent = H.tr("set_ep_ready");
        setStat.style.color = "var(--color-status-ok)";
      } else {
        setStat.textContent = H.tr("set_ep_pc");
        setStat.style.color = "var(--color-status-warn)";
      }
    }

    if (srcVal) {
      srcVal.textContent = drv.installed ? "VB-CABLE Output (eCapture 5.1)" : "Fallback Loopback (Default PC)";
      srcVal.style.color = drv.installed ? "var(--color-status-ok)" : "var(--color-status-warn)";
    }
    if (epVal && drv.name) {
      epVal.textContent = drv.name;
    }

    if (drvBtn) {
      drvBtn.disabled = false;
      if (!drv.installed) drvBtn.textContent = H.tr("set_btn_inst");
      else if (drv.name && drv.name.includes("CABLE")) drvBtn.textContent = H.tr("set_btn_sync");
      else if (drv.is_default) drvBtn.textContent = H.tr("set_btn_rest");
      else drvBtn.textContent = H.tr("set_btn_act");
    }

    const dbgOn = !!drv.debug_override;
    const dbgSet = document.getElementById("setting-debug-audio-toggle");
    if (dbgSet) dbgSet.checked = dbgOn;
    const dbgDash = document.getElementById("btn-debug-audio");
    const dbgDot = document.getElementById("dash-debug-dot");
    const dbgLbl = document.getElementById("dash-debug-label");
    if (dbgDash) dbgDash.classList.toggle("is-warn", dbgOn);
    if (dbgDot) dbgDot.style.background = dbgOn ? "var(--color-status-warn)" : "var(--color-text-muted)";
    if (dbgLbl) dbgLbl.textContent = dbgOn ? H.tr("dash_dbg_on") : H.tr("dash_dbg_off");
  }

  function triggerDriverAction() {
    if (driverActionBusy || typeof window.sendNativeCommand !== "function") return;
    driverActionBusy = true;
    setTimeout(() => { driverActionBusy = false; }, 800);

    const d = st.driver || {};
    if (!d.installed) {
      const stat = document.getElementById("setting-driver-status");
      if (stat) stat.textContent = "Membuka Installer (UAC)…";
      window.sendNativeCommand("install_audio_driver", { driver: "vbcable" });
    } else if (d.name && d.name.includes("CABLE")) {
      window.sendNativeCommand("sync_audio_names", {});
    } else if (d.is_default) {
      window.sendNativeCommand("restore_default_playback", {});
    } else {
      window.sendNativeCommand("switch_to_ht306", {});
    }
    H.showToast(H.tr("t_set_drv"));
  }

  function formatExportLines() {
    return st.logs.map((x) => {
      const ts = x.ft || x.t;
      const rep = x.rep > 1 ? ` (x${x.rep})` : "";
      return `${ts} | ${x.lvl.toUpperCase().padEnd(5, " ")} | ${x.sub} | ${x.msg}${rep}`;
    }).join("\n");
  }

  function copyLogsToClipboard() {
    const lines = formatExportLines();
    if (!lines) return;
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(lines).catch(() => {});
    } else {
      const ta = document.createElement("textarea");
      ta.value = lines;
      document.body.appendChild(ta);
      ta.select();
      try { document.execCommand("copy"); } catch (e) {}
      document.body.removeChild(ta);
    }
    H.showToast(H.tr("t_log_cp"));
  }

  function exportLogsFile() {
    const sent = typeof window.sendNativeCommand === "function" && window.sendNativeCommand("export_logs", {});
    if (!sent) {
      const content = `# HT306 Digital DDC Diagnostic Export\n${formatExportLines()}\n`;
      const blob = new Blob([content], { type: "text/plain;charset=utf-8" });
      const url = URL.createObjectURL(blob);
      const a = document.createElement("a");
      a.href = url;
      a.download = `ht306-log-${new Date().toISOString().slice(0, 10)}.log`;
      document.body.appendChild(a);
      a.click();
      document.body.removeChild(a);
      setTimeout(() => URL.revokeObjectURL(url), 1000);
    }
    H.showToast(H.tr("t_log_exp"));
  }

  function refresh() {
    syncDriverUi(st.driver);
    syncLiveVu(st.liveVuLine);
    updateUnreadPill();
    renderLogs();
  }

  function init() {
    document.querySelectorAll("#sys-subtab-nav [data-sys-sub]").forEach((b) => {
      b.addEventListener("click", () => switchSysSub(b.getAttribute("data-sys-sub")));
    });

    document.querySelectorAll("#log-filter-group [data-log-flt]").forEach((b) => {
      b.addEventListener("click", () => {
        document.querySelectorAll("#log-filter-group .seg-btn").forEach((x) => x.classList.toggle("is-active", x === b));
        st.logFilter = b.getAttribute("data-log-flt");
        st.logPausedByScroll = false;
        renderLogs();
      });
    });

    const subSel = document.getElementById("log-sub-filter");
    if (subSel) subSel.addEventListener("change", (e) => {
      st.logSubFilter = e.target.value || "all";
      st.logPausedByScroll = false;
      renderLogs();
    });

    const searchInp = document.getElementById("log-search");
    if (searchInp) searchInp.addEventListener("input", (e) => {
      st.logSearch = e.target.value.trim().toLowerCase();
      st.logPausedByScroll = false;
      renderLogs();
    });

    const term = document.getElementById("log-terminal");
    if (term) {
      term.addEventListener("scroll", () => {
        if (!st.autoScrollLog) return;
        const distFromBottom = term.scrollHeight - term.scrollTop - term.clientHeight;
        const nextPaused = distFromBottom > 24;
        if (st.logPausedByScroll !== nextPaused) {
          st.logPausedByScroll = nextPaused;
          updateJumpBtn();
        }
      }, { passive: true });
    }

    const jumpBtn = document.getElementById("log-jump-latest");
    if (jumpBtn) jumpBtn.addEventListener("click", () => {
      st.logPausedByScroll = false;
      if (term) term.scrollTop = term.scrollHeight;
      updateJumpBtn();
    });

    const autoScr = document.getElementById("auto-scroll-toggle");
    if (autoScr) autoScr.addEventListener("change", (e) => {
      st.autoScrollLog = e.target.checked;
      st.logPausedByScroll = false;
      if (st.autoScrollLog && term) term.scrollTop = term.scrollHeight;
      updateJumpBtn();
    });

    const vuRecChk = document.getElementById("log-vu-stream-toggle");
    if (vuRecChk) vuRecChk.addEventListener("change", (e) => {
      st.recordVuInLog = e.target.checked;
      if (typeof window.sendNativeCommand === "function") {
        window.sendNativeCommand("set_vu_log_stream", { enabled: st.recordVuInLog });
      }
    });

    const folderBtn = document.getElementById("log-folder-btn");
    if (folderBtn) folderBtn.addEventListener("click", () => {
      if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("open_log_folder", {});
      H.showToast(H.tr("t_log_dir"));
    });

    const exportBtn = document.getElementById("log-export-btn");
    if (exportBtn) exportBtn.addEventListener("click", exportLogsFile);

    const clrBtn = document.getElementById("log-clear-btn");
    if (clrBtn) clrBtn.addEventListener("click", () => {
      st.logs = [];
      st.unreadLogs = 0;
      st.logPausedByScroll = false;
      prevFilterKey = "";
      if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("clear_logs", {});
      updateUnreadPill(); renderLogs();
      H.showToast(H.tr("t_log_clr"));
    });

    const cpyBtn = document.getElementById("log-copy-btn");
    if (cpyBtn) cpyBtn.addEventListener("click", copyLogsToClipboard);

    const clrBuf = document.getElementById("btn-clear-buffer");
    if (clrBuf) clrBuf.addEventListener("click", () => {
      if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("reset_buffer", {});
    });

    const hdrAudio = document.getElementById("hdr-audio-badge");
    const drvBtn = document.getElementById("btn-install-vbcable");
    if (hdrAudio) hdrAudio.addEventListener("click", triggerDriverAction);
    if (drvBtn) drvBtn.addEventListener("click", triggerDriverAction);

    const toggleDbg = (nextVal) => {
      const next = typeof nextVal === "boolean" ? nextVal : !(st.driver && st.driver.debug_override);
      st.driver.debug_override = next;
      syncDriverUi(st.driver);
      if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("toggle_debug_audio", { enabled: next });
    };
    const dashDbgBtn = document.getElementById("btn-debug-audio");
    const setDbgToggle = document.getElementById("setting-debug-audio-toggle");
    if (dashDbgBtn) dashDbgBtn.addEventListener("click", () => toggleDbg());
    if (setDbgToggle) setDbgToggle.addEventListener("change", (e) => toggleDbg(e.target.checked));

    const saveBtn = document.getElementById("set-save-btn");
    if (saveBtn) saveBtn.addEventListener("click", () => {
      if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("save_config", {});
      H.showToast(H.tr("t_set_sv"));
    });

    const rstBtn = document.getElementById("set-reset-btn");
    if (rstBtn) rstBtn.addEventListener("click", () => {
      if (confirm("Kembalikan seluruh pengaturan ke default pabrik?")) {
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("factory_reset", {});
        H.showToast(H.tr("t_set_rst"));
      }
    });

    const bootBtn = document.getElementById("reboot-bootsel-btn");
    if (bootBtn) bootBtn.addEventListener("click", () => {
      if (confirm("Reboot RP2350-Zero ke mode ROM BOOTSEL untuk flashing .uf2?")) {
        if (typeof window.sendNativeCommand === "function") window.sendNativeCommand("reboot_bootsel", { target: "RP2350-Zero" });
        H.showToast(H.tr("t_set_boot"));
      }
    });

    refresh();
  }

  window.HT306.settings = { init, refresh, syncDriverUi, ingestLogs, syncLiveVu, switchSysSub };
})();
