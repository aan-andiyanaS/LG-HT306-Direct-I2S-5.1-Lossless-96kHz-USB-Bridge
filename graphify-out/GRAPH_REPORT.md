# Graph Report - E:\Project\HomeTheather  (2026-12-02)

## Corpus Check
- 130 files · ~374,212 words
- Verdict: corpus is large enough that graph structure adds value.

## Summary
- 1663 nodes · 3070 edges · 108 communities (100 shown, 8 thin omitted)
- Extraction: 91% EXTRACTED · 9% INFERRED · 0% AMBIGUOUS · INFERRED: 290 edges (avg confidence: 0.79)
- Token cost: 0 input · 0 output

## Graph Freshness
- Built from commit: `d0d4550f`
- Run `git rev-parse HEAD` and compare to check if the graph is stale.
- Run `graphify update .` after code changes (no API cost).

## Community Hubs (Navigation)
- Firmware Lossless Codec & I2S Engine Unit Tests
- Desktop Host WebView2 Window & Policy Worker
- Windows AudioPolicyManager & VB-Cable Endpoint Control
- WASAPI Real-Time AudioCapture & Micro-ASRC Pipeline
- Async WinUSB 8-Slot Transport & QPC Stall Guard
- Hardware Architecture, ADRs & Swiss UI Overview
- Python Prototype Capture & CLI Engine Tests
- Python Prototype Device Discovery Tests
- Thread-Safe AppState Snapshots & Telemetry Store
- Hybrid ABR USB Budget Controller (VBV/EWMA/BBA/QPC)
- RP2350 USB Descriptors, Control GPIO & LED
- Python Codec Parity & Rice Unit Tests
- Python Prototype HTTP UI Server Handlers
- Bridge v3.0 Design Spec & Format Ladder
- Desktop AppSettings & Persistence Schema
- WebView2 C++ Binding & RPC Filter
- 6-Ch Blackman Polyphase Resampler (RateResampler6Ch)
- StudioSurroundShaper (Butterworth Biquads & Haas Delay)
- WinUSB VID/PID Enumeration & Pipe Handling
- Python Prototype USB Hardware Discovery
- Python Prototype PyUSB Backend & Endpoints
- Multi-Format PCM Decoder & 6-Ch Channel Normalizer
- Python Prototype CLI & AudioSource Pipeline
- WebView2 Expected/Error Result Wrappers
- Python Prototype Application Runner & Tray
- Python End-to-End Lossless & PIO Bitstream Tests
- Project Documentation Index (EN & ID README/Docs)
- LG HT306 IC602 Pulsus PS9850 & Mainboard Schematic
- WebView2 Embedded Init/User Scripts & Win32 Shell
- Python Prototype UI Server Thread & Log Stream
- Audio DSP Settings & Experiment Bit-Depth State
- Frontend Settings, Diagnostics Log & ABR Telemetry UI
- AppState Lifecycle, Ring Log & Meter Decay
- Python Prototype UI Server HTTP Tests
- Python Prototype BulkTransport Streamer
- Real-Time StreamTelemetry & Clock Drift Counters
- LG HT306PD Physical PCB & Wiring Photography
- Frontend 6x6 Routing Matrix & Time-Alignment UI
- Live Dashboard Telemetry & 6-Ch Meter Snapshot
- Dual-Mode 74LVC157 Multiplexer & MT1389 Isolation
- Anti-Backpowering Option A (SN74LVC244A I_off Buffer)
- WASAPI Stream Format Parser & Capture Client
- C++ Audio DSP, Topology & Codec Quantizer Unit Tests
- Diagnostics & Error Dictionary UI Mockup
- WebView2 Exception & Access Error Handling
- Audio Endpoint Snapshot & Selection API
- Custom DSP Profile & Experiment Mode Config
- Python Prototype Package & PyUSB Transport Backend
- 5.1 Acoustic Sweep & Channel Verification Mockup
- Profiles & Auto-Switch Rule Engine Mockup
- Settings, Buffer Latency & RP2350 Preferences Mockup
- RP2350 Hardware Connection & CDC Port Info
- EmitProcessedFrames6Ch & Soft Limiter Pipeline
- Frontend 5.1 Acoustic Sweep & Signal Generator UI
- Hallmark v2.0.0 Swiss Console Design System & Assembler
- HT306 Switched VCC33 Power Domain & Decoupling Schematic
- WASAPI CaptureLoop & Throttled Diagnostic Logging
- Dynamic Win32 DLL Loader (webview.h)
- Crosspoint Routing & Matrix Synthesizer Mockup
- Any
- Hardware Mod Guide: MT1389 to PS9850 Injection
- webview_get_native_handle
- Frontend Telemetry Engine & Sample-Rate UI Sync
- 6-Channel Mixer & Lip-Sync Engine Mockup
- I2S ADATA0 (Pin 6 SSDIN0 / R631) Schematic Path
- I2S ADATA1 (Pin 7 SSDIN1 / R632) Schematic Path
- I2S ADATA2 (Pin 8 SSDIN2 / R633) Schematic Path
- Main Dashboard UI Concept & Link Budget Mockup
- bind
- RP2350-Zero Pinout, WS2812 LED & Clock Outputs
- LogEntry
- Frontend 6-Channel Mixer & Master Attenuator UI
- Frontend Profiles, Studio Surround & Mode Controls UI
- PIO0 4-Lane I2S Engine, DMA Ping-Pong & Hysteretic PLL Docs
- I2S LRCK (Pin 5 SLRCK / R647) Schematic Path
- Single-File HTML/CSS/JS Bundler (bundle_ui.py)
- Frontend 3D LiDAR Point-Cloud Soundstage Canvas
- Lossless 96 kHz Codec Specification Docs
- JRiver & PC Audio Bridge Architecture Docs
- AudioEndpointHelper Windows Device Enumeration
- ResolvedRate
- Frontend Bilingual Localization (EN/ID i18n.js)
- user_script
- UsbTransport Sleep/Resume & Async Cancellation
- get
- ChannelMeters
- FlattenAndUppercaseHwid
- CaptureThreadProc
- Frontend Application Boot & 6-Tab Navigation
- Python Codec Protocol & CRC-8 Contract
- ToDspMode
- RTK Command Output Rules (AGENTS.md)
- test_audio_rate_dsp (AudioRateDspTests Host CTest Target)
- Stitch Prototype: 5.1 Acoustic Sweep & RTA Spectrum
- Stitch Prototype: 6-Channel Mixer & Lip-Sync Console
- Stitch Prototype: Main Dashboard (initDashboard)
- Stitch Prototype: Audio Profiles & Process Auto-Switch
- Stitch Prototype: 6x6 Routing Crosspoint Matrix
- Stitch Prototype: Settings & Preferences

## God Nodes (most connected - your core abstractions)
1. `AppState` - 77 edges
2. `UsbTransport` - 76 edges
3. `AudioCapture` - 72 edges
4. `AudioPolicyManager` - 35 edges
5. `AdaptiveUsbBudgetController` - 32 edges
6. `AudioDspSettings` - 27 edges
7. `RateResampler6Ch` - 24 edges
8. `DummyTransport` - 24 edges
9. `Engine` - 24 edges
10. `StudioSurroundShaper` - 23 edges
11. `api_filter()` - 22 edges
12. `SineSource` - 22 edges
13. `BulkTransport` - 22 edges
14. `DeviceInfo` - 21 edges
15. `BridgeRequestHandler` - 21 edges

## Surprising Connections (you probably didn't know these)
- `Flexible 6x6 Routing & Auto Time-Alignment (tab_routing.html)` --semantically_similar_to--> `JRiver DSP Studio 5.1 & VB-Cable 96 kHz Configuration`  [INFERRED] [semantically similar]
  DESIGN.md → docs/04_Build_Flash_and_JRiver_Setup.md
