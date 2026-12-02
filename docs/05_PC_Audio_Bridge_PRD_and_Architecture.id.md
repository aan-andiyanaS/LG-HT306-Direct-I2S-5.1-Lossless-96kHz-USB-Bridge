# PRD & Arsitektur Teknis: Aplikasi Jembatan Audio PC (HT306 PC Audio Bridge Companion)

🌐 **Bahasa:** [English](./05_PC_Audio_Bridge_PRD_and_Architecture.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) | [Hardware & Mod Guide](./01_Hardware_Architecture_and_Mod_Guide.id.md) | [Codec 96 kHz](./02_Lossless_96kHz_Codec_Specification.id.md) | [PIO 4-Lane & DMA](./03_PIO_4Lane_I2S_and_DualCore_DMA.id.md) | [Topologi Audio JRiver](./06_JRiver_Audio_Data_Topology.id.md) | [Arsitektur Utuh](./07_Complete_Architecture_and_Topology.id.md) | [Kredit & Stack Teknologi](./08_Credits_and_Acknowledgments.id.md)

> [!NOTE]
> **Evolusi Implementasi Host PC:**
> Dokumen PRD ini mendefinisikan spesifikasi kebutuhan awal dan arsitektur logis bridge audio menggunakan prototipe Python (`pc_streamer/`). Pada rilis produksi saat ini, host desktop companion telah berevolusi menjadi aplikasi native C++17 berkinerja tinggi dengan antarmuka WebView2 (`pc_stream_app/`), sebagaimana tercatat pada [ADR-003](./decisions/ADR-003_JUCE8_WebView2_Modern_Desktop_UI.id.md), [06. Topologi Audio JRiver](./06_JRiver_Audio_Data_Topology.id.md), dan [07. Arsitektur Utuh & Topologi Lengkap](./07_Complete_Architecture_and_Topology.id.md).

---

## 1. Visi & Tujuan Produk (*Objective*)

Membangun aplikasi perantara audio berkinerja tinggi dan ultra-ringan di PC (**`HT306 Audio Bridge`**) untuk Windows 10/11 yang menjembatani audio sistem desktop (YouTube, Spotify, Game, Netflix) serta aplikasi pemutar musik audiophile (JRiver, Foobar2000, Tidal) menuju **LG HT306 Home Theater** melalui mikrokontroler **Waveshare RP2350-Zero** via pipa **WinUSB Bulk**.

### Masalah Utama yang Dipecahkan Secara Tuntas
Implementasi native USB Audio Class 2.0 (UAC2) pada USB Full-Speed (12 Mbps) menyebabkan latensi DPC kernel tinggi, stutter/freeze parah pada seluruh UI Windows, serta matinya layanan audio Windows akibat bug batas waktu (timeout) pada driver `usbaudio2.sys`. **HT306 PC Audio Bridge** menuntaskan masalah ini secara permanen:
- **Zero Kernel Hang:** Berkomunikasi murni via driver standar Microsoft `WinUSB` (`winusb.sys`) di *user-space* tanpa menyentuh kernel audio.
- **Pengalaman Audio Windows Alami:** Windows mendeteksi perangkat pemutar audio resmi (*"Speakers (LG HT306 Home Theater)"* via Virtual Audio Device / WASAPI Loopback). Pengguna dapat mengatur volume melalui slider taskbar Windows, tombol keyboard volume/mute, dan mixer volume per-aplikasi.
- **100% Bit-Perfect 96 kHz 5.1 Surround:** Menggunakan kompresi lossless real-time Delta-Rice (~716 KB/s vs 1.728 KB/s mentah) dengan jaminan kontrol aliran hardware ACK/NAK dan latensi sangat rendah (`< 5 ms`).

---

## 2. Arsitektur Sistem & Alur Data End-to-End

