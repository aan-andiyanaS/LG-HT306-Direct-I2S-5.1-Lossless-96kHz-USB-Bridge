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

    subgraph BRIDGE["Aplikasi HT306 PC Audio Bridge (User Space)"]
        CAP["Klien WASAPI Real-Time Capture\n(Event-Driven, 48k/96k PCM, Micro-ASRC & Lip-Sync 0..200 ms)"]
        ENC["Encoder Real-Time Adaptive Delta-Rice\n(Order 0/1/2/4 + Wasted-Bits + TPDF Guard, 48 Sampel, CRC-8)"]
        USB_TX["Transmitter WinUSB Async Bulk (4-Slot Overlapped)\n(Batch: 10 Subframe / 4096 B, EP 0x03 OUT + EP 0x83 IN Feedback)"]
        MON["Klien Diagnostik Serial & Detak Jantung\n(Membaca COM4 CDC ACM, Watermark Buffer & Stats)"]
        UI["Antarmuka WebView2 / System Tray + config.json\n(Sample Rate, Throughput, Volume, Delay, Kesehatan Buffer)"]

        VDEV -->|"Audio Stream"| CAP
        CAP -->|"Frame PCM Mentah"| ENC
        ENC -->|"Paket Lossless (0xA55A)"| USB_TX
        MON <-->|"Diagnostik"| UI
    end

    subgraph RP2350["Hardware USB Bridge Waveshare RP2350-Zero"]
        EP["WinUSB Bulk EP 0x03 OUT / 0x83 IN + CDC ACM"]
        C0["Core 0: Tugas USB, Feedback Queue & Reassembler 64-Byte"]
        C1["Core 1: Lossless Unpacker (< 0.03 ms di SRAM)"]
        DMA["DMA Controller Chained Ping-Pong Ring Buffer (128 Blok)"]
        PIO["Mesin PIO0 4-Lane I2S Sinkron (48 / 96 kHz)"]

        USB_TX -->|"Kabel USB (WinUSB)"| EP
        EP --> C0 --> C1 --> DMA --> PIO
        C0 -.->|"Detak Jantung & Stats"| MON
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

### FR-02: Deteksi Otomatis Perangkat & Transport WinUSB Bulk
* **Identitas Hardware Target:** `VID: 0x2E8A`, `PID: 0x4306`.
* **Antarmuka USB:** Interface 2 (Vendor Class), Endpoint `0x03` OUT (Audio Bulk Transfer, batch hingga 10 subframe / 4096 B) dan Endpoint `0x83` IN (USB Feedback untuk *closed-loop Micro-ASRC* pada Desktop Mode).
* **Siklus Hidup Koneksi:**
  - Mendeteksi secara otomatis saat kabel USB RP2350 dipasang atau dicabut.
  - Membuka kembali pipa USB secara otomatis tanpa crash jika kabel sempat terputus.
  - Menggunakan I/O asinkron non-blocking dengan buffer sirkular dan *drain guard* aman.

### FR-03: Kompresi Lossless Delta-Rice Real-Time
* **Ukuran Frame:** 48 sampel per channel per sub-frame (`0,5 ms` pada 96 kHz, `1,0 ms` pada 48 kHz).
* **Format Paket (`HT306_LosslessHeader_t` — 14 Byte):**
  ```
  [Sync Word: 0xA55A (2B)] [Packet Len (2B)] [Seq (1B)] [Flags (1B)] [NumFrames (1B)]
  [Rice K: 6B] [Payload CRC-8: 1B] [Anchor Samples: 18B] [Bitstream Residuals: ~300-450B]
  ```
* **Jaminan Bandwidth (`<= 680 KiB/s`):** Batas aman USB 1.1 TT dipatok pada `<= 348 B/paket @ 96 kHz` dan `<= 696 B/paket @ 48 kHz`. Selama memenuhi plafon, stream dikirim **24-bit penuh (*bit-exact*)**; pada puncak padat yang melewati plafon, encoder melakukan *step-down* bertahap per 2 bit (`shift_code 1..7`, mis. `22-bit` / `20-bit`) dengan **TPDF dither** dan **histeresis ~60 ms** lalu otomatis kembali ke 24-bit penuh.