- `EmitProcessedFrames6Ch` --calls--> `ht306_lossless_encode_frame_shifted()`  [INFERRED]
  pc_stream_app/src/audio_capture.h → firmware/src/lossless_codec.c
- `TestBitDepthQuantizerAndCodecRoundTrip()` --calls--> `ht306_lossless_encode_frame_shifted()`  [INFERRED]
  pc_stream_app/tests/test_audio_rate_dsp.cpp → firmware/src/lossless_codec.c
- `TestEncode24BitWhiteNoiseVerbatim()` --calls--> `ht306_lossless_encode_frame_flags()`  [INFERRED]
  pc_stream_app/tests/test_audio_rate_dsp.cpp → firmware/src/lossless_codec.c
- `ht306_rp2350_zero (RP2350 Firmware CMake Target)` --implements--> `Vendor Bulk Audio Transport with PC Companion Bridge`  [INFERRED]
  firmware/CMakeLists.txt → docs/decisions/ADR-001_Vendor_Bulk_Bridge_Over_UAC2.md
- `Native C++17 + WebView2 Desktop Architecture (pc_stream_app)` --conceptually_related_to--> `LG HT306 Direct-I2S Audio Bridge Architecture (v3.0)`  [INFERRED]
  tasks/todo.md → pc_streamer/design.md
- `Modular WebView2 UI & bundle_ui.py Assembler` --conceptually_related_to--> `ht306bridge 7-Tab Unified Web Dashboard SPA`  [INFERRED]
  tasks/todo.md → pc_streamer/ht306bridge/web/index.html
- `ht306_streamer_process_jriver_block()` --calls--> `ht306_lossless_encode_frame()`  [INFERRED]
  pc_streamer/src/main.c → firmware/src/lossless_codec.c
- `Bridge Mode & Config Persistence (%APPDATA%\HT306Bridge\config.json)` --shares_data_with--> `Flexible 6x6 Routing & Auto Time-Alignment (tab_routing.html)`  [INFERRED]
  docs/05_PC_Audio_Bridge_PRD_and_Architecture.md → DESIGN.md
- `README: LG HT306 Direct-I2S Lossless 96 kHz USB Bridge` --references--> `Doc 01: LG HT306 Hardware Architecture & Direct-I2S Mod Guide`  [EXTRACTED]
  README.md → docs/01_Hardware_Architecture_and_Mod_Guide.md

## Import Cycles
- None detected.

