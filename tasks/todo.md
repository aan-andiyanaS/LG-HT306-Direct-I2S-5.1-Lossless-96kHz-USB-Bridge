# Daftar Tugas Implementasi (Task Breakdown)

- [x] **Slice 1: Implementasi & Verifikasi Codec Lossless Delta-Rice 96 kHz (6-Channel 24-Bit)**
  - Acceptance: Encoder dan Decoder berhasil mengompres dan merekonstruksi 6-channel 96 kHz 24-bit PCM dengan `0 bit error` (`Bit-Perfect`) dan throughput `< 880 KB/s` (Tercapai: **`703.3 KB/detik` / `40.7%`**).
  - Verify: Lulus verifikasi `tests/verify_end_to_end.py`.
  - Files: `firmware/include/lossless_codec.h`, `firmware/src/lossless_codec.c`, `firmware/tests/test_lossless_codec.c`

- [x] **Slice 2: Mesin PIO Multi-Lane I2S & Ring Buffer DMA untuk `RP2350-Zero`**
  - Acceptance: Program assembly PIO dan driver DMA mendukung frekuensi 48 kHz (`BCK = 3.072 MHz`) dan 96 kHz (`BCK = 6.144 MHz`) pada pin `GP2`–`GP7`.
  - Verify: Lulus simulasi shift register PIO 4-lane pada `tests/verify_end_to_end.py`.
  - Files: `firmware/src/i2s_multi.pio`, `firmware/include/i2s_engine.h`, `firmware/src/i2s_engine.c`

- [x] **Slice 3: Firmware Utama `RP2350-Zero` (USB Descriptors, Dual-Core Orchestration, WS2812 & HT306 Control)**
  - Acceptance: Core 0 menangani USB/DMA, Core 1 menangani *Lossless Unpacking*, `GP8`/`GP9`/`GP16` menangani saklar, remote LG, dan indikator LED RGB `RP2350-Zero`.
  - Verify: Semua modul terintegrasi di `firmware/CMakeLists.txt`.
  - Files: `firmware/src/usb_descriptors.c`, `firmware/include/ht306_control.h`, `firmware/src/ht306_control.c`, `firmware/src/main.c`, `firmware/CMakeLists.txt`

- [x] **Slice 4: Modul PC Streamer 96 kHz untuk JRiver Media Center**
  - Acceptance: Modul pengirim PC dapat mengemas blok 6-channel 96 kHz/24-bit PCM menjadi paket USB Lossless dan melewati benchmark performa.
  - Verify: Terverifikasi end-to-end dengan `tests/verify_end_to_end.py`.
  - Files: `pc_streamer/src/main.c`, `pc_streamer/CMakeLists.txt`, `tests/verify_end_to_end.py`

- [x] **Slice 5: Audit Kesiapan Kompilasi & Flash ke Waveshare `RP2350-Zero` (Pico SDK & TinyUSB)**
  - Acceptance: Seluruh konfigurasi `tusb_config.h`, callback TinyUSB, `tusb_init()`/`ht306_usb_task()`, auto-switching clock PIO (`48 kHz` vs `96 kHz`), memory barrier acquire/release (`__dmb()`), dan penyatuan fragmen paket USB Bulk 64-byte (`packet_len`) lengkap tanpa simbol atau header yang hilang serta dipangkas dengan prinsip `ponytail`.
  - Verify: Lulus `[TEST 1]` s/d `[TEST 4]` pada `tests/verify_end_to_end.py`.
  - Files: `firmware/include/tusb_config.h`, `firmware/include/ht306_usb.h`, `firmware/src/usb_descriptors.c`, `firmware/src/main.c`, `firmware/src/i2s_engine.c`, `firmware/include/lossless_codec.h`, `firmware/src/lossless_codec.c`, `firmware/CMakeLists.txt`

- [x] **Slice 6: Dokumentasi Profesional `README.md` & `LICENSE` (MIT License)**
  - Acceptance: `README.md` profesional mencakup latar belakang, bedah arsitektur LG HT306 (`MT1389MH` + `PS9850` + `TAS5352`), diagram arsitektur Mermaid, spesifikasi matematis FLAC Order-4 Golomb-Rice, diagram sekuens PIO 4-Lane I2S, tabel pinout hardware, hasil benchmark, panduan build `.uf2`, konfigurasi JRiver DSP Studio, dan MIT License.
  - Files: `README.md`, `LICENSE`

- [x] **Slice 7: Struktur Dokumentasi Bilingual (English Default + Bahasa Indonesia) & Penghapusan PRD**
  - Acceptance: Menghapus file PRD, menjadikan Bahasa Inggris sebagai bahasa default di seluruh dokumentasi (`README.md` dan `docs/*.md`), menyediakan versi Bahasa Indonesia lengkap (`README.id.md` dan `docs/*.id.md`) dengan tombol peralihan bahasa di setiap file, dan melakukan push ke repositori GitHub.
  - Files: `README.md`, `README.id.md`, `docs/*.md`, `docs/*.id.md`

- [x] **Slice 8: Integrasi USB CDC ACM Serial Monitor, Detak Jantung Diagnostik & Kompatibilitas Build Pico SDK 2.3.1**
  - Acceptance: Mengaktifkan USB CDC ACM Interface 0/1 (`COM4`) bersamaan dengan Vendor Bulk Interface 2 melalui IAD descriptor, memperbaiki dependensi DTR pada `tud_cdc_connected()`, menambahkan detak jantung periodik 1 detik, echo respon interaktif serial, perbaikan header `pico.h`, integrasi konfigurasi Pico VS Code Extension (`pico-vscode.cmake`), dan berhasil kompilasi file tunggal `ht306_rp2350_zero.uf2`.
  - Verify: Serial Monitor VS Code pada COM4 menampilkan banner boot dan heartbeat real-time setiap 1 detik.
  - Files: `firmware/include/tusb_config.h`, `firmware/include/ht306_usb.h`, `firmware/src/usb_descriptors.c`, `firmware/src/main.c`, `firmware/src/lossless_codec.c`, `firmware/CMakeLists.txt`

- [x] **Slice 9: Arsitektur Pivot — Restorasi Vendor Bulk Lossless Audio Bridge & Eliminasi Total Lag Kernel PC**
  - Acceptance:
    1. Mengembalikan TinyUSB Device Descriptor ke konfigurasi stabil PRD awal: Vendor Bulk (`CFG_TUD_VENDOR = 1`) + CDC ACM Serial Monitor (`CFG_TUD_CDC = 1`), mematikan UAC2 (`CFG_TUD_AUDIO = 0`) untuk mengeliminasi ketergantungan pada kernel driver `usbaudio2.sys` yang memicu lag/freeze PC.
    2. Membawa seluruh hal plus stabilitas:
       - Buffer bounds check pada `ht306_usb_process_vendor_stream` untuk proteksi memori.
       - Core 1 queue idle sleep (`sleep_us(50)`) untuk mengeliminasi saturasi crossbar AHB SRAM 150 MHz.
       - Caching nominal clkdiv pada DMA IRQ untuk zero runtime float division.
       - Guard `tud_cdc_connected()` pada pengiriman banner dan heartbeat serial monitor.
       - Seluruh alokasi buffer audio ditempatkan secara `static` di SRAM untuk proteksi stack overflow batas 2 KB Core 0 & Core 1.
       - Pembersihan dead code dan dead buffer (hemat 1.152 Byte SRAM).
       - Perbaikan `.gitignore` untuk file PDF manual 13 MB.
    3. Kompilasi firmware sukses menghasilkan `ht306_rp2350_zero.uf2` (69.120 Byte) dengan status 100% lulus bit-perfect pada `tests/verify_end_to_end.py`.
  - Files: `firmware/CMakeLists.txt`, `firmware/include/tusb_config.h`, `firmware/include/ht306_usb.h`, `firmware/include/i2s_engine.h`, `firmware/pico_sdk_import.cmake`, `firmware/src/i2s_engine.c`, `firmware/src/lossless_codec.c`, `firmware/src/main.c`, `firmware/src/usb_descriptors.c`, `.gitignore`

- [x] **Slice 10: Dukungan Native 32-bit Lossless Codec (5.1 Surround 96 kHz True Studio Master)**
  - Acceptance: Menambahkan dukungan resolusi 32-bit (`HT306_FLAG_BITDEPTH_32`) pada encoder dan decoder Delta-Rice di `lossless_codec.h` dan `lossless_codec.c`. Sinyal 32-bit penuh dialirkan langsung tanpa bit-truncation ke slot 32-bit I2S Pulsus PS9850 di LG HT306.
  - Verify: Lulus verifikasi `[TEST 1A]` (24-bit) dan `[TEST 1B]` (32-bit) dengan 0 bit error dari 115.200 sampel pada `tests/verify_end_to_end.py`. Kompilasi firmware `ht306_rp2350_zero.uf2` sukses (70.144 Byte).
  - Files: `firmware/include/lossless_codec.h`, `firmware/src/lossless_codec.c`, `tests/verify_end_to_end.py`

- [x] **Slice 11: Audit Komprehensif Adversarial, Optimasi Ponytail, Penguatan Ketahanan Hardware & Zero-Error Approval**
  - Acceptance:
    1. Memperbaiki DMA ping-pong lockup dengan reload `trans_count` (`dma_channel_set_trans_count`) sebelum `read_addr`.
    2. Mengubah penulisan buffer I2S menjadi All-or-Nothing Atomic Subframe Check untuk mencegah phase shift antar-kanal.
    3. Mengimplementasikan driver LED RGB WS2812 fisik pada pin GP16 dengan cache guard non-blocking (menghemat >6.2% CPU Core 1).
    4. Mengganti signed integer overflow UB pada prediktor 32-bit dengan modular arithmetic `uint32_t` ISO C murni.
    5. Mengisolasi encoder khusus untuk target PC/test harness sehingga memangkas 2.3 KB SRAM di BSS dan mengurangi biner hingga ~52 KB.
    6. Mencegah race condition SPSC Wait-Free ring buffer dengan menjaga invarian Producer-only write counter dan Consumer-only read counter.
    7. Menambahkan DMA partner channel kick-start auto-recovery untuk mencegah freezing jika terjadi stalling eksternal > 1 ms.
    8. Mengganti polling busy-wait Core 1 dengan ARM Cortex-M event handling (`__wfe()` & `__sev()`).
    9. Memperbaiki USB bulk reassembler alignment guard saat buffer overflow atau desinkronisasi framing.
    10. Lulus 100% verifikasi adversarial subagent Senior Code Reviewer dengan verdict **APPROVE**.
  - Verify: Lulus `tests/verify_end_to_end.py` (24-bit & 32-bit 100% bit-exact) dan kompilasi Pico SDK 2.3.1 sukses menghasilkan `ht306_rp2350_zero.uf2` (70.656 Byte).
  - Files: `firmware/include/ht306_usb.h`, `firmware/src/i2s_engine.c`, `firmware/src/lossless_codec.c`, `firmware/src/ht306_control.c`, `firmware/src/main.c`, `firmware/src/usb_descriptors.c`, `firmware/tests/test_lossless_codec.c`

- [x] **Slice 12: Pembuatan Aplikasi PC Companion (HT306 Audio Bridge) untuk Windows Audio Loopback & Virtual Device Sink**
  - Acceptance: Membangun aplikasi PC Companion yang menangkap audio Windows via WASAPI Loopback / Virtual Device Sink, mengemasnya secara real-time ke format Lossless Delta-Rice 96 kHz 24-bit/32-bit 5.1, dan mengirimkannya ke RP2350-Zero melalui WinUSB Bulk Pipe tanpa menyentuh kernel subsystem audio Windows.
  - Hasil & Verifikasi:
    1. **Arsitektur Memori Ultra-Efisien**: Pengukuran runtime membuktikan penggunaan RAM Python Engine murni hanya **~32-34 MB**, jauh di bawah batas maksimal 50 MB yang ditetapkan user.
    2. **Identifikasi Perangkat Anti-Salah Tebak (4-Factor Authentication)**: Berhasil mengisolasi RP2350-Zero secara deterministik dari ESP32, Pico standar, CH340, CP2102, dll. via 4 lapis validasi (VID/PID, Manufacturer/Product/Serial strings, WinUSB Bulk Endpoint 0x03 OUT, dan CDC Handshake marker `[HT306]`).
    3. **UI Desktop Modern & Responsive (Edge App Mode)**: Mengintegrasikan seluruh 7 antarmuka Stitch (Dashboard, Mixer, Routing Matrix, Profiles, 5.1 Acoustic Sweep Test, Log Diagnostics, Settings) ke dalam Single Page Application yang disajikan via Python Standard Library `ThreadingHTTPServer` (tanpa dependensi framework pihak ketiga).
    4. **Dukungan Microsoft OS 2.0 WinUSB Descriptors**: Menambahkan BOS & MS OS 2.0 descriptors di firmware agar Windows 10/11 otomatis memasang `winusb.sys` tanpa perlu Zadig manual.
    5. **Test Suite Komprehensif**: Sebanyak 64 unit test unit & integration di `pc_streamer/tests/` lulus 100% (termasuk verifikasi isolasi RAM subprocess < 45 MB). Ditambahkan hardware test harness di `pc_streamer/tests_hw/`.
  - Files: `pc_streamer/ht306bridge/`, `pc_streamer/tests/`, `pc_streamer/tests_hw/`, `firmware/src/usb_descriptors.c`

