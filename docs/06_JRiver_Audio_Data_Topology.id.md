# 6. Topologi & Alur Data Audio Khusus JRiver Media Center

🌐 **Bahasa:** [English](./06_JRiver_Audio_Data_Topology.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) | [Panduan Setup JRiver](./04_Build_Flash_and_JRiver_Setup.id.md) | [PRD & Arsitektur PC Bridge](./05_PC_Audio_Bridge_PRD_and_Architecture.id.md) | [Topologi Sistem Utuh](./07_Complete_Architecture_and_Topology.id.md) | [Kredit & Stack Teknologi](./08_Credits_and_Acknowledgments.id.md)

Dokumen ini menjelaskan secara sederhana dan menyeluruh bagaimana suara dari **JRiver Media Center** berjalan melewati **VB-Cable**, ditangkap oleh **Aplikasi Desktop HT306**, lalu dikirim lewat kabel USB ke **Waveshare RP2350-Zero** hingga akhirnya berbunyi di ke-6 speaker **Home Theater LG HT306**.

Penjelasan disusun agar mudah dipahami oleh pengguna umum di luar pemrograman sekalipun, disertai catatan teknis di bagian akhir mengenai file kode mana saja yang menjalankan setiap tugas tersebut.

---

## 6.1. Gambaran Sederhana dalam Satu Kalimat

Secara sederhana, alur suara yang terjadi di komputer Anda adalah:

> **JRiver** memutar musik/film ke **VB-Cable** (*kartu suara virtual*) → **Aplikasi Desktop HT306** langsung mengambil suara dari VB-Cable dan menyesuaikan formatnya → **Aplikasi** mengirimkannya lewat kabel USB ke **RP2350-Zero** → **RP2350-Zero** membunyikan suara ke **6 speaker LG HT306**.

### Mengapa Tidak Langsung dari JRiver ke RP2350?
* **RP2350-Zero** pada sistem ini berkomunikasi memakai jalur data USB khusus berkecepatan stabil (*WinUSB Bulk*) dan **tidak** menyamar sebagai kartu suara standar Windows (*USB Audio Class 2*), karena driver bawaan kartu suara USB Windows terbukti memicu *lag* dan macet (*freeze*) pada komputer saat berjalan di USB Full-Speed.
* Agar JRiver tetap melihat sebuah "speaker/kartu suara" untuk memutar lagu, digunakan **VB-Cable** sebagai **kartu suara virtual** perantara di dalam Windows.
* **Aplikasi Desktop HT306** berperan sebagai **kurir pengambil dan pengepak** yang mengambil audio dari kartu suara virtual tersebut lalu mengantarkannya secara *real-time* ke papan RP2350-Zero.

---

## 6.2. Diagram Topologi Alur Data Audio JRiver

Diagram berikut memperlihatkan seluruh perjalanan suara dari atas ke bawah hingga keluar di speaker rumah:

```mermaid
flowchart TB
    subgraph S1["1. JRiver Media Center"]
        direction LR
        JR_FILE["Sumber Audio\n(2.0 atau 5.1 PCM)"] --> JR_DSP["DSP Studio 64-Bit\n(EQ, Room, Vol)"] --> JR_OUT["Output WASAPI\n(Exclusive / Shared)"]
    end

    subgraph S2["2. Terowongan Virtual VB-Cable"]
        direction LR
        VBC_IN["Pintu Masuk (Playback)\n'LG HT306 Home Theater'"] --> VBC_PIPE["Cermin Driver WDM"] --> VBC_OUT["Pintu Keluar (Recording)\n'LG HT306 Loopback Stream'"]
    end

    subgraph S3["3. Aplikasi Desktop HT306 (pc_stream_app)"]
        direction LR
        APP_POLICY["AudioPolicyManager\n(Penjaga Endpoint COM)"] -.->|"Aktifkan"| VBC_OUT
        APP_CAP["Capture WASAPI"] --> APP_DSP["Rantai Filter DSP\n(Lihat §6.5)"] --> APP_PACK["Codec Adaptif + ABR\n(Lihat Dok. 02)"] --> APP_USB["WinUSB 8-Slot\n(EP 0x03 OUT)"]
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

## 6.3. Bagaimana JRiver "Mode Eksklusif" Bisa Jalan Tanpa Membuat Suara Hilang?

Banyak pengguna mengalami suara macet atau indikator meter di aplikasi tidak bergerak ketika mengaktifkan **WASAPI Exclusive** di JRiver. Agar mudah dipahami, bayangkan **VB-Cable seperti sebuah terowongan yang punya dua pintu berbeda**:

1. **Pintu Masuk (*Playback / `LG HT306 Home Theater`*)**: Tempat JRiver mendorong suara masuk.
2. **Pintu Keluar (*Recording / `LG HT306 Loopback Stream`*)**: Tempat suara tersebut muncul kembali untuk diambil oleh Aplikasi Desktop.

* **Masalah yang terjadi sebelumnya:**
  Mode **WASAPI Exclusive** pada JRiver bersifat seperti "memasang gembok VIP" pada **Pintu Masuk** agar tidak ada aplikasi Windows lain yang ikut mencampuri suara di pintu tersebut. Sebelum pembaruan arsitektur, Aplikasi Desktop juga mencoba mengintip lewat **Pintu Masuk yang sama** (*Loopback Playback*). Akibatnya Windows menolak akses aplikasi, sehingga data suara tidak masuk ke aplikasi maupun ke RP2350. Selain itu, Windows sering mematikan **Pintu Keluar** secara bawaan.
* **Cara kerjanya sekarang:**
  Aplikasi Desktop kini secara otomatis menyalakan **Pintu Keluar (`LG HT306 Loopback Stream`)** lalu mengambil suara dari pintu belakang tersebut. Sementara itu, JRiver bebas mengunci **Pintu Masuk** secara penuh (*Exclusive*) sepuasnya tanpa pernah bertabrakan dengan Aplikasi Desktop.

Berikut diagram urutan langkah demi langkah dari mulai aplikasi dibuka hingga speaker berbunyi:

```mermaid
sequenceDiagram
    autonumber
    actor USER as Pengguna
    participant JR as JRiver Media Center
    participant VIN as VB-Cable Masuk (LG HT306 Home Theater)
    participant VOUT as VB-Cable Keluar (LG HT306 Loopback Stream)
    participant APP as Aplikasi Desktop HT306
    participant RP as RP2350-Zero & LG HT306

    Note over APP,VOUT: Tahap 1: Persiapan Otomatis Saat Aplikasi Jalan
    APP->>VOUT: Pastikan Pintu Keluar aktif & tidak di-Mute di Windows
    APP->>VOUT: Buka saluran penangkap suara (Standby menunggu audio)

    Note over USER,RP: Tahap 2: Pengguna Memutar Lagu / Film di JRiver
    USER->>JR: Tekan Play di JRiver
    JR->>VIN: Kunci Pintu Masuk dengan Mode WASAPI Exclusive (48k / 96k)
    JR->>VIN: Kirim aliran audio hasil olahan 64-bit DSP Studio
    VIN->>VOUT: Driver VB-Cable langsung meneruskan audio ke Pintu Keluar

    Note over APP,RP: Tahap 3: Pengolahan & Pengiriman ke Hardware
    VOUT-->>APP: Data suara masuk ke Aplikasi (Meter VU di layar bergerak!)
    APP->>APP: Samakan jadi 6 kanal 5.1 & jaga sample rate maksimal 96 kHz
    APP->>APP: Kemas data tanpa kurangi kualitas (Lossless + Cek Error)
    APP->>RP: Kirim via kabel USB Type-C secara berkelanjutan

    Note over RP: Tahap 4: Suara Keluar ke Speaker Fisik
    RP->>RP: Buka kemasan audio & ubah lampu LED (Hijau 48k / Ungu 96k)
    RP->>RP: Ubah jadi sinyal I2S ke Chip LG HT306 -> 6 Speaker Berbunyi!