## Hyperedges (group relationships)
- **End-to-End 5.1 Digital Audio Pipeline (PC -> RP2350 -> HT306)** — readme_vbcable, readme_ht306_desktop_app, docs_02_lossless_96khz_codec_specification_ht306_lossless_header, readme_waveshare_rp2350_zero, docs_03_pio_4lane_i2s_and_dualcore_dma_pio0_i2s_multi, docs_01_hardware_architecture_and_mod_guide_ic602_ps9850, docs_01_hardware_architecture_and_mod_guide_ic701_tas5352 [EXTRACTED 1.00]
- **96 kHz Real-Time Lossless Delta-Rice Codec Protocol** — docs_02_lossless_96khz_codec_specification_usb_11_bw_guard, docs_02_lossless_96khz_codec_specification_adaptive_linear_predictor, docs_02_lossless_96khz_codec_specification_escaped_golomb_rice, docs_02_lossless_96khz_codec_specification_ht306_lossless_header [EXTRACTED 1.00]
- **JRiver WASAPI Exclusive Dual-Endpoint Decoupling Flow** — docs_06_jriver_audio_data_topology_dual_endpoint_vbcable, docs_06_jriver_audio_data_topology_audio_policy_manager, docs_05_pc_audio_bridge_prd_and_architecture_wasapi_capture_engine, docs_06_jriver_audio_data_topology_rate_resampler_6ch [EXTRACTED 1.00]
- **4-Paper International Journal Publication Topology (Option B)** — docs_intent_rencana_publikasi_jurnal_internasional_umbrella_project, docs_intent_rencana_publikasi_jurnal_internasional_paper1_dsp_codec, docs_intent_rencana_publikasi_jurnal_internasional_paper2_embedded_pio_upcycling, docs_intent_rencana_publikasi_jurnal_internasional_paper3_os_winusb_wasapi, docs_intent_rencana_publikasi_jurnal_internasional_paper4_hybrid_webview2_ui [EXTRACTED 1.00]
- **HT306 Modular 6-Tab WebView2 UI Bundle** — pc_stream_app_ui_index_ht306_swiss_bundle, pc_stream_app_ui_shell_app_shell, pc_stream_app_ui_views_tab_dashboard_dashboard_view, pc_stream_app_ui_views_tab_mixer_mixer_view, pc_stream_app_ui_views_tab_profiles_profiles_view, pc_stream_app_ui_views_tab_routing_routing_view, pc_stream_app_ui_views_tab_system_system_view, pc_stream_app_ui_views_tab_test_test_view [INFERRED 0.95]
- **User-Space WinUSB Bulk Bridge & Native Desktop Stack** — docs_decisions_adr_001_vendor_bulk_bridge_over_uac2_vendor_bulk_transport, docs_decisions_adr_002_pc_companion_architecture_and_multi_device_isolation_four_factor_device_isolation, docs_decisions_adr_003_juce8_webview2_modern_desktop_ui_cpp_webview2_architecture, pc_stream_app_tools_vbcable_readme_vbcable_driver [INFERRED 0.85]
- **Stitch 7-Tab UI Prototype Suite & ht306bridge SPA** — pc_streamer_stitch_design_system_implementation_direct_i2s_precision_audio_design_design_system, pc_streamer_ht306bridge_web_index_spa_shell, pc_streamer_stitch_design_system_implementation_main_dashboard_lg_ht306_audio_bridge_code_initdashboard, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_code_mixer_console, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_code_initroutingmatrix, pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_code_selectprofile, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_code_acoustic_sweep_test, pc_streamer_stitch_design_system_implementation_log_diagnostics_lg_ht306_audio_bridge_code_log_diagnostics, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_code_initnavigationhighlight [INFERRED 0.95]
- **HT306 USB Lossless Packet & 4-Factor Protocol Contract** — pc_streamer_design_ht306_losslessheader_packet, pc_streamer_design_winusb_cdc_protocol, tasks_pc_app_plan_four_factor_device_contract, pc_streamer_stitch_design_system_implementation_log_diagnostics_lg_ht306_audio_bridge_code_log_diagnostics [EXTRACTED 1.00]
- **PC Companion Architecture Evolution (Python Prototype to Native C++17 WebView2)** — pc_streamer_design_audio_bridge_architecture, tasks_pc_app_plan_companion_plan, tasks_plan_dynamic_endpoint_presence, tasks_todo_cpp_webview2_migration, tasks_todo_dual_path_wasapi_ecapture [INFERRED 0.85]
- **Real-Time Audio Telemetry Monitoring Suite** — docs_images_ht306_dashboard_ui_hero_link_metrics, docs_images_ht306_dashboard_ui_metering_panel, docs_images_ht306_dashboard_ui_bus_clock_monitor [EXTRACTED 1.00]
- **5.1 Direct-I2S DSP and Output Chain** — docs_images_ht306_dashboard_ui_audio_pipeline_topology, docs_images_ht306_dashboard_ui_rp2350_dsp_engine, docs_images_ht306_dashboard_ui_ps9850_output_stage, docs_images_ht306_dashboard_ui_master_volume_attenuator [INFERRED 0.95]
- **HT306 Desktop Dashboard UI Architecture** — docs_images_ht306_dashboard_ui_layout_shell, docs_images_ht306_dashboard_ui_top_status_bar, docs_images_ht306_dashboard_ui_sidebar_nav, docs_images_ht306_dashboard_ui_control_toolbar, docs_images_ht306_dashboard_ui_design_system [INFERRED 0.85]
- **RP2350 Piggyback Hardware Mod Assembly** — docs_images_ht306_rp2350_hardware_rp2350_board, docs_images_ht306_rp2350_hardware_mounting_riser, docs_images_ht306_rp2350_hardware_mod_wire_harness, docs_images_ht306_rp2350_hardware_electrical_tape, docs_images_ht306_rp2350_hardware_smd_tap_points [EXTRACTED 1.00]
- **5-Line Discrete 5.1 I2S Injection Path** — docs_skema_injeksi_i2s_ht306_sn74lvc244a_rp2350_zero, docs_skema_injeksi_i2s_ht306_sn74lvc244a_sig_bck, docs_skema_injeksi_i2s_ht306_sn74lvc244a_sig_lrck, docs_skema_injeksi_i2s_ht306_sn74lvc244a_sig_adata0, docs_skema_injeksi_i2s_ht306_sn74lvc244a_sig_adata1, docs_skema_injeksi_i2s_ht306_sn74lvc244a_sig_adata2, docs_skema_injeksi_i2s_ht306_sn74lvc244a_u1_sn74lvc244a, docs_skema_injeksi_i2s_ht306_sn74lvc244a_ic602_ps9850 [EXTRACTED 1.00]
- **Anti-Backpowering I_off Protection Circuit** — docs_skema_injeksi_i2s_ht306_sn74lvc244a_u1_sn74lvc244a, docs_skema_injeksi_i2s_ht306_sn74lvc244a_rail_vcc33_ht306, docs_skema_injeksi_i2s_ht306_sn74lvc244a_ic102_278r33, docs_skema_injeksi_i2s_ht306_sn74lvc244a_c146_100uf, docs_skema_injeksi_i2s_ht306_sn74lvc244a_c_byp_100nf, docs_skema_injeksi_i2s_ht306_sn74lvc244a_ic602_ps9850 [EXTRACTED 1.00]
- **Shared Star Ground / DGND Network** — docs_skema_injeksi_i2s_ht306_sn74lvc244a_rail_star_ground, docs_skema_injeksi_i2s_ht306_sn74lvc244a_rp2350_gnd, docs_skema_injeksi_i2s_ht306_sn74lvc244a_u1_pin10_gnd, docs_skema_injeksi_i2s_ht306_sn74lvc244a_ic102_pin3_dgnd, docs_skema_injeksi_i2s_ht306_sn74lvc244a_c_byp_100nf [EXTRACTED 1.00]
- **5.1 Automated Sweep & Acoustic Verification Workflow** — pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_sweep_action_header, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_test_signal_excitation, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_active_execution_stepper, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_acoustic_soundstage_panel, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_acoustic_checklist_panel, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_rta_telemetry_panel [EXTRACTED 1.00]
- **RP2350 I2S Pin Mapping & Swap Remediation** — pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_acoustic_soundstage_panel, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_acoustic_checklist_panel, pc_streamer_stitch_design_system_implementation_5_1_acoustic_sweep_speaker_test_lg_ht306_audio_bridge_screen_rp2350_direct_i2s_bridge [EXTRACTED 1.00]
- **HT306 6-Channel Mixer UI Workspace Layout** — pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_sidebar_navigation, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_top_header_bar, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_mixer_header_controls, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_master_output_level, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_av_lip_sync_delay_engine, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_channel_alignment_console, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_action_toolbar, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_dsp_telemetry_footer [EXTRACTED 1.00]
- **RP2350-Zero Direct-I2S to TAS5508 6-Channel Signal Chain** — pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_rp2350_pio_i2s_bridge, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_av_lip_sync_delay_engine, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_channel_alignment_console, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_tas5508_core_dsp, pc_streamer_stitch_design_system_implementation_6_channel_mixer_lg_ht306_audio_bridge_screen_dsp_telemetry_footer [INFERRED 0.85]
- **Foreground Process Auto-Switch & Low-Jitter Handoff Pipeline** — pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_process_auto_switch_rules_table, pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_active_profile_banner, pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_handoff_ramp_parameters, pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_preset_movie_cinematic [EXTRACTED 1.00]
- **Dual Host JSON & RP2350 SPI Flash Persistence Flow** — pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_preset_library_grid, pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_persistence_engine_panel, pc_streamer_stitch_design_system_implementation_profiles_auto_switch_lg_ht306_audio_bridge_screen_rp2350_hardware_bridge [EXTRACTED 1.00]
- **LG HT306 WASAPI-to-I2S-to-DAC Audio Routing Pipeline** — pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_windows_wasapi_loopback_stream, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_six_by_six_crosspoint_matrix, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_rp2350_pio_i2s_bus, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_tas5508_dac_registers [EXTRACTED 1.00]
- **Routing & Channel Mapping Screen UI Layout** — pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_sidebar_navigation_and_bridge_status, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_top_header_and_quick_actions, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_mode_and_synthesizer_engine_panel, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_physical_i2s_line_status_panel, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_six_by_six_crosspoint_matrix, pc_streamer_stitch_design_system_implementation_routing_channel_mapping_matrix_lg_ht306_audio_bridge_screen_matrix_presets_and_verification_footer [EXTRACTED 1.00]
- **Settings & System Preferences Five-Card Configuration Layout** — pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_audio_engine_buffer_latency_card, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_firmware_hardware_bridge_card, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_windows_integration_card, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_global_hotkeys_card, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_toast_notifications_osd_card [EXTRACTED 1.00]
- **RP2350-Zero USB-to-I2S Transport & Clock Synchronization Controls** — pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_buffer_latency_profiles, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_i2s_master_clock_headroom, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_usb_bandwidth_safeguards, pc_streamer_stitch_design_system_implementation_settings_preferences_lg_ht306_audio_bridge_screen_rp2350_direct_i2s_bridge [INFERRED 0.95]

## Communities (108 total, 8 thin omitted)

### Community 0 - "Firmware Lossless Codec & I2S Engine Unit Tests"
Cohesion: 0.06
Nodes (66): BitReader_t, BitWriter_t, uint, ht306_compute_clkdiv_16_8(), ht306_extract_lane_from_pio_inline(), ht306_i2s_engine_init(), HT306_I2S_RAM_FUNC(), ht306_i2s_test_consume_block() (+58 more)

### Community 1 - "Desktop Host WebView2 Window & Policy Worker"
Cohesion: 0.10
Nodes (54): HINSTANCE, LPARAM, LPSTR, LRESULT, ostream, HWND, string, UINT (+46 more)

### Community 2 - "Windows AudioPolicyManager & VB-Cable Endpoint Control"
Cohesion: 0.08
Nodes (49): HKEY, interface, AudioDriverStatus, endpoint_id, endpoint_name, endpoint_visible, installed, is_default (+41 more)

### Community 3 - "WASAPI Real-Time AudioCapture & Micro-ASRC Pipeline"
Cohesion: 0.04
Nodes (53): AudioCapture, m_asrc_integrator, m_asrc_ppm, m_b0, m_b1, m_b2, m_b3, m_b4 (+45 more)

### Community 4 - "Async WinUSB 8-Slot Transport & QPC Stall Guard"
Cohesion: 0.04
Nodes (46): AsyncTxSlot, OVERLAPPED, atomic, HANDLE, LARGE_INTEGER, recursive_mutex, string, ULONGLONG (+38 more)

