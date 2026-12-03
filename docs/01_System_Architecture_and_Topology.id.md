# 1. Arsitektur Utuh & Topologi Lengkap Sistem (`LG HT306 Direct-I2S`)

🌐 **Bahasa:** [English](./01_System_Architecture_and_Topology.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) · Berikutnya: **[2. Arsitektur Hardware & Panduan Modifikasi](./02_Hardware_Architecture_and_Mod_Guide.id.md)** · [PC Bridge](./03_PC_Audio_Bridge_Architecture.id.md) · [PC Audio DSP](./04_PC_Audio_DSP_and_Player_Topology.id.md) · [Spesifikasi Codec](./05_Lossless_Codec_Specification.id.md) · [Filter Pengaman ABR](./06_Adaptive_ABR_and_Safety_Filters.id.md) · [PIO & DMA RP2350](./07_RP2350_PIO_I2S_and_DualCore_DMA.id.md)

Dokumen ini menyajikan gambaran **end-to-end** seluruh sistem — mulai dari aplikasi audio di Windows 10/11, transport USB pada `Waveshare RP2350-Zero`, lapisan proteksi **Anti-Backpowering**, hingga skematik aktual mainboard **LG HT306PD (`EAX63554302`)** berdasarkan verifikasi *Service Manual* resmi.

---

## 1.1. Topologi Sistem Utuh (*End-to-End Hardware & Software Architecture*)

Diagram berikut memetakan aliran sinyal audio 6-kanal (`FL, FR, C, LFE, SL, SR`), jalur kontrol/telemetri, dan batas pemisahan catu daya dari PC hingga ke 6 speaker:

```mermaid
flowchart TB
    subgraph PC["1. HOST PC WINDOWS 10/11 (pc_stream_app)"]
        direction TB
        APPS["Aplikasi Pemutar\n(JRiver / Desktop)"] --> VDEV["VB-Cable Virtual Sink\n(48 / 96 kHz 5.1)"]
        APM["AudioPolicyManager\n(Switch Endpoint COM)"] -.->|"Kebijakan"| VDEV
        VDEV --> CAP["AudioCapture\n(Rantai DSP — Dok. 04 §4.5)"] --> ENC["Codec Adaptif + ABR\n(Dok. 05 & Dok. 06)"] --> USBTX["UsbTransport (8-Slot)\n(EP 0x03 OUT / 0x83 IN)"]
        USBTX <-->|"Telemetri"| WEBUI["Hallmark Swiss Console\n(WebView2 SPA 6-Tab)"]
    end

    subgraph MCU["2. WAVESHARE RP2350-ZERO (SRAM copy_to_ram)"]
        direction LR
        TUSB["TinyUSB Stack\n(IRQ Prio 0 | 512B)"] --> REASM["Core 0: Reassembler\n& Umpan Balik EP 0x83"] --> Q1["g_packet_queue[64]"] --> UNPK["Core 1: Dekoder Adaptif\nSRAM (< 0,03 ms)"] --> Q2["g_pio_ring_buffer[128]"] --> DMA["Chained DMA\n(Sync — Dok. 07 §7.4)"] --> PIO["PIO0_SM0\n(4-Lane I2S)"]
        REASM -.->|"VU / Stats"| TUSB
    end

    subgraph PROT["3. ISOLASI ANTI-BACKPOWERING (Lihat §1.3)"]
        direction TB
        OPT_IC["Buffer Hardware I_off\n(SN74LVC244A pada VCC33)"]
        OPT_FW["Firmware GP10 Auto-Hi-Z\n(Alternatif Zero-IC)"]
    end

    subgraph HT["4. MAINBOARD LG HT306PD (PCB EAX63554302)"]
        direction TB
        INJ["Pad Resistor Diangkat (Pad B)\nR648, R647, R631..R633"] --> PS["IC602: Pulsus PS9850\n(69-Band EQ + PWM)"] --> AMP["IC701/702: TI TAS5352\n(330W Class-D)"] --> SPK["6 Speaker (5.1)"]
        MICOM["IC101: MICOM (LC87F5M64A)"] -->|"I2C Utuh"| PS
    end

    USBTX ==>|"USB Bulk + CDC"| TUSB
    PIO ==>|"GP2..GP6 (Seri 33R)"| PROT ==> INJ
```