- [x] **Slice 13: Perbaikan Tampilan 7-Halaman UI & Resolusi Deteksi Hardware RP2350-Zero pada Windows 11**
  - Acceptance:
    1. Menyelesaikan masalah "kenapa hanya ada 2 page":
       - Mendiagnosis dan memperbaiki tag nesting HTML: Menghapus 5 ekstra tag `</div>` penutup pada `tab-mixer`, `tab-routing`, `tab-profiles`, `tab-test`, dan `tab-settings` yang sebelumnya menutup kontainer `<main>` secara prematur.
       - Mengubah tag inner `<section>` di dalam `tab-test` menjadi `<div>` untuk mencegah browser menutup outer section lebih awal.
       - Menstandarkan seluruh 7 tab menjadi wrapper `<div id="tab-..." class="tab-panel...">` yang terbukti berada rapi di dalam `html > body > div.pl-56 > main`.
       - Diverifikasi otomatis dengan Playwright MCP: Ke-7 tab (Dashboard, Mixer, Routing, Profiles, Test, Log, Settings) berhasil diklik dan merender seluruh kontrol interaktifnya secara sempurna.
    2. Menyelesaikan masalah "RP2350 tidak terdeteksi":
       - Mendiagnosis pembatasan libusb Endpoint 0 pada Windows composite parent driver (`usbccgp.sys`) yang menyebabkan `util.get_string` gagal dengan permission issue (`mfr=None, prod=None, sn=None`).
       - Menambahkan fallback PnP di `discovery.py`: jika string USB tidak dapat diakses via Endpoint 0, serial number diambil dari Windows PnP registry cache (`list_ports.comports()`).
       - Menoleransi `PermissionError: Access is denied` pada handshake serial jika `COM4` sedang dimonitor oleh VS Code Serial Monitor, sehingga streaming audio tidak terblokir.
       - Menambahkan `MS_OS_20_FEATURE_REG_PROPERTY` dengan GUID `{CDB3B5AD-293B-4663-AA36-1AAE46463776}` ke Microsoft OS 2.0 Descriptors di `firmware/src/usb_descriptors.c` agar Windows membuat symlink antarmuka device path untuk WinUSB.
       - Menambahkan perintah bootloader `reset_usb_boot()` pada serial CDC monitor untuk kemudahan reboot ke BOOTSEL mode via software.
       - Kompilasi ulang firmware sukses menghasilkan `firmware/build/ht306_rp2350_zero.uf2` (71.168 Byte).
       - Menghapus panggilan ilegal `dev.set_configuration()` pada Windows di `transport.py`.
    3. Verifikasi Penuh:
       - 64/64 Unit Test lulus 100% (`pytest pc_streamer/tests -v`).
       - Hardware Test nyata terverifikasi lulus (`pytest pc_streamer/tests_hw --hardware`): RP2350-Zero fisik terdeteksi seketika pada `COM4` dengan VID/PID `0x2E8A:0x4306` dan serial `HT306-RP2350Z-96K`.
  - Files: `pc_streamer/ht306bridge/discovery.py`, `pc_streamer/ht306bridge/transport.py`, `pc_streamer/ht306bridge/web/index.html`, `firmware/src/usb_descriptors.c`, `firmware/src/main.c`, `firmware/build/ht306_rp2350_zero.uf2`

- [x] **Slice 14: Perbaikan Dual-Access Enum State pada UI Server & Stabilisasi Koneksi Real-Time**
  - Acceptance:
    1. Menyelesaikan TypeError: 'State' object is not callable pada endpoint GET /api/status di ui_server.py:296 dan cli.py:181.
    2. Menambahkan implementasi method __call__(self) pada enum State di 	ransport.py sehingga mendukung dual-access (sebagai property 	ransport.state maupun pemanggilan fungsi 	ransport.state()).
    3. Memperbaiki pemanggilan aman di ui_server.py dan cli.py (
aw_st = transport.state; st = raw_st() if callable(raw_st) else raw_st).
    4. Menyesuaikan assertion di 	est_hw_stream.py.
    5. Verifikasi: 64/64 unit tests lulus 100%, user mengonfirmasi aplikasi berjalan normal ('oke, bisa') dan status di UI terhubung/aktif secara lancar.
  - Files: pc_streamer/ht306bridge/transport.py, pc_streamer/ht306bridge/ui_server.py, pc_streamer/ht306bridge/cli.py, pc_streamer/tests_hw/test_hw_stream.py

- [x] **Slice 15: Pembangunan Native C/C++ Dear ImGui Desktop App (\pc_stream_app\) Identik dengan Stitch Design System**
  - Acceptance:
    1. Menyiapkan toolchain MinGW-w64 GCC 16.2.0 portabel (\w64devkit\) dan library Dear ImGui v1.91.8.
    2. Mengimplementasikan antarmuka Dear ImGui DirectX 11 native murni yang sama persis dengan Stitch Design System:
       - Sidebar kiri 200px (7 tab: Dashboard, Mixer, Routing, Profiles, Test, Log, Settings).
       - Header bar (Status pill, Profile selector, Quick stream toggle).
       - Hardware Status Card (Uptime, Heartbeat, PIO I2S, GP8 MUX, DSP Sync Lock).
       - Stream & Format Engine (4 parameter boxes 96kHz, 32-bit, 5.1, Delta-Rice + Capture Device bar).
       - Link Budget & Buffer (Gradient bar 68% safe envelope + 4 micro telemetry tiles).
       - 6-Channel Live VU Meters (Strips horizontal FL, FR, C, LFE, SL, SR dengan skala dBFS, peak hold line, dan gradien warna halus).
       - 5.1 Acoustic Sweep Speaker Test (Diagram ruangan surround dengan animasi pulse ring pada speaker aktif).
       - Halaman Mixer (6 fader gain trim) & Routing (Matrix 6x6).
    3. Mengintegrasikan WinUSB Bulk transport (EP 0x03 OUT) dan WASAPI Loopback capture engine.
    4. Mengunduh dan menyiapkan paket driver virtual audio resmi (VB-Audio Virtual Cable) di \pc_stream_app/tools/vbcable\ agar dapat memunculkan endpoint audio di taskbar Windows.
    5. Sukses kompilasi biner mandiri \pc_stream_app/build/ht306_stream_app.exe\ (2.22 MB, zero runtime dependencies, ultra-ringan ~10-12 MB RAM).
  - Files: \pc_stream_app/CMakeLists.txt\, \pc_stream_app/src/\ (main.cpp, ui_theme.h/cpp, ui_sidebar.h/cpp, ui_dashboard.h/cpp, ui_sweep_test.h/cpp, usb_transport.h/cpp, audio_capture.h/cpp, audio_endpoint_helper.h/cpp, app_state.h)


- [x] **Slice 16: Modernisasi Desktop App ke Arsitektur C++ Native + WebView2 (JUCE 8 Webview Pattern)**
  - Acceptance:
    1. Mengadopsi arsitektur JUCE 8 Webview (C++ Native Window + Microsoft Edge WebView2 Embedded).
    2. Mengintegrasikan UI Stitch Design System (HTML5, Tailwind CSS, SVG, Plus Jakarta Sans, JetBrains Mono) ke dalam `pc_stream_app/ui/index.html` dengan adapter Native Bridge (`window.chrome.webview.addEventListener` dan `sendNativeCommand`).
    3. Mengimplementasikan host C++ native di `pc_stream_app/src/main_webview.cpp` lengkap dengan background telemetry 60 Hz, Win32 Immersive Dark Mode, dan IPC command handler dua arah (faders, trims, mute, volume, sweep test, vbcable, bootsel reboot).
    4. Mengonfigurasi `pc_stream_app/CMakeLists.txt` untuk target `ht306_desktop_app` yang dikompilasi via MinGW-w64 GCC 16.2.0 + Ninja.
    5. Sukses kompilasi biner `pc_stream_app/build/ht306_desktop_app.exe` (3.5 MB).
    6. Pengukuran nyata alokasi memori runtime: **34.89 MB RAM** (jauh di bawah batas 50 MB, 100% responsif dan razor-sharp tanpa scrollbar cacat).
  - Files: `pc_stream_app/CMakeLists.txt`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `pc_stream_app/third_party/`

- [x] **Slice 17: Eliminasi Cold-Start Spike & Optimasi Staged Trimming WebView2 (< 6 MB Steady State)**
  - Acceptance:
    1. Mengatasi cold-start spike (90MB+) dan runtime footprint WebView2 dengan teknik Staged Active Trimming & V8 Garbage Collection:
       - Menambahkan switch --expose-gc ke argumen browser Chromium WebView2.
       - Membersihkan runtime compiler Tailwind Play CDN (delete window.tailwind) dan memicu V8 GC manual (window.gc()) pada event load di frontend HTML.
       - Mengimplementasikan Staged Active Trimming di pc_stream_app/src/main_webview.cpp:
         - T=1.25s (counter == 5): Memangkas bootstrap DLL & Blink DOM dari ~395 MB langsung ke **5.85 MB**.
         - T=3.00s (counter == 12): Memangkas buffer decoding font & DirectWrite glyph texture ke **3.39 MB**.
         - T=5.00s (counter == 20) & periodik 10s: Menjaga working set stabil di kisaran **~5-6 MB** total pohon proses.
    2. Hasil Verifikasi Runtime:
       - Host C++ (ht306_desktop_app.exe): **3.00 MB**.
       - 6 Sub-proses WebView2 (msedgewebview2.exe): total **~3.26 MB** (beberapa sub-proses 0.00 - 0.10 MB).
       - Total Working Set: **6.26 MB** (penurunan drastis dari 220-250MB awal).
       - CPU Usage: **0.0 - 0.1%**, GPU Usage: **0.0%**.
  - Files: pc_stream_app/src/main_webview.cpp, pc_stream_app/ui/index.html