### Community 5 - "Hardware Architecture, ADRs & Swiss UI Overview"
Cohesion: 0.06
Nodes (44): Custom Windows WDM/KS Kernel Audio Driver, Real-Time Delta-Rice Compression (0.5 ms Subframe), Kompresi Lossless Delta-Rice Real-Time, Kegagalan UAC2 Native (usbaudio2.sys), Transport Audio Vendor Bulk + PC Companion Bridge, Native UAC2 usbaudio2.sys Kernel Deadlock, Vendor Bulk Audio Transport with PC Companion Bridge, Microsoft WinUSB User-Space Driver (winusb.sys) (+36 more)

### Community 6 - "Python Prototype Capture & CLI Engine Tests"
Cohesion: 0.08
Nodes (30): Sinus per kanal berfrekuensi beda, untuk dry-run & tes. Real-time pacing…, SineSource, DummyTransport, get_ram_usage_mb(), main(), Mock transport untuk mode --dry-run tanpa hardware., Engine, EngineStats (+22 more)

### Community 7 - "Python Prototype Device Discovery Tests"
Cohesion: 0.13
Nodes (25): FakeSerial, FakeUsb, foreign(), good(), parametrize, test_backend_exception_handled(), test_foreign_rejected(), test_handshake_exception_and_no_port() (+17 more)

### Community 8 - "Thread-Safe AppState Snapshots & Telemetry Store"
Cohesion: 0.05
Nodes (31): AppState, active_device_id, active_device_index, available_devices, capture_reinit_generation, devices_mutex, devices_revision, disk_flush_urgent (+23 more)

### Community 9 - "Hybrid ABR USB Budget Controller (VBV/EWMA/BBA/QPC)"
Cohesion: 0.08
Nodes (24): AdaptiveUsbBudgetController, active_shift_bits, down_cooldown_blocks, ewma_initialized, ewma_kbs, kMaxAutoShiftBits, kMinKbsForEmergency, kMinKbsForStepDown (+16 more)

### Community 10 - "RP2350 USB Descriptors, Control GPIO & LED"
Cohesion: 0.09
Nodes (17): cdc_line_coding_t, ht306_control_init(), ht306_control_set_status_led(), ht306_i2s_mute_and_stop(), ht306_enter_bootsel_safe(), HT306_MAIN_NOINLINE_RAM_FUNC(), ht306_sample_rate_label(), main() (+9 more)

### Community 11 - "Python Codec Parity & Rice Unit Tests"
Cohesion: 0.14
Nodes (28): _bit_length(), _build_crc_tables(), decode_subframe(), encode_block(), _encode_core(), encode_subframe(), ndarray, Encoder lossless subframe (FLAC order-4 modular + Rice adaptif) vektorisasi… (+20 more)

### Community 12 - "Python Prototype HTTP UI Server Handlers"
Cohesion: 0.13
Nodes (15): BridgeRequestHandler, Request handler untuk REST API dan penyajian web UI statis., Menambahkan header Cross-Origin Resource Sharing (CORS)., Mengirim payload JSON terenkode UTF-8 dengan header CORS., Mengirim response error berformat JSON., Menangani preflight request CORS., Routing request HTTP GET., GET /api/status: Status live (state, device, format, stats, config, ram_mb). (+7 more)

### Community 13 - "Bridge v3.0 Design Spec & Format Ladder"
Cohesion: 0.08
Nodes (28): ht306_pc_streamer CMake Target, LG HT306 Direct-I2S Audio Bridge Architecture (v3.0), Auto Format Manager & Degradation Ladder, Headless CLI Mode (bridge --cli), USB Connection State Machine, HT306_LosslessHeader_t 14-Byte Packet Protocol, Smart 32-bit Transport Optimization, Dual-Channel WinUSB Bulk + CDC ACM Protocol (+20 more)

### Community 14 - "Desktop AppSettings & Persistence Schema"
Cohesion: 0.13
Nodes (23): deque, Fn, mutex, AppSettings, active_custom_profile_id, active_profile, custom_dsp_profiles, custom_speaker_presets (+15 more)

### Community 15 - "WebView2 C++ Binding & RPC Filter"
Cohesion: 0.14
Nodes (26): function, noresult, api_filter(), dispatch(), eval(), navigate(), resolve(), run() (+18 more)

### Community 16 - "6-Ch Blackman Polyphase Resampler (RateResampler6Ch)"
Cohesion: 0.10
Nodes (21): RateResampler6Ch, buffer_, configured_, cutoff_, half_taps_, in_rate_, kChannels, kMaxTaps (+13 more)

### Community 17 - "StudioSurroundShaper (Butterworth Biquads & Haas Delay)"
Cohesion: 0.12
Nodes (18): Biquad, vector, StudioSurroundShaper, configured_, delay_pos_, delay_samples_, delay_sl_, delay_sr_ (+10 more)

### Community 18 - "WinUSB VID/PID Enumeration & Pipe Handling"
Cohesion: 0.15
Nodes (23): ContainsRp2350VidPid(), string, ULONGLONG, CheckHardwarePresence, Close, CloseSerial, CloseSerialLocked, FindComPort (+15 more)

### Community 19 - "Python Prototype USB Hardware Discovery"
Cohesion: 0.16
Nodes (17): _check_endpoint(), _check_strings(), _check_vidpid(), DeviceInfo, discover(), DiscoveryResult, matches_identity(), Protocol (+9 more)

### Community 20 - "Python Prototype PyUSB Backend & Endpoints"
Cohesion: 0.12
Nodes (13): EndpointInfo, InterfaceInfo, PyUsbBackend, Enumerasi via pyusb + libusb_package (impor malas)., Exception, Protocol, _PyUsbHandle, BulkTransport: kirim paket ke EP 0x03 OUT dengan antrean bounded + thread… (+5 more)

### Community 21 - "Multi-Format PCM Decoder & 6-Ch Channel Normalizer"
Cohesion: 0.15
Nodes (22): ChannelRoutingMode, AudioStreamFormat, channel_mask, channels, format, sample_rate, valid_bits, BytesPerSample() (+14 more)

### Community 22 - "Python Prototype CLI & AudioSource Pipeline"
Cohesion: 0.11
Nodes (13): AudioSource, list_loopback_devices(), Exception, ndarray, Protocol, Sumber audio: WASAPI loopback (nyata) dan sintetis (dry-run/tes). Kontrak…, Format Windows tidak didukung firmware (tidak pernah di-resample diam-diam)., Menangkap mix keluaran perangkat default via pyaudiowpatch (mode shared). (+5 more)

### Community 23 - "WebView2 Expected/Error Result Wrappers"
Cohesion: 0.14
Nodes (11): error_type, basic_result, m_error, m_value, basic_result<void, Error, Exception>, m_error, optional, m_data (+3 more)