---

## 1.2. Topologi Skematik Mainboard (`IC501` ↔ `IC201` ↔ Titik Injeksi `IC602`)

Berdasarkan verifikasi skematik *LG HT306PD Service Manual* (`MAIN & AMP (#1)` & `(#2)`), terdapat **dua kelompok resistor seri** di jalur I2S. Resistor yang **wajib diangkat** adalah lima resistor di sisi **`IC602` (`R648, R647, R631, R632, R633`)** agar ADC **`IC201 (CS5346)`** tetap terisolasi bersama `IC501`.

```mermaid
flowchart LR
    subgraph MT["IC501: MediaTek MT1389FE/MH (DVD SoC)"]
        P156["Pin 156 LFE/GPIO -> R545 (100R)"]
        P158["Pin 158 AR/GPIO -> R547 (33R)"]
        P161["Pin 161 ALS/GPIO -> R550 (100R)"]
        P162["Pin 162 CENTER -> R551 (33R)"]
        P160["Pin 160 AL/GPIO1 -> R549 (33R)"]
        P157["Pin 157 ARS/GPIO -> R546 (100R)"]
    end

    subgraph ADC["IC201: CS5346-CQZ (Stereo ADC AUX/Tuner)"]
        A44["Pin 44 MCLK <- R205 (22R)"]
        A42["Pin 42 SCLK <- R203 (22R)"]
        A43["Pin 43 LRCK <- R202 (22R)"]
        A41["Pin 41 SDOUT -> R204 (22R) -> ADC_DATA"]
    end

    subgraph TP["Test Point Hulu (Pad A — Diputus ke IC602)"]
        T_BCK["TP609: BCK\n[R648 47R DIANGKAT]"]
        T_LRCK["TP608: LRCK\n[R647 47R DIANGKAT]"]
        T_D0["TP610: ADATA0\n[R631 100R DIANGKAT]"]
        T_D1["TP611: ADATA1\n[R632 100R DIANGKAT]"]
        T_D2["TP612: ADATA2\n[R633 100R DIANGKAT]"]
    end

    subgraph RP["Injeksi RP2350-Zero (+ Buffer/33R)"]
        G2["GP2 (LRCK) -> 33R"]
        G3["GP3 (BCK) -> 33R"]
        G4["GP4 (ADATA0 SL/FR) -> 33R"]
        G5["GP5 (ADATA1 FL/SR) -> 33R"]
        G6["GP6 (ADATA2 C/LFE) -> 33R"]
        G7["GP7 (ADATA3 7.1) — TIDAK DISAMBUNG"]
    end

    subgraph PS["IC602: Pulsus PS9850 (VDD_IO 3.26V | Core 1.25V)"]
        PS4["Pin 4: SBCK (Pad B)"]
        PS5["Pin 5: SLRCK (Pad B)"]
        PS6["Pin 6: SSDIN0 (Pad B)"]
        PS7["Pin 7: SSDIN1 (Pad B)"]
        PS8["Pin 8: SSDIN2 (Pad B)"]
        PS9["Pin 9: SSDIN3 (NC di PCB)"]
        PS_CTL["Pin 50 SO_SDA, 51 SCK_SCL, 53 nRESET"]
        PS_CLK["Pin 55 XIN, 56 XOUT <-> Crystal X602 (19.2 MHz)"]
    end

    subgraph CTRL["IC101: Audio MICOM (LC87F5M64A)"]
        C_I2C["PWM_DAT -> R638 (100R)\nPWM_CLK -> R637 (100R)\n9830_RESET -> R636 (100R / TP613)"]
        C_IR["RCU_IN (CN103 Pin 5 <- Front IR RC301)"]
    end

    P156 -->|"MCLK"| A44
    P158 -->|"BCK"| A42
    P161 -->|"LRCK"| A43

    P158 --> T_BCK
    P161 --> T_LRCK
    P162 --> T_D0
    P160 --> T_D1
    P157 --> T_D2

    T_BCK -.-x|"Putus Fisik"| PS4
    T_LRCK -.-x|"Putus Fisik"| PS5
    T_D0 -.-x|"Putus Fisik"| PS6
    T_D1 -.-x|"Putus Fisik"| PS7
    T_D2 -.-x|"Putus Fisik"| PS8

    G2 ==>|"Pad B"| PS5
    G3 ==>|"Pad B"| PS4
    G4 ==>|"Pad B"| PS6
    G5 ==>|"Pad B"| PS7
    G6 ==>|"Pad B"| PS8

    C_I2C ==>|"UTUH (EQ, Vol, Unmute)"| PS_CTL
```