```mermaid
flowchart TD
    subgraph WIN["Sub-sistem Audio Host Windows 10/11"]
        APP["Seluruh Aplikasi Windows\n(YouTube, Spotify, Games, VLC, JRiver)"]
        VOL["Kontrol Audio Windows\n(Slider Volume Taskbar & Tombol Media Keyboard)"]
        VDEV["Default Playback Device / Virtual Sink\n('LG HT306 Home Theater' via VB-Cable / WASAPI)"]
        APP --> VOL --> VDEV
    end

    subgraph BRIDGE["Aplikasi HT306 PC Audio Bridge (Native C++17 User Space — pc_stream_app)"]
        CAP["Penangkap WASAPI Real-Time + Rantai Filter DSP\n(48k/96k Sinc+ASRC, StudioSurroundShaper, Limiter,\nTime-Alignment 0..25ms, Lip-Sync 0..200ms, Topology)"]
        ENC["Encoder Lossless Opsi B & Hybrid ABR\n(Mid-Side, Skip 0x7F, Fine-Shift 1-bit, Verbatim 32..10b\nVBV 960 KB/s + EWMA + BBA + QPC | Mode Experiment)"]
        USB_TX["Transmitter WinUSB Async Bulk (8-Slot OVERLAPPED)\n(Batch <= 6 Subframe / 3.584 B, EP 0x03 OUT + EP 0x83 IN)"]
        MON["Klien Diagnostik Serial & Umpan Balik\n(Port CDC ACM + Sensor Stall QPC & Telemetri Ring)"]
        UI["Konsol Swiss Hallmark WebView2 (6 Tab + Stage 3D)\n(%APPDATA%\\HT306Bridge\\config.json + System Tray)"]

        VDEV -->|"Audio Stream"| CAP
        CAP -->|"Frame PCM 24-bit"| ENC
        ENC -->|"Paket Lossless (0xA55A)"| USB_TX
        MON <-->|"Telemetri & Kontrol"| UI
    end

    subgraph RP2350["Hardware USB Bridge Waveshare RP2350-Zero (SRAM copy_to_ram)"]
        EP["WinUSB Bulk EP 0x03 OUT / EP 0x83 IN + CDC ACM"]
        C0["Core 0: USBCTRL_IRQ (Buf RX 512B), Reassembler 14B & ACK EP 0x83"]
        C1["Core 1: Dekoder Lossless Opsi B (< 0,03 ms di SRAM)"]
        DMA["DMA Controller Ping-Pong (128 Blok, Fast-Refill 16, Fade-In Q16)"]
        PIO["Mesin PIO0 4-Lane I2S (147,43 MHz Exact Integer Clock Lock)"]

        USB_TX -->|"Kabel USB (WinUSB)"| EP
        EP --> C0 --> C1 --> DMA --> PIO
        C0 -.->|"Umpan Balik Antrean & Stats"| MON
    end

    subgraph HT306["Hardware Mainboard LG HT306"]
        PS["IC602: Pulsus PS9850 (69-Band EQ + ASRC 192kHz)"]
        TAS["IC701/IC702: TI TAS5352 (330W RMS Class-D Power Stage)"]
        SPK["6 Speaker: Front L/R, Surround L/R, Center, Subwoofer (5.1)"]

        PIO -->|"BCK, LRCK, ADATA0/1/2/3"| PS
        PS --> TAS --> SPK
    end
```

---

## 3. Spesifikasi Fungsional (FR)

### FR-01: Mesin Penangkapan Audio Windows (WASAPI Engine)
* **Mode yang Didukung:**
  1. **Mode Virtual Device Sink (Rekomendasi Utama):** Menangkap stream dari perangkat virtual (misal driver VB-CABLE resmi WHQL) yang disetel sebagai default playback. Mengisolasi suara HT306 agar tidak keluar di speaker internal laptop/monitor.
  2. **Mode System Loopback (Instan/Zero-Install):** Menangkap audio langsung dari render endpoint default aktif menggunakan flag `AUDCLNT_STREAMFLAGS_LOOPBACK`.
* **Karakteristik Latensi:** Menggunakan penanganan *event-driven* dengan durasi buffer antara `3 ms` hingga `10 ms`.
* **Format yang Diterima:** Menerima 48.000 Hz dan 96.000 Hz, 16-bit, 24-bit, serta 32-bit float PCM; dinormalisasi secara otomatis menjadi 24-bit signed integer untuk encoder.

### FR-02: Deteksi Otomatis Perangkat & Transport WinUSB Async 8-Slot
* **Identitas Hardware Target:** `VID: 0x2E8A`, `PID: 0x4306`.
* **Antarmuka USB:** Interface 2 (Vendor Class), Endpoint `0x03` OUT (Audio Bulk Transfer, **`8` slot asinkron `OVERLAPPED`**, batch hingga **`6 subframe / 3.584 B`**) dan Endpoint `0x83` IN (Umpan balik USB untuk *Micro-ASRC*, status *Integer Clock Lock*, dan kendali antrean BBA).
* **Siklus Hidup Koneksi & Stall:**
  - Mendeteksi pemasangan, pencabutan kabel USB, serta transisi Sleep/Wake Windows (`HandleSystemResume()` membatalkan & menguras antrean `OVERLAPPED` dengan aman).
  - Mengukur utang jeda penjadwalan driver host memakai `QueryPerformanceCounter` (`>= 10 ms` akumulatif / `>= 16 ms` tunggu tunggal, peluruhan `-3 ms`).