### Community 24 - "Python Prototype Application Runner & Tray"
Cohesion: 0.16
Nodes (14): AppRunner, find_app_browser(), main(), parse_app_args(), Namespace, Aplikasi Desktop Utama LG HT306 Audio Bridge. Menyatukan Audio Engine (WASAPI…, Mencari browser yang mendukung flag --app untuk jendela mandiri tanpa address…, Unit test untuk Application Runner (Desktop Companion Entry Point). (+6 more)

### Community 25 - "Python End-to-End Lossless & PIO Bitstream Tests"
Cohesion: 0.20
Nodes (16): BitReader, BitWriter, compute_flac_prediction_24(), compute_flac_prediction_32(), crc8(), decode_lossless_subframe(), encode_lossless_subframe(), estimate_optimal_rice_k() (+8 more)

### Community 26 - "Project Documentation Index (EN & ID README/Docs)"
Cohesion: 0.13
Nodes (21): Doc 01: LG HT306 Hardware Architecture & Direct-I2S Mod Guide, Doc 01 (ID): Arsitektur Hardware LG HT306 & Panduan Injeksi I2S, Doc 02: Lossless 96 kHz Codec Specification, Doc 02 (ID): Spesifikasi Codec Real-Time Lossless 96 kHz, Doc 03: PIO0 4-Lane Synchronous I2S & Dual-Core Wait-Free DMA, Doc 03 (ID): Mesin PIO0 4-Lane I2S & Dual-Core Wait-Free DMA, Doc 04: Firmware Build, PC App Build, Flashing, Testing & JRiver Setup, Doc 04 (ID): Panduan Build Firmware, Aplikasi PC, Flashing & Setup JRiver (+13 more)

### Community 27 - "LG HT306 IC602 Pulsus PS9850 & Mainboard Schematic"
Cohesion: 0.13
Nodes (21): C621 & C622 (22 pF Crystal Load Capacitors), C903 (450V DC SMPS High-Voltage Capacitor), IC101: Audio MICOM (LC87F5M64A), IC602 Core 1.25V (Pin 21, 43, 57), IC602 Pin 50 (SDA), IC602 Pin 51 (SCL), IC602 Pin 53 (nRES), IC602 Pin 55 (XIN) (+13 more)

### Community 28 - "WebView2 Embedded Init/User Scripts & Win32 Shell"
Cohesion: 0.16
Nodes (18): add_init_script(), add_user_script(), create_init_script(), namespace, init(), is_ascii_control_char(), is_json_special_char(), json_escape() (+10 more)

### Community 29 - "Python Prototype UI Server Thread & Log Stream"
Cohesion: 0.12
Nodes (17): fixture, BridgeHTTPServer, create_ui_server(), get_process_ram_mb(), UI Server: REST API dan Static Web Server untuk HT306 Audio Bridge. Menggunakan…, Mengembalikan estimasi memori RSS proses dalam megabyte (MB)., Threading HTTP Server untuk UI HT306 Bridge. Menyimpan referensi ke instance…, Mengambil salinan daftar pesan log terkini secara thread-safe. (+9 more)

### Community 30 - "Audio DSP Settings & Experiment Bit-Depth State"
Cohesion: 0.10
Nodes (20): AudioDspSettings, bit_perfect_mode, downmix_attenuation_db, experiment_bit_depth, experiment_dither, experiment_mode, limiter_enabled, lip_sync_delay_ms (+12 more)

### Community 31 - "Frontend Settings, Diagnostics Log & ABR Telemetry UI"
Cohesion: 0.26
Nodes (18): buildLogRowEl(), copyLogsToClipboard(), escHtml(), exportLogsFile(), formatExportLines(), ingestLogs(), init(), levelColor() (+10 more)

### Community 32 - "AppState Lifecycle, Ring Log & Meter Decay"
Cohesion: 0.19
Nodes (17): AddLog, AppState::AppState(), ClearLogs, DecayMeters, DrainPendingDiskLogLines, FormatLogsForExport, GetAudioDspSettingsSnapshot, GetLiveVuSerialSnapshot (+9 more)

### Community 33 - "Python Prototype UI Server HTTP Tests"
Cohesion: 0.19
Nodes (17): _http_request(), Any, Unit test untuk ui_server (BridgeHTTPServer dan BridgeRequestHandler).…, Memverifikasi file statis index.html produksi yang disajikan oleh ui_server., Helper untuk melakukan HTTP request murni menggunakan urllib., test_cors_options_preflight(), test_get_logs_endpoint(), test_get_meters_endpoint() (+9 more)

### Community 34 - "Python Prototype BulkTransport Streamer"
Cohesion: 0.18
Nodes (5): BulkTransport, Dukungan kompatibilitas agar bisa diakses sebagai property maupun fungsi., Non-blocking. Return False bila ada paket lama yang di-drop atau transport…, State, TransportStats

### Community 35 - "Real-Time StreamTelemetry & Clock Drift Counters"
Cohesion: 0.12
Nodes (16): CapturePathMode, StreamTelemetry, asrc_drift_ppm, bit_depth, capture_path, channels, codec_compression_pct, i2s_underrun_count (+8 more)

### Community 36 - "LG HT306PD Physical PCB & Wiring Photography"
Cohesion: 0.17
Nodes (16): Black Electrical Tape Strain Relief, FFC/Ribbon Connectors (CN101, CN108 area), Embedded Hardware Interfacing and Control Mod, Extruded Aluminum Amplifier Heatsink, LG HT306 Main PCB (Size 323x157, 11.01.07), IC503 Surface-Mount Integrated Circuit, Soldered Fine Mod Wire Bundle, Black Mounting Spacer / Riser Block (+8 more)

### Community 37 - "Frontend 6x6 Routing Matrix & Time-Alignment UI"
Cohesion: 0.30
Nodes (14): calcDelaysMs(), drawRt(), emitSpeakerLayout(), init(), projRt(), refresh(), renderCustomPresets(), renderDistRows() (+6 more)

### Community 38 - "Live Dashboard Telemetry & 6-Ch Meter Snapshot"
Cohesion: 0.22
Nodes (15): Lossless PC Audio Topology (Taskbar LG HT306 5.1 -> COM4/USB Link -> RP2350 -> 5.1 Direct-I2S -> PS9850), Real-Time Monitoring: Bus Stream & Clock Sync (Waveform Plot, DMA 64/128 Blok, ASRC -1.4 ppm, Codec 41%, SIMD Biquad + Limiter, Time-alignment Off 0.0 ms), Quick Control Toolbar (Sample Rate 96/48 kHz, Profiles Direct Studio/Cinema 5.1/Gaming/Music/Flat/Custom, Debug Audio OFF), Dark Pro-Audio Telemetry Design System (Obsidian Surfaces, Crimson-Magenta Active Accent, Emerald Link Health, Gradient dBFS Meters, Tabular Numerals), 5.1 Direct-I2S Output Active Banner and Link KPIs (96.0 kHz, 24-bit, 716 KB/s), Trilingual UI Localization (Indonesian ID, English EN, Japanese 日本語), Frameless Dark Desktop App Shell Layout (Header Bar, Icon Rail, Stacked Workspace), Master Volume 32-Bit Float Precision Attenuator (0.0 dB Unity Gain 100%, -60 to +6 dB Slider, -18/-12/-6/0 dB Presets) (+7 more)

### Community 39 - "Dual-Mode 74LVC157 Multiplexer & MT1389 Isolation"
Cohesion: 0.16
Nodes (15): IC201: CS5346-CQZ (Stereo ADC), IC501: MT1389FE/MH (DVD SoC - Intact), IC602 Pin 4 (SBCK), 2x IC 74LVC157 (Alternative Dual-Mode 4-Ch Multiplexer), Pad B (R648 - BCK Injection Point), R202 & R203 (22 Ω - IC201 CS5346 Resistors), R547 (33 Ω - IC501 Side Intact), R550 (100 Ω - IC501 Side Intact) (+7 more)

### Community 40 - "Anti-Backpowering Option A (SN74LVC244A I_off Buffer)"
Cohesion: 0.20
Nodes (15): Star Ground / DGND Bersama, Rpd1 (47 kΩ Pull-down Resistor - BCK), Rs1 (33 Ω Series Resistor - BCK), U1 Pin 10 (GND), U1 Pin 13 (2A2 - Unused Input Tied to GND), U1 Pin 15 (2A3 - Unused Input Tied to GND), U1 Pin 17 (2A4 - Unused Input Tied to GND), U1 Pin 18 (1Y1) (+7 more)

### Community 41 - "WASAPI Stream Format Parser & Capture Client"
Cohesion: 0.16
Nodes (15): IAudioCaptureClient, IAudioClient, ParseWaveFormat, HRESULT, InitializeWasapiClient(), OpenedStream, capture, client (+7 more)

### Community 42 - "C++ Audio DSP, Topology & Codec Quantizer Unit Tests"
Cohesion: 0.24
Nodes (14): ApplyOutputTopology(), ComputeExperimentCodecShiftCode(), FloatToInt24Safe(), OutputTopology, main(), TestAppStateLogging(), TestBitDepthQuantizerAndCodecRoundTrip(), TestDecodeInterleavedFormats() (+6 more)

### Community 43 - "Diagnostics & Error Dictionary UI Mockup"
Cohesion: 0.15
Nodes (15): Error Code Dictionary & Benchmark Panel, Log Level Filter & Search Toolbar, Diagnostics Page Header & Export Actions, Incident Telemetry KPI Card, Lossless Packetizer KPI Card, RP2350 Hardware Link KPI Card, Transport Health KPI Card, Layout: Sidebar + 4-KPI Row + 2-Column Split Workspace (+7 more)

### Community 44 - "WebView2 Exception & Access Error Handling"
Cohesion: 0.21
Nodes (9): exception_ptr, bad_access, error_info, m_code, m_message, exception, m_cause, m_error (+1 more)

### Community 45 - "Audio Endpoint Snapshot & Selection API"
Cohesion: 0.22
Nodes (14): GetActiveDeviceSnapshot, GetAvailableDevicesSnapshot, GetRecentLogsSnapshot, SelectDeviceById, SetAvailableDevices, AudioEndpointInfo, id, is_default (+6 more)

### Community 46 - "Custom DSP Profile & Experiment Mode Config"
Cohesion: 0.14
Nodes (14): CustomDspProfile, experiment_bit_depth, experiment_dither, experiment_mode, id, limiter_enabled, lip_sync_delay_ms, mutes (+6 more)

### Community 47 - "Python Prototype Package & PyUSB Transport Backend"
Cohesion: 0.16
Nodes (9): HT306 Audio Bridge - PC companion untuk LG HT306 via RP2350-Zero., PyUsbTransportBackend, Backend pyusb nyata; mapping USBError/ENODEV -> UsbDisconnected., Tes hardware nyata. Hanya jalan dengan: pytest pc_streamer/tests_hw --hardware, Tes streaming hardware nyata ke RP2350-Zero. Jalankan dengan: pytest…, Menguji pengiriman stream audio sinus 96 kHz 24-bit nyata ke RP2350-Zero selama…, Menguji pengiriman stream audio sinus 96 kHz 32-bit Studio Master ke…, test_real_hardware_bulk_stream_24bit() (+1 more)

### Community 48 - "5.1 Acoustic Sweep & Channel Verification Mockup"
Cohesion: 0.22
Nodes (14): Acoustic Checklist & Wiring Mismatch Remediation Panel, 5.1 Acoustic Soundstage (ITU-R BS.775 Spatial Matrix), Active Execution Sequence Progress Bar (FL -> C -> FR -> SR -> SL -> LFE), Dark-Mode Semantic Color Coding (Crimson Active, Emerald Verified, Amber Anomaly), EBU R128 Reference Calibration & Safety Limiter (-12 dBFS), HT306 DSP Mode Card (Direct Pass-Through, Configure DSP), ITU-R BS.775 5.1 Listening Angle & Phase Coherence Standard, RP2350-Zero Direct-I2S & WinUSB Bulk Hardware Bridge (+6 more)

### Community 49 - "Profiles & Auto-Switch Rule Engine Mockup"
Cohesion: 0.25
Nodes (14): Active Profile Hero Banner (DSP Slot #01), Handoff & Ramp Parameters Panel, Left Navigation Sidebar & USB Bridge Footer, Persistence Engine Panel, Preset #02: Bit-Perfect Studio, Preset #03: Gaming / Low Latency, Preset Library 4-Card Grid, Preset #01: Movie / Cinematic (+6 more)

### Community 50 - "Settings, Buffer Latency & RP2350 Preferences Mockup"
Cohesion: 0.19
Nodes (14): HT306 Audio Bridge App Shell & Sidebar Navigation, Audio Engine & Buffer Latency Card (WASAPI Direct), Buffer Latency Profile Selector (Auto / Low Latency / Safe Mode), %APPDATA%\HT306Bridge\config.json Persistence Bar, Dark Studio Design System (2-Column Grid, Crimson Accent, Monospace Telemetry), Firmware & Hardware Bridge Card (RP2350-Zero), Global Hotkeys Card (4 Configured Shortcuts & Exclusive Fullscreen Mode), DSP Resampling Headroom & I2S Master Clock (24.576 MHz RP2350 SysPLL Sync) (+6 more)

### Community 51 - "RP2350 Hardware Connection & CDC Port Info"
Cohesion: 0.15
Nodes (13): GetHwInfoSnapshot, HardwareInfo, com_port, detected, dsp_locked, fw_version, last_heartbeat_text, mux_high (+5 more)

### Community 52 - "EmitProcessedFrames6Ch & Soft Limiter Pipeline"
Cohesion: 0.26
Nodes (12): ApplySoftLimiter, AudioCapture::AudioCapture(), EmitProcessedFrames6Ch, FlushUsbBatch, GenerateTestSample, IsRunning, PumpSweepIfActive, Start (+4 more)

### Community 53 - "Frontend 5.1 Acoustic Sweep & Signal Generator UI"
Cohesion: 0.35
Nodes (11): drawTst(), fireSingleSpeaker(), init(), projTst(), refresh(), renderTestPills(), sendExperiment(), sendSweep() (+3 more)

### Community 54 - "Hallmark v2.0.0 Swiss Console Design System & Assembler"
Cohesion: 0.17
Nodes (12): 3D LiDAR Point Cloud Speaker Test (tab_test.html), Single-File WebView2 UI Bundle (bundle_ui.py), Flexible 6x6 Routing & Auto Time-Alignment (tab_routing.html), Hallmark CSS Design Tokens & Telemetry Motion, Design System: HT306 Digital DDC (Hallmark v2.0.0), PC Desktop Companion Build (w64devkit/Ninja + bundle_ui + WebView2), RP2350 Firmware Build & BOOTSEL Flashing (ht306_rp2350_zero.uf2), Bridge Mode & Config Persistence (%APPDATA%\HT306Bridge\config.json) (+4 more)

### Community 55 - "HT306 Switched VCC33 Power Domain & Decoupling Schematic"
Cohesion: 0.17
Nodes (12): C146 (Elco 100 µF - VCC33 Solder Point), C_BYP (100nF / 50V X7R/C0G Decoupling Capacitor), IC102 (278R33 Voltage Regulator), IC102 Pin 1 (In: 3.7VA Standby), IC102 Pin 2 (Out: VCC33 3.28V ON), IC102 Pin 3 (DGND), IC102 Pin 4 (Ctl: V33_CTL via R124), IC602 VDD_IO (Pin 16, 24, 29, 32, 35, 40, 48) (+4 more)

### Community 56 - "WASAPI CaptureLoop & Throttled Diagnostic Logging"
Cohesion: 0.23
Nodes (11): IMMDevice, IMMDeviceEnumerator, CaptureLoop, LogThrottled, NormalizeChannelsTo6Ch, CheckCaptureEndpointGain(), LogLevel, string (+3 more)

### Community 57 - "Dynamic Win32 DLL Loader (webview.h)"
Cohesion: 0.30
Nodes (8): mod_handle_t, string, wstring, load_library(), narrow_string(), native_library, m_handle, widen_string()

### Community 58 - "Crosspoint Routing & Matrix Synthesizer Mockup"
Cohesion: 0.27
Nodes (12): Dark-Mode Desktop Audio Utility Layout (Sidebar + Telemetry/Mode Grid + Crosspoint Matrix + Action Footer), Matrix Presets, Save/Export JSON & 5.1 Audio Sweep Verification Footer, Mode & Synthesizer Engine Panel (Direct 1:1, 2.0->5.1 Upmix, 7.1->5.1 Downmix, Dual-Mono), Physical I2S Line Status & Pinout Panel (ADATA0-2 & 6.144 MHz Clock Gen), Routing & Channel Mapping Matrix Screen (LG HT306 Audio Bridge), RP2350-Zero Direct-I2S PIO SM0-2 Bus (GP2-GP6, 64fs Frame Sync Lock), Left Sidebar Navigation & WinUSB/COM4 Firmware Bridge Status (v1.3.0), 6x6 Physical Crosspoint Matrix (WASAPI Inputs to LG HT306 DAC 1-6 Outputs) (+4 more)

### Community 59 - "Any"
Cohesion: 0.20
Nodes (5): BaseHTTPRequestHandler, Any, Menambahkan pesan log ke buffer ring., Minimalisir log HTTP pada stdout; hanya tampilkan jika status code error (>=…, Tangani error logging dan catat ke log buffer server.

### Community 60 - "Hardware Mod Guide: MT1389 to PS9850 Injection"
Cohesion: 0.22
Nodes (11): 74LVC157 Dual-Mode DVD/USB Multiplexer, Manual Bench-Test Power Sequencing & Back-Powering Risk, IC501: MediaTek MT1389MH DVD SoC, IC602: Pulsus PS9850 8-Channel Digital PWM Processor, IC701/IC702: TI TAS5352 Class-D Power Stage (330W RMS), 5 SMD Series Damping Resistors (No Trace Cutting), Anti-Backpowering Protection Layer (Option A I_off Buffer vs Option B GP10 Hi-Z), LG HT306PD Mainboard EAX63554302 Schematic (R647/R648/R631-R633 & TP608-TP612) (+3 more)

### Community 61 - "webview_get_native_handle"
Cohesion: 0.29
Nodes (11): browser_controller(), get_native_handle(), webview_create(), webview_get_native_handle(), webview_get_window(), webview_version(), widget(), window() (+3 more)

### Community 62 - "Frontend Telemetry Engine & Sample-Rate UI Sync"
Cohesion: 0.45
Nodes (10): applySampleRateUi(), applyVuDomFrame(), ensureVuRows(), formatUptime(), initTelemetry(), measureDashLayout(), onTabShow(), renderRtmCanvas() (+2 more)

### Community 63 - "6-Channel Mixer & Lip-Sync Engine Mockup"
Cohesion: 0.27
Nodes (11): Mixer Action Toolbar, AV Lip-Sync Delay Engine Card, Channel Alignment Console (TAS5508 Core), DSP Engine Telemetry Footer, Master Output Level Card, DSP Multi-Channel Mixer Header & Mode Controls, 6-Channel Mixer UI Mockup (HT306 Audio Bridge), RP2350-Zero Direct-I2S & PIO Bridge (+3 more)

### Community 64 - "I2S ADATA0 (Pin 6 SSDIN0 / R631) Schematic Path"
Cohesion: 0.20
Nodes (10): IC602 Pin 6 (SSDIN0 FL/FR), Pad B (R631 - DATA0 Injection Point), R631 (100 Ω - Lifted / Diangkat), RP2350-Zero GP4 (ADATA0 FL/FR), Rpd3 (47 kΩ Pull-down Resistor - ADATA0), Rs3 (33 Ω Series Resistor - ADATA0), I2S ADATA0 Signal (FL/FR), Pad A (TP610 DATA0) (+2 more)

### Community 65 - "I2S ADATA1 (Pin 7 SSDIN1 / R632) Schematic Path"
Cohesion: 0.20
Nodes (10): IC602 Pin 7 (SSDIN1 SL/SR), Pad B (R632 - DATA1 Injection Point), R632 (100 Ω - Lifted / Diangkat), RP2350-Zero GP5 (ADATA1 SL/SR), Rpd4 (47 kΩ Pull-down Resistor - ADATA1), Rs4 (33 Ω Series Resistor - ADATA1), I2S ADATA1 Signal (SL/SR), Pad A (TP611 DATA1) (+2 more)

### Community 66 - "I2S ADATA2 (Pin 8 SSDIN2 / R633) Schematic Path"
Cohesion: 0.20
Nodes (10): IC602 Pin 8 (SSDIN2 C/LFE), Pad B (R633 - DATA2 Injection Point), R633 (100 Ω - Lifted / Diangkat), RP2350-Zero GP6 (ADATA2 C/LFE), Rpd5 (47 kΩ Pull-down Resistor - ADATA2), Rs5 (33 Ω Series Resistor - ADATA2), I2S ADATA2 Signal (C/LFE), Pad A (TP612 DATA2) (+2 more)

### Community 67 - "Main Dashboard UI Concept & Link Budget Mockup"
Cohesion: 0.24
Nodes (10): Hardware Link & Bridge Telemetry Banner, Link Budget & Buffer Panel, 6-Channel Live VU Meters Panel, HT306 Audio Bridge Main Dashboard UI Mockup, Bit-Perfect USB-to-I2S 5.1 Home Theater Audio Streaming Purpose, Left Sidebar Navigation & Firmware Summary, Stream & Format Engine Card, Top Window Title & Status Header (+2 more)

### Community 68 - "bind"
Cohesion: 0.31
Nodes (7): binding_t, bind(), binding_ctx_t, m_arg, m_callback, webview_bind(), sync_binding_t

### Community 69 - "RP2350-Zero Pinout, WS2812 LED & Clock Outputs"
Cohesion: 0.22
Nodes (9): IC602 Pin 9 (SSDIN3 - NC), GND (RP2350-Zero), RP2350-Zero GP16 (LED RGB WS2812), RP2350-Zero GP2 (BCK 6.144MHz), RP2350-Zero GP7 (ADATA3 - NC), RP2350-Zero GP9 (IR 3.7VA - NC), Waveshare RP2350-Zero (Arm Cortex-M33 @ 150 MHz), I2S BCK Signal (6.144 MHz) (+1 more)

### Community 70 - "LogEntry"
Cohesion: 0.22
Nodes (9): LogLevel, LogEntry, full_timestamp, level, message, repeat_count, seq, subsystem (+1 more)

### Community 71 - "Frontend 6-Channel Mixer & Master Attenuator UI"
Cohesion: 0.56
Nodes (8): init(), refresh(), renderMixerStrips(), setLipSyncMs(), setMasterDb(), syncLimiterAndDelayUI(), syncMasterUI(), syncMixerStripsUI()

### Community 72 - "Frontend Profiles, Studio Surround & Mode Controls UI"
Cohesion: 0.47
Nodes (8): escHtml(), init(), markDirty(), refresh(), renderProfileCards(), selectBuiltin(), syncDirectLockUI(), syncProfileIndicators()

### Community 73 - "PIO0 4-Lane I2S Engine, DMA Ping-Pong & Hysteretic PLL Docs"
Cohesion: 0.25
Nodes (8): 4-Lane Nibble Bit-Interleaver (ht306_interleave_4lanes_to_pio_words), Schmitt-Trigger Hysteretic PLL & Closed-Loop Micro-ASRC, PIO0_SM0 4-Lane Synchronous I2S (i2s_multi.pio), Wait-Free Monotonic SPSC Queues & Chained Ping-Pong DMA, CDC ACM Serial Diagnostic & Heartbeat Monitor (COM4), RateResampler6Ch (Blackman Windowed-Sinc & Auto-Clamp <= 96 kHz), RP2350-Zero WS2812 RGB LED Telemetry (GP16), Prior Art: tierneytim/Pico-USB-audio

### Community 74 - "I2S LRCK (Pin 5 SLRCK / R647) Schematic Path"
Cohesion: 0.25
Nodes (8): IC602 Pin 5 (SLRCK), Pad B (R647 - LRCK Injection Point), RP2350-Zero GP3 (LRCK 48/96k), Rpd2 (47 kΩ Pull-down Resistor - LRCK), Rs2 (33 Ω Series Resistor - LRCK), I2S LRCK Signal (48/96 kHz), U1 Pin 16 (1Y2), U1 Pin 4 (1A2)

### Community 75 - "Single-File HTML/CSS/JS Bundler (bundle_ui.py)"
Cohesion: 0.36
Nodes (7): Path, bundle_ui(), main(), Bundle UI - Assembler for PC Streamer HTML/JS Interface Combines shell…, Verifies that all 6 views, CSS, scripts, and offline readiness pass validation, Bundles shell + styles + 6 views + scripts into single output HTML file, verify_ui()

### Community 76 - "Frontend 3D LiDAR Point-Cloud Soundstage Canvas"
Cohesion: 0.36
Nodes (5): createStaticCloud(), getPal(), hash2(), pushDynDot(), renderCloud()

### Community 77 - "Lossless 96 kHz Codec Specification Docs"
Cohesion: 0.29
Nodes (7): Adaptive Linear Predictor (Order-4/1/2/0) & Wasted-Bits Removal, ZigZag Mapping & Escaped Golomb-Rice Coding (CLZ), HT306_LosslessHeader_t (14-Byte Stateless Packet & CRC-8), Unified Safe USB 1.1 TT Bandwidth Guard (<= 680 KiB/s), Automated Test & Verification Suites (DSP, Codec C, UI Bundle, E2E Python), Prior Art: xiph/flac, Prior Art: dbry/WavPack

### Community 78 - "JRiver & PC Audio Bridge Architecture Docs"
Cohesion: 0.33
Nodes (7): JRiver DSP Studio 5.1 & VB-Cable 96 kHz Configuration, WASAPI Event-Driven Capture Engine (3-10 ms), User-Space WinUSB Async Bulk Transport (VID 0x2E8A, PID 0x4306), AudioPolicyManager (COM IPolicyConfig & Endpoint Auto-Switch), Dual-Endpoint VB-Cable Tunnel (eRender vs eCapture), Microsoft OS 2.0 Descriptors (Driverless WinUSB Binding), VB-Cable Virtual Soundcard (LG HT306 Home Theater)

### Community 79 - "AudioEndpointHelper Windows Device Enumeration"
Cohesion: 0.38
Nodes (5): AudioEndpointHelper, EnumerateDevices, string, wstring, WideToUtf8()

### Community 80 - "ResolvedRate"
Cohesion: 0.29
Nodes (7): SampleRateMode, ResolvedRate, clamped_from_high, resampled, target_rate, valid_input, ResolveTargetSampleRate()

### Community 81 - "Frontend Bilingual Localization (EN/ID i18n.js)"
Cohesion: 0.38
Nodes (3): applyTranslations(), setLang(), tr()

### Community 82 - "user_script"
Cohesion: 0.47
Nodes (5): impl, user_script, m_code, m_impl, unique_ptr

### Community 83 - "UsbTransport Sleep/Resume & Async Cancellation"
Cohesion: 0.53
Nodes (6): CancelAndDrainAsyncTxLocked, CloseWinUsbHandlesLocked, HandleSystemResume, ResetTransportState, TriggerCheck, WritePacket

### Community 84 - "get"
Cohesion: 0.33
Nodes (4): get(), library_symbol, m_name, Symbol

### Community 85 - "ChannelMeters"
Cohesion: 0.40
Nodes (5): GetMetersSnapshot, ChannelMeters, clipped, peak_db, peak_hold_db

### Community 86 - "FlattenAndUppercaseHwid"
Cohesion: 0.40
Nodes (5): DWORD, LPVOID, FlattenAndUppercaseHwid(), SafeToUpper(), WorkerThreadProc

### Community 87 - "CaptureThreadProc"
Cohesion: 0.50
Nodes (4): CaptureThreadProc, WaitStopMs, DWORD, LPVOID

### Community 88 - "Frontend Application Boot & 6-Tab Navigation"
Cohesion: 0.83
Nodes (3): boot(), refreshAll(), switchTab()

### Community 90 - "Python Codec Protocol & CRC-8 Contract"
Cohesion: 0.50
Nodes (3): crc8(), Kontrak protokol bersama PC <-> RP2350. Cermin dari…, CRC-8 poly 0x07, init 0x00 (sama dengan ht306_crc8).

### Community 91 - "ToDspMode"
Cohesion: 0.67
Nodes (3): SampleRateMode, SampleRatePreference, ToDspMode()

## Knowledge Gaps
- **398 isolated node(s):** `id`, `name`, `is_default`, `peak_db`, `peak_hold_db` (+393 more)
  These have ≤1 connection - possible missing edges or undocumented components.
- **8 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `start_ui_server_thread()` connect `Python Prototype UI Server Thread & Log Stream` to `Python Prototype Application Runner & Tray`, `Any`, `Single-File HTML/CSS/JS Bundler (bundle_ui.py)`, `Python Prototype UI Server HTTP Tests`?**
  _High betweenness centrality (0.188) - this node is a cross-community bridge._
- **Why does `AudioCapture` connect `WASAPI Real-Time AudioCapture & Micro-ASRC Pipeline` to `Async WinUSB 8-Slot Transport & QPC Stall Guard`, `Thread-Safe AppState Snapshots & Telemetry Store`, `WASAPI Stream Format Parser & Capture Client`, `Hybrid ABR USB Budget Controller (VBV/EWMA/BBA/QPC)`, `Desktop AppSettings & Persistence Schema`, `6-Ch Blackman Polyphase Resampler (RateResampler6Ch)`, `StudioSurroundShaper (Butterworth Biquads & Haas Delay)`, `EmitProcessedFrames6Ch & Soft Limiter Pipeline`, `CaptureThreadProc`, `WASAPI CaptureLoop & Throttled Diagnostic Logging`?**
  _High betweenness centrality (0.077) - this node is a cross-community bridge._
- **Why does `AppState` connect `Thread-Safe AppState Snapshots & Telemetry Store` to `AppState Lifecycle, Ring Log & Meter Decay`, `Windows AudioPolicyManager & VB-Cable Endpoint Control`, `Real-Time StreamTelemetry & Clock Drift Counters`, `WASAPI Real-Time AudioCapture & Micro-ASRC Pipeline`, `Async WinUSB 8-Slot Transport & QPC Stall Guard`, `LogEntry`, `Audio Endpoint Snapshot & Selection API`, `Desktop AppSettings & Persistence Schema`, `AudioEndpointHelper Windows Device Enumeration`, `WinUSB VID/PID Enumeration & Pipe Handling`, `RP2350 Hardware Connection & CDC Port Info`, `EmitProcessedFrames6Ch & Soft Limiter Pipeline`, `ChannelMeters`, `WASAPI CaptureLoop & Throttled Diagnostic Logging`?**
  _High betweenness centrality (0.071) - this node is a cross-community bridge._
- **What connects `id`, `name`, `is_default` to the rest of the system?**
  _398 weakly-connected nodes found - possible documentation gaps or missing edges._
- **Should `Firmware Lossless Codec & I2S Engine Unit Tests` be split into smaller, more focused modules?**
  _Cohesion score 0.0647887323943662 - nodes in this community are weakly interconnected._
- **Should `Desktop Host WebView2 Window & Policy Worker` be split into smaller, more focused modules?**
  _Cohesion score 0.09740259740259741 - nodes in this community are weakly interconnected._
- **Should `Windows AudioPolicyManager & VB-Cable Endpoint Control` be split into smaller, more focused modules?**
  _Cohesion score 0.07896575821104122 - nodes in this community are weakly interconnected._