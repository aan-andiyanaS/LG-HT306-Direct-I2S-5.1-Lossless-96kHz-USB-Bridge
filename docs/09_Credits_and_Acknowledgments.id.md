# 9. Kredit, Inspirasi & Stack Teknologi Proyek

🌐 **Bahasa:** [English](./09_Credits_and_Acknowledgments.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) · Sebelumnya: **[8. Build, Flash & Setup Host](./08_Build_Flash_and_Host_Setup.id.md)** · [Topologi Sistem](./01_System_Architecture_and_Topology.id.md) · [Modifikasi Hardware](./02_Hardware_Architecture_and_Mod_Guide.id.md) · [Codec Lossless](./05_Lossless_Codec_Specification.id.md) · [Filter ABR](./06_Adaptive_ABR_and_Safety_Filters.id.md)

Dokumen ini mendokumentasikan sumber inspirasi, proyek rujukan (*prior art*), latar belakang perancangan, serta inventaris lengkap perangkat keras, firmware, pustaka PC, aset visual/UI (ikon & tipografi), dan perkakas pengembang yang membangun **LG HT306 USB Direct-I2S Hi-Res Audio Bridge**.

---

## 9.1. 💡 Latar Belakang, Inspirasi & Rujukan *Prior Art*

### 1. Penyelamatan & Peningkatan Nilai (*Upcycling*) Home Theater Klasik
Sistem DVD Home Theater 5.1 era 2010-an seperti **LG HT306 (`HT306PD` / `HT306SU` / `HT306SF`)** memiliki prosesor digital dan power amplifier Class-D diskrit berkualitas tinggi:
* Memadukan prosesor audio digital **Pulsus PS9850** (komputasi internal 32-bit, *69-Band Biquad Parametric EQ*, modulasi PWM multisaluran) dengan sepasang power stage **Texas Instruments TAS5352** bertenaga rel tinggi ($P_{\text{VDD}} \approx 35\text{V}$).
* Namun, perangkat tangguh ini sering terbengkalai karena **tidak memiliki input digital HDMI ARC, Optical S/PDIF, maupun USB 5.1**—input eksternal satu-satunya hanya sepasang RCA analog stereo (2.0).
* **Inspirasi Utama:** Membedah skematik resmi mainboard **LG EAX63554302**, memutus jalur I2S dari pemutar DVD MediaTek usang, dan menyuntikkan sinyal digital 6-kanal murni langsung dari PC modern tanpa rugi konversi ganda ADC-DAC—mengubah unit *vintage* menjadi **Kartu Suara Digital 5.1 (`96 kHz / 24-bit`)**.