```

---

## 6.4. Penjelasan Pengolahan Angka "64-Bit" & Penyesuaian Sample Rate Otomatis

### Apa Maksud "64-Bit" di JRiver? Apakah Aman?
* Saat Anda melihat keterangan **64-bit** di JRiver (*64-bit audio engine / DSP Studio*), itu berarti **ketelitian hitungan matematika di dalam JRiver** saat mengatur *Equalizer*, volume digital, atau *upsampling*. Tujuannya agar detail suara halus tidak hilang selama proses hitung internal.
* Saat suara meninggalkan JRiver menuju Windows dan VB-Cable, komputer secara otomatis menurunkannya ke format kontainer **24-bit atau 32-bit PCM**, yang kemudian ditangkap oleh Aplikasi Desktop dan diteruskan utuh ke chip **Pulsus PS9850** di LG HT306. Jadi, menggunakan engine 64-bit di JRiver **100% aman dan justru bagus untuk kejernihan**.

### Apa yang Terjadi Jika Sample Rate di JRiver Diubah-ubah?
Chip suara pada **RP2350-Zero** dan **LG HT306** berjalan paling stabil pada standar **`48 kHz`** (standar film/TV) atau **`96 kHz`** (standar Hi-Res Audio). Diagram di bawah menjelaskan bagaimana Aplikasi Desktop menjaga kecepatan suara JRiver agar selalu aman:

```mermaid
flowchart LR
    IN["Kecepatan Asli dari JRiver / VB-Cable"]

    IN -->|"44.1 kHz atau 48 kHz"| M_AUTO_48{"Mode Kecepatan di Aplikasi?"}
    IN -->|"88.2 kHz atau 96 kHz"| M_AUTO_96{"Mode Kecepatan di Aplikasi?"}
    IN -->|"176.4 kHz, 192 kHz, atau 384 kHz"| M_HIGH{"Mode Kecepatan di Aplikasi?"}

    M_AUTO_48 -->|"Auto"| OUT48["Dikirim 48.000 Hz\nLampu RP2350: HIJAU"]
    M_AUTO_48 -->|"96k Lock"| OUT96_U["Di-upsample ke 96.000 Hz\nLampu RP2350: UNGU"]
    M_AUTO_48 -->|"48k Lock"| OUT48

    M_AUTO_96 -->|"Auto / 96k Lock"| OUT96["Dikirim 96.000 Hz Murni\nLampu RP2350: UNGU"]
    M_AUTO_96 -->|"48k Lock"| OUT48_D["Di-downsample ke 48.000 Hz\nLampu RP2350: HIJAU"]

    M_HIGH -->|"Auto / 96k Lock"| OUT96_C["Otomatis Dinetralkan ke 96.000 Hz\nStatus Dashboard: Auto Clamp\nLampu RP2350: UNGU"]
    M_HIGH -->|"48k Lock"| OUT48_C["Diturunkan ke 48.000 Hz\nLampu RP2350: HIJAU"]
```

* **Jika kecepatan asli sudah sama dengan target** (misalnya JRiver mengeluarkan `48 kHz` dan targetnya `48 kHz`, atau JRiver `96 kHz` dan targetnya `96 kHz`), pengubah kecepatan (*resampler*) akan masuk mode **Bypass** (dilewati langsung tanpa mengubah satu bit pun).
* **Jika JRiver diatur lebih tinggi dari `96 kHz`** (misalnya `192 kHz`), pada mode **Auto** aplikasi akan otomatis menetralkannya ke **`96 kHz`** memakai filter berkualitas tinggi (*Windowed-Sinc*) agar RP2350-Zero tetap berbunyi mulus tanpa suara putus-putus atau error.
* **Jika musik berhenti / hening total selama sekitar 0,6 detik**, aplikasi berhenti mengirim paket audio agar papan RP2350-Zero kembali ke mode **Standby (LED Biru)** secara bersih.

---

## 6.5. Rantai Lengkap Filter DSP & Pengaman Audio pada Aplikasi PC (`pc_stream_app`)

Sebelum audio meninggalkan Windows menuju USB bridge RP2350, `pc_stream_app` menyalurkan setiap frame melewati rangkaian filter terurut di dalam fungsi `AudioCapture::EmitProcessedFrames6Ch()`. Tiap filter menyelesaikan masalah spesifik—mulai dari format kanal, sinkronisasi clock, batas frekuensi speaker, hingga kepadatan bandwidth USB—tanpa mengubah sinyal bersih ketika dinonaktifkan atau dilewati pada **Mode Bit-Perfect**:

### Alur Utama Rantai DSP PC (`Ringkasan`)

```mermaid
flowchart LR
    D1["1. Dekode WASAPI"] --> D2["2. Normalisasi 5.1"] --> BP{"Mode Bit-Perfect?"}
    BP -->|"Tidak"| D3["3. RateResampler6Ch\n& Micro-ASRC"]
    D3 --> D4["4. StudioSurroundShaper"]
    D4 --> D5["5. Topology Fold-Down"]
    D5 --> D6["6. Gain & Limiter"]
    D6 --> D7["7. Delay & Lip-Sync"]
    D7 --> D8["8. Silence Gate"]
    BP -->|"Ya (Bypass 3..7)"| D8
    D8 --> D9["9. Codec Adaptif + ABR"] --> D10["10. WinUSB EP 0x03"]
