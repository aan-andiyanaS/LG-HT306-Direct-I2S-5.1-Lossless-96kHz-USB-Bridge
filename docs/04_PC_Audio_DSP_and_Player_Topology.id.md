# 4. Topologi Pipeline Audio PC, Engine DSP & Pemutar (`VB-Cable` / JRiver)

🌐 **Bahasa:** [English](./04_PC_Audio_DSP_and_Player_Topology.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) · Sebelumnya: **[3. Arsitektur Aplikasi Bridge PC](./03_PC_Audio_Bridge_Architecture.id.md)** · Berikutnya: **[5. Spesifikasi Codec Lossless](./05_Lossless_Codec_Specification.id.md)** · [Setup Build & Host](./08_Build_Flash_and_Host_Setup.id.md)

Dokumen ini menjelaskan bagaimana audio dari aplikasi Windows atau **JRiver Media Center** berjalan melewati **VB-Cable**, diproses oleh rantai DSP **Aplikasi Desktop HT306 (`pc_stream_app`)**, lalu dikirim lewat USB ke **Waveshare RP2350-Zero** hingga berbunyi di ke-6 speaker **Home Theater LG HT306**.

Penjelasan disusun dari gambaran awam hingga rincian mekanisme tiap filter DSP dan daftar file kode sumbernya untuk pengembang.

---

## 4.1. Gambaran Sederhana dalam Satu Kalimat

Secara garis besar, alur suara di dalam komputer bekerja sebagai berikut:

> **Pemutar (JRiver / Windows)** mengirim suara ke **VB-Cable** (*kartu suara virtual*) → **Aplikasi Desktop HT306** menangkap, mengolah DSP, dan memadatkan datanya → **WinUSB Bulk (`EP 0x03`)** meneruskannya ke **RP2350-Zero** → **`PIO0` 4-Lane I2S** menggerakkan **6 speaker fisik LG HT306**.

### Mengapa Tidak Langsung dari Pemutar ke RP2350?
* **RP2350-Zero** menggunakan protokol data USB deterministik khusus (**WinUSB Bulk**) alih-alih menyamar sebagai kartu suara standar Windows (UAC2), sehingga bebas dari lonjakan latensi DPC driver audio kernel pada USB Full-Speed.
* Karena Windows tidak memunculkan perangkat WinUSB sebagai output audio standar, **VB-Cable** berperan sebagai **kartu suara virtual** target untuk JRiver, Foobar2000, Kodi, maupun suara sistem Windows.
* **Aplikasi Desktop HT306** bertugas sebagai jembatan *real-time*: menyamakan susunan kanal (`1.0..7.1 -> 5.1`), menjaga *sample rate* aman hardware (`<= 96 kHz`), menjalankan filter DSP spasial opsional, mengompresi data secara lossless, dan mengirimkannya stabil melalui `EP 0x03`.

---

## 4.2. Diagram Topologi Alur Data Audio

Diagram berikut memperlihatkan perjalanan data dari sumber pemutar hingga keluar di 6 speaker ruangan:

```mermaid
flowchart TB
    subgraph S1["1. JRiver Media Center / Windows Audio"]
        direction LR
        JR_FILE["Sumber Audio\n(2.0 atau 5.1 PCM)"] --> JR_DSP["DSP Pemutar / Mixer\n(mis. JRiver 64-Bit)"] --> JR_OUT["Output WASAPI\n(Exclusive / Shared)"]
    end

    subgraph S2["2. Terowongan Virtual VB-Cable"]
        direction LR
        VBC_IN["Pintu Masuk (Playback)\n'LG HT306 Home Theater'"] --> VBC_PIPE["Cermin Driver WDM"] --> VBC_OUT["Pintu Keluar (Recording)\n'LG HT306 Loopback Stream'"]
    end

    subgraph S3["3. Aplikasi Desktop HT306 (pc_stream_app)"]
        direction LR
        APP_POLICY["AudioPolicyManager\n(Penjaga Endpoint COM)"] -.->|"Aktifkan"| VBC_OUT
        APP_CAP["Capture WASAPI"] --> APP_DSP["Rantai Filter DSP\n(Lihat §4.5)"] --> APP_PACK["Codec Adaptif + ABR\n(Dok. 05 & 06)"] --> APP_USB["WinUSB 8-Slot\n(EP 0x03 OUT)"]
    end

    subgraph S4["4. RP2350-Zero & Amplifier LG HT306"]
        direction LR
        RP_RX["Core 0: USB RX\n& Reassembler"] --> RP_DEC["Core 1: Dekoder\nSRAM"] --> RP_I2S["PIO0 4-Lane I2S\n& Chained DMA"] --> LG_AMP["IC602 PS9850\n+ TI TAS5352"] --> SPK["6 Speaker (5.1)"]
    end

    JR_OUT ==>|"Aliran Audio"| VBC_IN
    VBC_OUT ==>|"eCapture (Tanpa Bentrok)"| APP_CAP
    APP_USB ==>|"USB Bulk (0xA55A)"| RP_RX
```