### FR-03: Kompresi Lossless Opsi B & Kontrol Anggaran Hibrida (`AdaptiveUsbBudgetController`)
* **Ukuran Frame:** 48 sampel per channel per sub-frame (`0,5 ms` pada 96 kHz, `1,0 ms` pada 48 kHz).
* **Fitur Kompresi Opsi B:** Prediktor adaptif `Order-4/1/2/0`, lewati kanal hening `0x7F` (`0` bit), *Pairwise Mid-Side Stereo* (`FL/FR`, `SL/SR`), *1-bit Fine-Shift* (`0..15` via `flags[7:5]` + `rice_k[0]` Bit 7), dan mode cadangan *Packed Verbatim* (`32b 1.166 B / 24b 878 B / 16b 590 B / 12b 446 B / 10b 374 B`).
* **Jaminan Bandwidth Hibrida (`<= 960 KB/s`):** Memadukan **VBV Leaky-Bucket** (`960 KB/s`, turun 1-bit di `8.192 B` / 2-bit di `16.384 B`), **EWMA Lambat** (`> 1.040 KB/s`), **BBA RP2350** (`Q < 24` / `< 12` / `>= 42`), dan **QPC TX Stall**. Selama ruang bandwidth cukup, stream dikirim **24-bit penuh (*bit-exact*)**; saat beban berlebih menetap, presisi turun bertahap per **1-bit memakai TPDF dither** paling rendah sampai **lantai `16-bit`**, lalu pulih pasca stabil **`1.500 ms`** (`<= 950 / <= 915 KB/s`), disertai **`Mode Experiment` (`1..24 bit`)** di antarmuka UI.

### FR-04: Integritas Bit-Perfect, Rantai Filter DSP & Persistensi
* **Pass-Through Audiophile (Bit-Perfect Mode):** Sampel diteruskan murni tanpa perubahan gain/biquad/fold-down/time-alignment/lip-sync, sementara sinkronisasi clock dikendalikan oleh **Hysteretic PLL** hardware RP2350 (`48k step=2`, `96k step=1`).
* **Rantai Filter Desktop & Direct DSP:** Mencakup bank biquad Butterworth `StudioSurroundShaper` (`LFE 24–110 Hz`, `Surround 120 Hz–6,5 kHz + Haas 15 ms` atau mode diskrit `24 Hz HPF + 12 kHz LPF`), `ApplyOutputTopology` (`2.0..5.1`), soft limiter `tanh()`, *Time-Alignment* (`0..25 ms`), **AV Lip-Sync Delay (`0–200 ms`)**, serta **Micro-ASRC** berumpan balik `EP 0x83`.
* **Persistensi Konfigurasi:** Pengaturan aplikasi disimpan otomatis ke `%APPDATA%\HT306Bridge\config.json` (profil, matriks routing, geometri speaker, `experiment_mode` / `experiment_bit_depth`, kunci sample rate, bahasa UI) dan dimuat ulang saat startup.

### FR-05: Diagnostik Real-Time & Monitor Serial HUD
* Terhubung secara simultan ke port serial CDC ACM (`COM4`) untuk memantau status hardware RP2350:
  - Detak jantung dan uptime mikrokontroler.
  - Persentase watermark ring buffer DMA dan catatan underrun/overrun.
  - Konfirmasi sample rate aktif (48 kHz vs 96 kHz).

---

## 4. Tech Stack Produksi & Struktur Direktori (`pc_stream_app/`)

### Tech Stack Produksi
* **Host Native & Mesin Audio:** C++17 (`ht306_desktop_app.exe`), Win32 + COM (`ole32.dll` / `mmdeviceapi.h` / `audioclient.h`) pada utas **MMCSS `Pro Audio`** dengan pemakaian RAM rendah (`< 35 MB`).
* **Komunikasi USB:** Pemanggilan native langsung ke `winusb.dll` + `setupapi.dll` (**`8-slot` I/O asinkron `OVERLAPPED`**, tanpa perlu Zadig berkat descriptor Microsoft OS 2.0 di firmware).
* **Antarmuka Desktop:** **Microsoft Edge WebView2** merender bundel tunggal **Hallmark v2.0.0 Swiss Console** (**6 tab**: Dashboard, Mixer, Routing Matrix, Tes Akustik 3D Point-Cloud, Profil & Mode Experiment, Sistem & Log Diagnostik) lewat `bundle_ui.py`.
* **Purwarupa Awal (`pc_streamer/`):** Purwarupa Python 3.10+ & test harness C yang dipertahankan sebagai referensi dan penguji validasi.