```

#### Pecahan A: Pemilihan Resampler & `Micro-ASRC` Loop Tertutup (`RateResampler6Ch`)

```mermaid
flowchart TD
    R_IN["Aliran Float 6-Ch Ternormalisasi"] --> R_BP{"Mode Bit-Perfect\natau (Rate Sama & !ASRC)?"}
    R_BP -->|"Ya"| PASS["Bypass Murni 0-Bit Error\nSinkronisasi Pakai PLL RP2350"]
    R_BP -->|"Tidak"| MODE_R{"Rate Asal == Rate Target?"}
    MODE_R -->|"Ya (ASRC Desktop)"| ASRC["Blackman LUT 32-Tap (cutoff 0,48)\nTrim Fase PI via Antrean EP 0x83"]
    MODE_R -->|"Tidak (Konversi Rate)"| SINC["Blackman Sinc LUT 32..64-Tap\n64 Fase Polifase (Clamp <= 96 kHz)"]
```

#### Pecahan B: Filter Biquad Akustik (`StudioSurroundShaper`) & `Soft Limiter tanh()`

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

#### Pecahan C: Buffer Tunda, `Silence Gate (~600 ms)` & `Resume Grace (250 ms)`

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

### Penjelasan Per Bagian Rantai Filter PC (Jelas & Teknis)

1. **Dekoder Multi-Format & Normalisasi 6 Kanal (`NormalizeChannelsTo6ChLinear`):**
   * Membaca format `IEEE_FLOAT32`, `PCM16`, `PCM24_PACKED`, dan `PCM32` menjadi bilangan titik mengambang ternormalisasi, lalu memetakan konfigurasi sumber `1.0` hingga `7.1` ke tata letak baku `5.1` (`FL, FR, C, LFE, SL, SR`) dengan peredaman *downmix* yang dapat diatur (`-12..0 dB`, bawaan `-3,0 dB`).
2. **Penyelaras Sample Rate & Blackman Sinc Resampler + Micro-ASRC (`RateResampler6Ch`):**
   * Mengamankan sumber `> 96 kHz` (seperti `192 kHz` atau `384 kHz`) agar turun secara bersih ke `96 kHz` (atau `48 kHz` pada `LOCK_48K`) memakai **bank filter polifase Blackman Windowed-Sinc 64 fase** (`32..64 tap`, tanpa komputasi `sin/cos` saat berjalan).
   * Di **Mode Desktop**, pengontrol PI membaca isi buffer RP2350 via `EP 0x83` lalu menggeser fase interpolasi sedikit demi sedikit (`Micro-ASRC` `32-tap`, `cutoff = 0,48`) untuk mengimbangi selisih jam kristal PC vs MCU. Di **Mode Bit-Perfect** (atau saat rate sama tanpa ASRC), resampler dilewati seutuhnya dengan *0 bit error*.
3. **Pembentuk Spasial Butterworth Biquad & Delay Haas (`StudioSurroundShaper`):**
   * Memakai filter IIR **Butterworth orde-2 (`Q = 1/sqrt(2)`)**:
     * Saat mode `Stereo Upmix` / `Dual-Mono`, **Subwoofer LFE dibatasi di `24 Hz – 110 Hz`** agar vokal/treble tidak masuk ke subwoofer, sedangkan kanal belakang **Surround `SL/SR` disaring `120 Hz – 6,5 kHz` + *Haas Delay* `15 ms`** supaya arah vokal tetap mengunci ke speaker depan `FL/FR`.
     * Pada pemutaran **Discrete `5.1`**, kanal utama `FL/FR/C` diteruskan polos sementara `LFE` dipasangi filter subsonik **`24 Hz` HPF** dan `SL/SR` diberi pelembutan udara **`12 kHz` LPF** guna meredam desis berlebih pada speaker satelit belakang.
4. **Lipat Topologi Output (`ApplyOutputTopology`):**
   * Menyesuaikan keluaran ke susunan speaker fisik **`2.0`, `2.1`, `3.1`, `4.0`, `4.1`, atau `5.1`** yang dipilih di antarmuka Console—mencampur kanal yang dimatikan secara proporsional ke kanal aktif sehingga dialog `Center` atau dentuman `LFE` tidak hilang begitu saja.
5. **Gain Smoothing, Inversi Fase & Soft Limiter `tanh()` (`ApplySoftLimiter`):**
   * Menghaluskan perpindahan volume master (`-60..+6 dB`) dan trim kanal (`-12..+12 dB`) di tiap sampel untuk mencegah bunyi *zipper*, menerapkan mute/solo/fase `180°`, serta meredam puncak sinyal berlebih mulai ambang **`0,85`** dengan kurva halus `tanh()` berplafon **`0,9885`** agar tidak terjadi *hard digital clipping*.
6. **Penyelaras Jarak Speaker (`0..25 ms`) & Delay Lip-Sync AV (`0..200 ms`):**
   * Menambahkan tunda mikro (`0..25 ms`) pada speaker yang jaraknya lebih dekat dari titik dengar (`speaker_distances_m`) sehingga suara tiba bersamaan di telinga pendengar, dilanjutkan buffer tunda sirkular **AV Lip-Sync (`0..200 ms`)** agar audio sinkron dengan tampilan layar TV/monitor.
7. **Silence Gate (`~600 ms`) & Masa Jeda Bangun (`250 ms`):**
   * Jika semua 6 kanal hening total selama `~600 ms`, pengiriman paket USB dihentikan sementara agar RP2350 masuk mode hemat hening (`g_silence_block`, **LED Biru Standby**). Ketika audio mulai berbunyi lagi atau baru bangun dari mode tidur Windows (`250 ms` `in_resume_grace`), pemicu darurat ABR ditahan sesaat selagi antrean terisi kembali.
8. **Pengaman Hybrid ABR & Pengiriman 8-Slot Async WinUSB:**
   * Blok 48 sampel yang telah diproses dikirim melalui **Codec Lossless Adaptif Multi-Tahap + Hybrid ABR** (lihat rincian alur di [Dokumen 02 §2.5](./02_Lossless_96kHz_Codec_Specification.id.md#25-alur-filter-pengaman-bandwidth-lossless-adaptiveusbbudgetcontroller-hybrid-abr--mode-experiment)) lalu dibundel hingga **`6 subframe / 3.584 B`** per transaksi melalui **`8` slot asinkron `OVERLAPPED` WinUSB** pada Endpoint `0x03 OUT`.

---

## 6.6. Panduan Singkat untuk Pengguna Non-Teknis

Agar koneksi JRiver selalu lancar setiap kali digunakan:
1. **Di JRiver Media Center:** Pilih perangkat output **`LG HT306 Home Theater [WASAPI]`**. Jangan menyalakan fitur *Bitstreaming* mentah (Dolby/DTS terkompresi langsung tanpa di-decode), karena aplikasi ini menerima audio PCM/Float yang sudah dipecah menjadi 2 hingga 6 kanal.
2. **Di Windows Privacy Settings (*Izin Mikrofon*):** Pastikan izin akses **Mikrofon untuk aplikasi desktop (*Allow desktop apps to access your microphone*)** dalam keadaan **ON**. Karena Pintu Keluar VB-Cable (`LG HT306 Loopback Stream`) dikategorikan Windows sebagai perangkat rekaman/mikron, jika izin ini mati Windows akan memblokir aplikasi mengambil suara dari JRiver.
3. **Di LG HT306:** Pastikan unit Home Theater menyala pada mode **`AUX`**. Anda tetap bebas memilih preset EQ bawaan LG (`BASS BLAST`, `NATURAL`, `PLII MOVIE`, dll.) melalui remote asli LG.
4. **Cek Warna Lampu LED di Papan RP2350-Zero:**
   * 🔵 **Biru:** Siaga (*Standby*) — RP2350 terhubung, menunggu musik diputar atau sedang jeda.
   * 🟢 **Hijau:** Musik/film sedang berjalan di **`48 kHz`** (`5.1 Surround`).
   * 🟣 **Ungu:** Musik/film sedang berjalan di **`96 kHz`** (`5.1 Hi-Res Lossless`).
   * 🔴 **Merah:** Ada gangguan data / kerusakan paket / kesalahan inisialisasi I2S.

---

## 6.7. Catatan Teknis: Daftar File Kode Sumber yang Bertugas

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