---

## 4.3. Bagaimana "WASAPI Exclusive Mode" Berjalan Tanpa Suara Hilang

Mengaktifkan **WASAPI Exclusive Mode** di JRiver sebelumnya membuat meter VU aplikasi mati atau audio hilang. Bayangkan **VB-Cable sebagai terowongan dengan dua pintu terpisah**:

1. **Pintu Masuk (*Playback Pin / `LG HT306 Home Theater`*)**: Tempat aplikasi pemutar mendorong audio masuk ke Windows.
2. **Pintu Keluar (*Recording Pin / `LG HT306 Loopback Stream`*)**: Tempat driver WDM menggandakan audio masuk agar bisa ditangkap aplikasi perekam.

* **Bentrok Lama:** Di mode **WASAPI Exclusive**, JRiver mengunci **Pintu Masuk** sehingga permintaan *loopback playback* pada pintu yang sama langsung ditolak Windows dengan `AUDCLNT_E_DEVICE_INVALIDATED` (`0x88890004`). Selain itu Windows kerap membiarkan **Pintu Keluar** nonaktif secara default.
* **Solusi Terpisah:** `AudioPolicyManager` memanfaatkan COM Windows (`IPolicyConfig`) untuk memastikan **Pintu Keluar (`LG HT306 Loopback Stream`)** selalu aktif dan tidak ter-mute, lalu menangkap eksklusif dari `eCapture` sementara JRiver bebas mengunci `eRender`.

```mermaid
sequenceDiagram
    autonumber
    actor USER as Pengguna
    participant JR as Pemutar (mis. JRiver)
    participant VIN as VB-Cable Masuk (LG HT306 Home Theater)
    participant VOUT as VB-Cable Keluar (LG HT306 Loopback Stream)
    participant APP as Aplikasi Desktop HT306
    participant RP as RP2350-Zero & LG HT306

    Note over APP,VOUT: Tahap 1: Persiapan Otomatis Saat Aplikasi Jalan
    APP->>VOUT: Pastikan Pintu Keluar aktif & tidak di-Mute di Windows
    APP->>VOUT: Buka saluran penangkap suara (Standby menunggu audio)

    Note over USER,RP: Tahap 2: Pengguna Memutar Audio
    USER->>JR: Tekan Play
    JR->>VIN: Kunci Pintu Masuk dengan Mode WASAPI Exclusive (48k / 96k)
    JR->>VIN: Kirim aliran audio hasil olahan 64-bit DSP Studio
    VIN->>VOUT: Driver VB-Cable langsung meneruskan audio ke Pintu Keluar

    Note over APP,RP: Tahap 3: Pengolahan & Pengiriman ke Hardware
    VOUT-->>APP: Data suara masuk ke Aplikasi (Meter VU bergerak)
    APP->>APP: Samakan jadi 6 kanal 5.1 & jaga sample rate maksimal 96 kHz
    APP->>APP: Kemas data tanpa kurangi kualitas (Codec + Guard ABR)
    APP->>RP: Kirim via kabel USB Type-C (WinUSB Bulk EP 0x03)

    Note over RP: Tahap 4: Suara Keluar ke Speaker Fisik
    RP->>RP: Buka kemasan audio & ubah LED (Hijau 48k / Ungu 96k)
    RP->>RP: Ubah jadi sinyal I2S ke Chip LG HT306 -> 6 Speaker Berbunyi
```

---