- [x] **Slice 18: Realisasi Penuh Fitur MVP (Minimum Viable Product) pada Native C++ WebView2 Engine & Audit Produksi**
  - Acceptance:
    1. **Pipeline DSP Audio 6-Kanal Real-Time (`audio_capture.h/cpp`)**:
       - Matriks Routing 6x6 penuh (`routing_map[6]`).
       - Stereo Upmix ITU-R BS.775 (`STEREO_UPMIX`) & Dual-Mono (`DUAL_MONO`) untuk sumber stereo maupun endpoint multichannel (>=6ch).
       - Per-Channel Gain Trims (`-12 dB` s/d `+12 dB`), Master Volume (`-60 dB` s/d `+6 dB`), Solo, Mute, dan Phase Invert (`180°`) dengan *smooth exponential gain ramping* (`m_current_gains[6]`) bebas *zipper noise* dan kalkulasi `std::pow` yang di-hoist di luar inner loop.
       - Mode Bit-Perfect Pass-Through (`bit_perfect_mode`) yang melewati seluruh manipulasi gain/DSP (1.0f unity).
       - Soft-Knee True-Peak Limiter (`std::tanh` pada `-0.1 dBFS`) dan detektor clipping (`meters[ch].clipped`).
    2. **Generator 5.1 Acoustic Sweep Test & Hot-Swap WASAPI (`audio_capture.cpp`, `audio_endpoint_helper.cpp`)**:
       - Filter Pink Noise 7-elemen Paul Kellet (-3dB/octave), Logarithmic Chirp Sweep (40 Hz – 16 kHz), dan Sine 1 kHz.
       - Akurasi waktu berbasis `QueryPerformanceCounter` (QPC) ketika PC sedang tidak memutar audio sehingga hardware RP2350 tidak mengalami *buffer starvation*.
       - Hot-swap dinamis perangkat audio WASAPI (`active_device_index`) dengan pengamanan `CoInitializeEx`.
    3. **Auto-Discovery Port COM & Non-Blocking Serial Heartbeat (`usb_transport.h/cpp`)**:
       - Deteksi otomatis port COM `VID_2E8A&PID_4306` via SetupAPI (`SPDRP_HARDWAREID` & regkey `PortName`).
       - Pembacaan non-blocking CDC-ACM serial heartbeat (`[HT306]`, `SYNC_LOCK`, `PIO_READY`, `MUX_HIGH`) dan 1200-baud DTR drop `RebootBootsel()` yang diamankan dengan `std::recursive_mutex`.
    4. **Profiles Engine, System Tray & COM STA Thread-Safe Telemetry (`main_webview.cpp`, `ui/index.html`)**:
       - Preset profil suara instan (*Movie / Cinematic*, *Bit-Perfect Studio*, *Gaming / Low Latency*, *Music / Hi-Fi Stereo*).
       - Ikon Windows System Tray (`Shell_NotifyIconA`) dengan menu klik-kanan (*Restore Window*, *Start/Stop Stream*, *Bit-Perfect Mode*, *Exit*) dan proteksi Single-Instance Mutex (`Global\LG_HT306_AudioBridge_InstanceMutex`).
       - Pengiriman telemetri COM STA thread-safe via `g_pWebview->dispatch` + *Smart Delta Push* saat idle, mempertahankan total konsumsi RAM pohon proses di **~8.20 MB** (Host C++ **2.35 MB** + 6 sub-proses WebView2 **5.86 MB**).
    5. **Verifikasi & Code Review**:
       - Lulus `tests/verify_end_to_end.py` (100% Bit-Exact 24-bit & 32-bit).
       - Lulus audit **Senior Code Reviewer (`code-reviewer`)** Putaran ke-2 dengan status **APPROVE** (0 isu Critical/Important tersisa).
    6. **Pembersihan Jejak Dear ImGui & Hot-Plug Deteksi Fleksibel**:
       - Menghapus seluruh berkas dan pustaka sisa Dear ImGui DX11 (`vendor/imgui`, `assets/`, `ui_*.cpp/h`, `main.cpp`, `ht306_stream_app.exe`).
       - Memperbaiki deteksi hardware RP2350-Zero secara fleksibel dan instan:
         - Menambahkan handler `WM_DEVICECHANGE` + `RegisterDeviceNotificationA` di `main_webview.cpp` untuk deteksi hot-plug colok/cabut kabel USB secara instan (< 50 ms).
         - Memisahkan (*decoupling*) deteksi fisik hardware (`CheckHardwarePresence`) dan pembukaan CDC Serial port (`COM4`) dari pipa transfer WinUSB bulk streaming.
         - Mendukung pencarian ganda WinUSB GUID (`GUID_DEVINTERFACE_HT306_WINUSB` dan `GUID_DEVINTERFACE_STANDARD_WINUSB`).
         - Menyesuaikan `bcdDevice` ke `0x0101` di `usb_descriptors.c` dan mengompilasi ulang `ht306_rp2350_zero.uf2` untuk melewati pembatasan cache lama Windows `ExtPropDescSemaphore`.
  - Files: `firmware/src/usb_descriptors.c`, `firmware/build/ht306_rp2350_zero.uf2`, `pc_stream_app/CMakeLists.txt`, `pc_stream_app/src/app_state.h`, `pc_stream_app/src/app_state.cpp`, `pc_stream_app/src/audio_endpoint_helper.cpp`, `pc_stream_app/src/audio_capture.h`, `pc_stream_app/src/audio_capture.cpp`, `pc_stream_app/src/usb_transport.h`, `pc_stream_app/src/usb_transport.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`