### Struktur Direktori Aplikasi PC
```text
pc_stream_app/
├── CMakeLists.txt                   # Build C++17 desktop companion + target unit test CTest
├── src/
│   ├── main_webview.cpp             # Jendela Win32, WebView2 JSON-RPC, PolicyWorker, hook Sleep/Wake
│   ├── app_state.h / .cpp           # Snapshot POD aman-utas, telemetri, log & persistensi config.json
│   ├── audio_capture.h / .cpp       # Loop WASAPI eCapture/eRender, rantai filter 6-ch & batch USB
│   ├── audio_rate_dsp.h             # Polyphase Blackman Sinc/ASRC, StudioSurroundShaper, Hybrid ABR
│   ├── usb_transport.h / .cpp       # WinUSB asinkron 8-slot EP 0x03/0x83 + sensor QPC + CDC monitor
│   ├── audio_policy_manager.h/.cpp  # Aktivasi pin VB-Cable via COM IPolicyConfig & alih default
│   └── audio_endpoint_helper.h/.cpp # Enumerasi perangkat audio Windows MMDevice
├── tools/bundle_ui.py               # Minifier & penyatu index.html tunggal beserta verifikator aset
├── ui/                              # Kode sumber modular Swiss Console (6 tab + Stage 3D Canvas)
└── tests/test_audio_rate_dsp.cpp    # Unit test: resampler, shaper, ABR VBV/EWMA/BBA/QPC & codec
```

---

## 5. Perintah Build & Verifikasi

```powershell
# 1. Konfigurasi & build Aplikasi Desktop Native C++17 (w64devkit / Ninja)
cmake -B pc_stream_app/build -S pc_stream_app -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build pc_stream_app/build --target ht306_desktop_app test_audio_rate_dsp

# 2. Bundel UI tunggal & verifikasi integritas skrip
python pc_stream_app/tools/bundle_ui.py --inline-scripts --verify

# 3. Jalankan unit test C++ DSP/ABR/Codec + verifikasi End-to-End Python
ctest --test-dir pc_stream_app/build --output-on-failure
python tests/verify_end_to_end.py
```

*(Lihat [04. Panduan Build, Flash & Setup JRiver](./04_Build_Flash_and_JRiver_Setup.id.md) untuk pengaturan `PATH` lengkap termasuk kompilasi firmware `arm-none-eabi-gcc` dan `test_lossless_codec`.)*

---

## 6. Standar Gaya Kode (*Code Style*)

- **Clean Code:** Fungsi kecil yang melakukan satu hal pada satu tingkat abstraksi. Penamaan kata kerja untuk operasi, kata benda untuk objek status.
- **Prinsip Ponytail:** Mengutamakan DLL bawaan sistem operasi Windows (`winusb.dll`, `ole32.dll`) sebelum menambah dependensi library berat pihak ketiga.
- **Type Annotations:** Memberikan type hint lengkap pada seluruh fungsi publik.

---

## 7. Batasan Kerja (*Boundaries*)

| Kategori | Aturan |
| :--- | :--- |
| **Selalu Lakukan** | Verifikasi checksum CRC-8 pada setiap paket; reset buffer saat sample rate berganti; tangani pencabutan kabel USB secara anggun; catat jumlah frame drop. |
| **Tanyakan Dulu** | Menambah framework audio berat eksternal (seperti PortAudio / JUCE); mengubah sync word (`0xA55A`); mengubah urutan pemetaan channel. |
| **Jangan Lakukan** | Jangan menggunakan kompresi lossy (seperti MP3/AAC); jangan melakukan upmixing/audio mixing palsu; jangan menginstall driver kernel unsigned. |

---

## 8. Kriteria Keberhasilan (*Success Criteria*)

1. **Zero PC Lag:** Menjalankan aplikasi bridge menghasilkan 0% stuttering UI Windows, nol lonjakan latensi DPC, dan 0 frame drop selama 2 jam pemutaran kontinyu.
2. **Kemurnian Suara (Bit-Perfect):** Terverifikasi secara matematis dengan 0 bit error.
3. **Latensi Sangat Rendah:** Delay transmisi audio end-to-end di bawah `10 ms` (bebas delay lip-sync saat menonton video/film).
4. **Efisiensi Bandwidth:** Throughput USB selalu berada di bawah `850 KB/s`.
5. **Integrasi Windows:** Slider volume taskbar dan tombol mute Windows mengontrol suara secara alami.
