# 🎬 LG HT306 Direct-I2S 5.1/7.1 Lossless 96 kHz USB Bridge (`Waveshare RP2350-Zero`)

🌐 **Bahasa:** [English](./README.md) | **Bahasa Indonesia**

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform: RP2350-Zero](https://img.shields.io/badge/MCU-Waveshare%20RP2350--Zero-purple.svg)](https://www.waveshare.com/rp2350-zero.htm)
[![Audio: 96kHz 24-bit 5.1](https://img.shields.io/badge/Audio-96kHz%20%2F%2024--bit%205.1%20Bit--Perfect-success.svg)](docs/05_Lossless_Codec_Specification.id.md)
[![Target DSP: Pulsus PS9850](https://img.shields.io/badge/DSP-Pulsus%20PS9850%20(IC602)-orange.svg)](docs/02_Hardware_Architecture_and_Mod_Guide.id.md)
[![Hardware: LG HT306 Verified](https://img.shields.io/badge/Hardware-LG%20HT306%20Terverifikasi%20(6--Ch%2048%2F96kHz)-2ea44f.svg)](docs/01_System_Architecture_and_Topology.id.md)
[![Tests: 100% Passing](https://img.shields.io/badge/Verification-100%25%20Bit--Exact-brightgreen.svg)](docs/08_Build_Flash_and_Host_Setup.id.md)

> [!TIP]
> **Integrasi Hardware Terverifikasi (`v1.0.0-ht306-integrated`):** Pengujian fisik langsung pada mainboard **LG HT306 (`EAX63554302`)** (`IC602 Pulsus PS9850`) telah berhasil dengan **seluruh 6 speaker diskrit (`FL, FR, C, LFE, SL, SR`) terkonfirmasi akurat 100%** melalui Direct-I2S (`48 kHz` / `96 kHz`), WinUSB *asynchronous* **8-slot**, **Codec Lossless Adaptif Multi-Tahap + Hybrid ABR (`<= 960 KB/s`)**, dan *Hysteretic PLL / Integer Clock Lock*.

**Jembatan Audio Digital Multichannel (*Direct-to-PWM Processor*) berbasis `Waveshare RP2350-Zero` untuk mengubah Home Theater DVD LG HT306 (`HT306SU` / `HT306SF` / `HT306PD`) menjadi sistem Surround 5.1/7.1 murni digital hingga `96 kHz / 24-bit Lossless` dari PC (JRiver Media Center) — sambil tetap mempertahankan 100% fitur Hardware EQ bawaan LG.**

---

## 1. Tentang Proyek Ini

Home Theater **LG HT306** memiliki penguat daya *Full-Digital Class-D* **`330W RMS`** (berbasis prosesor PWM 8-kanal **`Pulsus PS9850` / `IC602`** dan *power stage* **`TI TAS5352`**), namun bawaan pabriknya hanya menyediakan input analog stereo (`AUX` RCA) tanpa input optik/HDMI multichannel.

Proyek ini memotong jalur analog tersebut dan menyuntikkan **6-Channel Digital I2S (`BCK`, `LRCK`, `ADATA0..2`)** secara langsung dari PC ke kaki input **`IC602 (Pulsus PS9850)`** menggunakan **`Waveshare RP2350-Zero`**:
* **100% Murni Digital (*Bit-Perfect*):** Tanpa konversi DAC/ADC analog sedikit pun.
* **Menembus Batas USB 1.1 Full-Speed untuk `96 kHz / 24-bit 5.1`:** Memadatkan aliran `1.728,0 KB/detik` menjadi **`716,1 KB/detik` (`41,4%`)** menggunakan algoritma *Real-Time Lossless Adaptive Order 0/1/2/4 + Wasted-Bits & Escaped Golomb-Rice* (`0 bit error`, latensi `< 0,03 ms` di `Core 1`).
* **EQ Bawaan LG HT306 Tetap Aktif:** Jalur kontrol **`I2C` (`SDA`/`SCL`)** dari chip utama **`MediaTek MT1389MH` (`IC501`)** dibiarkan utuh sehingga seluruh preset **69-Band Hardware EQ** (*Bass Blast, Natural, Pop, Classic, Volume*) tetap berfungsi lewat remote asli LG.

### Pratinjau Visual (Konsol Desktop & Integrasi Hardware)

| Dashboard Desktop HT306 Digital DDC (`96 kHz / 24-bit 5.1`) | `RP2350-Zero` Terhubung ke Mainboard `LG HT306` (`IC602`) |
| :---: | :---: |
| ![Dashboard Desktop HT306 Digital DDC](docs/images/ht306-dashboard-ui.png) | ![RP2350-Zero Terhubung ke Board LG HT306](docs/images/ht306-rp2350-hardware.jpg) |
| *Konsol aplikasi native C++17 WebView2 dengan pemantauan VU 6-kanal real-time, stream lossless `96.0 kHz`, serta telemetri micro-ASRC dan buffer DMA.* | *Modul Waveshare `RP2350-Zero` terpasang di atas mainboard `LG HT306 (EAX63554302)` dengan kabel I2S tersambung ke jajaran resistor damping menuju `IC602 (Pulsus PS9850)`.* |

---

## 2. Cara Kerja & Diagram Arsitektur Garis Besar

Secara ringkas dan sederhana, gambaran besar seluruh alur data audio adalah:

$$\text{Pemutar (JRiver / Windows)} \longrightarrow \text{VB-Cable (Kartu Suara Virtual)} \longrightarrow \text{Aplikasi Desktop HT306} \longrightarrow \text{RP2350-Zero} \longrightarrow \text{Amplifier LG HT306} \longrightarrow \text{6 Speaker}$$

```mermaid
flowchart LR
    subgraph PC["1. Host PC (Windows 10/11)"]
        direction TB
        APP["Aplikasi Pemutar\n(JRiver / Audio Desktop)"]
        VBC["Kartu Suara Virtual\n(VB-Cable 5.1 Sink)"]
        HOST["Aplikasi Desktop HT306\n(DSP + Codec Adaptif + ABR)"]
        APP --> VBC --> HOST
    end

    subgraph MCU["2. Waveshare RP2350-Zero"]
        direction TB
        C0["Core 0: Penerima TinyUSB\n(WinUSB + Feedback EP 0x83)"]
        C1["Core 1: Dekoder Lossless\n(Dekode SRAM Statis)"]
        PIO["DMA Ping-Pong + PIO0\n(I2S Master 4-Lane)"]
        C0 --> C1 --> PIO
    end

    subgraph HT306["3. Mainboard LG HT306"]
        direction TB
        PS["IC602: Pulsus PS9850\n(Prosesor PWM + 69-Band EQ)"]
        TAS["IC701/702: TI TAS5352\n(Amplifier Class-D 330W)"]
        SPK["6 Speaker Fisik (5.1)\n(FL, FR, C, LFE, SL, SR)"]
        PS --> TAS --> SPK
    end

    HOST ==>|"WinUSB Bulk (EP 0x03)"| C0
    PIO ==>|"Resistor 33R (GP2..GP6)"| PS
```

### 4 Tahapan Utama Rantai Alur Audio:
1. **Sumber Audio & Kartu Suara Virtual:** **JRiver Media Center** (atau aplikasi Windows lainnya) memutar audio ke perangkat virtual **VB-Cable** (`LG HT306 Home Theater`). VB-Cable bertindak sebagai "kartu suara virtual" sehingga Windows memiliki target pemutaran resmi.
2. **Aplikasi Desktop HT306 (`ht306_desktop_app.exe`):** Menangkap data audio dari pin rekaman VB-Cable (`LG HT306 Loopback Stream`), menyeragamkan kanal menjadi 5.1 surround, menjaga kestabilan kecepatan sampling aman $\le 96\text{ kHz}$ (48k atau 96k), mengompresi paket secara *lossless*, lalu mengirimkannya ke jalur **WinUSB Bulk (EP 0x03 OUT)**.
3. **Mikrokontroler `Waveshare RP2350-Zero`:** `Core 0` menerima paket USB ke SRAM, `Core 1` membuka kompresi kembali menjadi PCM 32-bit murni secara instan (< 0,03 ms), dan **Mesin PIO0 Multi-Lane I2S** membangkitkan detak sinyal digital fisik (`BCK`, `LRCK`, `ADATA0..2`).
4. **Mainboard LG HT306:** Sinyal I2S masuk ke `Pad B` dari 5 resistor seri menuju **`IC602 (Pulsus PS9850)`**, diolah oleh **69-Band Hardware EQ** bawaan LG (yang dikontrol oleh `MT1389MH` via `I2C` pada mode `AUX`), lalu diperkuat oleh **`TI TAS5352`** langsung ke 6 speaker fisik.

> 📖 **Dokumentasi Detail & Mendalam:**
> * Untuk arsitektur perangkat keras lengkap, proteksi kelistrikan *Anti-Backpowering*, dan pembagian skematik PCB, lihat **[01_System_Architecture_and_Topology.id.md](docs/01_System_Architecture_and_Topology.id.md)**.
> * Untuk rincian alur audio & DSP PC, pencegahan bentrok *WASAPI Exclusive*, dan panduan awam, lihat **[04_PC_Audio_DSP_and_Player_Topology.id.md](docs/04_PC_Audio_DSP_and_Player_Topology.id.md)**.
> * Untuk spesifikasi codec lossless & filter pengaman bandwidth Hybrid ABR, lihat **[05_Lossless_Codec_Specification.id.md](docs/05_Lossless_Codec_Specification.id.md)** dan **[06_Adaptive_ABR_and_Safety_Filters.id.md](docs/06_Adaptive_ABR_and_Safety_Filters.id.md)**.
> * Untuk inspirasi proyek dan daftar lengkap stack teknologi yang digunakan, lihat **[09_Credits_and_Acknowledgments.id.md](docs/09_Credits_and_Acknowledgments.id.md)**.

---

## 3. Ringkasan Pemetaan Pin (`RP2350-Zero` $\rightarrow$ `IC602 Pulsus PS9850`)

| Pin `RP2350-Zero` | Sinyal | Kanal Audio | Titik Sambung di Mainboard LG HT306 (`IC602`) |
| :---: | :--- | :--- | :--- |
| **`GP2`** | `I2S_LRCK` | Word Select (`Fs`) | Via Resistor `33 Ω` $\rightarrow$ Pad Resistor `LRCK` (arah `IC602`) |
| **`GP3`** | `I2S_BCK` | Bit Clock (`64 × Fs`) | Via Resistor `33 Ω` $\rightarrow$ Pad Resistor `BCK` (arah `IC602`) |
| **`GP4`** | `I2S_ADATA0` | **Surround L & Front R** | Via Resistor `33 Ω` $\rightarrow$ Pad Resistor `ADATA0` (arah `IC602`) |
| **`GP5`** | `I2S_ADATA1` | **Front L & Surround R** | Via Resistor `33 Ω` $\rightarrow$ Pad Resistor `ADATA1` (arah `IC602`) |
| **`GP6`** | `I2S_ADATA2` | **Center & Subwoofer (LFE)** | Via Resistor `33 Ω` $\rightarrow$ Pad Resistor `ADATA2` (arah `IC602`) |
| **`GP7` / `GP8` / `GP9`** | Ekspansi | `ADATA3` (7.1) / `MUX` / `IR` | *(Opsional)* Ekspansi 7.1, Switch `74LVC157`, & Remote LG |
| **`GND`** | `Ground` | Referensi Digital (`3.3V`) | Titik **`GND` Digital** di dekat `IC602` pada Mainboard HT306 |

---

## 4. Quick Start (Build, Flash, & Verifikasi)

```powershell
# 1. Jalankan Verifikasi End-to-End (Codec Bit-Perfect, PIO 4-Lane, & USB 64-Byte Reassembly)
python tests/verify_end_to_end.py

# 2. Compile Firmware menjadi ht306_rp2350_zero.uf2 (Membutuhkan Pico SDK v2.0+)
cmake -B firmware/build -S firmware -G Ninja -DPICO_BOARD=pico2 -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build -j

# 3. Build Aplikasi Desktop PC (ht306_desktop_app.exe & test_audio_rate_dsp.exe, w64devkit/MSVC + Ninja)
cmake -B pc_stream_app/build -S pc_stream_app -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build pc_stream_app/build -j
```
* **Cara Flash:** Tahan tombol **`BOOT`** pada `RP2350-Zero` saat mencolokkan USB Type-C ke PC, lalu salin file **`firmware/build/ht306_rp2350_zero.uf2`** ke drive **`RP2350`** yang muncul.
* **Panduan Toolchain & `PATH` Lengkap:** Lihat **[08_Build_Flash_and_Host_Setup.id.md](docs/08_Build_Flash_and_Host_Setup.id.md)** untuk setup `PATH` Windows (`w64devkit` / `.pico-sdk`), unit test C/C++, dan pengaturan `VB-Cable` 96 kHz.

---

## 5. Dokumentasi Teknis Lengkap (`docs/`)

Dokumentasi teknis disusun secara terurut *top-down* (`01..09`) dalam format bilingual beserta Catatan Keputusan Arsitektur (`docs/decisions/`):

| Dokumen | Domain | Isi Penjelasan Detail |
| :--- | :---: | :--- |
| 📄 **[01_System_Architecture_and_Topology.id.md](docs/01_System_Architecture_and_Topology.id.md)**<br>*(EN: [English Version](docs/01_System_Architecture_and_Topology.md))* | Arsitektur & Kelistrikan | Arsitektur utuh hardware & software, proteksi kelistrikan **Anti-Backpowering** (`SN74LVC244A` vs `GP10` auto-Hi-Z), *state machine* urutan daya aman, serta skematik PCB resmi. |
| 📄 **[02_Hardware_Architecture_and_Mod_Guide.id.md](docs/02_Hardware_Architecture_and_Mod_Guide.id.md)**<br>*(EN: [English Version](docs/02_Hardware_Architecture_and_Mod_Guide.md))* | Modifikasi Hardware | Bedah chip mainboard LG HT306, anatomi **5 resistor seri SMD** (*no trace cutting*), serta alasan mode **`AUX`** & settingan **`2 to 5.1 (PLII)` / EQ Bawaan** tidak bentrok dengan sinyal 5.1 PC. |
| 📄 **[03_PC_Audio_Bridge_Architecture.id.md](docs/03_PC_Audio_Bridge_Architecture.id.md)**<br>*(EN: [English Version](docs/03_PC_Audio_Bridge_Architecture.md))* | PRD Aplikasi PC | Dokumen Kebutuhan Produk (PRD) dan spesifikasi arsitektur native C++17 / WebView2 **Aplikasi Perantara Audio PC (`pc_stream_app`)** pada Windows 10/11. |
| 📄 **[04_PC_Audio_DSP_and_Player_Topology.id.md](docs/04_PC_Audio_DSP_and_Player_Topology.id.md)**<br>*(EN: [English Version](docs/04_PC_Audio_DSP_and_Player_Topology.md))* | DSP Audio & Pemutar | Topologi audio Windows/JRiver, dual-endpoint VB-Cable, **rantai filter DSP PC** (`Blackman Sinc`, `Micro-ASRC`, `StudioSurroundShaper`, `Soft Limiter`, `Time-Alignment`, `Silence Gate`), & peta kode. |
| 📄 **[05_Lossless_Codec_Specification.id.md](docs/05_Lossless_Codec_Specification.id.md)**<br>*(EN: [English Version](docs/05_Lossless_Codec_Specification.md))* | Protokol Codec | **Codec Adaptif Multi-Tahap** (`16-in-24`, `Order 0/1/2/4`, Mid-Side, Skip Hening `0x7F`, *Fine-Shift* 1-bit `0..15`, *Packed Verbatim* `32..10b`) serta struktur paket 14-byte `CRC-8` (`48/96 kHz`). |
| 📄 **[06_Adaptive_ABR_and_Safety_Filters.id.md](docs/06_Adaptive_ABR_and_Safety_Filters.id.md)**<br>*(EN: [English Version](docs/06_Adaptive_ABR_and_Safety_Filters.md))* | Pengaman Bandwidth | Pengendali laju **`AdaptiveUsbBudgetController` (`<= 960 KB/s`)**: 7 modul sub-filter (*Silence Gate*, *Mode Experiment*, *VBV*, *EWMA*, *RP2350 BBA*, *QPC TX Stall*, *TPDF + Uji Spekulatif*). |
| 📄 **[07_RP2350_PIO_I2S_and_DualCore_DMA.id.md](docs/07_RP2350_PIO_I2S_and_DualCore_DMA.id.md)**<br>*(EN: [English Version](docs/07_RP2350_PIO_I2S_and_DualCore_DMA.md))* | Firmware RP2350 | Diagram timing **`i2s_multi.pio`**, DMA Ping-Pong `copy_to_ram` SRAM, **Fast-Refill (`16`) & Fade-In Q16**, serta mekanisme **Hysteretic PLL vs Integer Clock Lock**. |
| 📄 **[08_Build_Flash_and_Host_Setup.id.md](docs/08_Build_Flash_and_Host_Setup.id.md)**<br>*(EN: [English Version](docs/08_Build_Flash_and_Host_Setup.md))* | Build & Setup | Panduan kompilasi **firmware (`.uf2`)** dan **aplikasi desktop (`ht306_desktop_app.exe`)**, flashing `RP2350-Zero`, unit test, `VB-Cable` 96 kHz, serta setup **JRiver `DSP Studio`**. |
| 📄 **[09_Credits_and_Acknowledgments.id.md](docs/09_Credits_and_Acknowledgments.id.md)**<br>*(EN: [English Version](docs/09_Credits_and_Acknowledgments.md))* | Referensi & Kredit | Dokumentasi sumber inspirasi, latar belakang *upcycling*, daftar lengkap teknologi, kompatibilitas pemutar media, & lisensi MIT. |

### Catatan Keputusan Arsitektur (`docs/decisions/`)
* **[ADR-001](docs/decisions/ADR-001_Vendor_Bulk_Bridge_Over_UAC2.id.md)** *([EN](docs/decisions/ADR-001_Vendor_Bulk_Bridge_Over_UAC2.md))* — Pemilihan WinUSB Vendor Bulk *User-Space* Dibandingkan USB Audio Class 2.0 (UAC2) Bawaan.
* **[ADR-002](docs/decisions/ADR-002_PC_Companion_Architecture_and_Multi_Device_Isolation.id.md)** *([EN](docs/decisions/ADR-002_PC_Companion_Architecture_and_Multi_Device_Isolation.md))* — Arsitektur Aplikasi Companion, Efisiensi Memori (`< 50 MB`), dan Isolasi Multi-Perangkat.
* **[ADR-003](docs/decisions/ADR-003_JUCE8_WebView2_Modern_Desktop_UI.id.md)** *([EN](docs/decisions/ADR-003_JUCE8_WebView2_Modern_Desktop_UI.md))* — Modernisasi Antarmuka Desktop via Native C++17 + Embedded WebView2 (`< 10 MB` RAM).

---

## 6. Struktur Direktori

```text
HomeTheather/
├── README.md                              # Ringkasan proyek & navigasi utama (Bahasa Inggris)
├── README.id.md                           # Ringkasan proyek & navigasi utama (Bahasa Indonesia)
├── LICENSE                                # Lisensi Open-Source MIT
├── docs/                                  # Dokumentasi teknis mendalam (Bilingual: EN & ID)
├── firmware/                              # Firmware C/PIO untuk Waveshare RP2350-Zero
├── pc_stream_app/                         # Aplikasi desktop native C++ WebView2
├── pc_streamer/                           # Purwarupa streamer audio PC (Python/C++)
└── tests/                                 # Suite verifikasi matematis & simulasi hardware
```

---

## 7. Inspirasi & Referensi Proyek Serupa (*Prior Art*)

* **[`tierneytim/Pico-USB-audio`](https://github.com/tierneytim/Pico-USB-audio):** Pelopor 8-Channel Multi-Lane I2S pada Raspberry Pi Pico (`48 kHz`), yang kami kembangkan lebih lanjut dengan *Core 1 Lossless Order-4 Golomb-Rice Unpacker* agar menembus **`96 kHz / 24-bit 5.1`**.
* **[`xiph/flac`](https://github.com/xiph/flac)** & **[`dbry/WavPack`](https://github.com/dbry/WavPack):** Inspirasi matematis prediktor polinomial linear Orde-4 dan pengodean residual Golomb-Rice.
* **[`raspberrypi/pico-extras`](https://github.com/raspberrypi/pico-extras)** & **[`hathach/tinyusb`](https://github.com/hathach/tinyusb):** Fondasi *Chained Ping-Pong DMA* + `PIO` dan USB Device stack pada `RP2350`.

---

## 8. Lisensi (MIT License)

Proyek ini dilisensikan di bawah **[MIT License](LICENSE)** — bebas digunakan, dimodifikasi, dan dikembangkan untuk keperluan pribadi maupun komersial.