### 2. Rujukan Proyek Terbuka (*Prior Art*) & Fondasi Codec
* 🔌 **[`tierneytim/Pico-USB-audio`](https://github.com/tierneytim/Pico-USB-audio):** Pelopor transmisi 8-channel multi-lane I2S di Raspberry Pi Pico (`48 kHz`), yang dikembangkan lebih lanjut dengan dekoder lossless SRAM `Core 1` hingga tembus **`96 kHz / 24-bit 5.1`** pada USB 1.1 Full-Speed.
* 🗜️ **[`xiph/flac`](https://github.com/xiph/flac) & [`dbry/WavPack`](https://github.com/dbry/WavPack):** Fondasi matematis prediktor polinomial linear tetap (`Order 0/1/2/4`), korelasi stereo *Mid-Side*, reduksi *Wasted-Bits*, serta pengodean entropi *Golomb-Rice*.
* ⚡ **[`raspberrypi/pico-extras`](https://github.com/raspberrypi/pico-extras) & [`hathach/tinyusb`](https://github.com/hathach/tinyusb):** Rujukan arsitektur *Chained Ping-Pong DMA + PIO* serta stack perangkat USB komposit WinUSB/CDC pada `RP2350`.

### 3. Standar Bit-Perfect & Ekosistem JRiver Media Center
* Dirancang mengikuti filosofi audiophile untuk menjaga keutuhan data dari pemutar media hingga ke modulasi PWM speaker.
* **JRiver Media Center** (*64-bit float DSP Studio*, *Parametric EQ*, dan *Room Correction*) menjadi acuan utama pengujian jangkauan dinamis, pemisahan *WASAPI Exclusive*, dan akurasi pemetaan 6 speaker.

---

## 9.2. 🛠️ Daftar Lengkap Stack Teknologi

### 🔌 A. Perangkat Keras & Komponen Silikon (*Hardware & Silicon*)

| Komponen / Silikon | Produsen / Spesifikasi | Peran dalam Proyek |
| :--- | :--- | :--- |
| **RP2350-Zero** | Waveshare / Raspberry Pi Ltd | Mikrokontroler utama: Dual ARM Cortex-M33 @ 150 MHz (`147,428571 MHz` kunci clock presisi), 520 KB SRAM, USB 1.1 Full-Speed, eksekusi dual-core, mesin state PIO hardware. |
| **Pulsus PS9850** (`IC602`) | Pulsus Technologies | Prosesor Audio Digital & Modulator PWM 6-Ch di mainboard HT306: input langsung 4-lane I2S, EQ biquad 69-band, kontrol volume master/kanal, kristal `19,2 MHz` (`X602`). |
| **TAS5352** (`IC701`, `IC702`) | Texas Instruments | Dual Amplifier Class-D bertenaga rel $P_{\text{VDD}} = 34,8\text{V}$–$37,35\text{V}$ DC (daya total sistem `330W RMS`). |
| **SN74LVC244A** | Texas Instruments | Octal Buffer/Line Driver 3-state dengan proteksi *partial-power-down* $I_{\text{off}}$: Mengisolasi `IC602` dari bocoran *back-powering* saat HT306 mati/standby. |
| **74LVC157** *(Opsi Dual-Mode)* | NXP / TI | Quad 2-input multiplexer kecepatan tinggi untuk berpindah mulus antara pemutar DVD asli dan mode USB PC melalui pin `GP8`. |
| **MediaTek MT1389** (`IC501`) | MediaTek Inc | SoC DVD bawaan HT306: Jalur output I2S-nya diputus lewat 5 resistor SMD (`R648, R647, R631..R633`), sementara jalur `I2C` dibiarkan aktif untuk kontrol remote EQ & volume. |
| **CS5346-CQZ** (`IC201`) & **`278R33`** (`IC102`) | Cirrus Logic / KEC | ADC Stereo AUX/Tuner (`IC201`, dilewati bersih pada injeksi I2S langsung) serta regulator tersaklar `VCC33` (`3,28V`, `IC102`) yang dipantau untuk proteksi anti-*backpowering*. |
| **LC87F5M64A** (`IC101`) | Sanyo / ON Semiconductor | Audio MICOM mainboard: Mengatur urutan boot daya, penerima remote IR depan, mode `AUX`, serta konfigurasi register `I2C` ke `IC602`. |
| **WS2812B Smart RGB LED** | Worldsemi | Indikator status onboard pin `GP16` (🔵 Biru = Standby, 🟢 Hijau = 48 kHz, 🟣 Ungu = 96 kHz, 🔴 Merah = Error). |

---

### ⚙️ B. Arsitektur Firmware Tertanam (`firmware/`)

| Teknologi / Pustaka | Versi / Lisensi | Peran dalam Proyek |
| :--- | :--- | :--- |
| **Raspberry Pi Pico SDK** | v2.3.1 (`BSD-3-Clause`) | Fondasi C/C++ firmware, HAL RP2350, *memory barrier* (`__dmb()`), eksekusi SRAM `copy_to_ram`, dan orkestrasi dual-core (`multicore_launch_core1`). |
| **TinyUSB** | v0.18.0+ (`MIT License`) | Stack USB open-source yang menjalankan USB Composite Device (`WinUSB` Vendor Bulk + Monitor Serial `CDC ACM`). |
| **Microsoft OS 2.0 Descriptors** | Standar Microsoft | Descriptor BOS & registry MS OS 2.0 tertanam agar Windows 10/11 otomatis memasang driver `winusb.sys` tanpa perlu Zadig. |
| **Codec Adaptif Multi-Tahap** | Open-Source Kustom (`MIT`) | Kompresi lossless *real-time*: deteksi otomatis `16-in-24`, prediktor `Order-4/1/2/0`, skip kanal hening `0x7F`, *Pairwise Mid-Side Stereo*, *1-bit Fine-Shift* (`0..15`), dan *Packed Verbatim* (`32..10-bit`). |
| **PIO Assembly (`i2s_multi.pio` & `ws2812.pio`)** | Assembly Kustom (Pico PIO) | Mesin state 32-bit presisi siklus untuk keluaran 4-lane I2S sinkron pada *falling edge* `BCK` (`64 × Fs`) serta sinyal LED RGB `WS2812B`. |
| **Chained Ping-Pong DMA** | DMA Hardware RP2350 | Rantai DMA sirkular SPSC (*Prefill 64*, *Fast-Refill 16*, *Fade-In Q16*, `g_silence_block`, *Hysteretic PLL* vs *Integer Clock Lock*). |

---

### 💻 C. Aplikasi Host Desktop PC (`pc_stream_app/`)

| Komponen / Modul | Teknologi / Lisensi | Peran dalam Proyek |
| :--- | :--- | :--- |
| **Aplikasi Companion C++17** | Native Win32 / C++17 | Bridge host mandiri berkinerja tinggi dengan pemakaian memori rendah (`< 35 MB` RAM) tanpa ketergantungan framework GUI berat. |
| **`webview/webview`** | **MIT License** *(Serge Zaitsev & Steffen André Langnes)* | Pustaka C/C++ *header-only* ([`third_party/webview/webview.h`](../pc_stream_app/third_party/webview/webview.h)) yang menjembatani jendela Win32 dengan Microsoft Edge WebView2. |
| **Microsoft Edge WebView2 SDK** | Microsoft (Lisensi `WebView2`) | Runtime Chromium tertanam berbasis sistem Windows 10/11 bawaan (`third_party/webview2/`). |
| **Windows Core Audio, MMCSS & DWM** | Windows SDK (`ole32`, `mmdeviceapi`, `avrt`, `dwmapi`) | Penangkapan audio WASAPI *event-driven* (`IAudioCaptureClient`), prioritas utas **`Pro Audio` MMCSS** (`avrt.dll`), dan integrasi bingkai gelap jendela Windows (`dwmapi.dll`). |
| **Microsoft WinUSB (`winusb.dll`)** | Windows Kernel Usermode API | Transfer massal asinkron **`8-slot OVERLAPPED`** langsung ke `EP 0x03 OUT` + umpan balik `EP 0x83 IN` dengan pelacakan stall QPC, melewati bug `usbaudio2.sys`. |
| **VB-Audio Virtual Cable** | VB-Audio Software | Terowongan audio virtual yang memisahkan pin pemutaran (`eRender`) untuk penguncian eksklusif dari pin rekaman (`eCapture`) untuk sadapan aplikasi. |
| **Windows Audio Policy Manager** | COM `IPolicyConfig` & Registry | Modul C++ internal untuk menyelaraskan nama endpoint, mengaktifkan pin capture secara paksa, dan memindahkan default audio saat kabel USB dicolok/dicabut. |
| **Mesin DSP Multi-Kanal & Hybrid ABR** | Pure C++17 (`audio_rate_dsp.h`) | Dekoder multi-format (`F32/PCM16/24/32`), resampler *Blackman Sinc* 64 fase + *Micro-ASRC*, `StudioSurroundShaper` biquad Butterworth + *Haas 15 ms*, `ApplyOutputTopology`, *soft limiter `tanh()`*, *Time-Alignment*, dan **Hybrid ABR 7 Sub-Filter + Mode Experiment**. |

---

### 🎨 D. Ikon, Sistem Desain UI & Tipografi

| Aset Visual / Elemen Desain | Sumber / Lisensi | Penggunaan dalam Proyek |
| :--- | :--- | :--- |
| **Ikon Vektor `<svg>` Inline & Logo Kustom** | Aset Vektor Kustom (`MIT`) | Logo merek SVG (`#brand-logo-svg`), indikator kanal 5.1, ikon mixer/routing, dan simbol telemetri yang tertanam langsung di `pc_stream_app/ui/` agar bekerja 100% *offline*. |
| **Ikon Aplikasi Desktop (`ht306.ico`)** | Resource Kustom (`ht306.rc`) | Ikon resmi aplikasi `.exe`, Windows Taskbar, dan judul jendela desktop ([`pc_stream_app/resources/ht306.ico`](../pc_stream_app/resources/ht306.ico)). |
| **Konsol Swiss Hallmark v2.0.0 (`SPA`)** | HTML5 / CSS3 (`oklch`) / Vanilla ES6 JS | Antarmuka responsif 6-tab (`Dashboard`, `Mixer`, `Routing Matrix`, `3D LiDAR Stage`, `Profil & Mode Experiment`, `Sistem & Log`) yang digabungkan oleh `bundle_ui.py`. |
| **Tipografi (`Plus Jakarta Sans` & `JetBrains Mono`)** | SIL Open Font License (`OFL 1.1`) | Font antarmuka sans-serif & monospace untuk angka telemetri presisi (dengan cadangan otomatis ke font sistem `Segoe UI` dan `Cascadia Mono` / `Consolas` saat offline). |
| **Ikon Purwarupa (`Material Symbols Outlined`) & `Google Stitch`** | Google (`Apache 2.0`) | Digunakan pada tahap desain purwarupa UI (`pc_streamer/stitch_design_system_implementation/` & berkas `*.prototype.html`) sebelum UI produksi bermigrasi ke SVG inline offline. |

---

### 🔧 E. Perkakas Pengembang, Build & Pengujian

| Perkakas / Framework | Versi / Peran | Penggunaan dalam Proyek |
| :--- | :--- | :--- |
| **Arm GNU Toolchain & Pico Tools** | `arm-none-eabi-gcc` `15.2` / `picotool` | Kompilasi silang firmware ARM Cortex-M33 dan pengemasan citra `.uf2` (`firmware/CMakeLists.txt`). |
| **CMake, Ninja & `w64devkit`** | CMake `3.20+` / Ninja / MinGW-w64 GCC | Sistem build lintas platform untuk mengompilasi `ht306_desktop_app.exe` di Windows secara ringkas tanpa ketergantungan Visual Studio penuh. |
| **Python 3 & NumPy** | Python `3.10+` | Suite verifikasi end-to-end (`tests/verify_end_to_end.py`), pembundel UI (`bundle_ui.py`), validator dokumentasi/Mermaid, serta purwarupa NumPy (`pc_streamer/`). |
| **CTest & Suite Pengujian Otomatis** | Unit Test & Simulasi Host | Suite uji DSP/ABR C++ (`test_audio_rate_dsp`), codec/DMA C (`test_lossless_codec`), dan simulasi *bit-exact* PIO/USB di Python. |
| **Playwright MCP & Graphify** | Verifikasi UI & Audit Kode | Pengujian interaktif antarmuka WebView2 secara otomatis serta audit graf pengetahuan arsitektur codebase. |
| **Antigravity AI Agent** | Google DeepMind | Orkestrasi arsitektur, penulisan spesifikasi formal, implementasi kode terisolasi, *adversarial review*, dan verifikasi dokumentasi. |

---

## 9.3. 🎵 Pemutar Media & Ekosistem yang Didukung

Audio bridge ini telah teruji dan bekerja optimal pada beragam ekosistem pemutar media:
1. **JRiver Media Center (DSP Studio):** Pemutaran *bit-perfect* melalui **WASAPI Exclusive**, koreksi akustik ruangan (*Room Correction*), crossover subwoofer, serta pemrosesan internal *64-bit float*.
2. **Foobar2000 & Tidal / Pemutar Hi-Res:** Pemutaran audiophile lewat komponen output WASAPI atau endpoint eksklusif.
3. **VLC Media Player & Kodi:** Pemutaran video HD dengan audio 5.1 surround diskrit PCM (hasil dekode Dolby Digital, DTS, AAC 5.1, FLAC 5.1).
4. **Platform Streaming & Game Harian:** YouTube, Spotify, Netflix, Disney+, dan Game PC lewat jalur audio Windows Shared Mode standar.

---

## 9.4. 🙏 Ucapan Terima Kasih & Penghargaan

* **Raspberry Pi Foundation:** Atas rancangan silikon `RP2040` / `RP2350`, Pico SDK, dan subsistem PIO berpresisi tinggi.
* **Waveshare Electronics:** Atas modul `RP2350-Zero` ringkas yang menjadi pengontrol utama jembatan USB-to-I2S.
* **LG Electronics:** Atas desain penguat Class-D **LG HT306** yang kokoh serta publikasi skematik resmi *Service Manual* (`EAX63554302`).
* **Vincent Burel (VB-Audio Software):** Atas perangkat lunak **VB-Audio Virtual Cable** yang memampukan perutean audio virtual dua pintu di Windows.
* **Pulsus Technologies, Texas Instruments & Cirrus Logic:** Atas komponen silikon **`PS9850`**, **`TAS5352`**, **`SN74LVC244A`**, dan **`CS5346`** yang menopang tahap pemrosesan digital hingga isolasi daya.
* **Para Kontributor Open-Source Hulu (`TinyUSB`, `webview/webview`, `Pico-USB-audio`, `FLAC`, `WavPack`):** Atas pustaka, deskriptor USB, dan fondasi algoritmik terbuka yang memungkinkan proyek ini terwujud.

---

## 9.5. 📜 Lisensi Proyek

Seluruh kode sumber firmware, aplikasi host desktop, aset ikon/UI buatan sendiri, skrip pengujian, serta dokumentasi teknis dalam repositori ini dirilis di bawah:

**[MIT License](../LICENSE)**  
Hak Cipta (c) 2026 Tim Pengembang & Kontributor Proyek LG HT306 Audio Bridge.

*(Komponen pihak ketiga tetap tunduk pada lisensi masing-masing, termasuk `Pico SDK` BSD-3-Clause, `TinyUSB` MIT, `webview/webview` MIT, dan lisensi `Microsoft.Web.WebView2` SDK pada `pc_stream_app/third_party/`.)*