### FR-04: Integritas Bit-Perfect, Sinkronisasi & Persistensi
* **Pass-Through Audiophile (Bit-Perfect Mode):** Sampel diteruskan murni tanpa perubahan gain/DSP/lip-sync delay, sementara sinkronisasi clock dikendalikan oleh **Hysteretic PLL** hardware RP2350 (`48k step=2`, `96k step=1`).
* **Kontrol Desktop Mode:** Mendukung gain per-kanal, *Studio Surround Shaper*, **AV Lip-Sync Delay (`0–200 ms`, buffer sirkular 6-ch)**, serta **Micro-ASRC** berumpan balik EP `0x83`.
* **Persistensi Konfigurasi:** Pengaturan aplikasi (mode, profil, `active_device_id`, volume, sample rate mode, limiter, `lip_sync_delay_ms`, routing preset/map, trim/mute/solo/phase) disimpan otomatis ke `%APPDATA%\HT306Bridge\config.json` dan dimuat ulang saat startup.

### FR-05: Diagnostik Real-Time & Monitor Serial HUD
* Terhubung secara simultan ke port serial CDC ACM (`COM4`) untuk memantau status hardware RP2350:
  - Detak jantung dan uptime mikrokontroler.
  - Persentase watermark ring buffer DMA dan catatan underrun/overrun.
  - Konfirmasi sample rate aktif (48 kHz vs 96 kHz).

---

## 4. Tech Stack & Struktur Direktori

### Tech Stack
* **Bahasa & Runtime:** Python 3.10+ (CLI/GUI Utama) dengan inti pelengkap C++20 (`pc_streamer`).
* **Audio Capture:** Native Windows WASAPI via `ctypes` (memanggil antarmuka COM `ole32.dll` / `mmdeviceapi.h`) atau `soundcard`.
* **Komunikasi USB:** Memanggil langsung `winusb.dll` dan `setupapi.dll` bawaan Windows (**100% native tanpa perlu install Zadig atau driver libusb pihak ketiga**).
* **Build Executable:** Single-file standalone `.exe` via PyInstaller (pengguna akhir tidak perlu menginstall Python).

### Tata Letak Direktori Proyek
```text
pc_streamer/
├── CMakeLists.txt                 # Konfigurasi build C++ native
├── src/
│   ├── main.c                     # Pengujian harness C streamer
│   └── (implementasi C++)
├── ht306_bridge/                  # Aplikasi Companion Python
│   ├── __init__.py
│   ├── app.py                     # Entry point utama aplikasi (CLI/GUI)
│   ├── audio_capture.py           # Klien penangkap audio WASAPI Loopback / Virtual Sink
│   ├── lossless_encoder.py        # Encoder Delta-Rice real-time 96 kHz 24-bit
│   ├── winusb_transport.py        # Wrapper native winusb.dll untuk endpoint Bulk RP2350
│   ├── cdc_monitor.py             # Pembaca diagnostik serial COM4
│   └── ui_tray.py                 # Icon status System Tray & HUD
├── run_bridge.bat                 # Script peluncur satu-klik
└── tests/
    └── test_bridge_loopback.py    # Uji otomatis pipeline loopback audio
```

---

## 5. Perintah Eksekusi (*Commands*)

```powershell
# 1. Jalankan Aplikasi Bridge pada mode development
python pc_streamer/ht306_bridge/app.py

# 2. Jalankan dengan target device tertentu (misal Virtual Cable)
python pc_streamer/ht306_bridge/app.py --device "CABLE Output" --rate 96000

# 3. Uji Verifikasi End-to-End Encoding & Pipa USB
python tests/verify_end_to_end.py

# 4. Bangun file Executable mandiri Windows (ht306_bridge.exe)
pyinstaller --onefile --name "HT306_Audio_Bridge" pc_streamer/ht306_bridge/app.py
```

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