> **Catatan Penting Skematik:**
> * Jika menggunakan mode Dual-Mode (`74LVC157`), input `A` (sinyal DVD asli) dapat diambil dari **`TP609`, `TP608`, `TP610`, `TP611`, `TP612`** atau sisi `Pad A` bekas `R648..R633` (dibutuhkan **2× `74LVC157`** untuk 5 jalur).
> * **`GP9` (`REMOCON_TX`)** pada [ht306_control.h](file:///e:/Project/HomeTheather/firmware/include/ht306_control.h#L15) dibiarkan belum disambungkan pada injeksi awal karena jalur `RCU_IN` terhubung ke rel standby `3.7VA`.

---

## 1.3. Topologi Kelistrikan, Domain Daya, & Mekanisme Anti-Backpowering

Diagram di bawah menjelaskan akar masalah *back-powering* (rel `VCC33` turun ke `0V` saat HT306 Standby/Mati sementara RP2350-Zero tetap mendapat `5V` dari USB PC) beserta dua mekanisme isolasi pengaman:

### Arsitektur Domain Daya (`PC Always-On` vs `VCC33 HT306 Switched`)

```mermaid
flowchart LR
    subgraph PWR_PC["Domain PC (Always-On)"]
        USB5["USB VBUS (5V)"] --> RP33["LDO RP2350 (3.3V)"] --> RP_IO["Output GP2..GP6"]
    end

    subgraph PWR_HT["Domain LG HT306 (SMPS -> Mainboard)"]
        AC["Listrik AC 220V"] --> T901["SMPS Standby T901\n(Rel 3.7VA)"]
        AC --> T902["SMPS Utama T902\n(VCC50 / PVDD 34.8V)"]
        T901 --> MIC_P["IC101 MICOM (~3.48V)"]
        T901 --> IC102["IC102 Reg 278R33"]
        MIC_P -->|"V33_CTL\n(ON=HIGH)"| IC102
        IC102 -->|"3.28V ON / 0V Stby"| VCC33["VCC33 -> IC602 VDD_IO"]
    end

    GND_BUS["Star Ground Wajib: RP2350 GND <==> HT306 DGND"]
```

### Cara Kerja Kedua Skema Isolasi Anti-*Backpowering*
* **Skema Utama — IC Buffer Proteksi `I_off` (`SN74LVC244A`, Direkomendasikan):**
  * Catu daya IC buffer diambil khusus dari **rel `VCC33` milik HT306 (`C146+`)**, bukan dari regulator `3,3V` USB PC. Kedua pin *enable* `1OE#` dan `2OE#` diikat ke `GND`, jalur `GP2..GP6` RP2350 masuk ke pin input (`A`), lalu pin output (`Y`) diteruskan melalui resistor seri `33 Ω` menuju Pin `4..8` `IC602`.
  * **Mekanisme kelistrikan:** Saat HT306 **ON (`VCC33 = 3,28V`)**, kelima sinyal I2S diteruskan bersih dengan level logika CMOS/TTL penuh; begitu HT306 **Standby/Mati (`VCC33 = 0V`)**, sirkuit *partial-power-down* (`I_off`) internal `SN74LVC244A` memaksa seluruh pin output `Y` masuk ke **isolasi impedansi tinggi (`Hi-Z`)**, mencegah arus bocor masuk ke `IC602` yang tidak berdaya.
* **Alternatif Zero-IC — Sensor Tegangan `GP10` + Firmware Auto-Hi-Z:**
  * Pantau rel `HT306 VCC33` lewat rangkaian pembagi tegangan (**resistor seri `10 kΩ`** dari `C146+` + **pull-down `100 kΩ`** ke `GND`) yang dihubungkan ke pin input **`GP10` RP2350** (membatasi arus dioda ESD dan menghasilkan `~3,0V` logika `HIGH` saat ON serta `0V` saat Standby).
  * **Mekanisme firmware:** Selama `GP10 == LOW`, firmware menahan seluruh pin `GP2..GP8` pada kondisi input mengambang (`Hi-Z`) dengan LED Biru Standby. Saat `GP10` terbaca `HIGH`, firmware memberi jeda `400 ms` agar inisialisasi `I2C` `IC101` terhadap `IC602` rampung sebelum mengaktifkan `PIO0`; ketika daya kembali ke `0V`, pin langsung dikembalikan ke `Hi-Z`.

---

## 1.4. Diagram State Operasional Aman (*Power Sequencing*)

```mermaid
stateDiagram-v2
    [*] --> BOOT_HIZ: USB PC Terpasang
    BOOT_HIZ: Pin I2S Hi-Z / Terisolasi\nLED Biru Standby | USB Aktif

    BOOT_HIZ --> WAIT_HT306_ON: Pantau VCC33 / GP10
    WAIT_HT306_ON --> HT306_BOOT_DELAY: HT306 ON (VCC33 = 3.28V)
    HT306_BOOT_DELAY: Tunda 300-500 ms\nInisialisasi I2C IC101 Selesai
    HT306_BOOT_DELAY --> I2S_IDLE_ZERO: Aktifkan Output I2S\nKirim g_silence_block

    I2S_IDLE_ZERO --> STREAMING_ACTIVE: Paket EP 0x03 Masuk
    STREAMING_ACTIVE: 48k (Hijau) / 96k (Ungu)\nPIO0 4-Lane + Clock Lock

    STREAMING_ACTIVE --> I2S_IDLE_ZERO: PC Berhenti -> Hening Nol
    STREAMING_ACTIVE --> SAFE_ISOLATE: HT306 Standby (VCC33 = 0V)
    I2S_IDLE_ZERO --> SAFE_ISOLATE: HT306 Standby (VCC33 = 0V)

    SAFE_ISOLATE: Isolasi Instan I_off / Hi-Z\nKoneksi USB Tetap Aktif
    SAFE_ISOLATE --> WAIT_HT306_ON: Siap untuk Nyala Ulang
```

---

## 1.5. Tabel Referensi Cepat Meja Kerja (Pinout, Komponen, & Titik Ukur)

| Jalur / Sinyal | Pin `RP2350-Zero` | Resistor Proteksi | Komponen Asli PCB `EAX63554302` (Diangkat) | Test Point Hulu (`Pad A`) | Tujuan di `IC602 (PS9850)` (`Pad B`) |
| :--- | :---: | :---: | :--- | :---: | :--- |
| **`I2S_LRCK`** | `GP2` | `33 Ω` seri | **`R647`** (`47 Ω`) | `TP608` | **Pin 5** (`SLRCK`) |
| **`I2S_BCK`** | `GP3` | `33 Ω` seri | **`R648`** (`47 Ω`) | `TP609` | **Pin 4** (`SBCK`) |
| **`I2S_ADATA0`** (`SL/FR`) | `GP4` | `33 Ω` seri | **`R631`** (`100 Ω`) | `TP610` | **Pin 6** (`SSDIN0`) |
| **`I2S_ADATA1`** (`FL/SR`) | `GP5` | `33 Ω` seri | **`R632`** (`100 Ω`) | `TP611` | **Pin 7** (`SSDIN1`) |
| **`I2S_ADATA2`** (`C/LFE`) | `GP6` | `33 Ω` seri | **`R633`** (`100 Ω`) | `TP612` | **Pin 8** (`SSDIN2`) |
| **Sense `VCC33` *(Firmware Auto-Hi-Z)*** | `GP10` | `10 kΩ` seri + `100 kΩ` ke `GND` | *(Tidak mengangkat resistor)* | — | Kaki **`+` `C146`** / **`IC102` Pin 2** (`3.28V` ON / `0V` Standby) |
| **`MUX_SELECT` *(Opsi Dual-Mode)*** | `GP8` | Pull-down `10 kΩ` ke `GND` | *(Pakai 2× `74LVC157`, catu `VCC33`)* | — | Pin `Select` kedua IC `74LVC157` |
| **Ground Bersama** | `GND` | Kabel pendek tebal | Titik `DGND` dekat `IC602` | — | Referensi bersama **wajib disolder lebih dulu** |
| **Tidak Dipakai** | `GP7`, `GP9` | — | Pin 9 `IC602` (`SSDIN3`) NC; `RCU_IN` pada `3.7VA` | — | **Jangan disambung** saat injeksi I2S awal |

---

## 1.6. Panduan Pengujian Meja Kerja Sementara (*Bench Testing Direct Injection*)

Untuk pengujian awal sebelum rangkaian proteksi `SN74LVC244A` dipasang permanen, penyambungan langsung `GP2..GP6` ke `Pad B` dapat dijalankan secara aman dengan mengikuti panduan ketat berikut:

### 1.6.1. Aturan Pengkabelan & Resistor Seri
* **Wajib Gunakan Resistor Seri:** Sisipkan resistor **`33 Ω – 100 Ω`** di antara pin `GP2..GP6` dan `Pad B` (misal: `47 Ω` untuk clock `GP2/GP3` dan `100 Ω` untuk data `GP4..GP6`). Jangan pernah menggunakan kawat jumper polos `0 Ω`.
* **Kabel Pendek:** Panjang kawat jumper serabut maksimal **≤ 10 cm** dan seragam.
* **GND Lebih Dahulu:** Solder `GND` `RP2350-Zero` ke `DGND` HT306 sebelum menghubungkan jalur sinyal.

### 1.6.2. Urutan Daya Manual Wajib (*Manual Power Sequencing*)
Karena mesin `PIO0` pada RP2350 memancarkan detak clock aktif `BCK/LRCK` (`3,3V`) begitu dicolok ke PC, urutan berikut **wajib dipatuhi tanpa boleh terbalik**:

```mermaid
sequenceDiagram
    autonumber
    participant HT as LG HT306 (VCC33)
    participant PS as IC602 (Pulsus PS9850)
    participant RP as Waveshare RP2350-Zero
    participant PC as Host PC (USB)

    Note over HT,PC: PROSEDUR MENYALAKAN (POWER-ON)
    HT->>PS: 1. Colok AC 220V & Nyalakan Power ON -> Mode AUX
    HT->>PS: 2. Tunggu 2-3 detik (VCC33 stabil 3.28V, IC101 selesai inisialisasi)
    PC->>RP: 3. BARU colokkan kabel USB Type-C ke PC (RP2350 boot)
    RP->>PS: 4. PIO0 mulai memancarkan I2S ke Pad B (Aman: VCC33 sudah aktif)
    PC->>PS: 5. Putar audio uji coba bertahap (Volume kecil VOL 3-5)

    Note over HT,PC: PROSEDUR MEMATIKAN (POWER-OFF)
    PC->>RP: 6. Hentikan pemutaran audio di PC
    PC->>RP: 7. CABUT kabel USB RP2350 dari PC TERLEBIH DAHULU (RP2350 mati 0V)
    HT->>PS: 8. BARU matikan / Standby-kan HT306 (VCC33 turun ke 0V)
```

> [!CAUTION]
> Jangan pernah mematikan HT306 saat USB RP2350 masih dicolok ke PC, dan jangan menyalakan USB PC saat HT306 masih mati/standby. Kelalaian urutan dapat menyebabkan tegangan `3,3V` dari RP2350 merembes masuk ke `IC602` yang sedang tidak berdaya (*parasitic back-powering*).

---

## 1.7. Peta Lengkap Filter Pengaman & Pengolahan Sinyal (Indeks Lintas Dokumen)

Setiap lapisan sistem memiliki rangkaian filter pengaman dan sinkronisasi tersendiri. Untuk rincian cara kerja beserta parameter teknis di masing-masing subsistem, rujuk dokumen berikut:

| Lapisan Sistem | Cakupan Filter Pengaman & Pengolahan | Dokumen Teknis |
| :--- | :--- | :--- |
| **Rantai DSP Audio PC** | Normalisasi kanal (`1.0..7.1 -> 5.1`), Polyphase Blackman Sinc 64 fase + Closed-Loop `EP 0x83` Micro-ASRC, Biquad Butterworth `StudioSurroundShaper` (`24 Hz / 110 Hz / 120 Hz / 6,5 kHz / 12 kHz`) + *Haas delay* `15 ms`, *fold-down* `ApplyOutputTopology`, *Soft Limiter `tanh()`* (`0,85 -> 0,9885`), *Time-Alignment* (`0..25 ms`), *Lip-Sync* (`0..200 ms`), dan *Silence Gate* (`~600 ms`). | [04. Topologi DSP Audio PC & Pemutar §4.5](./04_PC_Audio_DSP_and_Player_Topology.id.md#45-rantai-lengkap-filter-dsp--pengaman-audio-pada-aplikasi-pc-pc_stream_app) |
| **Protokol Codec Lossless** | Kompresi **Adaptif Multi-Tahap** (deteksi `16-in-24`, lewati kanal hening `0x7F`, *Mid-Side* berpasangan, *1-bit Fine-Shift* `0..15`, prediktor `Order-4/1/2/0`, *Escaped Golomb-Rice* + `CRC-8`, *Packed Verbatim* `32..10b`). | [05. Spesifikasi Codec Lossless §5.3](./05_Lossless_Codec_Specification.id.md#53-pipeline-encoder-multi-tahap-order-4120-shift-mid-side--verbatim-guard) |
| **Penjaga Bandwidth USB (Hybrid ABR)** | **Pipeline 7 Sub-Filter Pengaman**: Gerbang Hening (`~600 ms`) & Jeda Bangun (`250 ms`), Mode Experiment (`1..24 bit`), **VBV *Leaky-Bucket*** (`960 KB/s`), **EWMA Lambat** (`1.040 KB/s`), **BBA RP2350** (`EP 0x83`), **Stall QPC WinUSB**, *TPDF dither*, lantai aman `16-bit`, & Uji Naik Spekulatif `1.500 ms`. | [06. Filter Pengaman Bandwidth & Hybrid ABR §6.2–§6.3](./06_Adaptive_ABR_and_Safety_Filters.id.md#62-arbitrasi-gabungan-4-sensor--mesin-status-kedalaman-bit) |
| **Filter Sinkronisasi & Proteksi RP2350** | Penyatuan paket `0xA55A` + `CRC-8`, penahan awal *Prefill* (`64`) vs pemulihan cepat *Fast-Refill* (`16`), ramp *Fade-In Q16* `48-sampel`, hening nol `g_silence_block`, serta kendali clock ganda (*Hysteretic PLL* vs *Integer Clock Lock* `147,428571 MHz`). | [07. PIO 4-Lane & DMA RP2350 §7.4](./07_RP2350_PIO_I2S_and_DualCore_DMA.id.md#74-mekanisme-filter-sinkronisasi--proteksi-hardware-rp2350-zero) |
| **Isolasi Kelistrikan & Anti-Backpowering** | Buffer Hardware `I_off` (`SN74LVC244A` berdaya `VCC33`) dan Alternatif Sensor Tegangan `GP10` (`10 kΩ / 100 kΩ` auto-Hi-Z), memutus bocoran tegangan `3,3 V` USB ke `IC602` saat HT306 mati. | [01. Topologi Sistem Utuh §1.3 & §1.4](#13-topologi-kelistrikan-domain-daya--mekanisme-anti-backpowering) |