## 4.4. Pemrosesan "64-Bit" & Penyelarasan Sample Rate Otomatis

### Apa Maksud "64-Bit" di JRiver? Apakah Aman?
* Keterangan **64-bit** di JRiver (*64-bit audio engine / DSP Studio*) hanya menunjuk pada **ketelitian komputasi internal** saat menghitung Equalizer, volume digital, dan penundaan ruang sehingga perhitungan bebas galat pembulatan.
* Saat keluar menuju Windows/VB-Cable, JRiver menurunkannya ke PCM **24-bit atau 32-bit**, lalu `pc_stream_app` meneruskannya utuh ke **Pulsus PS9850**. Engine 64-bit di JRiver **100% aman dan dianjurkan**.

### Penyesuaian Sample Rate Otomatis (`48 kHz` vs `96 kHz`)
Hardware `RP2350-Zero` dan `Pulsus PS9850` beroperasi paling stabil pada **`48 kHz`** atau **`96 kHz`**. Aplikasi menormalkan seluruh laju masukan sesuai aturan berikut:

| Laju Sumber Masuk | Perilaku Mode `Auto` | Mode `48k Lock` / `96k Lock` | LED RGB `RP2350` (`GP16`) |
| :--- | :--- | :--- | :---: |
| **`44,1 kHz` / `48 kHz`** | `48 kHz` (`48k` bypass presisi *bit-exact*; `44,1k` di-resample mulus ke `48k`) | `48k Lock` → `48 kHz` / `96k Lock` → naik ke `96 kHz` | 🟢 Hijau (`48k`) / 🟣 Ungu (`96k`) |
| **`88,2 kHz` / `96 kHz`** | `96 kHz` (`96k` bypass presisi *bit-exact*; `88,2k` di-resample mulus ke `96k`) | `48k Lock` → turun `48 kHz` / `96k Lock` → `96 kHz` | 🟣 Ungu (`96k`) / 🟢 Hijau (`48k`) |
| **`>= 176,4 kHz` (`176,4 / 192 / 384 kHz`)** | **Otomatis Dinetralkan ke `96 kHz`** via filter polifase *Blackman Sinc* 64 fase (`UI: Auto Clamp`) | `48k Lock` → `48 kHz` / `96k Lock` → `96 kHz` | 🟣 Ungu (`96k`) / 🟢 Hijau (`48k`) |

* **Standby Hening:** Bila keheningan total (`puncak < 1e-6`) bertahan selama `~600 ms`, pengiriman USB dihentikan sementara dan LED `RP2350-Zero` kembali ke **Mode Standby (🔵 Biru)**.

---

## 4.5. Rantai Lengkap Filter DSP & Pengaman Audio pada Aplikasi PC (`pc_stream_app`)

Di dalam `AudioCapture::EmitProcessedFrames6Ch()`, setiap frame berjalan melewati tahapan DSP terurut berikut. Ketika **Mode Bit-Perfect** diaktifkan, tahap `3..7` dilewati utuh sementara normalisasi kanal dan gerbang hening pengaman tetap aktif:

