/**
 * HT306 Digital DDC - Shared State, Constants, Toast & Exact Prototype i18n Engine (ID / EN / JA)
 */
(function () {
  "use strict";

  const CH_CODES = ["FL", "FR", "C", "LFE", "SL", "SR"];
  const CH_PINS = ["GP5 AD1-L", "GP4 AD0-R", "GP6 AD2-L", "GP6 AD2-R", "GP4 AD0-L", "GP5 AD1-R"];
  const CH_FULL_NAMES = ["Front Left", "Front Right", "Center", "Subwoofer", "Surround Left", "Surround Right"];
  const LAYOUT_MASKS = {
    "2.0": [true, true, false, false, false, false],
    "2.1": [true, true, false, true, false, false],
    "3.1": [true, true, true, true, false, false],
    "4.0": [true, true, false, false, true, true],
    "4.1": [true, true, false, true, true, true],
    "5.1": [true, true, true, true, true, true]
  };
  const ROOM_PRESETS = {
    ht306:     { dist: [2.50, 2.50, 2.50, 2.50, 2.50, 2.50], ang: [-45, 45, 0, -25, -135, 135] },
    opposite:  { dist: [2.80, 2.80, 2.60, 2.60, 2.20, 2.20], ang: [-30, 30, 0, -20, -150, 150] },
    nearfield: { dist: [1.10, 1.10, 1.05, 1.25, 1.40, 1.40], ang: [-35, 35, 0, -18, -115, 115] },
    living:    { dist: [3.60, 3.60, 3.40, 3.80, 2.40, 2.40], ang: [-28, 28, 0, -22, -120, 120] }
  };

  const I18N = {
    id: {
      top_connected: "Terhubung", top_disconnected: "Menunggu RP2350…", top_taskbar: "Taskbar: LG HT306 5.1", top_profile: "Profil:",
      nav_dashboard: "Dashboard", nav_mixer: "Mixer", nav_routing: "Routing & Delay", nav_profiles: "Profil Suara", nav_test: "Uji Speaker", nav_system: "Sistem, Bridge & Log",
      lbl_rate: "Rate", lbl_word: "Word", lbl_link: "Link",
      dash_h1: "Output 5.1 Direct-I2S Aktif", dash_sub: "Jalur audio PC lossless ke PS9850 via RP2350 dengan pemantauan level kanal waktu nyata dan attenuator presisi 32-bit float.",
      dash_rate_lbl: "Rate sampling", dash_prof_lbl: "Profil cepat", dash_dbg_off: "Debug Audio: OFF", dash_dbg_on: "Debug Audio: ON",
      dash_vu_hdr: "Metering 6-Kanal & Master Bus", dash_vu_meta: "Skala linier -60.0 s.d. 0.0 dBFS · I2S Lock stabil",
      dash_col_ch: "Kanal", dash_col_lvl: "Level", dash_vol_master: "Volume master",
      dash_act: "Aktif", dash_muted: "Bisu", st_active: "Aktif", st_muted: "Bisu",
      dash_mute_lbl: "Disenyapkan (Mute)", dash_unity: "Unity Gain (100%)", dash_boost: "Boost +{0} dB (Limiter)", dash_atten: "Redaman ({0}%)",
      dash_rtm_hdr: "Real-Time Monitoring: Bus Stream & Sinkronisasi Jam", dash_dsp_lbl: "Engine DSP", dash_align_lbl: "Time-alignment", dash_align_val: "Aktif (343 m/s)", dash_align_off: "Nonaktif (0.0 ms)", dash_align_bp: "Bypass (0.0 ms)",
      mix_h1: "Mixer Multi-Kanal & Penyelarasan", mix_sub: "Trim gain per kanal (-12..+12 dB), inversi fasa 180°, solo/mute diskrit, Soft Peak Limiter, dan kompensasi delay AV lip-sync.",
      mix_vol_master: "Volume Master", mix_quick_preset: "Preset cepat", mix_dly_hdr: "Kompensasi Delay AV Lip-Sync", mix_dly_range: "0 s.d. 200 ms",
      mix_dly_lbl: "Preset delay", mix_dly_0: "Bypass (0ms)", mix_dly_12: "Gaming (12ms)", mix_dly_24: "Film (24ms)", mix_dly_65: "Proyektor (65ms)",
      mix_console_hdr: "Konsol Penyelarasan 6-Kanal (Pulsus PS9850)", mix_console_meta: "3-Lane I2S GP4..GP6 · 6 Kanal Diskrit",
      mix_rst_all: "Reset Semua Trim 0 dB", mix_rst_peaks: "Reset Peak Hold", mix_go_test: "Buka Uji Sweep 5.1", mix_mute_btn: "Mute", mix_unmute_btn: "Unmute", mix_rst_0: "Reset 0",
      rt_h1: "Matriks Routing I2S & Tata Letak Speaker", rt_sub: "Seret unit speaker di panggung 3D tampak atas (HUD Point-Cloud) untuk menyetel jarak 0.50 s.d. 8.00 m dan delay otomatis (343 m/s).",
      rt_swap: "Tukar SL ↔ SR", rt_reset: "Reset Posisi Awal", rt_direct: "Reset Direct Studio",
      rt_stage_hdr: "Panggung Point-Cloud 3D Tampak Atas (HUD / Spatial Drag)",
      rt_pre_ht306: "Standar HT306 (45°/135°)", rt_pre_opp: "Berhadapan (30°/150°)", rt_pre_near: "Nearfield Meja", rt_pre_living: "Ruang Keluarga",
      rt_hint: "Seret speaker untuk geser jarak & sudut · Scroll zoom", rt_max_fmt: "Acuan terjauh: {0} m (0.0 ms)",
      rt_saved_lbl: "Preset tersimpan:", rt_pre_ph: "Nama preset (mis. Sofa)…", rt_save_btn: "Simpan Preset",
      rt_mx_hdr: "Matriks Routing Kanal 6×6 (WASAPI Input ke Output PS9850)", rt_mx_col_out: "Output I2S Fisik",
      rt_mx_norm: "Mapping 1:1 Normal Aktif", rt_mx_cust: "Matriks Kustom 6×6 Aktif", rt_mx_swap: "SL ↔ SR Ditukar", rt_mx_rst: "Mapping 1:1 & Posisi Awal", rt_mx_upmix: "Stereo 2.0 → 5.1 Upmix Aktif",
      rt_topo_lbl: "Topologi Output", rt_topo_fmt: "{0} Speaker Aktif ({1})", rt_mx_topo: "Downmix 5.1 → {0} ({1} speaker aktif)", rt_off: "Nonaktif", t_topo: "Topologi speaker diubah ke {0} ({1} aktif)",
      rt_align_lbl: "Time-Alignment (343 m/s)", rt_align_off_hud: "Time-Alignment: Nonaktif (0.0 ms)", rt_mx_off: "Nonaktif (Default 1:1)", t_align_on: "Time-Alignment (343 m/s) diaktifkan", t_align_off: "Time-Alignment dinonaktifkan (0.0 ms)",
      prof_h1: "Profil Karakter Suara", prof_sub: "Pilih profil pemrosesan DSP sesuai konten. Perubahan langsung tersinkron ke trim Mixer, limiter, dan delay lip-sync.",
      prof_go_mix: "Sesuaikan di Mixer", prof_act_pre: "Aktif:", prof_cur: "Profil Aktif Saat Ini", prof_enable: "Aktifkan {0}",
      tst_h1: "Uji Speaker 5.1 & Lab Kuantisasi", tst_sub: "Verifikasi jalur kabel 3D (FL → C → FR → SR → SL → LFE) serta uji kuantisasi 24 s.d. 1 bit secara real-time.",
      tst_sweep_start: "Mulai Auto-Sweep 5.1", tst_sweep_stop: "Hentikan", tst_sig_lbl: "Sinyal uji", tst_lvl_lbl: "Level aman", tst_stat_pre: "Status:",
      tst_ready: "Siap", tst_sweeping: "Auto-Sweep Aktif",
      tst_cam_iso: "Isometrik 3D", tst_cam_top: "Tampak Atas", tst_cam_ear: "Setinggi Telinga",
      tst_hint: "Seret untuk orbit 3D, scroll zoom, klik speaker untuk uji", tst_act_fmt: "Aktif: {0} ({1}°) / {2} m / {3}", tst_screen_lbl: "LAYAR / DEPAN", tst_listener_lbl: "PENDENGAR",
      tst_lab_hdr: "Lab Kuantisasi Bit-Depth (24 → 1 bit)", tst_exp_mode: "Mode Experiment",
      tst_bp_guard: "Mode Experiment sedang aktif di atas profil Direct Studio: kuantisasi bit-depth manual diterapkan sementara di atas jalur direct PCM 24-bit.",
      tst_lab_stat_lbl: "Status lab:", tst_lab_auto: "Auto (Aman)", tst_lab_exp: "Experiment ({0}-bit)",
      tst_noise_lbl: "TPDF noise shape:", tst_on: "Aktif", tst_off_trunc: "Nonaktif (Truncation)",
      sys_h1: "Sistem, Hardware Bridge & Log", sys_sub: "Konfigurasi tersimpan ke %APPDATA%\\HT306Bridge\\config.json dan seluruh jejak runtime bridge terekam langsung ke sub-tab Log & Diagnostik.",
      sub_cfg: "Konfigurasi & Bridge", sub_log: "Log & Diagnostik", sub_hint: "Perubahan konfigurasi di sub-tab kiri tetap tercatat otomatis ke buffer Log Live.",
      log_copy: "Salin Log", log_clear: "Bersihkan", log_c1: "Koneksi serial", log_c2: "Engine PIO & MUX", log_c3: "Integritas buffer", log_c4: "Heartbeat firmware",
      log_headroom: "Headroom Aman", log_rst_buf: "Reset", log_src: "Sumber: Audio Windows (WASAPI)", log_f_all: "Semua", log_f_dbg: "Debug", log_sub_all: "Semua Subsistem", log_search_ph: "Cari subsistem atau pesan…", log_autoscroll: "Auto-scroll", log_rows: "Baris:", log_empty: "Tidak ada entri log yang cocok",
      log_vu_hdr: "Monitor VU Hardware RP2350 (CDC 4 Hz)", log_vu_rec: "Rekam VU ke Log", log_vu_idle: "Menunggu stream [VU 5.1] dari RP2350…", log_folder: "Folder Log", log_export: "Ekspor .log", log_jump: "↓ Lompat ke Terbaru", t_log_exp: "Log diagnostik diekspor ke folder Logs", t_log_dir: "Membuka folder %APPDATA%\\HT306Bridge\\logs",
      set_reset: "Reset Pabrik", set_save: "Simpan Konfigurasi", set_src_hdr: "Sumber Audio & Driver Windows", set_kv_src: "Sumber Capture", set_kv_ep: "Endpoint Render", set_kv_path: "Jalur Capture", set_kv_path_val: "Terkunci · Exclusive-Safe Direct",
      set_ep_title: "Endpoint Audio Taskbar (VB-CABLE)", set_ep_st: "Status:", set_ep_ready: "Terpasang & Siap 5.1", set_drv_btn: "Kelola Driver",
      set_ep_miss: "VB-CABLE belum terpasang", set_ep_sync: "Perlu sinkronisasi nama HT306", set_ep_pc: "Terpasang (Speaker PC Default)",
      set_btn_inst: "Pasang Driver", set_btn_sync: "Sinkronkan Nama", set_btn_rest: "Kembalikan Speaker PC", set_btn_act: "Aktifkan HT306",
      set_dbg_title: "Mode Debug Tanpa RP2350", set_dbg_desc: "Munculkan endpoint virtual Windows walau hardware tidak tersambung.",
      set_hw_hdr: "Hardware Bridge", set_hw_c1: "Controller", set_hw_c2: "USB Pipe", set_hw_c3: "Target DAC/EQ", set_hw_c4: "Clock Sistem", set_hw_c5: "DMA Ring", set_boot_btn: "Reboot ke Mode BOOTSEL (.uf2)", set_boot_hint: "Salin ht306_rp2350_zero.uf2 ke drive RPI-RP2 setelah masuk mode BOOTSEL.",
      t_rst_trim: "Semua trim kanal dikembalikan ke 0.0 dB", t_rst_pk: "Peak hold direset", t_pre_ap: "Preset \"{0}\" diterapkan", t_pre_sv: "Preset \"{0}\" disimpan",
      t_swap: "Kanal surround SL ↔ SR ditukar", t_prof: "Profil beralih ke {0}", t_test_ch: "Menguji kanal {0} ({1})",
      t_log_clr: "Buffer log dibersihkan", t_log_cp: "Log diagnostik disalin ke clipboard",
      t_set_sv: "Pengaturan disimpan ke config.json", t_set_rst: "Konfigurasi dikembalikan ke default pabrik", t_set_drv: "Membuka perintah driver VB-CABLE 5.1", t_set_boot: "Perintah reboot BOOTSEL dikirim ke RP2350",
      lock_lbl: "Terkunci: Direct Studio", t_lock_tab: "Tab Mixer & Routing dinonaktifkan saat profil Direct Studio aktif",
      p_desc_0: "Routing 5.1 diskrit dengan penguatan dialog (+1.5 dB C & LFE), Soft Limiter, serta lip-sync film 24 ms.",
      p_desc_1: "Pass-through murni bit-exact tanpa trim gain, limiter, ASRC, maupun delay. Tab Mixer & Routing dikunci.",
      p_desc_2: "Delay 0 ms untuk respons instan dengan penguatan +1.0 dB di kanal C, LFE, SL, dan SR.",
      p_desc_3: "Semua trim netral 0.0 dB dengan mode Stereo Upmix 2.0 ke 5.1, lip-sync 0 ms, dan Soft Limiter aktif.",
      p_desc_4: "Seluruh nilai dimulai dari nol (Master & Trim 0.0 dB, Delay 0 ms, Limiter mati) dalam konfigurasi 5.1 Diskrit.",
      p_desc_5: "Aktif otomatis saat parameter DSP, Mixer, Routing, atau Lab diubah dari preset bawaan.",
      p_spec_on: "Aktif", p_spec_off: "Nonaktif", p_spec_zero_dly: "0 ms (Nol)", p_cust_edit: "Sesuai ubahan terakhir", p_cust_none: "Belum dimodifikasi",
      prof_cust_draft: "Custom (Draft*)", dash_cust_opt: "Custom", prof_save_ph: "Nama profil custom…",
      prof_save_new: "Simpan Profil Baru", prof_overwrite: "Timpa Aktif", prof_saved_hdr: "Profil Custom Tersimpan",
      prof_saved_empty: "Belum ada profil custom tersimpan. Ubah setting apa saja lalu simpan di Kartu 06.", prof_del: "Hapus",
      prof_cnt_fmt: "{0} tersimpan", t_cust_sv: "Profil custom \"{0}\" disimpan", t_cust_upd: "Profil \"{0}\" diperbarui", t_cust_del: "Profil \"{0}\" dihapus"
    },
    en: {
      top_connected: "Connected", top_disconnected: "Waiting RP2350…", top_taskbar: "Taskbar: LG HT306 5.1", top_profile: "Profile:",
      nav_dashboard: "Dashboard", nav_mixer: "Mixer", nav_routing: "Routing & Delay", nav_profiles: "Sound Profiles", nav_test: "Speaker Test", nav_system: "System, Bridge & Logs",
      lbl_rate: "Rate", lbl_word: "Word", lbl_link: "Link",
      dash_h1: "5.1 Direct-I2S Output Active", dash_sub: "Lossless PC audio pipeline to PS9850 via RP2350 with real-time channel metering and 32-bit float precision attenuator.",
      dash_rate_lbl: "Sample rate", dash_prof_lbl: "Quick profile", dash_dbg_off: "Debug Audio: OFF", dash_dbg_on: "Debug Audio: ON",
      dash_vu_hdr: "6-Channel Metering & Master Bus", dash_vu_meta: "Linear scale -60.0 to 0.0 dBFS · I2S Lock stable",
      dash_col_ch: "Channel", dash_col_lvl: "Level", dash_vol_master: "Master volume",
      dash_act: "Active", dash_muted: "Muted", st_active: "Active", st_muted: "Muted",
      dash_mute_lbl: "Muted (Silent)", dash_unity: "Unity Gain (100%)", dash_boost: "Boost +{0} dB (Limiter)", dash_atten: "Attenuated ({0}%)",
      dash_rtm_hdr: "Real-Time Monitoring: Bus Stream & Clock Sync", dash_dsp_lbl: "DSP Engine", dash_align_lbl: "Time-alignment", dash_align_val: "Active (343 m/s)", dash_align_off: "Off (0.0 ms)", dash_align_bp: "Bypass (0.0 ms)",
      mix_h1: "Multi-Channel Mixer & Alignment", mix_sub: "Per-channel gain trim (-12..+12 dB), 180° phase invert, discrete solo/mute, Soft Peak Limiter, and AV lip-sync delay.",
      mix_vol_master: "Master Volume", mix_quick_preset: "Quick presets", mix_dly_hdr: "AV Lip-Sync Delay Compensation", mix_dly_range: "Range 0 to 200 ms",
      mix_dly_lbl: "Delay presets", mix_dly_0: "Bypass (0ms)", mix_dly_12: "Gaming (12ms)", mix_dly_24: "Cinema (24ms)", mix_dly_65: "Projector (65ms)",
      mix_console_hdr: "6-Channel Alignment Console (Pulsus PS9850)", mix_console_meta: "3-Lane I2S GP4..GP6 · 6 Discrete Channels",
      mix_rst_all: "Reset All Trims 0 dB", mix_rst_peaks: "Reset Peak Hold", mix_go_test: "Open 5.1 Sweep Test", mix_mute_btn: "Mute", mix_unmute_btn: "Unmute", mix_rst_0: "Zero 0 dB",
      rt_h1: "I2S Routing Matrix & Speaker Layout", rt_sub: "Drag speakers on the top-down 3D stage (HUD Point-Cloud) to adjust 0.50–8.00 m distances and automatic time-alignment delay (343 m/s).",
      rt_swap: "Swap SL ↔ SR", rt_reset: "Reset Layout", rt_direct: "Reset Direct Studio",
      rt_stage_hdr: "Top-Down 3D Point-Cloud Stage (HUD / Spatial Drag)",
      rt_pre_ht306: "HT306 Std (45°/135°)", rt_pre_opp: "Opposing (30°/150°)", rt_pre_near: "Desk Nearfield", rt_pre_living: "Living Room",
      rt_hint: "Drag speakers to adjust distance & angle · Scroll zoom", rt_max_fmt: "Furthest ref: {0} m (0.0 ms)",
      rt_saved_lbl: "Saved presets:", rt_pre_ph: "Preset name (e.g. Sofa)…", rt_save_btn: "Save Preset",
      rt_mx_hdr: "6×6 Channel Routing Matrix (WASAPI Input to PS9850 Output)", rt_mx_col_out: "Physical I2S Out",
      rt_mx_norm: "1:1 Normal Mapping Active", rt_mx_cust: "Custom 6×6 Matrix Active", rt_mx_swap: "SL ↔ SR Swapped", rt_mx_rst: "1:1 Mapping & Default Layout", rt_mx_upmix: "Stereo 2.0 → 5.1 Upmix Active",
      rt_topo_lbl: "Output Topology", rt_topo_fmt: "{0} Active Speakers ({1})", rt_mx_topo: "Downmix 5.1 → {0} ({1} speakers active)", rt_off: "Off", t_topo: "Speaker topology switched to {0} ({1} active)",
      rt_align_lbl: "Time-Alignment (343 m/s)", rt_align_off_hud: "Time-Alignment: Off (0.0 ms)", rt_mx_off: "Off (1:1 Default)", t_align_on: "Time-Alignment (343 m/s) enabled", t_align_off: "Time-Alignment disabled (0.0 ms)",
      prof_h1: "DSP Sound Profiles", prof_sub: "Select a DSP character preset for your content. Changes apply live to Mixer trims, limiter, and lip-sync delay.",
      prof_go_mix: "Fine-tune in Mixer", prof_act_pre: "Active:", prof_cur: "Currently Active Profile", prof_enable: "Activate {0}",
      tst_h1: "5.1 Speaker Test & Bit Quantization Lab", tst_sub: "Verify 3D speaker wiring (FL → C → FR → SR → SL → LFE) and test 24-to-1 bit quantization in real time.",
      tst_sweep_start: "Start 5.1 Auto-Sweep", tst_sweep_stop: "Stop", tst_sig_lbl: "Test signal", tst_lvl_lbl: "Safe level", tst_stat_pre: "Status:",
      tst_ready: "Ready", tst_sweeping: "Auto-Sweep Active",
      tst_cam_iso: "3D Isometric", tst_cam_top: "Top View", tst_cam_ear: "Ear Level",
      tst_hint: "Drag to orbit 3D, scroll zoom, click speaker to test", tst_act_fmt: "Active: {0} ({1}°) / {2} m / {3}", tst_screen_lbl: "SCREEN / FRONT", tst_listener_lbl: "LISTENER",
      tst_lab_hdr: "Bit-Depth Quantization Lab (24 → 1 bit)", tst_exp_mode: "Experiment Mode",
      tst_bp_guard: "Experiment Mode is active over Direct Studio: manual bit-depth quantization temporarily overrides pure 24-bit PCM.",
      tst_lab_stat_lbl: "Lab status:", tst_lab_auto: "Auto (Safe)", tst_lab_exp: "Experiment ({0}-bit)",
      tst_noise_lbl: "TPDF noise shape:", tst_on: "Active", tst_off_trunc: "Off (Truncation)",
      sys_h1: "System, Hardware Bridge & Logs", sys_sub: "Configuration is saved to %APPDATA%\\HT306Bridge\\config.json and all runtime bridge traces stream directly into the Logs & Diagnostics sub-tab.",
      sub_cfg: "Config & Bridge", sub_log: "Logs & Diagnostics", sub_hint: "Changes made in Config & Bridge are recorded automatically into the live Log buffer.",
      log_copy: "Copy Log", log_clear: "Clear", log_c1: "Serial connection", log_c2: "PIO Engine & MUX", log_c3: "Buffer integrity", log_c4: "Firmware heartbeat",
      log_headroom: "Headroom Safe", log_rst_buf: "Reset", log_src: "Source: Windows Audio (WASAPI)", log_f_all: "All", log_f_dbg: "Debug", log_sub_all: "All Subsystems", log_search_ph: "Search subsystem or message…", log_autoscroll: "Auto-scroll", log_rows: "Lines:", log_empty: "No matching log entries",
      log_vu_hdr: "RP2350 Hardware VU Monitor (CDC 4 Hz)", log_vu_rec: "Record VU to Log", log_vu_idle: "Waiting for [VU 5.1] stream from RP2350…", log_folder: "Log Folder", log_export: "Export .log", log_jump: "↓ Jump to Latest", t_log_exp: "Exported diagnostic log to Logs folder", t_log_dir: "Opening %APPDATA%\\HT306Bridge\\logs",
      set_reset: "Factory Reset", set_save: "Save Config", set_src_hdr: "Audio Source & Windows Driver", set_kv_src: "Capture Source", set_kv_ep: "Render Endpoint", set_kv_path: "Capture Path", set_kv_path_val: "Locked · Exclusive-Safe Direct",
      set_ep_title: "Taskbar Audio Endpoint (VB-CABLE)", set_ep_st: "Status:", set_ep_ready: "Installed & Ready 5.1", set_drv_btn: "Manage Driver",
      set_ep_miss: "VB-CABLE not installed", set_ep_sync: "Needs HT306 name sync", set_ep_pc: "Installed (PC Speaker Default)",
      set_btn_inst: "Install Driver", set_btn_sync: "Sync Names", set_btn_rest: "Restore PC Speaker", set_btn_act: "Enable HT306",
      set_dbg_title: "Debug Mode Without RP2350", set_dbg_desc: "Expose virtual Windows playback endpoint even when RP2350-Zero hardware is disconnected.",
      set_hw_hdr: "Hardware Bridge", set_hw_c1: "Controller", set_hw_c2: "USB Pipe", set_hw_c3: "Target DAC/EQ", set_hw_c4: "System Clock", set_hw_c5: "DMA Ring", set_boot_btn: "Reboot to BOOTSEL (.uf2)", set_boot_hint: "Copy ht306_rp2350_zero.uf2 to the RPI-RP2 drive after entering BOOTSEL mode.",
      t_rst_trim: "All channel trims reset to 0.0 dB", t_rst_pk: "Peak hold cleared", t_pre_ap: "Preset \"{0}\" applied", t_pre_sv: "Preset \"{0}\" saved",
      t_swap: "Surround channels SL ↔ SR swapped", t_prof: "Switched profile to {0}", t_test_ch: "Testing channel {0} ({1})",
      t_log_clr: "Log buffer cleared", t_log_cp: "Diagnostic log copied to clipboard",
      t_set_sv: "Settings saved to config.json", t_set_rst: "Settings restored to factory defaults", t_set_drv: "Running VB-CABLE 5.1 driver command", t_set_boot: "BOOTSEL reboot command sent to RP2350",
      lock_lbl: "Locked: Direct Studio", t_lock_tab: "Mixer & Routing tabs are disabled while Direct Studio profile is active",
      p_desc_0: "Discrete 5.1 routing with +1.5 dB Center & LFE boost, Soft Limiter, and 24 ms cinema lip-sync delay.",
      p_desc_1: "Pure bit-exact pass-through with zero trim, limiter, ASRC, or delay. Mixer & Routing tabs are locked.",
      p_desc_2: "Zero-delay instant response with +1.0 dB boost across C, LFE, SL, and SR positional channels.",
      p_desc_3: "Neutral 0.0 dB trims across all channels with Stereo 2.0 to 5.1 upmix, 0 ms delay, and Soft Limiter active.",
      p_desc_4: "All DSP controls initialized to zero (Master & Trims 0.0 dB, 0 ms delay, Limiter off) on Discrete 5.1.",
      p_desc_5: "Selected automatically whenever any DSP, Mixer, Routing, or Quantization Lab setting differs from a preset.",
      p_spec_on: "Active", p_spec_off: "Off", p_spec_zero_dly: "0 ms (Zero)", p_cust_edit: "Live user snapshot", p_cust_none: "Not modified yet",
      prof_cust_draft: "Custom (Draft*)", dash_cust_opt: "Custom", prof_save_ph: "Custom profile name…",
      prof_save_new: "Save New Profile", prof_overwrite: "Overwrite Active", prof_saved_hdr: "Saved Custom Profiles",
      prof_saved_empty: "No saved custom profiles yet. Modify any setting and save in Preset 06.", prof_del: "Delete",
      prof_cnt_fmt: "{0} saved", t_cust_sv: "Saved custom profile \"{0}\"", t_cust_upd: "Updated profile \"{0}\"", t_cust_del: "Deleted profile \"{0}\""
    },
    ja: {
      top_connected: "接続済み", top_disconnected: "RP2350 待機中…", top_taskbar: "出力: LG HT306 5.1", top_profile: "プロファイル:",
      nav_dashboard: "ダッシュボード", nav_mixer: "ミキサー", nav_routing: "ルーティング & 遅延", nav_profiles: "サウンド設定", nav_test: "スピーカーテスト", nav_system: "システム・設定・ログ",
      lbl_rate: "サンプル", lbl_word: "ビット", lbl_link: "転送帯域",
      dash_h1: "5.1 Direct-I2S 出力稼働中", dash_sub: "RP2350 経由で PS9850 へロスレス伝送。リアルタイム 6ch メータリングと 32-bit float 高精度アッテネータを搭載。",
      dash_rate_lbl: "サンプリング周波数", dash_prof_lbl: "クイック切替", dash_dbg_off: "デバッグ音声: OFF", dash_dbg_on: "デバッグ音声: ON",
      dash_vu_hdr: "6チャンネル VU メーター & マスターバス", dash_vu_meta: "リニア目盛 -60.0 ～ 0.0 dBFS · I2S ロック安定",
      dash_col_ch: "CH", dash_col_lvl: "レベル", dash_vol_master: "マスター音量",
      dash_act: "有効", dash_muted: "消音", st_active: "有効", st_muted: "消音",
      dash_mute_lbl: "ミュート中", dash_unity: "ユニティゲイン (100%)", dash_boost: "ブースト +{0} dB (リミッター)", dash_atten: "減衰 ({0}%)",
      dash_rtm_hdr: "リアルタイム監視: バスストリーム & クロック同期", dash_dsp_lbl: "DSP エンジン", dash_align_lbl: "タイムアライメント", dash_align_val: "有効 (343 m/s)", dash_align_off: "無効 (0.0 ms)", dash_align_bp: "バイパス (0.0 ms)",
      mix_h1: "マルチチャンネル・ミキサー & 位相調整", mix_sub: "各チャンネルトリム (-12..+12 dB)、位相反転 180°、ソロ/ミュート、ソフトリミッター、AV リップシンク遅延補正。",
      mix_vol_master: "マスター音量", mix_quick_preset: "プリセット", mix_dly_hdr: "AV リップシンク遅延補正", mix_dly_range: "範囲 0 ～ 200 ms",
      mix_dly_lbl: "遅延プリセット", mix_dly_0: "バイパス (0ms)", mix_dly_12: "ゲーム (12ms)", mix_dly_24: "映画 (24ms)", mix_dly_65: "プロジェクター (65ms)",
      mix_console_hdr: "6チャンネル調整コンソール (Pulsus PS9850)", mix_console_meta: "3レーン I2S GP4..GP6 · 独立6チャンネル",
      mix_rst_all: "全トリムを 0 dB に戻す", mix_rst_peaks: "ピークホールド解除", mix_go_test: "5.1 スイープテストを開く", mix_mute_btn: "Mute", mix_unmute_btn: "解除", mix_rst_0: "0 dB 戻す",
      rt_h1: "I2S ルーティング行列 & スピーカー配置", rt_sub: "トップビュー 3D ステージ上でスピーカーをドラッグし、距離 (0.50～8.00 m) と自動タイムアライメント遅延 (343 m/s) を設定します。",
      rt_swap: "SL ↔ SR 入替", rt_reset: "初期位置に戻す", rt_direct: "Direct Studio に戻す",
      rt_stage_hdr: "トップビュー 3D ポイントクラウド (ドラッグ & ズーム)",
      rt_pre_ht306: "HT306 標準 (45°/135°)", rt_pre_opp: "対向配置 (30°/150°)", rt_pre_near: "デスク近接", rt_pre_living: "リビング",
      rt_hint: "ドラッグで距離・角度を調整 · スクロールで拡大縮小", rt_max_fmt: "最遠基準: {0} m (0.0 ms)",
      rt_saved_lbl: "保存済み:", rt_pre_ph: "プリセット名 (例: ソファ)…", rt_save_btn: "保存",
      rt_mx_hdr: "6×6 ルーティングマトリクス (WASAPI 入力 → PS9850 出力)", rt_mx_col_out: "物理 I2S 出力",
      rt_mx_norm: "1:1 標準マッピング有効", rt_mx_cust: "カスタム 6×6 マトリクス有効", rt_mx_swap: "SL ↔ SR 入替済み", rt_mx_rst: "1:1 マッピング & 初期配置", rt_mx_upmix: "ステレオ 2.0 → 5.1 アップミックス有効",
      rt_topo_lbl: "出力チャンネル構成", rt_topo_fmt: "有効 {0}ch ({1})", rt_mx_topo: "ダウンミックス 5.1 → {0} ({1}ch 有効)", rt_off: "停止", t_topo: "スピーカー構成を {0} ({1}ch) に変更しました",
      rt_align_lbl: "タイムアライメント (343 m/s)", rt_align_off_hud: "タイムアライメント: 無効 (0.0 ms)", rt_mx_off: "無効 (1:1 標準)", t_align_on: "タイムアライメント (343 m/s) を有効化しました", t_align_off: "タイムアライメントを無効化しました (0.0 ms)",
      prof_h1: "DSP サウンドプロファイル", prof_sub: "コンテンツに応じた DSP 特性を選択します。選択内容はミキサーやリミッターへ即座に反映されます。",
      prof_go_mix: "ミキサーで微調整", prof_act_pre: "適用中:", prof_cur: "現在適用中のプロファイル", prof_enable: "{0} を適用",
      tst_h1: "5.1 スピーカーテスト & 量子化ラボ", tst_sub: "3D 配置と配線 (FL → C → FR → SR → SL → LFE) を確認し、24→1 bit の量子化をリアルタイム検証します。",
      tst_sweep_start: "オートスイープ開始", tst_sweep_stop: "停止", tst_sig_lbl: "テスト信号", tst_lvl_lbl: "安全レベル", tst_stat_pre: "状態:",
      tst_ready: "待機中", tst_sweeping: "オートスイープ実行中",
      tst_cam_iso: "3D アイソメ", tst_cam_top: "上面図", tst_cam_ear: "リスニング高さ",
      tst_hint: "ドラッグで3D回転 · スクロールでズーム · クリックで再生", tst_act_fmt: "選択中: {0} ({1}°) / {2} m / {3}", tst_screen_lbl: "画面 / 前面", tst_listener_lbl: "視聴位置",
      tst_lab_hdr: "ビット深度 量子化ラボ (24 → 1 bit)", tst_exp_mode: "実験モード",
      tst_bp_guard: "Direct Studio 上で実験モードが有効です：24-bit PCM 出力に手動量子化が一時適用されています。",
      tst_lab_stat_lbl: "ラボ状態:", tst_lab_auto: "自動 (安全)", tst_lab_exp: "実験中 ({0}-bit)",
      tst_noise_lbl: "TPDF ディザ:", tst_on: "有効", tst_off_trunc: "無効 (切り捨て)",
      sys_h1: "システム・Hardware Bridge & ログ", sys_sub: "設定は %APPDATA%\\HT306Bridge\\config.json に保存され、すべての動作トレースは「ログ & 診断」サブタブに自動記録されます。",
      sub_cfg: "設定 & Bridge", sub_log: "ログ & 診断", sub_hint: "設定サブタブでの変更は、右側のライブログバッファへ自動的に記録されます。",
      log_copy: "ログをコピー", log_clear: "クリア", log_c1: "シリアル接続", log_c2: "PIO & MUX", log_c3: "バッファ整合性", log_c4: "ファームウェア心拍",
      log_headroom: "ヘッドルーム正常", log_rst_buf: "リセット", log_src: "入力: Windows Audio (WASAPI)", log_f_all: "すべて", log_f_dbg: "Debug", log_sub_all: "全サブシステム", log_search_ph: "サブシステムや文字列を検索…", log_autoscroll: "自動スクロール", log_rows: "行数:", log_empty: "一致するログがありません",
      log_vu_hdr: "RP2350 ハードウェア VU モニター (CDC 4 Hz)", log_vu_rec: "VU をログ記録", log_vu_idle: "RP2350 の [VU 5.1] ストリーム待機中…", log_folder: "ログフォルダ", log_export: ".log 出力", log_jump: "↓ 最新へ移動", t_log_exp: "診断ログをエクスポートしました", t_log_dir: "%APPDATA%\\HT306Bridge\\logs を開きます",
      set_reset: "初期化", set_save: "設定を保存", set_src_hdr: "オーディオ入力 & Windows ドライバー", set_kv_src: "キャプチャ入力", set_kv_ep: "再生エンドポイント", set_kv_path: "取得経路", set_kv_path_val: "固定 · 排他互換ダイレクト",
      set_ep_title: "タスクバー仮想出力 (VB-CABLE)", set_ep_st: "状態:", set_ep_ready: "導入済み · 5.1 待機", set_drv_btn: "ドライバー管理",
      set_ep_miss: "VB-CABLE 未導入", set_ep_sync: "HT306 名前の同期が必要", set_ep_pc: "導入済み (PC 標準出力)",
      set_btn_inst: "導入する", set_btn_sync: "名前を同期", set_btn_rest: "PC スピーカーに戻す", set_btn_act: "HT306 を有効化",
      set_dbg_title: "RP2350 なしデバッグモード", set_dbg_desc: "実機未接続時でも Windows 仮想再生エンドポイントを有効化します。",
      set_hw_hdr: "ハードウェアブリッジ", set_hw_c1: "コントローラ", set_hw_c2: "USB パイプ", set_hw_c3: "対象 DAC/EQ", set_hw_c4: "システムクロック", set_hw_c5: "DMA リング", set_boot_btn: "BOOTSEL モードで再起動 (.uf2)", set_boot_hint: "BOOTSEL 起動後、RPI-RP2 ドライブへ ht306_rp2350_zero.uf2 をコピーしてください。",
      t_rst_trim: "全チャンネルのトリムを 0.0 dB に戻しました", t_rst_pk: "ピークホールドをリセットしました", t_pre_ap: "プリセット「{0}」を適用しました", t_pre_sv: "プリセット「{0}」を保存しました",
      t_swap: "サラウンド SL ↔ SR を入れ替えました", t_prof: "プロファイルを「{0}」に切り替えました", t_test_ch: "チャンネル {0} ({1}) をテスト中",
      t_log_clr: "ログバッファを消去しました", t_log_cp: "ログをクリップボードにコピーしました",
      t_set_sv: "設定を config.json に保存しました", t_set_rst: "工場出荷時の設定に戻しました", t_set_drv: "VB-CABLE 5.1 ドライバーアクションを実行します", t_set_boot: "BOOTSEL 再起動コマンドを RP2350 へ送信しました",
      lock_lbl: "ロック中: Direct Studio", t_lock_tab: "Direct Studio プロファイル有効時はミキサーとルーティングタブが無効になります",
      p_desc_0: "セリフ帯域 (+1.5 dB C & LFE)、ソフトリミッター、映画向け 24 ms 遅延補正を備えた独立 5.1 プロファイル。",
      p_desc_1: "トリム・リミッター・ASRC・遅延をすべてバイパスする純粋なビットパーフェクト出力。Mixer・Routing はロックされます。",
      p_desc_2: "遅延 0 ms の即時レスポンスと定位チャンネル (C, LFE, SL, SR) +1.0 dB 強化。",
      p_desc_3: "全チャンネルフラット 0.0 dB でステレオ 2.0 → 5.1 アップミックス、0 ms 遅延、ソフトリミッターを有効化。",
      p_desc_4: "マスター 0.0 dB・全トリム 0.0 dB・遅延 0 ms・リミッター無効の完全ゼロ基準 (5.1ch 標準)。",
      p_desc_5: "プリセットから任意の DSP・ミキサー・ルーティング・量子化ラボ設定を変更すると自動で切り替わります。",
      p_spec_on: "有効", p_spec_off: "無効", p_spec_zero_dly: "0 ms (ゼロ)", p_cust_edit: "変更済みの設定を保持", p_cust_none: "未変更",
      prof_cust_draft: "カスタム (下書き*)", dash_cust_opt: "カスタム", prof_save_ph: "カスタムプロファイル名…",
      prof_save_new: "新規保存", prof_overwrite: "上書き保存", prof_saved_hdr: "保存済みカスタムプロファイル",
      prof_saved_empty: "保存済みカスタムはありません。設定を変更して Preset 06 から保存できます。", prof_del: "削除",
      prof_cnt_fmt: "{0} 件保存済み", t_cust_sv: "カスタム「{0}」を保存しました", t_cust_upd: "「{0}」を上書き更新しました", t_cust_del: "「{0}」を削除しました"
    }
  };

  const state = {
    lang: "id",
    activeTab: "dashboard",
    sampleRateMode: "96k",
    masterDb: 0.0,
    muted: false,
    dspMode: "dsp",
    limiterOn: true,
    delayMs: 24,
    activeProfile: "Cinema 5.1",
    activeCustomId: null,
    customDirty: false,
    savedCustomProfiles: [],
    speakerLayout: "5.1",
    timeAlignOn: false,
    routingPreset: 0,
    trimsDb: [0.0, 0.0, 1.5, 1.5, 0.0, 0.0],
    solos: [false, false, false, false, false, false],
    mutes: [false, false, false, false, false, false],
    phases: [false, false, false, false, false, false],
    distancesM: [2.5, 2.5, 2.5, 2.5, 2.5, 2.5],
    anglesDeg: [-45, 45, 0, -25, -135, 135],
    routeMap: [0, 1, 2, 3, 4, 5],
    selectedRouteIdx: 2,
    customPresets: [],
    activeTestCh: "C",
    sweepRunning: false,
    sweepAutoLoop: false,
    testSignal: 1,
    testSignalName: "PINK NOISE",
    testLevelDb: -20,
    expMode: false,
    expBits: 24,
    ditherOn: true,
    hwDetected: false,
    driver: { installed: false, visible: false, is_default: false, debug_override: false, name: "" },
    telemetry: {
      sample_rate: 96000, input_sample_rate: 96000, bit_depth: 24, channels: 6,
      throughput_kbs: 0, usb_queued_blocks: 0, usb_ring_capacity: 128,
      asrc_drift_ppm: 0, codec_compression_pct: 100, underrun_count: 0, i2s_underrun_count: 0,
      capture_path: "disconnected"
    },
    logs: [],
    liveVuLine: "",
    recordVuInLog: false,
    sysSub: "cfg",
    unreadLogs: 0,
    logFilter: "all",
    logSubFilter: "all",
    logSearch: "",
    autoScrollLog: true,
    logPausedByScroll: false
  };

  function tr(key) {
    const dict = I18N[state.lang] || I18N.id;
    let str = dict[key] !== undefined ? dict[key] : (I18N.id[key] !== undefined ? I18N.id[key] : key);
    for (let i = 1; i < arguments.length; i++) {
      str = str.replace(`{${i - 1}}`, arguments[i]);
    }
    return str;
  }

  let toastTimer = 0;
  function showToast(msg) {
    const t = document.getElementById("app-toast");
    const m = document.getElementById("app-toast-msg");
    if (!t || !m) return;
    m.textContent = msg;
    t.classList.add("is-shown");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => t.classList.remove("is-shown"), 2200);
  }

  function isChActive(idx) {
    const mask = LAYOUT_MASKS[state.speakerLayout] || LAYOUT_MASKS["5.1"];
    return !!mask[idx];
  }

  function isDirectLocked() {
    return state.dspMode === "bitperfect" || state.activeProfile.toLowerCase().includes("direct") || state.activeProfile.toLowerCase().includes("bit-perfect");
  }

  function applyTranslations() {
    document.documentElement.lang = state.lang;
    document.querySelectorAll("[data-i18n]").forEach((el) => {
      el.textContent = tr(el.getAttribute("data-i18n"));
    });
    document.querySelectorAll("[data-i18n-ph]").forEach((el) => {
      el.setAttribute("placeholder", tr(el.getAttribute("data-i18n-ph")));
    });
    document.querySelectorAll("#lang-grp [data-lang]").forEach((b) => {
      b.classList.toggle("is-active", b.getAttribute("data-lang") === state.lang);
    });
  }

  function setLang(lang, emitIpc) {
    if (!I18N[lang]) return;
    state.lang = lang;
    applyTranslations();
    if (emitIpc && typeof window.sendNativeCommand === "function") {
      window.sendNativeCommand("set_language", { lang });
    }
    if (window.HT306.onRefreshAll) window.HT306.onRefreshAll();
  }

  window.HT306 = {
    CH_CODES, CH_PINS, CH_FULL_NAMES, LAYOUT_MASKS, ROOM_PRESETS, I18N,
    state, tr, showToast, isChActive, isDirectLocked, applyTranslations, setLang
  };
})();