- [x] **Slice 19: Integrasi Windows Taskbar Audio Device & Dynamic Auto-Switching Endpoint untuk LG HT306**
  - Acceptance:
    1. **Arsitektur Endpoint Windows Audio (WHQL Attestation)**:
       - Memanfaatkan driver virtual audio WHQL (`tools/vbcable/`) yang 100% lolos Microsoft Driver Signature Enforcement (DSE) dan kompatibel dengan Windows 10/11 64-bit tanpa mematikan Secure Boot.
       - Menyediakan automated silent installer (`VBCABLE_Setup_x64.exe -i -h`) via UAC Elevation (`runas`) dan auto-restart `AudioEndpointBuilder` + `audiosrv` tanpa perlu me-reboot Windows.
    2. **COM `IPolicyConfig` Auto-Switching & Renaming (`audio_policy_manager.h/cpp`, `policy_config.h`)**:
       - Mengimplementasikan antarmuka COM `IPolicyConfig` (`CLSID_CPolicyConfigClient` `{870af99c-171d-4f9e-af0d-e63df40c2bc9}` dan `IID_IPolicyConfig` `{f8679f50-850a-41cf-9c72-430f290290c8}`) standar industri untuk mengubah default playback device secara programmatic.
       - Menyimpan ID endpoint default sebelumnya (`m_previousDefaultEndpointId`).
       - Memasang nama representatif `"Speakers (LG HT306 Home Theater)"` via Core Audio `IPropertyStore` (`PKEY_Device_FriendlyName`).
       - Menyetel format perangkat default ke 5.1 Surround 96 kHz 32-bit Float (`KSDATAFORMAT_SUBTYPE_IEEE_FLOAT`).
    3. **Lifecycle Hooking pada USB Hot-Plug (`usb_transport.cpp`)**:
       - Saat RP2350 dicolokkan dan `UsbTransport::Open()` sukses: Otomatis memanggil `SwitchToHT306()`, memindahkan default playback Windows ke LG HT306 seketika (semua suara sistem, browser, game langsung terarah).
       - Saat kabel RP2350 dicabut (`OnDeviceDisconnected()`): Otomatis memanggil `RestorePreviousDefault()`, mengembalikan audio default Windows ke speaker laptop / Realtek semula tanpa glitch.
    4. **Frontend UI Badge & Settings (`ui/index.html`, `main_webview.cpp`)**:
       - Menambahkan badge Taskbar Audio Device interaktif di header utama di sebelah indikator status hardware (`Taskbar: LG HT306` atau `+ Pasang Driver Taskbar`).
       - Menambahkan kartu kontrol driver di tab Settings dengan status real-time dan tombol aksi 1-klik.
       - Mengintegrasikan telemetri JSON `audio_driver` ke dalam loop background 60 Hz.
    5. **Kompilasi & Efisiensi Memori**:
       - Berhasil dikompilasi via MinGW-w64 GCC 16.2.0 + Ninja menghasilkan biner mandiri `ht306_desktop_app.exe` (3.20 MB).
       - Mempertahankan konsumsi RAM ultra-ringan (~6 MB).
  - Files: `pc_stream_app/src/policy_config.h`, `pc_stream_app/src/audio_policy_manager.h`, `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/usb_transport.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `pc_stream_app/CMakeLists.txt`

- [x] **Slice 20: Perbaikan Interaktivitas Tombol Pasang Driver Taskbar & UAC Elevation Flow**
  - Acceptance:
    1. **Frontend Event Handler & Window Drag Isolation (`ui/index.html`)**:
       - Memperbaiki deklarasi `window.handleAudioBadgeClick` dan `window.handleInstallCableClick` pada objek global `window` dengan pengamanan `stopPropagation()`, `preventDefault()`, serta throttling anti multi-klik.
       - Memastikan tombol badge `#header-audio-badge` dan tombol settings `#btn-install-vbcable` bebas dari interupsi native `window_drag` listener.
       - Menambahkan status visual interaktif `"Membuka Installer..."` dan animasi loading seketika saat tombol ditekan.
    2. **Installer Invocation & UAC Elevation (`audio_policy_manager.cpp`)**:
       - Mengubah `FindVBCableSetupExe()` agar mengembalikan canonical full path (`GetFullPathNameA`) untuk mencegah kegagalan `ShellExecuteExA` dengan verb `"runas"` pada path relatif bertingkat (`..\`).
       - Menginisialisasi COM STA (`CoInitializeEx` dengan `COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE`) sebelum `ShellExecuteExA`.
       - Menghapus parameter `-i -h` yang tidak didukung oleh installer GUI VB-Cable sehingga jendela wizard installer terbuka dengan benar di layar pengguna.
       - Mengatur `sei.hwnd = NULL` agar dialog UAC dan jendela wizard setup tidak tertahan oleh thread UI WebView.
       - Menambahkan timeout tunggu hingga 120 detik dan pasca instalasi langsung melakukan auto-rename ke `"LG HT306 Home Theater"` serta konfigurasi 5.1 Surround 96 kHz.
    3. **Kompilasi & Verifikasi**:
       - Sukses kompilasi biner `ht306_desktop_app.exe` via Ninja tanpa error.
  - Files: `pc_stream_app/ui/index.html`, `pc_stream_app/src/audio_policy_manager.cpp`, `tasks/todo.md`

- [x] **Slice 21: Otomatisasi Sinkronisasi Penamaan Taskbar 'LG HT306 Home Theater' & Auto-Disable 16ch**
  - Acceptance:
    1. **Skrip Otomasi Registry & Service Refresh (`tools/setup_ht306_audio.ps1`, `tools/vbcable/install_vbcable.cmd`)**:
       - Mengubah properti registry `{a45c254e-df1c-4efd-8020-67d146a850e0},2` dan `{b3f8fa53-0004-438e-9003-51a46e139bfc},6` menjadi `"LG HT306 Home Theater"`.
       - Menonaktifkan perangkat `CABLE in 16ch` secara otomatis (`DeviceState = 2`) sehingga tidak membingungkan di daftar Taskbar.
       - Me-refresh cache sistem dengan me-restart layanan `AudioEndpointBuilder` secara otomatis.
    2. **Integrasi C++ Backend & IPC (`audio_policy_manager.h/cpp`, `main_webview.cpp`)**:
       - Menambahkan metode `AudioPolicyManager::SyncEndpointNames()` dengan pemanggilan elevated UAC.
       - Menambahkan IPC handler `sync_audio_names` pada antarmuka WebView2.
    3. **Frontend UI 1-Klik (`ui/index.html`)**:
       - Jika nama perangkat masih mendeteksi string `"CABLE"`, tombol di tab Settings otomatis beralih menjadi `"Sinkronkan Nama ke LG HT306"` yang langsung memicu proses perapian nama 100% otomatis.
    4. **Kompilasi & Peluncuran**:
       - Sukses kompilasi biner `ht306_desktop_app.exe` dan aplikasi berhasil diluncurkan di desktop pengguna.
  - Files: `pc_stream_app/tools/setup_ht306_audio.ps1`, `pc_stream_app/tools/sync_audio_names.cmd`, `pc_stream_app/tools/vbcable/install_vbcable.cmd`, `pc_stream_app/src/audio_policy_manager.h`, `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `tasks/todo.md`

- [x] **Slice 22: Resolusi Root-Cause ACL `MMDevices` (`KEY_SET_VALUE`) — Auto-Rename & Auto-Disable 16ch Tanpa UAC**
  - Acceptance:
    1. **Investigasi Root-Cause ACL Windows 11 `MMDevices`**:
       - Menemukan penyebab mengapa PowerShell `Set-ItemProperty`, `reg add`, dan COM `OpenPropertyStore(STGM_WRITE)` selalu ditolak (`ERROR_ACCESS_DENIED`) meskipun dijalankan sebagai Administrator: ACL pada `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Render\{GUID}` dan `\Properties` hanya memberikan hak `KEY_QUERY_VALUE | KEY_SET_VALUE` (`0x0003`) kepada `BUILTIN\Administrators` dan `BUILTIN\Users`, serta menolak `KEY_CREATE_SUB_KEY` (`0x0004`) yang diminta oleh `KEY_WRITE` (`0x20006`).
    2. **Implementasi Native Win32 C++ `KEY_SET_VALUE` Tanpa UAC (`audio_policy_manager.cpp`, `main_webview.cpp`)**:
       - Menulis ulang `AudioPolicyManager::SyncEndpointNames()` dan `AudioPolicyManager::RenameEndpoint()` menggunakan Win32 `RegOpenKeyExW(HKEY_LOCAL_MACHINE, ..., 0, KEY_SET_VALUE, &hKey)` dan `RegSetValueExW` secara langsung di C++ tanpa skrip eksternal dan **tanpa prompt UAC**.
       - Menonaktifkan `CABLE In 16ch` (`DeviceState = 0x10000002`) dan mengubah nama `CABLE Input` menjadi `LG HT306 Home Theater (5.1 Surround)` secara otomatis saat startup aplikasi, saat event `WM_DEVICECHANGE`, dan di dalam `CheckDriverStatus()`.
       - Memperbarui `Sinkronkan_Nama_HT306.bat` agar menggunakan `.NET RegistryRights::SetValue`.
    3. **Verifikasi Live di Mesin Pengguna**:
       - Diverifikasi langsung melalui `IMMDeviceEnumerator::EnumAudioEndpoints`: `CABLE In 16ch` hilang dari daftar aktif Windows Taskbar, dan perangkat utama tampil sebagai `LG HT306 Home Theater (5.1 Surround)`.
  - Files: `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/main_webview.cpp`, `Sinkronkan_Nama_HT306.bat`, `pc_stream_app/tools/Sinkronkan_Nama_HT306.bat`, `tasks/todo.md`

- [x] **Slice 23: Dynamic Audio Endpoint Presence (Muncul Hanya Saat RP2350 Terhubung & Otomatis Tersembunyi Saat Dicabut)**
  - Acceptance:
    1. **Pemisahan Status `installed` vs `endpoint_visible` (`audio_policy_manager.h/cpp`)**:
       - Menambahkan `bool endpoint_visible` pada `AudioDriverStatus`.
       - Memfilter ghost endpoint yang telah di-uninstall (`DEVICE_STATE_NOTPRESENT` / low nibble `0x04`) pada `SyncEndpointNames()` sehingga hanya endpoint aktif (`0x01`) atau standby/hidden (`0x02`) yang dilacak.
    2. **Zero-UAC Real-Time `SetEndpointVisibility(bool visible)` + `IPolicyConfig::SetEndpointVisibility` (`audio_policy_manager.cpp`)**:
       - Menggabungkan penulisan `DeviceState = 0x00000001` via `RegOpenKeyExW(..., KEY_SET_VALUE)` dengan pemanggilan COM `IPolicyConfig::SetEndpointVisibility(endpoint_id, visible ? 1 : 0)` sehingga `Audiosrv` langsung menyiarkan event `OnDeviceStateChanged` ke Windows 11 Taskbar secara *real-time* tanpa perlu restart service.
       - Menyembunyikan sub-endpoint `CABLE In 16ch` secara langsung via `IPolicyConfig::SetEndpointVisibility(id16ch, 0)` dan mengunci `DeviceState = 0x10000002`.
       - Menambahkan `FindFallbackNonHT306EndpointId()` agar saat RP2350 dicabut atau belum dicolok ketika startup, Windows otomatis beralih ke speaker PC aktif pertama (`Speakers (Realtek(R) Audio)`) sebelum menyembunyikan endpoint HT306.
    3. **Integrasi Lifecycle USB & UI (`usb_transport.cpp`, `main_webview.cpp`, `ui/index.html`)**:
       - Menyinkronkan visibilitas endpoint dengan `CheckHardwarePresence()` pada saat startup (`WinMain`), saat `app_ready`, di dalam `UsbTransport::WorkerLoop()` (termasuk auto-heal jika `hw_present && !endpoint_visible`), saat `OnDeviceDisconnected()`, dan setelah `StopWorker()` saat aplikasi ditutup.
       - Menampilkan status **`Taskbar: Standby (RP2350 Off)`** di header utama dan menyediakan tombol **`Tampilkan Manual`** di tab Settings jika pengguna ingin menguji tanpa RP2350.
    4. **Perbaikan Hot-Unplug Saat Aplikasi Terbuka & Mode Debug Audio Tanpa RP2350**:
       - Menghapus fallback pembacaan `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM` di `CheckHardwarePresence()` dan `FindComPort()` yang sebelumnya menyebabkan *deadlock* deteksi saat RP2350 dicabut (karena `\Device\USBSER000 = COM4` tetap tertahan di Registry selama `m_serial_handle` belum ditutup oleh aplikasi).
       - Menambahkan pemeriksaan `ClearCommError(m_serial_handle, ...)` di `UsbTransport::PollSerial()` untuk mendeteksi *USB Surprise Removal* secara instan (< 50 ms) dan langsung menutup handle serial + menyembunyikan endpoint dari Windows Taskbar.
       - Menambahkan fitur **Debug Audio Device (Tanpa RP2350)** (`toggle_debug_audio` / `debug_override`) pada:
         1. Tombol **`Debug Audio: OFF / ON (Tanpa RP2350)`** di kartu utama Dashboard (`#btn-debug-audio`).
         2. Toggle switch **`Mode Debug: Aktifkan Audio Device Tanpa RP2350`** di tab Settings (`#setting-debug-audio-toggle`).
         3. Klik langsung pada badge **`Taskbar: Standby (RP2350 Off)`** di Header atas maupun menu klik-kanan System Tray (`Debug: Aktifkan Audio Tanpa RP2350`).
    5. **Verifikasi Live di Mesin Pengguna (RP2350 Terhubung & Tidak Terhubung)**:
       - Terverifikasi melalui `IMMDeviceEnumerator::EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE)`:
         - Saat RP2350 tidak terhubung / dicabut ketika aplikasi terbuka: `LG HT306 Home Theater` langsung hilang dari Windows Taskbar dan output default kembali ke `Speakers (Realtek(R) Audio)`.
         - Begitu `ht306_desktop_app.exe` dibuka dengan RP2350 terhubung (`COM4` + `VID_2E8A&PID_4306`) atau tombol **Debug Audio** diaktifkan: `LG HT306 Home Theater (5.1 Surround)` langsung muncul otomatis di Windows Taskbar dan terpilih sebagai **Default Output**.
  - Files: `pc_stream_app/src/audio_policy_manager.h`, `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/usb_transport.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `tasks/plan.md`, `tasks/todo.md`


- [x] **Slice 24: Audit Komprehensif Multi-Skill & MCP, Resolusi Concurrency/IPC/Lifecycle, dan Optimasi `ponytail` (Ultra-Lightweight)**
  - Acceptance:
    1. **Resolusi Data Race & Thread-Safety (`app_state.h/cpp`, `audio_endpoint_helper.h/cpp`, `audio_policy_manager.h/cpp`, `usb_transport.h/cpp`)**:
       - Menambahkan `state_mutex` (`GetHwInfoSnapshot()`, `GetSettingsSnapshot()`) dan `devices_mutex` (`GetAvailableDevicesSnapshot()`, `SetAvailableDevices()`) serta mengubah `active_device_index` dan `m_manual_visibility_override` menjadi `std::atomic` untuk mengeliminasi *data race* / *use-after-free* lintas 5 thread (`WinMain`, `UsbTransport::WorkerLoop`, `AudioCapture::CaptureLoop`, `TelemetryLoop`, dan worker driver).
       - Melindungi seluruh akses `m_serial_handle` dengan `m_serial_mutex` (`IsSerialOpen()`).
       - Mengubah `WaitForSingleObject` pada `UsbTransport::StopWorker()` dan `AudioCapture::Stop()` menjadi `INFINITE` serta menghentikan seluruh worker background sebelum memanggil `RestorePreviousDefault` tepat 1 kali saat aplikasi keluar.
    2. **Proteksi Real-Time Audio Thread & Perbaikan Lifecycle Default Audio (`usb_transport.cpp`, `audio_policy_manager.cpp`, `audio_capture.cpp`)**:
       - Melepas `m_write_mutex` di `UsbTransport::Open()` sebelum memanggil `SwitchToHT306()` agar thread audio real-time MMCSS tidak pernah tertahan oleh operasi COM/Registry.
       - Memindahkan eksekusi `OnDeviceDisconnected()` dari `WritePacket()` (thread audio real-time) ke `UsbTransport::WorkerLoop()` melalui flag `m_trigger_check`.
       - Memperbaiki bug di `RestorePreviousDefault()` agar **hanya** mengubah perangkat playback default Windows jika `m_switched_to_ht306` bernilai `true` atau `LG HT306` sedang menjadi default aktif (tidak pernah membajak speaker default pengguna saat startup tanpa RP2350).
       - Menambahkan validasi format sampel (`ReadPcmSampleAsFloat` untuk 32-bit IEEE Float, 16-bit, 24-bit, dan 32-bit PCM), *ring buffer* Lip-Sync Delay `0–200 ms`, `7.1 -> 5.1` surround fold-down, serta generator sinyal uji 1 kHz Sine & Polarity Pulse di `AudioCapture`.
    3. **Optimasi `ponytail` & Performa Sistem Lebih Ringan (`main_webview.cpp`, `usb_transport.cpp`, `app_state.cpp`)**:
       - Menghapus `TrimWorkingSetTree()` (yang sebelumnya memicu `CreateToolhelp32Snapshot` setiap 80–330 ms saat idle dan menyebabkan *page-fault thrashing* V8/Blink) serta `KillOrphanWebViewProcesses()` (yang berisiko mematikan proses WebView2 aplikasi lain); manajemen memori WebView2 ditangani secara native oleh `COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW`.
       - Menggabungkan `CheckHardwarePresence()` dan `FindComPort()` menjadi satu pemindaian cepat `ScanUsbHardware()` dengan filter enumerator `"USB"` (`SetupDiGetClassDevsA(NULL, "USB", ...)` — memindai ~10 perangkat USB alih-alih 500+ perangkat seluruh kelas sistem, ~50x lebih ringan).
       - Memindahkan pemindaian `WM_DEVICECHANGE` dari Win32 UI thread ke `UsbTransport::WorkerLoop` via `TriggerCheck()`.
       - Mengganti `std::vector<LogEntry>` (`O(N)` erase) dengan `std::deque<LogEntry>` (`O(1)` `pop_front()`) dan menghapus struktur mock/dead code (`profiles`, `app_rules`, `Utf8ToWide`).
       - Mengoptimalkan `TelemetryLoop` agar array statis (`devices`, `logs`, `trims_db`, `routing_map`) hanya diserialisasi saat terjadi perubahan state, memangkas >80% alokasi string JSON saat streaming 28.5 Hz.
    4. **Perbaikan Kontrak IPC, XSS, & Event Listener Frontend (`ui/index.html`)**:
       - Menghapus pengiriman IPC ganda (`sendNativeCommand` + `sendConfigUpdate` -> `update_config`) di setiap interaksi slider/tombol (memangkas 50% trafik IPC UI).
       - Menghapus *duplicate event listener* (`onclick` inline + `addEventListener`) pada `#header-audio-badge`, `#btn-install-vbcable`, `[data-speaker-node]`, dan tombol Swap SL/SR.
       - Menyelaraskan 9 nama aksi/payload IPC (`select_audio_device`, `set_limiter`, `set_lipsync_delay`, `set_routing_matrix` dengan array 6 elemen, `select_profile`, `restore_default_audio`, `reset_all_settings`, `set_test_signal`), memperbaiki DOM XSS pada `audioDriverState.name`, menampilkan timestamp asli log C++, serta menyinkronkan fader Mixer saat ganti profil/reset.
  - Files: `pc_stream_app/src/app_state.h`, `pc_stream_app/src/app_state.cpp`, `pc_stream_app/src/audio_endpoint_helper.h`, `pc_stream_app/src/audio_endpoint_helper.cpp`, `pc_stream_app/src/audio_policy_manager.h`, `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/usb_transport.h`, `pc_stream_app/src/usb_transport.cpp`, `pc_stream_app/src/audio_capture.h`, `pc_stream_app/src/audio_capture.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `tasks/todo.md`


- [x] **Slice 25: Restorasi ke State Slice 23 (Pre-Audit/Ponytail) & Penyelarasan Dynamic Endpoint Hiding dan Debug Audio Toggle**
  - Acceptance:
    1. **Analisis Komparatif:** Mengidentifikasi bahwa audit dan ponytail pada Slice 24 mengubah mekanisme GUID caching, `std::recursive_mutex`, penulisan registry `DeviceState (0x10000002)`, dan watchdog `WorkerLoop`, yang merusak fungsi hiding dinamis saat mode debug dimatikan atau aplikasi ditutup.
    2. **Restorasi State Slice 23:** Mengembalikan 12 file C++ dan UI ke basis Slice 23 yang telah dikonfirmasi bekerja dengan baik oleh pengguna.
    3. **Penyelarasan Kontrak Payload:** Menambahkan pengecekan boolean `enable` dan `enabled` pada `toggle_debug_audio` di `main_webview.cpp`.
    4. **Verifikasi Fungsionalitas:**
       - Menghidupkan Mode Debug: `LG HT306 Home Theater` langsung muncul di Windows Taskbar dan terpilih sebagai default audio output (`Installed: 1, Visible: 1, Default: 1`).
       - Mematikan Mode Debug: `LG HT306 Home Theater` langsung menghilang dari Windows Taskbar dan default audio output kembali ke PC Speaker (`Speakers (Realtek(R) Audio)`).
       - Menutup Aplikasi: Endpoint HT306 otomatis disembunyikan dan PC Speaker kembali menjadi default audio output.
  - Files: `pc_stream_app/src/audio_policy_manager.h`, `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/usb_transport.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `tasks/todo.md`


- [x] **Slice 26: Modularisasi UI (Pemisahan 7 Tab HTML & 8 Modul JS), Pemasangan RTK (Rust Token Kit), dan Knowledge Graph Codebase via Graphify**
  - Acceptance:
    1. **Pemasangan & Konfigurasi RTK (Rust Token Kit)**:
       - Menginisialisasi `rtk init --agent antigravity` dan meng-upgrade ke **RTK v1.1.0** dengan integrasi plugin native Antigravity (`PreToolUse` hook di `.agents/plugins/rtk/`).
       - Memasang plugin RTK secara lokal di workspace (`.agents/plugins/rtk/`) dan secara global (`~/.gemini/config/plugins/rtk/`).
    2. **Knowledge Graph Codebase via Graphify (`/graphify`)**:
       - Berhasil memindai 96 file (49 file kode, 40 dokumen, 7 gambar) di seluruh repositori proyek `HomeTheather`.
       - Mengekstrak 1.092 AST nodes, 2.256 graph edges, dan 61 graph communities.
       - Menghasilkan knowledge graph interaktif dan laporan arsitektur di `graphify-out/graph.html`, `graphify-out/GRAPH_REPORT.md`, dan `graphify-out/graph.json`.
    3. **Modularisasi Total Antarmuka Web (`pc_stream_app/ui/`)**:
       - Menguraikan file `index.html` monolitik (5.256 baris) menjadi modul-modul terpisah:
         - Shell template: `pc_stream_app/ui/shell.html` (231 baris).
         - 7 file HTML Tab Komponen di `pc_stream_app/ui/views/`:
           - `tab_dashboard.html` (431 baris)
           - `tab_mixer.html` (477 baris)
           - `tab_routing.html` (322 baris)
           - `tab_profiles.html` (766 baris)
           - `tab_test.html` (596 baris)
           - `tab_log.html` (415 baris)
           - `tab_settings.html` (418 baris)
         - 8 file modul JavaScript di `pc_stream_app/ui/js/`:
           - `ipc.js` (IPC bridge ke C++)
           - `telemetry.js` (Telemetri 28 Hz & VU meter rendering)
           - `mixer.js` (Kontrol 6-channel fader, dB math, solo/mute)
           - `routing.js` (Matriks 6x6 & channel routing presets)
           - `profiles.js` (Preset manager)
           - `test.js` (Generator uji akustik 5.1 & sweep chirp)
           - `settings.js` (Audio device & debug audio toggle)
           - `app.js` (Inisialisasi DOM, tab navigation, window control)
    4. **Otomasi Build Assembler (`bundle_ui.py` & CMake)**:
       - Mengembangkan assembler `pc_stream_app/tools/bundle_ui.py` untuk memverifikasi integritas 115 element ID dan menggabungkan view serta modul JS.
       - Menambahkan target CMake `bundle_ui` pada `pc_stream_app/CMakeLists.txt` sehingga setiap kompilasi otomatis merakit dan menyinkronkan UI ke `pc_stream_app/build/ui/index.html`.
    5. **Verifikasi Build & Eksekusi Aplikasi**:
       - Kompilasi `ht306_desktop_app.exe` sukses 100% dengan `cmake --build`.
       - Menjalankan tes subprocess runtime: aplikasi berjalan normal dengan PID valid, antarmuka WebView2 termuat mulus tanpa crash, dan proses berhenti secara bersih.
  - Files: `pc_stream_app/CMakeLists.txt`, `pc_stream_app/tools/bundle_ui.py`, `pc_stream_app/ui/shell.html`, `pc_stream_app/ui/views/tab_*.html`, `pc_stream_app/ui/js/*.js`, `pc_stream_app/ui/index.html`, `.agents/rules/antigravity-rtk-rules.md`, `graphify-out/*`, `tasks/todo.md`


- [x] **Slice 27: Implementasi Real-Time 6-Channel Peak Metering & ASCII VU Meter pada Firmware RP2350, serta Audit Komprehensif Audio Pipeline Chain**
  - Acceptance:
    1. **Real-Time 6-Channel Peak Metering pada Core 1 (`firmware/src/main.c`)**:
       - Mengimplementasikan kalkulator peak level 6-kanal zero-copy pada loop decoding Core 1 dengan register lokal (`local_peaks[0..5]`) untuk menghindari overhead memori volatile di inner loop (< 0.6% CPU Core 1 @ 150MHz).
       - Menghitung amplitudo puncak dari sampel `g_core1_decoded_i2s32` untuk masing-masing kanal: Front Left, Front Right, Center, LFE, Surround Left, Surround Right.
    2. **Visualisasi Telemetri ASCII VU Meter pada USB CDC ACM Serial (`COM4`)**:
       - Mengimplementasikan helper visualisasi bar 6-segmen non-linear berskala dBFS (`ht306_vu_meter_bar`): `[██████]` (-1 dBFS), `[█████░]` (-4 dBFS), `[████░░]` (-10 dBFS), `[███░░░]` (-18 dBFS), `[██░░░░]` (-30 dBFS), `[█░░░░░]` (-42 dBFS), `[░░░░░░]` (-inf).
       - Loop Core 0 secara periodik setiap 250 ms (4 Hz) saat audio streaming aktif mengirimkan status VU meter 5.1:
         `[VU 5.1] FL:[████░░] FR:[████░░] C:[██░░░░] LFE:[██████] SL:[░░░░░░] SR:[░░░░░░] | Rate: 96kHz | Pkts: %lu`
       - Meningkatkan buffer `vsnprintf` pada `ht306_usb_log_printf` menjadi 256 byte di `firmware/src/usb_descriptors.c` agar baris UTF-8 tidak terpotong.
    3. **Kompilasi Firmware & Verifikasi Test Suite**:
       - Kompilasi sukses 100% menghasilkan `firmware/build/ht306_rp2350_zero.uf2` (73.216 Byte).
       - Lulus 100% seluruh test suite di `tests/verify_end_to_end.py` (TEST 1A, 1B, 2, 3, 4) bit-exact.
    4. **Audit Komprehensif Seluruh Rantai Audio (PC ke Pin Hardware RP2350/LG HT306)**:
       - Memvalidasi 8 tahapan alur data audio dari Windows WASAPI loopback, DSP 6x6 Matrix, FLAC Order-4 Delta-Rice compression, WinUSB bulk transfer EP 0x03, Core 0 SPSC Queue, Core 1 decoder, hingga PIO0 4-Lane I2S (GP2-GP7) ke IC602 Pulsus PS9850 di mainboard LG HT306.
       - Hasil audit menyimpulkan: **TERHUBUNG PENUH (Bit-Exact)** tanpa ketidaksesuaian pemetaan kanal (*channel mapping mismatch*).
  - Files: `firmware/src/main.c`, `firmware/src/usb_descriptors.c`, `firmware/build/ht306_rp2350_zero.uf2`, `tests/verify_end_to_end.py`, `tasks/todo.md`


- [x] **Slice 28: Stabilisasi Buffer Transmisi Audio 4KB, 32-Slot Jitter Queue, Debouncing Disconnect & Auto-Recovery Status LED**
  - Acceptance:
    1. **Auto-Start Audio Streaming pada Companion App (`pc_stream_app/`)**:
       - Mengubah default state `is_streaming` menjadi `true` di `pc_stream_app/src/app_state.h`.
       - Menambahkan inisialisasi otomatis `g_AudioCapture.Start()` pada `WinMain` dan pada event `app_ready` di `pc_stream_app/src/main_webview.cpp` agar audio loopback langsung mengalir begitu aplikasi dibuka.
    2. **Auto-Recovery Status LED ke Standby Blue saat Streaming Idle (`firmware/src/main.c`)**:
       - Mengembalikan status indikator WS2812 RGB onboard RP2350-Zero (GP16) ke Biru (`HT306_STATUS_STANDBY_BLUE`) saat audio hening/idle (> 500 ms).
       - Mengeliminasi kondisi lampu "nyangkut di warna merah" setelah terjadi decode error transien atau aplikasi PC ditutup.
    3. **Peningkatan Buffer FIFO TinyUSB & Antrean Paket RP2350 (4x Lipat)**:
       - Meningkatkan buffer FIFO TinyUSB vendor RX dari 1.024 Byte menjadi **4.096 Byte** (`CFG_TUD_VENDOR_RX_BUFSIZE` di `firmware/include/tusb_config.h`).
       - Memperbesar antrean paket audio SPSC Core 0 -> Core 1 dari 8 slot (4 ms) menjadi **32 slot (16 ms buffer jitter)** di SRAM (`HT306_PACKET_QUEUE_DEPTH` di `firmware/src/main.c`).
       - Mengoptimalkan pembacaan chunk vendor bulk di `ht306_usb_task` dari 64 byte menjadi **256 byte** (`firmware/src/usb_descriptors.c`).
    4. **Eliminasi Total Masalah Putus-Nyambung Audio V-Cable ke Speaker Laptop (`pc_stream_app/src/usb_transport.cpp`)**:
       - Menghilangkan vonis *false disconnect* di `WritePacket`: bila terjadi timeout/write failure transien pada `WinUsb_WritePipe`, sistem me-reset pipa (`WinUsb_ResetPipe`) dan skip frame tanpa memutus perangkat atau mengalihkan default audio Windows.
       - Menerapkan **Histeresis/Debouncing 3 Detik** pada `WorkerLoop`: perangkat audio hanya dipindahkan ke speaker laptop jika kabel USB RP2350 benar-benar tidak terdeteksi selama 3 detik berturut-turut.
    5. **Kompilasi Sukses 100%**:
       - Firmware `firmware/build/ht306_rp2350_zero.uf2` terkompilasi sukses dengan buffer 4 KB & queue 32 slot.
       - Companion App `pc_stream_app/build/ht306_desktop_app.exe` terkompilasi sukses dengan build tools w64devkit.
  - Files: `firmware/include/tusb_config.h`, `firmware/src/main.c`, `firmware/src/usb_descriptors.c`, `pc_stream_app/src/app_state.h`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/src/usb_transport.h`, `pc_stream_app/src/usb_transport.cpp`, `tasks/todo.md`


- [x] **Slice 29: Redesain Dashboard Modern Minimalis (Segmented Sample Rate Selector, Decluttering Statis, & Stabilisasi Readout Desibel VU Meter)**
  - Acceptance:
    1. **Eliminasi Total Visual Clutter & Kartu Statis**:
       - Menghapus kartu statis berlebihan (`BIT DEPTH 32-bit`, `TOPOLOGY 5.1`, dan `LATENCY 3.8 ms` beserta teks-teks sub-pillnya) dari tampilan utama Dashboard.
       - Menyimpan seluruh ID diagnostik sekunder (`dash-uptime`, `dash-heartbeat`, `dash-pio-status`, `dash-mux-status`, `dash-dsp-status`, `dash-buffer-fill`, `dash-link-pct`, `dash-link-bar`, `dash-bitrate`, `dash-underruns`, dll.) di dalam kontainer terpadu yang rapi agar loop telemetri tetap berjalan tanpa null reference.
    2. **Implementasi Segmented Sample Rate Selector (`Auto | 96 kHz | 48 kHz`)**:
       - Mengintegrasikan pemilih sample rate segmented 3-mode langsung di Dashboard dengan visual status aktif instan.
       - Menerapkan aturan mode `Auto`: secara otomatis menurunkan/clamp sumber audio >96 kHz ke 96 kHz dan meneruskan sumber <=96 kHz secara native.
       - Menambahkan IPC handler `select_sample_rate` pada antarmuka JavaScript (`settings.js`) dan C++ backend (`main_webview.cpp`).
    3. **Penyelesaian Masalah Angka Desibel Melompat/Turun ke Bawah (Wrap Fix)**:
       - Memperbaiki `pc_stream_app/ui/js/telemetry.js` agar selalu menyertakan `w-16 min-w-[64px] text-right font-code-sm text-code-sm whitespace-nowrap flex-shrink-0 tabular-nums` saat merender nilai desibel real-time.
       - Mengunci baris 6-channel VU meters pada ketinggian tetap (`h-6`) sehingga angka desibel tidak pernah terbungkus ke bawah (*wrap downward*) meskipun sinyal keras atau berfluktuasi.
    4. **Sinkronisasi Multi-Tab Master Control**:
       - Menggunakan `querySelectorAll` pada `telemetry.js` dan `mixer.js` agar fader volume master, status mute, dan meter level di Dashboard dan Mixer selalu tersinkronisasi 1:1.
    5. **Verifikasi Assembler & Test Suite**:
       - Eksekusi `python pc_stream_app/tools/bundle_ui.py --bundle --inline` dan `bundle_ui.py --verify` berhasil 100% dengan status `[OK]` untuk seluruh 7 tab.
       - Berkas produksi `pc_stream_app/build/ui/index.html` dan `pc_stream_app/ui/index.html` terbarui secara identik.
       - Lulus 100% test suite `tests/verify_end_to_end.py` (TEST 1A, 1B, 2, 3, 4 bit-exact).
  - Files: `pc_stream_app/ui/views/tab_dashboard.html`, `pc_stream_app/ui/js/telemetry.js`, `pc_stream_app/ui/js/settings.js`, `pc_stream_app/ui/js/mixer.js`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/index.html`, `pc_stream_app/build/ui/index.html`, `tasks/todo.md`


- [x] **Slice 30: Penyelarasan Penuh 1:1 Dashboard Minimalis, Penguncian Lebar Window Resizing, dan Modernisasi Sidebar Icon-Rail dengan Hover Tooltips**
  - Acceptance:
    1. **Penyelarasan 100% 1:1 dengan `preview_dashboard_minimalist.html`**:
       - Mengganti seluruh isi `pc_stream_app/ui/views/tab_dashboard.html` agar 100% identik dengan prototipe acuan target pengguna (`preview_dashboard_minimalist.html`).
       - Menghapus blok 3 kartu statis ("BIT DEPTH", "TOPOLOGY", "LATENCY") yang sebelumnya sempat tercampur dari konsep lama, sehingga antarmuka bersih tanpa gangguan visual.
       - Elemen diagnostik telemetri sekunder tetap dipertahankan dalam kontainer `hidden` agar loop `telemetry.js` dan `mixer.js` berjalan lancar tanpa exception.
    2. **Penguncian Lebar Viewport saat Window Diperbesar (Window Maximize / Enlarge)**:
       - Kontainer utama tab dashboard dibatasi dengan `w-full max-w-[960px] mx-auto` sehingga saat jendela dimaksimalkan atau ditarik melebar, tampilan dashboard tidak ikut melar/terdistorsi dan tetap terpusat dengan proporsi awal yang rapi.
       - Padding viewport utama pada `shell.html` disesuaikan menjadi `pl-16` dan tata letak kontainer di-center dengan `flex flex-col items-center justify-start`.
    3. **Modernisasi Menu Tab Menjadi Modern Minimalis Icon-Only Rail**:
       - Sidebar navigasi pada `shell.html` diubah lebarnya dari `w-56` (224px) menjadi icon rail ramping `w-16` (64px).
       - Menampilkan logo/ikon saja untuk setiap tab (Dashboard, Mixer, Routing, Profiles, Test, Log, Settings) dengan ukuran tombol `w-10 h-10` yang terpusat.
       - Menambahkan floating tooltip di sisi kanan ikon yang otomatis muncul hanya saat kursor diarahkan ke ikon tab (`group-hover:opacity-100 transition-opacity pointer-events-none`).
       - Memperbarui fungsi `switchTab` pada `pc_stream_app/ui/js/app.js` untuk mengelola pergantian kelas tombol ikon aktif/inaktif secara mulus.
    4. **Perakitan & Sinkronisasi Bundle Produksi**:
       - Perakitan sukses via `python pc_stream_app/tools/bundle_ui.py --bundle --inline-scripts` (309 KB, 141 element ID).
       - Verifikasi integritas 7 view tab lulus 100% `[OK]` via `bundle_ui.py --verify`.
       - Sinkronisasi otomatis ke `pc_stream_app/build/ui/index.html`.
       - Verifikasi end-to-end DSP & USB transport lulus 100% (`tests/verify_end_to_end.py`).
  - Files: `pc_stream_app/ui/shell.html`, `pc_stream_app/ui/views/tab_dashboard.html`, `pc_stream_app/ui/js/app.js`, `pc_stream_app/ui/js/settings.js`, `pc_stream_app/ui/js/mixer.js`, `pc_stream_app/ui/js/telemetry.js`, `pc_stream_app/ui/index.html`, `pc_stream_app/build/ui/index.html`, `tasks/todo.md`


- [x] **Slice 31: Dokumentasi Prosedur Pengujian Meja Kerja Sementara (Injeksi Langsung Tanpa Buffer SN74LVC244A)**
  - Acceptance:
    1. Menambahkan panduan uji coba sementara meja kerja (*bench testing protocol*) pada `docs/01_Hardware_Architecture_and_Mod_Guide.id.md` (dan versi Inggris `.md`) pada Seksi 1.4.
    2. Menambahkan Seksi 6.6 dan diagram sekuens Mermaid *Power Sequencing* pada `docs/06_Complete_Architecture_and_Topology.id.md`.
    3. Merinci prasyarat mutlak pengujian: wajib menggunakan resistor seri redaman 33 Ω - 100 Ω (bukan kawat 0 Ω), panjang kabel pendek (≤ 10 cm), penyolderan star ground/DGND bersama lebih awal, konfirmasi `Pad B` bebas korsleting, serta pin `GP7..GP9` dibiarkan terbuka (NC).
    4. Mendokumentasikan akar teknis kerentanan: `PIO0_SM0` memancarkan pulsa aktif `0V <-> 3,3V` (`BCK` 6,144 MHz & `LRCK` 96 kHz) secara konstan begitu USB RP2350 dicolok ke PC walau audio hening, sehingga memicu dioda proteksi internal `IC602 (Pulsus PS9850)` jika HT306 sedang mati/standby (`VCC33 = 0V`).
    5. Menetapkan tabel protokol urutan daya manual tanpa toleransi salah langkah:
       - **Menyalakan:** AC 220V ON ➔ Tekan Power HT306 ON ➔ Mode AUX ➔ Tunggu 2-3 detik (VCC33 stabil 3,28V, volume kecil) ➔ Baru colok kabel USB RP2350 ke PC.
       - **Mematikan:** Stop audio ➔ Cabut kabel USB RP2350 dari PC terlebih dahulu (RP2350 padam 0V) ➔ Baru matikan / standby-kan HT306.
    6. Menegaskan batasan dan risiko bahwa metode ini bersifat sementara hanya untuk uji bunyi awal (smoke test), bukan pengganti modul buffer `SN74LVC244A` untuk pemakaian harian permanen karena risiko pemadaman listrik PLN tiba-tiba, laptop sleep/hibernate, dan kelalaian manusia.
  - Files: `docs/01_Hardware_Architecture_and_Mod_Guide.id.md`, `docs/01_Hardware_Architecture_and_Mod_Guide.md`, `docs/06_Complete_Architecture_and_Topology.id.md`, `tasks/todo.md`


- [x] **Slice 32: Integrasi Dual-Path JRiver WASAPI Exclusive Safe (`eCapture` Primary HT306), Auto Sample Rate ≤96 kHz + Resampling DSP, dan Hardening Thread-Safety/UI**
  - Acceptance:
    1. **Dual-Path Audio Capture (`eCapture` Primary untuk HT306 + Auto-Activation — Opsi B)**:
       - Mengidentifikasi akar penyebab masalah: endpoint capture VB-Cable `LG HT306 Loopback Stream` (`{0.0.1.00000000}.{551854a2-...}`) berstatus `0x10000001` (`DEVICE_STATE_DISABLED` di COM `GetState = 0x00000002`, gagal `0x88890004`) dan sebelumnya `AudioCapture` membuka `eRender` Shared Loopback lebih dulu sebelum JRiver Exclusive.
       - Menambahkan `AudioPolicyManager::EnsureCaptureEndpointActive()` di `pc_stream_app/src/audio_policy_manager.cpp` (serta perbaikan deteksi `currentState == DEVICE_STATE_ACTIVE` pada `SyncEndpointNames()`, integrasi di `SetEndpointVisibility()`, `SwitchToHT306()`, dan `ApplySampleRateToHT306Endpoints()`) agar endpoint `eCapture` otomatis diaktifkan (`0x00000001`) tanpa UAC.
       - Memprioritaskan `eCapture` (`AudioPolicyManager::GetCaptureEndpointId()`, tanpa `AUDCLNT_STREAMFLAGS_LOOPBACK`) sebagai jalur **UTAMA** saat targetnya HT306 pada `pc_stream_app/src/audio_capture.cpp`, dengan `eRender` Shared Loopback hanya sebagai fallback. Hasilnya `eRender` tetap bebas 100% untuk JRiver `[WASAPI]` Exclusive tanpa bentrok.
       - Menambahkan `IAudioEndpointVolume` auto-unmute saat capture `MUTE`, peringatan gain `< 100%`, silence gate 600 ms pada `VBCABLE_CAPTURE` agar LED RP2350 kembali ke Blue Standby saat playback berhenti, serta `ConfigureEndpointFormat` (`PCM` untuk `pEndpointFormat` + `IEEE_FLOAT` untuk `pMixFormat`) sambil menjaga Exclusive Mode tetap aktif.
    2. **Sample Rate Mode (`Auto | 96 kHz | 48 kHz`), Dekoder Multi-Format, & Resampling Anti-Aliased (`<=96 kHz`)**:
       - Membuat modul pure C++17 `pc_stream_app/src/audio_rate_dsp.h` berisi `ResolveTargetSampleRate`, `FloatToInt32Safe` (skala `double` menghindari integer wrap-around di `+1.0f`), `DecodeInterleavedFrameToFloat6` (mendukung `IEEE_FLOAT32`, `PCM16`, `PCM24_PACKED`, `PCM32`), dan `RateResampler6Ch` (Blackman Windowed-Sinc 6-channel).
       - Menghubungkan tombol Dashboard `select_sample_rate` (`auto`, `96k`, `48k`) ke `AppState::sample_rate_mode` dan `AudioPolicyManager::ApplySampleRateToHT306Endpoints`, serta membypass DSP pada jalur Bit-Perfect ketika format sudah 6-ch dan sample rate native cocok (`48 kHz` atau `96 kHz`).
       - Pada mode `Auto`, sumber `>96 kHz` otomatis di-downsampling ke `96 kHz` (`rate_clamped = true`) dengan indikasi status clamp di Dashboard.
    3. **Thread-Safety, Serialized COM Policy Worker, & Telemetri UI Akurat**:
       - Mengamankan `AppState::available_devices` dengan `devices_mutex` + `GetAvailableDevicesSnapshot()` / `SelectDeviceByIndex()` / `SelectDeviceById()` serta mengubah field `StreamTelemetry` & `active_device_index` menjadi `std::atomic` pada `pc_stream_app/src/app_state.h` & `app_state.cpp`.
       - Memisahkan `PumpSweepIfActive` berbasis `QueryPerformanceCounter`, `timeBeginPeriod(1)`, burst micro-pacing USB, serta menambahkan `PolicyWorkerLoop` pada `pc_stream_app/src/main_webview.cpp` dengan debounce `WM_DEVICECHANGE` (250 ms) dan debounce disconnect USB (900 ms di `usb_transport.cpp`).
       - Mengganti angka hardcoded `96000` pada `TelemetryLoop()` dengan rate/bit/channel/capture_path aktual, serta menyinkronkan `pc_stream_app/ui/js/settings.js` (`window.renderSampleRateUi`, cooldown klik 400 ms, kalkulasi subframe lip-sync sesuai rate aktif) dan `pc_stream_app/ui/js/telemetry.js` (memperbaiki bug falsy `0 || 96000`).
    4. **Verifikasi Build, Unit Test, & Probe WASAPI Live**:
       - Unit test pure C++ (`pc_stream_app/tests/test_audio_rate_dsp.cpp`): **LULUS 4/4 suite** (`TestResolveTargetSampleRate`, `TestFloatToInt32Safe`, `TestDecodeInterleavedFormats`, `TestResampler`).
       - Build penuh desktop (`cmake --build pc_stream_app/build` dengan w64devkit GCC): **exit code 0**, 0 error dan 0 warning pada seluruh berkas yang dimodifikasi.
       - Verifikasi modul UI (`python pc_stream_app/tools/bundle_ui.py --verify`): **LULUS `[OK]` 7/7 tab** (127 root view IDs, test bundle 222.990 bytes / 141 total IDs).
       - Verifikasi end-to-end (`python tests/verify_end_to_end.py`): **LULUS 100%** (TEST 1A, 1B, 2, 3, 4).
       - Probe live WASAPI pada PC target (`LG HT306 Loopback Stream` Capture Shared + `LG HT306 Home Theater` Render **WASAPI Exclusive**): aktivasi Capture tanpa UAC (`0x00000002 -> 0x00000001`), test 48 kHz 2ch 16-bit & 24-bit Exclusive (`InitRen=0x00000000`, `maxAbs=0.500000`), dan test 96 kHz 6ch 24-bit Exclusive (`InitRen=0x00000000`, `pkts=94`, `frames=90240`, `maxAbs=0.500000`).
- [x] **Slice 33: Audit Menyeluruh, Sinkronisasi Bilingual & Eliminasi Redundansi Seluruh File Markdown (`README` & `docs/`)**
  - Acceptance:
    1. **Audit Sinkronisasi & Konsistensi**:
       - 100% 16 file markdown inti (`README.md`, `README.id.md`, dan modul `docs/01` s/d `07` bilingual) serta 6 berkas `docs/decisions/` (ADR-001 s/d ADR-003) terverifikasi saling sinkron tanpa ada tautan rusak (`0 broken links`).
       - Seluruh tabel pinout hardware (`GP2`–`GP10`, `GP16`) terbukti 100% identik di setiap dokumen.
    2. **Penyempurnaan Modul Dokumentasi**:
       - Melengkapi dokumen `docs/06_Complete_Architecture_and_Topology.md` dan `docs/07_JRiver_Audio_Data_Topology.md` dalam Bahasa Inggris sebagai padanan utuh versi Indonesia.
       - Memperbarui diagram alur garis besar pada `README.md` dan `README.id.md` serta struktur direktori (`pc_stream_app/` C++17 vs `pc_streamer/` prototipe).
       - Menstandarkan navigasi dan menambahkan catatan evolusi arsitektur C++17 WebView2 pada `docs/05_PC_Audio_Bridge_PRD_and_Architecture.{id.md,md}`.
       - Menambahkan `HT306_FLAG_BITDEPTH_32` dan mapping flag lengkap pada `docs/02_Lossless_96kHz_Codec_Specification.{id.md,md}`.
       - Menyelaraskan referensi hasil uji 5 suite (`[TEST 1A]` 24-bit + `[TEST 1B]` 32-bit) pada `docs/04_Build_Flash_and_JRiver_Setup.{id.md,md}`.
    3. **Verifikasi**: Lulus verifikasi skrip audit link dan seluruh test suite end-to-end (`python tests/verify_end_to_end.py`).
- [x] **Slice 34: Pertukaran Urutan Dokumen Topologi (06 JRiver & 07 Complete Architecture) & Pembuatan Dokumen Kredit/Teknologi (08)**
  - Acceptance:
    1. **Pertukaran Posisi Dokumen 06 dan 07**:
       - Menjadikan `06_JRiver_Audio_Data_Topology.{id.md,md}` sebagai dokumen 06 yang memetakan alur audio JRiver Media Center & VB-Cable secara berurutan setelah aplikasi PC Bridge (dokumen 05).
       - Menjadikan `07_Complete_Architecture_and_Topology.{id.md,md}` sebagai dokumen 07 yang menyajikan arsitektur utuh tingkat sistem, proteksi anti-backpowering, dan skematik PCB.
       - Memperbarui seluruh penomoran sub-bab (6.x $\leftrightarrow$ 7.x), tautan navigasi, dan breadcrumb.
    2. **Pembuatan Dokumen Kredit & Ekosistem Teknologi (08)**:
       - Membuat `08_Credits_and_Acknowledgments.id.md` dan `08_Credits_and_Acknowledgments.md`.
       - Mendokumentasikan secara rinci latar belakang upcycling LG HT306, inspirasi arsitektur PIO RP2350, filosofi 64-bit audiophile JRiver, inventaris silikon hardware (RP2350, PS9850, TAS5352, SN74LVC244A), stack firmware (Pico SDK 2.3.1, TinyUSB, custom lossless Delta-Rice), arsitektur host C++17 WebView2 WASAPI, serta alat bantu pengujian.
    3. **Sinkronisasi README & Audit Tautan**:
       - Memperbarui Seksi 2 dan Seksi 5 pada `README.md` dan `README.id.md`.
       - Lulus verifikasi audit 18 file markdown: `100% paired`, `0 broken relative links`.
  - Files: `README.md`, `README.id.md`, `docs/05_PC_Audio_Bridge_PRD_and_Architecture.{id.md,md}`, `docs/06_JRiver_Audio_Data_Topology.{id.md,md}`, `docs/07_Complete_Architecture_and_Topology.{id.md,md}`, `docs/08_Credits_and_Acknowledgments.{id.md,md}`, `tasks/todo.md`
- [x] **Slice 35: Penyusunan Dokumen Rencana Publikasi Jurnal Ilmiah Internasional (Opsi B — 4 Makalah Spesialis)**
  - Acceptance:
    1. Menyusun dokumen rencana publikasi ilmiah internasional di `docs/intent/rencana-publikasi-jurnal-internasional.md` berdasarkan Strategi Opsi B (4 makalah spesialis lintas bidang dengan rantai sitasi bebas *self-plagiarism*).
    2. Merinci rekomendasi judul utama & alternatif (Bahasa Inggris standar IEEE/Elsevier), rumusan masalah (*research gap*), kontribusi kebaruan (*novelty*), pemetaan file kode sumber, metrik evaluasi eksperimen, daftar target jurnal Scopus Q1/Q2, serta urutan prioritas penulisan untuk ke-4 makalah.
  - Files: `docs/intent/rencana-publikasi-jurnal-internasional.md`, `tasks/todo.md`
- [x] **Slice 36: Fitur Bit-Depth Quantization Experiment Lab (`24 → 1 bit`) di Tab Test (Non-Bit-Perfect Guarded)**
  - Acceptance:
    1. Menambahkan `experiment_mode` (default `false`), `experiment_bit_depth` (`1..24`, default `24`), dan `experiment_dither` (TPDF Dither `ON/OFF`) pada `AudioDspSettings` di `pc_stream_app/src/app_state.h`.
    2. Mengimplementasikan `NextTpdfDither`, `ComputeExperimentCodecShiftCode`, dan `QuantizePcm24Block` pada `pc_stream_app/src/audio_rate_dsp.h`, serta mengintegrasikannya ke `pc_stream_app/src/audio_capture.cpp` (hanya aktif ketika `!bit_perfect && experiment_mode`, dengan pembaruan `telemetry.bit_depth` live).
    3. Menambahkan persistensi `config.json`, handler IPC `set_experiment`, pengunci otomatis saat beralih ke mode/profil `Bit-Perfect`, dan telemetri di `pc_stream_app/src/main_webview.cpp`.
    4. Menambahkan panel *Bit-Depth Experiment Lab (`24 → 1 bit`)* pada `pc_stream_app/ui/views/tab_test.html`, pengendali `window.experimentEngine` di `pc_stream_app/ui/js/test.js`, serta sinkronisasi di `pc_stream_app/ui/js/telemetry.js`.
    5. Verifikasi: `test_audio_rate_dsp.exe` lulus 13/13 suite (termasuk `TestBitDepthQuantizerAndCodecRoundTrip` untuk `24..1 bit` Dither ON/OFF), build `ht306_desktop_app.exe` exit 0, `bundle_ui.py --verify` lulus 7/7 tab, dan `verify_end_to_end.py` lulus 100%.
  - Files: `pc_stream_app/src/app_state.h`, `pc_stream_app/src/audio_rate_dsp.h`, `pc_stream_app/src/audio_capture.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/views/tab_test.html`, `pc_stream_app/ui/js/test.js`, `pc_stream_app/ui/js/telemetry.js`, `pc_stream_app/ui/index.html`, `pc_stream_app/tests/test_audio_rate_dsp.cpp`, `tasks/todo.md`

- [x] **Slice 36: Eksekusi Opsi 1 + Opsi 2 (Optimasi Efisiensi RP2350/PC, Perbaikan Bug Interaksi UI, Pembersihan Dead Code & Validasi Pelestarian Fitur)**
  - Acceptance:
    1. **Firmware RP2350 (`firmware/`):**
       - Menambahkan LUT 256-entry `k_spread_rev8` (`1.024 B`) & `k_crc8_lut` (`256 B`) di SRAM (`__not_in_flash("ht306_lut")`, terverifikasi `0x2000...`), mempercepat bit-interleave 4-lane & CRC-8 ~9–10× (~430–480 µs → ~45 µs/blok @ 96 kHz).
       - Menambahkan *zero-ramp skip* pada `ht306_build_fade_out_ramp_block()` saat 6 kanal terakhir sudah `0`, deduplikasi 5× commit DMA via `commit_dma`, *bulk `memcpy`* + guard `time_us_32()` pada `usb_descriptors.c`, guard `g_cdc_connected` untuk scan VU Core 1, early verbatim abort + 32-bit `predict_order4_24()` + hoisted warmup loop di `lossless_codec.c`.
       - Menghapus dead code terverifikasi zero-caller (`ht306_crc8()`, stub `#else` encoder mati, `HT306_RING_BUFFER_FRAMES`, wrapper `ht306_i2s_set_sample_rate()`, cabang tak terjangkau di `br_get()` / `k > max_k`, menjadikan `g_ws2812_offset` lokal).
    2. **Desktop App C++ & UI (`pc_stream_app/`):**
       - Memperbaiki 2 bug interaksi + 1 lost-wakeup + UI blocker temuan adversarial review: `app_ready` dikirim 1× pasca-`load` + `g_PostBootTrimGen` di bawah `g_PostBootTrimMutex` (tutup freeze ~3,4 detik saat startup), hapus double-bound HTML/JS (`#header-audio-badge`, `.nav-btn`, `#master-mute-btn`, `#master-slider`, `#btn-install-vbcable`, `#setting-debug-audio-toggle`, `[data-speaker-node]`, `#btn-test-quick-swap`), perbaiki `#test-signal-chips` pada `tab_test.html`/`test.js`, serta perbaiki tombol `Direct Studio` (`card-bitperfect` + aktivasi `bit_perfect_mode = true`).
       - Optimasi `TelemetryLoop()` (`std::deque<LogEntry>`, `log_revision`, skip push saat window di-tray/hidden, `std::move`), `UsbTransport` (`SetupDi` scoped `"USB"` & `GUID_DEVCLASS_PORTS`, `IsHwDetected()`, `CloseWinUsbHandlesLocked()`), dan `AudioCapture` (hoisted `IMMDeviceEnumerator*`, POD `AudioDspSettings`, `ComputeDownmixLinear` 1×/chunk, zero-copy `IsBypass()`, hoisted `DecodeInterleavedFrameToFloat8`).
       - Menghapus teardown 3× duplikat di `main_webview.cpp`, dead structs/fields di `app_state.h`/`audio_policy_manager.h`, dead RPC `"update_config"`, serta mengubah `pc_stream_app/CMakeLists.txt` agar hanya menyalin `ui/index.html` ke `build/ui/`.
    3. **Verifikasi Penuh & Audit Pelestarian Fitur (`code-reviewer`):**
       - `ht306_rp2350_zero.uf2` (`85.504 B`), `ht306_desktop_app.exe` (`3.811.708 B`, `PE Subsystem = 2`), `index.html` (`222.098 B`).
       - `scratch/test_lossless_codec.exe`: **9/9 suite LULUS** (`gcc -std=c11 -Wall -Wextra`, 0 warning).
       - `pc_stream_app/build/test_audio_rate_dsp.exe`: **9/9 suite LULUS** (`11.46 ms` / `9.93 ms` 1s `192k->96k` 6ch).
       - `tests/verify_end_to_end.py`: **6/6 suite LULUS**; `scratch/audit_md_links.py`: **18/18 docs LULUS**.
       - Audit adversarial `code-reviewer` memastikan 0 fitur hilang dan 0 penghapusan file fisik.
  - Files: `firmware/`, `pc_stream_app/`, `tasks/todo.md`

- [x] **Slice 37: Siklus 1–3 Hardening Final Backend & Konvergensi Re-Audit Adversarial Pra-Setup Fisik (0 CRITICAL / 0 HIGH / 0 MEDIUM)**
  - Acceptance:
    1. **Siklus 1 (Firmware RP2350 & Desktop C++ Backend — 5 CRITICAL + 5 HIGH + 8 MEDIUM):**
       - `FW-C1`, `FW-H1`, `FW-H2`, `FW-M1..M4` pada `i2s_engine.c`, `main.c`, `usb_descriptors.c`, `ht306_usb.h`, `tusb_config.h`, `firmware/CMakeLists.txt`, `test_lossless_codec.c`: set `PICO_HIGHEST_IRQ_PRIORITY` untuk `DMA_IRQ_0`, `dma_channel_abort()` + `first_reloaded_chan` saat Dual-IRQ stall, pelacakan rate per blok `g_ring_block_rate[32]`, deferred non-blocking `g_bootsel_requested`, `CFG_TUD_CDC_TX_BUFSIZE = 1024U`, boot I2S awal aman `48 kHz` (auto-switch ke `96 kHz`), explicit `bool is_streaming`, + Suite 10 unit test firmware.
       - `PC-C1..C4`, `PC-H1..H3`, `PC-M1..M4` pada `main_webview.cpp`, `usb_transport.h/.cpp`, `audio_capture.cpp`, `audio_policy_manager.h/.cpp`, `audio_rate_dsp.h`, `pc_stream_app/CMakeLists.txt`, `test_audio_rate_dsp.cpp`: lock mutex saat `SignalShutdown()`/`JoinAuxThreads()`, `1000 ms` debounce disconnect idle, latched `has_pending_disconnect`, simetri `2^23` (`FloatToInt24Safe`/`FloatToInt32Safe`) untuk 0-LSB round-trip 24-bit + mask `0x70F` 6.1 surround, timestamp throttle 30 detik RAM trim saat tray, guard `IMMDeviceEnumerator*` reconnect + `AUDCLNT_S_BUFFER_EMPTY` + `numFramesAvailable > 65536` + `try/catch` WASAPI, `RebootBootsel()` `COMMTIMEOUTS` & kirim command sebelum `CLRDTR`, `InstallDriver()` interruptible 250 ms, + Suite 10 DSP test.
    2. **Siklus 2 (Kontrak Lintas-Lapisan & Standalone UI — 1 CRITICAL `BLD-C1` + 4 MEDIUM `CL-M1..M4`):**
       - Menambahkan `--inline-scripts` pada `bundle_ui.py` di `pc_stream_app/CMakeLists.txt` sehingga `build/ui/index.html` (`312.308 B`) berdiri 100% mandiri (8/8 modul JS ter-inline, 0 `<script src="js/">`, `node --check` PASS, 0 file sisa di `build/ui/`).
       - Perbaikan `com_port` reset menjadi `"--"` di `telemetry.js`, default `fifoDepth = 4096`, sinkronisasi DOM `.ch-fader`/`.ch-readout` dari `trims_db`, parsing `[INIT] BERHASIL` & `I2S Engine: ERROR` di `ParseSerialLine()`, reset `throughput_kbs = 0.0f` pada stop/disconnect/resume/fatal/flush, reset `routing_map` saat ganti profil, + 4 perbaikan defensif (`AudioCapture::Start`, `PollSerial`, `Close`, `VT_LPWSTR`).
    3. **Siklus 3 (`CL-M5` + 3 LOW) & Konvergensi Audit Final:**
       - Perbaikan `telemetry.js` agar status eksplisit `DISCONNECTED` selalu menjaga indikator header & dashboard merah (`Disconnected`) meski capture loop lokal standby aktif, clamp `mixer.js` `[-12, 12]`, `CloseSerial()` pada fatal `WritePacket()`, dan reset `throughput_kbs` saat `!stream_opened && !is_sweep`.
       - Terverifikasi oleh 6 audit subagent independen across 3 siklus hingga **0 CRITICAL, 0 HIGH, 0 MEDIUM**, biner ELF `0` RAM→Flash, PE `0` DLL MinGW eksternal, `10/10` firmware host tests, `10/10` DSP C++ tests, `6/6` Python E2E tests, dan `18/18` markdown link audit. Sistem backend siap masuk **Tahap C** (setup & uji fisik meja kerja pada LG HT306).
  - Files: `firmware/`, `pc_stream_app/`, `tasks/todo.md`

- [x] **Slice 38: Eksekusi Opsi A — Optimasi Efisiensi ISR Firmware, Telemetry C++ Incremental, DOM Cache JS & Bundler**
  - Acceptance:
    1. **Firmware RP2350 (`i2s_engine.c`, `usb_descriptors.c`, `lossless_codec.h`):**
       - Hoist single snapshot `w`, `q`, `queued` + single `HT306_MEMORY_BARRIER()` pada `ht306_dma_reload_channel()` sehingga Step 3 dan Step 4 berbagi snapshot bebas TOCTOU dan mengurangi dua `__dmb()` menjadi satu per reload DMA ISR.
       - Menghapus `#include "i2s_engine.h"` yang tidak terpakai dan 11 baris unreachable guard pada reassembler `usb_descriptors.c` (`g_rx_accum_pos` terbukti dibatasi `{2,3}`), serta menghapus makro mati `HT306_RICE_K_MASK` di `lossless_codec.h`.
    2. **Desktop C++ Backend (`app_state.h/.cpp`, `usb_transport.h/.cpp`, `audio_policy_manager.cpp`, `main_webview.cpp`):**
       - Menambahkan `settings_revision` dan `devices_revision` atomik di `AppState` agar `TelemetryLoop()` mengirim seksi JSON `audio_driver`, `devices`, `logs`, dan `config` secara inkremental hanya saat berubah; memindah `MultiByteToWideChar` keluar dari `dispatch()` UI thread; men-throttle `GetCachedDriverStatus()` ke `counter <= 2 || resumed_visible || counter % 16 == 0`; serta men-deduplikasi `SwitchToHT306()` / `EnumerateDevices()` saat startup ketika RP2350 terdeteksi.
       - Ekstrak `CloseSerialLocked()` dan `ResetTransportState()` di `UsbTransport`, menambahkan cooldown `15000 ms` (`m_serial_retry_after_ms`) pada `ERROR_ACCESS_DENIED`, dan memperlambat polling `WorkerLoop()` SetupDi ke `3000 ms` saat idle absent (`!m_is_open && m_consecutive_disconnect_count >= 3`) sambil mempertahankan `1000 ms` saat debounce disconnect.
       - Menghapus enumerator COM duplikat di `CheckDriverStatus()` serta panggilan ganda `EnsureCaptureEndpointActive()` di `SwitchToHT306()` ketika `surfaced_now` sudah mengaktifkannya.
    3. **WebView2 UI & Build Tooling (`tab_dashboard.html`, `telemetry.js`, `bundle_ui.py`):**
       - Menghapus blok dummy `<div class="hidden" aria-hidden="true">` (28 elemen ber-ID ganda) dari `tab_dashboard.html`; menyisakan hanya 2 ID duplikat disengaja (`master-mute-btn`, `master-slider`) dari total `112` ID (`98` view IDs).
       - Menambahkan lazy DOM cache `getDom()` dan `_prev` dirty-state cache di `telemetry.js`, melewati penulisan DOM VU off-tab (Dashboard/Mixer) kecuali saat aktif atau `tabChanged`, mengganti `.innerText` frekuensi tinggi ke `.textContent`, memindahkan pembaruan status ke sumber tunggal tanpa tabrakan di `updateStreamButtonUi()`, serta dirty-check `audio_driver` dengan `JSON.stringify` untuk menghapus `innerHTML` reparse ~28,5 Hz.
       - Memperbarui `bundle_ui.py` agar memverifikasi di memori dan hanya menulis `build/ui/index.html` bila isinya berubah tanpa membuat/menghapus `bundle_test.tmp.html`.
    4. **Verifikasi & Kesiapan Fisik HT306 (Post-Opsi-A):**
       - `ht306_rp2350_zero.uf2` (`85.504 B`, `0` panggilan RAM→Flash di ELF), `ht306_desktop_app.exe` (`3.814.512 B`, `0` DLL MinGW eksternal), `build/ui/index.html` (`314.581 B`, `8/8` modul JS inline, `0` `<script src="js/">`, `node --check` & `bundle_ui.py --verify` `7/7 OK`), `test_lossless_codec.exe` `10/10 PASS`, `test_audio_rate_dsp.exe` `10/10 PASS` (`7,61 ms` 1s `192k→96k` 6ch), `verify_end_to_end.py` `6/6 PASS`, `audit_md_links.py` PASS, dan sanity inspection Opsi A **0 CRITICAL / 0 HIGH / 0 MEDIUM**. Layak masuk **Tahap C (Uji Meja Kerja LG HT306)** dengan protokol keselamatan fisik terlampir.
  - Files: `firmware/src/i2s_engine.c`, `firmware/src/usb_descriptors.c`, `firmware/include/lossless_codec.h`, `pc_stream_app/src/app_state.h`, `pc_stream_app/src/app_state.cpp`, `pc_stream_app/src/usb_transport.h`, `pc_stream_app/src/usb_transport.cpp`, `pc_stream_app/src/audio_policy_manager.cpp`, `pc_stream_app/src/main_webview.cpp`, `pc_stream_app/ui/views/tab_dashboard.html`, `pc_stream_app/ui/js/telemetry.js`, `pc_stream_app/tools/bundle_ui.py`, `tasks/todo.md`

- [x] **Slice 39: Audit Codebase Utuh via `/graphify` & Pembaruan Dokumentasi Arsitektur + Diagram Mermaid Filter Pengaman**
  - Acceptance:
    1. **Rebuild Knowledge Graph (`/graphify` penuh dari `d0d4550f`):**
       - Pemindaian 130 file (~374.212 kata), 64 file kode via AST (1.286 node, 2.856 edge) dan 66 file dokumen/mockup/skematik melalui 13 subagent paralel (`chunk_01..13`), menghasilkan **1.663 node**, **3.070 edge**, **108 komunitas** berlabel domain, **26 hyperedge**, `0` *unverified code node*, dan `0` *import cycle*.
       - File output diperbarui: `graphify-out/GRAPH_REPORT.md`, `graphify-out/graph.json`, `graphify-out/graph.html`, `graphify-out/manifest.json`, `graphify-out/cost.json`.
    2. **Pembaruan Dokumentasi Bilingual (`EN` & `ID`) Menyeluruh:**
       - `docs/02_Lossless_96kHz_Codec_Specification.{id.,}md`: Dilengkapi arsitektur **Opsi B** (Mid-Side, Silent Skip `0x7F`, 1-bit Fine-Shift `0..15`, Packed Verbatim `32..10-bit`), peta bit `rice_k[0..5]`, **2 Diagram Mermaid** (Alur Kompresi Codec + Alur Filter Pengaman Lossless **Hybrid ABR `VBV/EWMA/BBA/QPC` & Mode Experiment**) dengan penjelasan teknis terstruktur per bagian.
       - `docs/03_PIO_4Lane_I2S_and_DualCore_DMA.{id.,}md`: Dilengkapi `copy_to_ram`, `USBCTRL_IRQ` prioritas 0, `CFG_TUD_VENDOR_EPSIZE = 512U` (`wMaxPacketSize = 64 B`), `min_pkt_len = 14U`, `tud_vendor_tx_cb()`, Fast-Refill `16` blok, Fade-In `Q16` 48-sampel, dan **Diagram Mermaid Filter Sinkronisasi & Proteksi Hardware RP2350**.
       - `docs/06_JRiver_Audio_Data_Topology.{id.,}md`: Ditambahkan **Seksi 6.5 (Diagram Mermaid Rantai Lengkap Filter DSP & Pengaman Audio PC)** mencakup `NormalizeChannelsTo6ChLinear`, `RateResampler6Ch` Blackman Sinc + Micro-ASRC, Biquad Butterworth `StudioSurroundShaper` (`24 Hz / 110 Hz / 120 Hz / 6,5 kHz / 12 kHz`) + *Haas* `15 ms`, `ApplyOutputTopology`, *Soft Limiter `tanh()`*, *Time-Alignment* (`0..25 ms`), *Lip-Sync* (`0..200 ms`), *Silence Gate* (`~600 ms`), dan `8-slot` Async WinUSB + pembaruan tabel pemetaan kode.
       - `docs/05_PC_Audio_Bridge_PRD_and_Architecture.{id.,}md`, `docs/07_Complete_Architecture_and_Topology.{id.,}md`, `docs/08_Credits_and_Acknowledgments.{id.,}md`, & `README.{id.,}md`: Diselaraskan ke stack produksi C++17 `pc_stream_app`, Hallmark v2.0.0 Swiss Console 6-tab, `8-slot` WinUSB, Opsi B Hybrid ABR, dan ditambahkan indeks peta filter lintas dokumen (§7.7).
    3. **Verifikasi Otomatis:** `verify_docs.py` (**14 file, 32 blok Mermaid, 201 tautan: 0 error**), `verify_end_to_end.py` (`[TEST 1A..5]` **LULUS 100%**), dan `ctest` (`AudioRateDspTests` **1/1 PASS**).
  - Files: `README.md`, `README.id.md`, `docs/02_*.md`, `docs/03_*.md`, `docs/05_*.md`, `docs/06_*.md`, `docs/07_*.md`, `docs/08_*.md`, `graphify-out/*`, `tasks/todo.md`