### Alur Kerja Terurut Rantai DSP PC (Tahap 1–9)
1. **Dekoder Multi-Format WASAPI (`DecodeInterleavedFrameToFloat8`):** Membaca format `IEEE_FLOAT32`, `PCM16`, `PCM24_PACKED`, atau `PCM32` ke `float` ternormalisasi.
2. **Normalisasi Kanal ke `5.1` (`NormalizeChannelsTo6ChLinear`):** Memetakan sumber `1.0..7.1` ke tata letak baku `5.1` (`FL, FR, C, LFE, SL, SR`) dengan peredaman *fold-down* belakang yang dapat diatur (`-12..0 dB`, default `-3,0 dB`). *(Batas Bypass: **Mode Bit-Perfect** langsung melompat dari sini ke Tahap 8).*
3. **Penyelaras Rate & `Micro-ASRC` Loop Tertutup (`RateResampler6Ch`):**
   * **Jalur Bypass Murni:** Saat `bit_perfect == true`, atau saat `in_rate == out_rate` dengan ASRC Desktop mati, audio lewat dengan **0-bit error** dan sinkronisasi clock ditangani oleh hardware PLL RP2350 ([Dok. 07 §7.4](./07_RP2350_PIO_I2S_and_DualCore_DMA.id.md#74-mekanisme-filter-sinkronisasi--proteksi-hardware-rp2350-zero)).
   * **Konversi Sample Rate Polifase:** Bila laju berbeda atau `> 96 kHz`, **bank filter polifase Blackman Windowed-Sinc 64 fase (`32..64 tap`, tanpa `sin/cos` saat jalan)** menurunkan atau menaikkan rate ke `48 kHz` / `96 kHz`.
   * **Closed-Loop `Micro-ASRC` (Mode Desktop):** Saat rate masukan dan keluaran sama, filter LUT `32-tap` (`cutoff = 0,48`) dikendalikan pengontrol PI berbasis isi antrean `RP2350 EP 0x83`, menggeser fase interpolasi halus dalam rentang `±500 ppm` guna meredam pergeseran jam kristal antara PC dan mikrokontroler.
4. **Pembentuk Spasial Biquad Akustik (`StudioSurroundShaper`):** Menjalankan bank IIR **Butterworth orde-2 (`Q = 1/sqrt(2)`)** sesuai mode routing sebelum pencampuran topologi output.
5. **Lipat Topologi Output (`ApplyOutputTopology`):** Mencampur kanal yang tidak dipakai (`Center`, `LFE`, `SL/SR`) memakai koefisien `-3 dB` (`0,7071`) untuk susunan `2.0`, `2.1`, `3.1`, `4.0`, `4.1`, atau meneruskan `5.1` utuh.
6. **Gain Smoothing, Inversi Fase & Soft Limiter `tanh()` (`ApplySoftLimiter`):** Menghaluskan pengatur volume master (`-60..+6 dB`) & trim (`-12..+12 dB`) tiap sampel, menerapkan polaritas/mute/solo, serta membatasi puncak sinyal di atas **`0,85`** dengan kurva halus `tanh()` berplafon **`0,9885`**.
7. **Time-Alignment Spasial (`0..25 ms`) & Delay Lip-Sync AV (`0..200 ms`):** Memberikan tunda kompensasi jarak antar-speaker (`delta_m / 343 m/s`) dilanjutkan buffer tunda sirkular sinkronisasi suara-video.
8. **Silence Gate (`~600 ms`) & Masa Jeda Bangun (`250 ms`):** Menghentikan transfer USB saat hening `>= 600 ms` dan meredam alarm pemicu saat bangun/mulai (`250 ms`).
9. **Kompresi Lossless, Hybrid ABR & Pengiriman WinUSB 8-Slot:** Meneruskan blok 48-sampel ke [Dok. 05 (Codec)](./05_Lossless_Codec_Specification.id.md) & [Dok. 06 (Filter Pengaman ABR)](./06_Adaptive_ABR_and_Safety_Filters.id.md) lalu mengirim batch hingga `6 subframe / 3.584 B` melalui `EP 0x03 OUT`.

#### Filter Biquad Akustik (`StudioSurroundShaper`) & `Soft Limiter tanh()`

```mermaid
flowchart TD
    S_IN["Frame 6-Kanal Pasca-Resampler"] --> R_TYPE{"Mode Routing Aktif?"}

    R_TYPE -->|"Stereo Upmix / Dual-Mono"| UP_C["Center: Jumlah Mono L+R"]
    UP_C --> UP_LFE["LFE: HPF 24 Hz + LPF 110 Hz\n(Cegah Vokal Masuk Subwoofer)"]
    UP_LFE --> UP_SUR["SL/SR: HPF 120 Hz + LPF 6,5 kHz\n+ Haas Delay 15 ms"]

    R_TYPE -->|"Discrete 5.1"| DIS_F["FL/FR/C: Pass-Through Murni"]
    DIS_F --> DIS_LFE["LFE: HPF Subsonik 24 Hz"]
    DIS_LFE --> DIS_SUR["SL/SR: LPF Lembut 12 kHz"]

    UP_SUR --> TOPO["ApplyOutputTopology\nFold-Down Presisi (2.0..5.1)"]
    DIS_SUR --> TOPO
    TOPO --> GAIN["Smoothing Volume/Trim + Polaritas"]
    GAIN --> LIM{"Amplitudo > 0,85\n& Limiter Aktif?"}
    LIM -->|"Ya"| TANH["Pembatas Halus tanh()\nPlafon Maksimal 0,9885"]
    LIM -->|"Tidak"| LIN["Pass-Through Linear"]
```

#### Buffer Tunda, `Silence Gate (~600 ms)` & `Resume Grace (250 ms)`

```mermaid
stateDiagram-v2
    [*] --> StandbySilence: Aplikasi Mulai / Audio Mati

    StandbySilence: Standby / Kirim USB Berhenti\nLED Biru RP2350 (g_silence_block)
    ResumeGrace: Masa Jeda Bangun (250 ms)\nIsi Ulang Delay | Darurat ABR Ditahan
    ActiveStreaming: Streaming Aktif dengan Delay\nTime-Alignment (0..25ms) + Lip-Sync (0..200ms)

    StandbySilence --> ResumeGrace: Sinyal Non-Nol Terdeteksi
    ResumeGrace --> ActiveStreaming: Lewat Masa Jeda 250 ms
    ActiveStreaming --> StandbySilence: Hening Beruntun >= 600 ms
```

---

## 4.6. Panduan Singkat untuk Pengguna Non-Teknis

Agar koneksi pemutar audio selalu lancar:
1. **Di JRiver Media Center / Windows Player:** Pilih output **`LG HT306 Home Theater [WASAPI]`**. Jangan menyalakan *Bitstreaming* mentah (Dolby/DTS tanpa *decode*) karena bridge mengharapkan PCM multisaluran ter-decode.
2. **Di Windows Privacy Settings:** Pastikan **Allow desktop apps to access your microphone** aktif (**ON**) agar aplikasi diizinkan membaca `LG HT306 Loopback Stream`.
3. **Di LG HT306:** Nyalakan unit pada mode **`AUX`** (preset EQ hardware LG tetap dapat diubah lewat remote asli LG).
4. **Cek Warna Lampu LED di Papan `RP2350-Zero` (`GP16`):**
   * 🔵 **Biru:** Siaga (*Standby*) — Hardware siap, menunggu musik atau sedang jeda.
   * 🟢 **Hijau:** Streaming aktif di **`48 kHz`** (`5.1 Surround`).
   * 🟣 **Ungu:** Streaming aktif di **`96 kHz`** (`5.1 Hi-Res Lossless`).
   * 🔴 **Merah:** Gangguan data / kerusakan paket / kesalahan inisialisasi I2S.

---

## 4.7. Catatan Teknis: Daftar File Kode Sumber yang Bertugas

Bagian ini mencatat file-file kode sumber aktual di dalam repositori beserta tanggung jawab spesifik masing-masing pada topologi di atas.

### A. Aplikasi Desktop Host (`pc_stream_app/`)

| Tahapan pada Topologi | File yang Bertugas | Fungsi / Tugas Utama di Dalam Kode |
| :--- | :--- | :--- |
| **Penjaga Pintu Masuk & Pintu Keluar VB-Cable** | [audio_policy_manager.h](../pc_stream_app/src/audio_policy_manager.h)<br>[audio_policy_manager.cpp](../pc_stream_app/src/audio_policy_manager.cpp)<br>[policy_config.h](../pc_stream_app/src/policy_config.h) | • `SyncEndpointNames()`: Menamai endpoint menjadi `LG HT306 Home Theater` dan `LG HT306 Loopback Stream`, serta menyembunyikan varian 16-kanal.<br>• `EnsureCaptureEndpointActive()`: Memaksa endpoint rekaman `eCapture` (`LG HT306 Loopback Stream`) aktif (`DEVICE_STATE_ACTIVE`) melalui Registry & COM `IPolicyConfig`.<br>• `SwitchToHT306()` & `RestorePreviousDefault()`: Mengalihkan audio default Windows secara otomatis saat RP2350 terhubung/terputus.<br>• `ApplySampleRateToHT306Endpoints()`: Mengatur format 5.1 surround `48000` atau `96000 Hz` pada endpoint Render dan Capture. |
| **Penangkap Audio, Rantai Filter DSP & Batch USB** | [audio_capture.h](../pc_stream_app/src/audio_capture.h)<br>[audio_capture.cpp](../pc_stream_app/src/audio_capture.cpp) | • `CaptureLoop()`: Membuka `eCapture` (`LG HT306 Loopback Stream`) agar tidak bentrok dengan *WASAPI Exclusive* JRiver (dengan cadangan `eRender` loopback) di utas prioritas *MMCSS Pro Audio*.<br>• `EmitProcessedFrames6Ch()`: Menjalankan smoothing gain, fase, `ApplySoftLimiter` (`tanh()`), `StudioSurroundShaper`, `Time-Alignment`, `Lip-Sync Delay`, *silence gate* (`~600 ms`), kontrol `AdaptiveUsbBudgetController` / bypass *Experiment*, serta pengiriman batch `FlushUsbBatch` (`<= 6 subframe / 3.584 B`). |
| **Filter DSP & Pengontrol Anggaran Hibrida** | [audio_rate_dsp.h](../pc_stream_app/src/audio_rate_dsp.h) | • `DecodeInterleavedFrameToFloat8()` & `NormalizeChannelsTo6ChLinear()` (`1..8 ch -> 5.1`).<br>• `RateResampler6Ch`: Resampler polifase *Blackman Windowed-Sinc* 64 fase (`16–64` tap) + Micro-ASRC & bypass *0-bit-error*.<br>• `StudioSurroundShaper`: Bank biquad Butterworth (`24 Hz`, `110 Hz`, `120 Hz`, `6,5 kHz`, `12 kHz`) + *Haas delay* `15 ms`.<br>• `ApplyOutputTopology()`, `ComputeTimeAlignmentDelaysMs()`, `QuantizePcm24Block()` + `NextTpdfDither()`.<br>• `AdaptiveUsbBudgetController`: Kontrol hibrida VBV (`960 KB/s`), EWMA (`1.040 KB/s`), BBA (`EP 0x83`), sensor stall QPC, lantai `16-bit`, dan penahan naik `1.500 ms`. |
| **WinUSB Asinkron 8-Slot & Monitor Serial** | [usb_transport.h](../pc_stream_app/src/usb_transport.h)<br>[usb_transport.cpp](../pc_stream_app/src/usb_transport.cpp) | • `Open()` & `WritePacket()`: Membuka antarmuka RP2350 (`VID 0x2E8A`, `PID 0x4306`) memakai **`8` slot asinkron `OVERLAPPED`** pada Bulk OUT `EP 0x03` disertai pelacak utang tunggu QPC (`>= 10 ms` / `>= 16 ms`).<br>• `PollFeedback()`: Membaca isi antrean & status `HT306_FB_FLAG_INT_CLK_LOCKED` lewat Bulk IN `EP 0x83`.<br>• `WorkerLoop()` & `HandleSystemResume()`: *Hotplug* instan, pembatalan slot aman saat Windows Sleep/Wake, dan monitor serial CDC. |
| **Daftar Perangkat & Penyimpan Status Bersama** | [audio_endpoint_helper.h](../pc_stream_app/src/audio_endpoint_helper.h)<br>[audio_endpoint_helper.cpp](../pc_stream_app/src/audio_endpoint_helper.cpp)<br>[app_state.h](../pc_stream_app/src/app_state.h)<br>[app_state.cpp](../pc_stream_app/src/app_state.cpp) | • `EnumerateDevices()`: Mendaftar perangkat audio aktif di Windows.<br>• `AppState`: Menyimpan snapshot POD aman-utas (`AudioDspSettings`, `CustomDspProfile`, `experiment_mode`, `StreamTelemetry`, `HardwareInfo`, `ChannelMeters`). |
| **Konsol Hallmark Swiss WebView2 UI** | [main_webview.cpp](../pc_stream_app/src/main_webview.cpp)<br>[app.js](../pc_stream_app/ui/js/app.js)<br>[stage3d.js](../pc_stream_app/ui/js/stage3d.js)<br>[bundle_ui.py](../pc_stream_app/tools/bundle_ui.py) | • `main_webview.cpp`: Worker asinkron kebijakan audio, sinkronisasi rate Windows, hook sleep/wake, serta pembaruan telemetri JSON.<br>• `ui/` (dibundel *single-file* oleh `bundle_ui.py`): Konsol Swiss 6-tab (`dashboard`, `mixer`, `routing`, `test` dengan panggung awan titik 3D, `profiles` + Mode Experiment, `system` + log diagnostik real-time). |

---

### B. Codec Lossless Bersama & Firmware Mikrokontroler (`firmware/`)

| Tahapan pada Topologi | File yang Bertugas | Fungsi / Tugas Utama di Dalam Kode |
| :--- | :--- | :--- |
| **Algoritma Kompresi & Dekompresi Lossless** | [lossless_codec.h](../firmware/include/lossless_codec.h)<br>[lossless_codec.c](../firmware/src/lossless_codec.c) | • **Dipakai oleh PC & RP2350 secara bersamaan** (lihat `CMakeLists.txt`).<br>• Di PC (`ht306_lossless_encode_frame_shifted` & `..._flags`): Mengemas 48 sampel × 6 kanal dengan **pipeline adaptif multi-tahap** (Mid-Side, lewati kanal hening `0x7F`, *fine-shift* 1-bit `0..15`, prediksi `Order-4/1/2/0`, serta *packed verbatim* `32/24/16/12/10-bit`) dan checksum **CRC-8 Header `[2..12]` + Payload**.<br>• Di RP2350 (`ht306_lossless_decode_frame_ex`): Membuka kompresi kembali ke PCM 32-bit *MSB-aligned* `0 bit error` dalam `< 0,03 ms`. |
| **Penerima USB & Descriptor Windows** | [ht306_usb.h](../firmware/include/ht306_usb.h)<br>[tusb_config.h](../firmware/include/tusb_config.h)<br>[usb_descriptors.c](../firmware/src/usb_descriptors.c) | • Mendeklarasikan USB Composite (`CDC ACM` + `Vendor WinUSB EP 0x03 OUT / EP 0x83 IN`) beserta **Microsoft OS 2.0** untuk pemasangan `winusb.sys` otomatis tanpa Zadig.<br>• Menggunakan `CFG_TUD_VENDOR_EPSIZE = 512U` internal RX (`wMaxPacketSize = 64 B` di kabel), `ht306_usb_process_vendor_stream()` (`min_pkt_len = 14U`), dan ACK instan `tud_vendor_tx_cb()`. |
| **Orkestrasi Dual-Core RP2350-Zero** | [main.c](../firmware/src/main.c) | • **Core 0 (`main` & `ht306_core0_loop`):** Menjalankan clock Exact `147,428571 MHz`, `USBCTRL_IRQ` prioritas tertinggi, antrean *lock-free* `g_packet_queue[64]`, umpan balik `EP 0x83`, serta menunda `[VU 5.1]` bila trafik USB masuk aktif (`tud_vendor_available() > 0`).<br>• **Core 1 (`ht306_core1_lossless_worker`):** Bangun instan via `__wfe()`, membongkar paket di SRAM (`copy_to_ram`), dan mendorong blok terinterleave ke DMA. |
| **Mesin DMA, Fast-Refill & I2S PIO0** | [i2s_engine.h](../firmware/include/i2s_engine.h)<br>[i2s_engine.c](../firmware/src/i2s_engine.c)<br>[i2s_multi.pio](../firmware/src/i2s_multi.pio) | • *Ring buffer* SRAM `128` blok (`Prefill 64`, `Fast-Refill 16` pasca-underrun), `ht306_i2s_build_fade_in_block()` (ramp Q16 48-sampel), pengaman `g_silence_block`, dan pemilih otomatis *Hysteretic PLL* vs *Integer Clock Lock*.<br>• Program assembly `i2s_multi.pio` (`PIO0_SM0`) mengeluarkan `GP2` (`LRCK`), `GP3` (`BCK`), dan `GP4`–`GP6` (`ADATA0`–`ADATA2`) ke `IC602 (Pulsus PS9850)`. |
| **Kontrol LED Indikator, MUX & Remote** | [ht306_control.h](../firmware/include/ht306_control.h)<br>[ht306_control.c](../firmware/src/ht306_control.c) | • Mengatur pin MUX **`GP8`** (`HIGH` = mode PC USB aktif), pin remote **`GP9`**, serta LED RGB WS2812 **`GP16`** (Biru = Standby, Hijau = 48 kHz, Ungu = 96 kHz, Merah = Error). |
