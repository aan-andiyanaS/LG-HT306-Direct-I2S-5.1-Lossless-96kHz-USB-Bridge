# 2. Spesifikasi Matematis & Protokol Codec *Real-Time Lossless* (`96 kHz / 24-bit 5.1`)

🌐 **Bahasa:** [English](./02_Lossless_96kHz_Codec_Specification.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md)

Dokumen ini menjabarkan spesifikasi matematis dan struktur paket pada [`firmware/include/lossless_codec.h`](../firmware/include/lossless_codec.h), [`firmware/src/lossless_codec.c`](../firmware/src/lossless_codec.c), dan [`firmware/src/usb_descriptors.c`](../firmware/src/usb_descriptors.c).

---

## 2.1. Mengapa Diperlukan Kompresi *Real-Time Lossless*?

Antarmuka USB bawaan pada mikrokontroler `RP2350` / `RP2040` bekerja pada standar **USB 1.1 Full-Speed (`12 Mbps`)** yang memiliki batas kapasitas praktis sekitar **`1.000 KB/detik`**:
* **Mode `48 kHz / 24-bit 5.1` (Mentah):** `48.000 × 6 × 3 Byte = 864 KB/detik` *(Muat di kabel USB Full-Speed)*.
* **Mode `96 kHz / 24-bit 5.1` (Mentah):** `96.000 × 6 × 3 Byte = 1.728 KB/detik` *(Melebihi batas fisik USB Full-Speed sebesar 72%)*.

Dengan algoritma **Pipeline Lossless Adaptif Opsi B** (**Adaptive Linear Predictor `Order-4 / 1 / 2 / 0` + Pairwise Mid-Side Stereo + Silent-Channel Skip + 1-Bit Fine-Shift / Wasted-Bits + Escaped Golomb-Rice + Packed Verbatim Fallback**), aliran mentah `1.728,0 KB/detik` dipadatkan rata-rata menjadi ~**`716,1 KB/detik` (`41,4%`)** dengan **kemurnian matematis 100% (`0 bit error`)** saat ruang bandwidth mencukupi serta waktu buka kompresi `< 0,03 milidetik` di `Core 1` `RP2350-Zero`. Codec lossless yang sama menangani aliran **48 kHz** maupun **96 kHz** (dibedakan lewat flag di header).

Karena antarmuka USB 1.1 Full-Speed memiliki batas kapasitas fisik di kisaran `1.000 KB/detik` (termasuk overhead USB Host Controller / *Transaction Translator*), pengiriman burst berukuran besar secara terus-menerus berisiko memenuhi antrean transfer OS atau membuat buffer mikrokontroler kehabisan data (*underrun*). Untuk mencegah hal itu tanpa memotong audio secara sepihak, aplikasi PC menggabungkan kompresi Opsi B dengan pengontrol anggaran hibrida (**`AdaptiveUsbBudgetController`: `VBV Leaky-Bucket` + `Slow EWMA` + `BBA Queue Feedback` + `QPC Driver TX Stall Sensor`**) berplafon target **`<= 960 KB/detik`**—audio berjalan **24-bit penuh (*bit-exact*)** selama tersedia ruang bandwidth, turun bertahap 1-bit hingga batas lantai **`16-bit`** hanya saat beban padat berkelanjutan, dan dilengkapi **Mode Experiment** untuk pengujian manual `1..24 bit`.

---

## 2.2. Mikro-Frame `0,5 ms` (`48 Sampel / Channel`)

Setiap paket mengemas tepat **48 frame waktu** (`0,5 milidetik` pada `96 kHz`, atau `1,0 milidetik` pada `48 kHz`), total `288 sampel` (`6 channel × 48`).
* **Sampel ke-0 (`Anchor Frame`):** Dikirim mentah tanpa kompresi (`6 channel × 3 byte = 18 byte` pada Offset `14..31`).
* Ini menjamin bahwa setiap paket bersifat **100% independen (*stateless across packets*)** — jika 1 paket terganggu pada kabel USB, paket berikutnya langsung pulih seketika tanpa merusak aliran audio.

---

## 2.3. Prediktor Linear Adaptif Per-Kanal (`Order-4 / 1 / 2 / 0`) & *Wasted-Bits*

Untuk indeks sampel $n \in \lbrace 1, \dots, 47 \rbrace$ pada setiap channel $c \in \lbrace 0, \dots, 5 \rbrace$, encoder mengevaluasi 4 kandidat prediktor dan memilih biaya bit terkecil per kanal (`pred_code` disimpan pada bit `[6:5]` dari `rice_k[c]`):
* `pred_code = 0` (**Order-4**, default *backward-compatible*):
  * Transisi awal: $n = 1 \implies x_c[0]$, $n = 2 \implies 2x_c[1] - x_c[0]$, $n = 3 \implies 3x_c[2] - 3x_c[1] + x_c[0]$
  * Kondisi tunak ($n \ge 4$):

$$\hat{x}_c[n] = 4x_c[n-1] - 6x_c[n-2] + 4x_c[n-3] - x_c[n-4]$$

* `pred_code = 1` (**Order-1**): $\hat{x}_c[n] = x_c[n-1]$
* `pred_code = 2` (**Order-2**): $\hat{x}_c[n] = 2x_c[n-1] - x_c[n-2]$ ($x_c[0]$ pada $n=1$)
* `pred_code = 3` (**Order-0**): $\hat{x}_c[n] = 0$ (ideal untuk sinyal frekuensi tinggi padat)

Jika seluruh sampel 24-bit dalam subframe memiliki 8 bit LSB nol (*16-in-24*, misal sumber 16-bit), atau saat ABR menurunkan resolusi secara dinamis, codec menerapkan **`shift_bits` (`0..15`)** yang dikodekan lewat gabungan dua field: pergeseran kasar (`shift_code * 2` pada `flags[7:5]`) ditambah bit penambah `+1` bit halus (*fine-shift*) pada `rice_k[0]` Bit `7` (`HT306_RICE_FINE_SHIFT_BIT = 0x80`). Selain itu, tiga teknik reduksi lossless **Opsi B** bekerja sebelum jatuh ke *fallback* mentah:
* **Silent-Channel Skip (`0x7F`):** Setiap kanal yang ke-48 sampelnya bernilai nol penuh menandai `rice_k[ch] & 0x7F == 0x7F` (`HT306_RICE_SILENT_CH`), sehingga mengirim **0 byte anchor dan 0 bit bitstream** untuk kanal tersebut (sangat efektif untuk sumber stereo `2.0` atau kanal `C/LFE/Surround` yang sedang hening).
* **Lossless Pairwise Mid-Side Stereo (`FR = FR - FL`, `SR = SR - SL`):** Untuk pasangan depan (`0/1`) dan belakang (`4/5`), encoder menguji efisiensi bit antara mode L/R independen vs selisih modulo-24-bit `Side = R - L`, lalu menandai `rice_k[1]` Bit `7` (`HT306_RICE_SIDE_FRONT_BIT`) atau `rice_k[5]` Bit `7` (`HT306_RICE_SIDE_SURR_BIT`) bila korelasi menghemat ukuran paket—dapat direkonstruksi sempurna bit-demi-bit lewat `R = L + Side` (`sext24`) di RP2350.
* **Packed Verbatim Anti-Overflow Fallback:** Jika residual entropi tetap melebihi ukuran sampel mentah (seperti *white noise* skala penuh), encoder beralih bersih ke mode *verbatim* (`HT306_FLAG_VERBATIM_RAW`) sesuai kedalaman bit aktif: **32-bit (`1.166 B`)**, **24-bit (`878 B`)**, **16-bit (`590 B`, `shift_bits 8..11`)**, **12-bit terkemas (`446 B`, 2 sampel per 3 byte, `shift_bits 12..13`)**, atau **10-bit terkemas (`374 B`, 4 sampel per 5 byte, `shift_bits 14..15`)** untuk 48 frame.

```mermaid
flowchart TD
    IN["Input Blok: 48 Frame x 6 Kanal\n(PCM 24-bit / 32-bit Bertanda + shift_bits 0..15)"]
    SHIFT["Geser Kanan Opsional & Wasted-Bits\nKode Kasar flags[7:5] + Halus rice_k[0] Bit 7"]
    SIL{"Kanal Bernilai Nol Penuh?\n(Ke-48 Sampel == 0)"}
    MARK_SIL["Setel rice_k[ch] = 0x7F\nKirim 0 Byte Anchor & 0 Bit Rice"]
    MS_EVAL{"Pasangan Stereo Berkorelasi?\n(FL/FR atau SL/SR)\nSide = (R - L) mod 24-bit"}
    MS_ON["Aktifkan Mode Side:\nSetel rice_k[1] atau rice_k[5] Bit 7 = 1"]
    MS_OFF["Pertahankan Mode L / R Terpisah"]
    PRED["Uji 4 Prediktor Linear per Kanal\n(Order-4, Order-1, Order-2, Order-0)"]
    CLZ["Pemetaan ZigZag Error -> Tak Bertanda z\nHitung Rice k Optimal via Instruksi CLZ"]
    CMP{"Ukuran Terkompresi < Ukuran Verbatim?"}
    RICE["Tulis Header 14B + Anchor 0 (3B/ch)\n+ Bitstream Escaped Golomb-Rice"]
    VERB["Aktifkan HT306_FLAG_VERBATIM_RAW\nKemas PCM Mentah: 32b / 24b / 16b / 12b / 10b"]
    CRC["Hitung CRC-8 (poly 0x07)\natas Header[2..12] + Payload -> Offset 13"]

    IN --> SHIFT --> SIL
    SIL -->|"Ya"| MARK_SIL --> CRC
    SIL -->|"Tidak"| MS_EVAL
    MS_EVAL -->|"Lebih Hemat Bit"| MS_ON --> PRED
    MS_EVAL -->|"Tidak Hemat"| MS_OFF --> PRED
    PRED --> CLZ --> CMP
    CMP -->|"Ya"| RICE --> CRC
    CMP -->|"Tidak"| VERB --> CRC
```

### Penjelasan Alur Kompresi Codec Per Bagian:
1. **Input Blok & Seleksi Shift 1-Bit (`0..15`):** Menerima 48 sampel beruntun (`0,5 ms` pada `96 kHz`) untuk 6 kanal. Bila sinyal memiliki bit nol bawah (*16-in-24*) atau ABR menurunkan presisi dinamis, pergeseran kanan membulat simetris diterapkan sebelum tahap prediksi.
2. **Deteksi Kanal Hening (`0x7F`):** Setiap kanal tanpa sinyal selama satu blok langsung diberi penanda `0x7F` sehingga memakan nol bit *payload* tanpa mengganggu bit kontrol bit-7 di `rice_k[0/1/5]`.
3. **Transformasi Mid-Side Berpasangan:** Mengukur selisih antara kanal kiri dan kanan pada pasangan depan dan belakang secara independen. Saat dialog tengah atau suara mono mendominasi pasangan stereo, selisih `R - L` mendekati nol sehingga kode residual menyusut drastis tanpa kehilangan 1 bit data pun.
4. **Kompetisi 4 Prediktor & Estimasi `k` (`CLZ`):** Menguji empat prediktor polinomial sekaligus (`Order-4/1/2/0`) per kanal aktif lalu memilih kode dengan total bit paling ringkas.
5. **Jaminan Batas Ukuran Verbatim & Proteksi `CRC-8`:** Jika sinyal bersifat acak murni dan membesar bila dikompresi, jalur *verbatim* menjamin panjang paket tidak pernah melampaui batas presisi aktif (`878 B` pada 24-bit, `590 B` pada 16-bit, `446 B` pada 12-bit), ditutup oleh pengecekan integritas `CRC-8`.

Nilai selisih (*residual*) dihitung dalam aritmetika komplemen-2 24-bit:

$$e_c[n] = \mathrm{sext}_{24}\left(x_c[n] - \hat{x}_c[n]\right)$$

---

## 2.4. Pemetaan ZigZag & *Escaped Golomb-Rice Coding*

1. **ZigZag Mapping:** Mengubah angka bertanda $e_c[n] \in [-2^{23}, 2^{23}-1]$ menjadi bilangan bulat tak bertanda $z \in [0, 2^{24}-1]$ agar angka di sekitar nol selalu bernilai positif kecil:

   $$z = (e \ll 1) \oplus (e \gg 31)$$

2. **Penentuan Parameter Optimal $k$ dengan Instruksi Hardware `CLZ`:**
   Parameter Golomb-Rice $k_c \in \lbrace 0, \dots, 22 \rbrace$ dihitung dari rata-rata residual kondisi tunak ($n \ge 3$):

   $$k_c = \min\left(22,\ 31 - \mathrm{CLZ}(\bar{z}_c)\right)$$

   Untuk sampel transisi awal $n \in \lbrace 1, 2 \rbrace$, digunakan $k_{\mathrm{warmup}} = k_c + 6$ agar lonjakan polinomial awal tidak memperbesar kode unary.

3. **Kode Bit *Escaped Golomb-Rice*:**
   Bagi nilai $z$ menjadi kuosien $q = \lfloor z / 2^k \rfloor$ (`q = z >> k`) dan sisa $r = z \bmod 2^k$ (`r = z & ((1 << k) - 1)`):
   * **Kondisi Normal** ($q < 15$): Tulis $q$ buah bit `1`, diikuti 1 bit `0` (*stop bit*), lalu tulis sisa $r$ sebanyak $k$ bit.
   * **Kondisi *Transient / Explosion Escape*** ($q \ge 15$): Tulis `15` buah bit `1` diikuti bit `0`, lalu tulis nilai utuh $z$ sebanyak **25 bit mentah**. Mekanisme *escape* ini menjamin bahwa ledakan ekstrem (*full-scale white noise*) sekalipun tidak akan pernah menyebabkan *buffer overflow*.

---

## 2.5. Alur Filter Pengaman Bandwidth Lossless (`AdaptiveUsbBudgetController` Hybrid ABR & Mode Experiment)

Mengalirkan audio `96 kHz / 24-bit 5.1` melintasi jalur `12 Mbps` USB 1.1 Full-Speed membutuhkan mekanisme pengaman waktu nyata agar antrean transfer host OS maupun buffer penerima RP2350 tidak mengalami stagnasi. Alih-alih menurunkan resolusi secara permanen atau memotong puncak sinyal, aplikasi PC mengevaluasi kondisi jalur setiap blok `0,5 ms`:

```mermaid
flowchart TD
    BLK["Input Blok Terkuantisasi: 48 Frame x 6 Kanal\n(PCM 24-bit Bertanda dari Audio Engine PC)"]
    EXP{"Mode Experiment Aktif?\n(experiment_mode == ON)"}
    EXP_Q["Terapkan Bit-Depth Manual (1..24 bit)\nQuantizePcm24Block + Opsi TPDF Dither\nLewati Filter Pengaman Hybrid ABR"]

    ABR_Q["Kuantisasi ke Kedalaman ABR Aktif (24..16 bit)\nshift = active_shift_bits (0..8)\nTerapkan NextTpdfDither bila shift > 0"]
    ENCODE["Kompres Subframe via Codec Opsi B\nUkur Ukuran Paket USB Aktual (Byte)"]

    SENS["Kumpulkan 4 Sinyal Telemetri Jalur:\n1. VBV Debt: utang byte wire_debt vs laju kuras 960 KB/s\n2. EWMA Rate: rata-rata laju KB/s vs 1.040 KB/s\n3. RP2350 BBA: usb_queued_blocks vs [12, 24, 42]/128\n4. QPC Stall: WinUSB Wait Debt >= 10 ms / 16 ms"]

    EMERG{"Risiko Underrun Darurat?\nQueue < 12 blok & laju >= 650 KB/s\n(Di luar masa jeda bangun 250 ms)"}
    FAST{"Beban Berat VBV / Antrean?\ndebt >= 16.384 B (turun 2-bit)\natau debt >= 8.192 B (turun 1-bit)\natau Q < 24 & laju >= 700 KB/s"}
    SLOW{"Kelebihan Laju Berkelanjutan?\nEWMA > 1.040 KB/s selama > 60 ms\natau QPC WinUSB TX Stall >= 10 ms"}
    STEP_DN["Turunkan Resolusi (+1 atau +2 bit shift)\nDibatas Ketat kMaxAutoShiftBits = 8\n(Lantai Kualitas Minimum = 16-bit)"]

    UP_CHK{"Jalur Kembali Longgar & Stabil?\nlaju <= 950 KB/s (<= 915 KB/s pasca-stall)\n& Queue >= 42/128 (atau tak tersambung)\n& Bertahan Stabil >= 1.500 ms?"}
    STEP_UP["Naikkan Resolusi (-1 bit shift)\nUji Pemulihan Menuju 24-bit Penuh (shift = 0)"]
    HOLD["Pertahankan Shift Saat Ini\nKirim Paket ke 8-Slot Async WinUSB"]

    BLK --> EXP
    EXP -->|"Ya"| EXP_Q --> ENCODE
    EXP -->|"Tidak"| ABR_Q --> ENCODE --> SENS --> EMERG
    EMERG -->|"Ya"| STEP_DN --> HOLD
    EMERG -->|"Tidak"| FAST
    FAST -->|"Ya"| STEP_DN
    FAST -->|"Tidak"| SLOW
    SLOW -->|"Ya"| STEP_DN
    SLOW -->|"Tidak"| UP_CHK
    UP_CHK -->|"Ya"| STEP_UP --> HOLD
    UP_CHK -->|"Tidak"| HOLD
```

### Penjelasan Teknis Per Bagian (Terstruktur & Jelas untuk Semua Kalangan)

| Komponen / Tahapan Filter | Prinsip Kerja (Penjelasan Teknis Sederhana) | Parameter & Batas Tepat di Kode |
| :--- | :--- | :--- |
| **1. Bypass Mode Experiment (`experiment_mode`)** | Saklar pengujian manual pada antarmuka UI (aktif di seluruh profil termasuk Direct Studio). Ketika diaktifkan, seluruh pengontrol otomatis Hybrid ABR dilewati sehingga pengguna atau peneliti dapat menguji perilaku codec tepat pada `1` hingga `24 bit` dengan kendali TPDF dither ON/OFF. | Rentang presisi `1..24 bit`; batas `shift_bits` `[0..15]`; opsi TPDF dither Xorshift32 (`NextTpdfDither`). |
| **2. Pelacak Utang Bandwidth VBV (`wire_debt_bytes`)** | Bekerja seperti pencatat saldo antrean data USB. Setiap paket yang keluar menambah jumlah byte ke pencatat utang (`wire_debt_bytes`), sementara setiap detik yang berlalu mengurangi utang sesuai kapasitas aman USB (`960 KB/s`). Lonjakan suara singkat hanya menaikkan saldo sesaat; kepadatan ekstrem yang berkepanjangan akan menyentuh batas pemicu. | Laju kuras target **`960,0 KB/s`**; turun cepat 1-bit pada **`8.192 B`** (`~8 ms` antrean); turun berat 2-bit pada **`16.384 B`** (`~16 ms` antrean); batas plafon utang **`49.152 B`**; masa jeda (*cooldown*) **`80/40` blok (`~40 ms`)**. |
| **3. Filter Laju Lambat EWMA (`kStepDownCeilingKbs`)** | Menghitung rata-rata berjalan (*exponential moving average*) throughput USB. Mencegah penurunan bit-depth akibat puncak musik sangat singkat; penurunan hanya aktif jika beban rata-rata menembus batas aman USB 1.1 secara terus-menerus di atas `60 ms`. | Batas penurunan **`1.040,0 KB/s`** bertahan **`120/60` blok (`~60 ms`)**; jeda antar-penurunan **`240/120` blok (`~120 ms`)**; hanya aktif bila laju nyata melampaui **`700 KB/s`** (normal) / **`650 KB/s`** (darurat) agar audio pelan tidak ikut diturunkan. |
| **4. Sensor Antrean Buffer RP2350 (`EP 0x83` BBA)** | Membaca langsung tingkat isi buffer SRAM RP2350 (`usb_queued_blocks` dari total `128` blok) yang dikirim balik tiap `20 ms`. Memastikan PC segera melonggarkan ukuran paket jika buffer di mikrokontroler mulai menipis akibat kemacetan USB. | Batas waspada **`Q < 24`** (`< 12 ms` @ 96k); batas darurat **`Q < 12`** (`< 6 ms` @ 96k); syarat sehat untuk naik kembali **`Q >= 42`**. Dinonaktifkan selama **`250 ms` `in_resume_grace`** saat baru bangun/mulai. |
| **5. Sensor Kemacetan Driver WinUSB (`QPC TX Stall`)** | Memakai pewaktu presisi tinggi Windows (`QueryPerformanceCounter`) untuk mengukur durasi tunggu saat seluruh `8` slot asinkron WinUSB sedang penuh. Mendeteksi kemacetan penjadwal USB Windows (`xHCI` / Hub) lebih awal sebelum buffer RP2350 sempat kosong. | Mengakumulasi penalti waktu (`m_tx_wait_debt_us`): memicu penurunan pada **`>= 10 ms` akumulasi** atau **`>= 16 ms` tunggu tunggal**; meluruh **`-3 ms`** tiap pengiriman lancar; menahan kenaikan selama **`600 ms`** serta memperketat syarat naik menjadi **`<= 915,0 KB/s`**. |
| **6. Kuantizer Halus 1-Bit + TPDF Dither & Lantai 16-Bit** | Saat salah satu pengaman aktif, kedalaman bit dikurangi bertahap **`1-bit` demi `1-bit`** disertai *TPDF dither* (derau acak segitiga berlevel sangat rendah agar galat pembulatan tidak memunculkan distorsi nada harmonik). Pengurangan otomatis **dibatasi paling rendah di `16-bit`** (`kMaxAutoShiftBits = 8`) demi mempertahankan kualitas minimal setara CD studio. | Pergeseran otomatis **`0..8 bit`** (**`24-bit` sampai `16-bit`**); dikodekan presisi ke `flags[7:5]` + `rice_k[0]` Bit `7`. |
| **7. Uji Pemulihan Bertahap (`1.500 ms` Hold)** | Setelah beban audio kembali ringan, ABR tidak langsung melompat ke `24-bit` agar tidak terjadi osilasi naik-turun cepat. Sistem menahan kondisi hingga throughput turun di bawah `950 KB/s` (`915 KB/s` pasca-stall) dan antrean RP2350 stabil **`>= 42/128`** selama **`1.500 ms`** (`3.000` blok @ 96k), lalu menguji naik `1-bit` per siklus hingga kembali **24-bit penuh (*bit-exact*)**. | Target pemulihan **`950,0 KB/s`** (`915,0 KB/s` bila sempat stall `< 600 ms`); durasi tahan stabil **`3.000` / `1.500` blok (`~1.500 ms`)**. |

---

## 2.6. Struktur Paket USB (`HT306_LosslessHeader_t` — Header 14-Byte)

```text
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|       sync_word (0xA55A)      |          packet_len           |  Offset 0..3
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|   sequence    |     flags     |  num_frames   |   rice_k[0]   |  Offset 4..7
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|   rice_k[1]   |   rice_k[2]   |   rice_k[3]   |   rice_k[4]   |  Offset 8..11
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|   rice_k[5]   | payload_crc8  |                               |  Offset 12..13
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+                               +
|                  Anchor Frame 0 (6 Ch x 3B = 18B)             |  Offset 14..31
+                               +-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                               |  Packed Golomb-Rice Bitstream |  Offset 32..N
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Offset Byte | Nama Field | Tipe | Deskripsi |
| :---: | :--- | :---: | :--- |
| **`0..1`** | `sync_word` | `uint16_t` | Penanda awal paket (`0xA55A`, Little-Endian: `0x5A, 0xA5`). |
| **`2..3`** | `packet_len` | `uint16_t` | Panjang total paket dalam byte (`header + payload`) untuk penyatuan potongan 64-byte USB Bulk. |
| **`4`** | `sequence` | `uint8_t` | Nomor urut paket (`0..255`) untuk deteksi *packet drop*. |
| **`5`** | `flags` | `uint8_t` | Bit `0`: `HT306_FLAG_RATE_96KHZ` (`1` = `96 kHz`, `0` = `48 kHz`), Bit `1`: `HT306_FLAG_BITDEPTH_24` (transport PC `24-bit`, *verbatim* `878 B`), Bit `2`: `HT306_FLAG_CHANNELS_8` (ditolak decoder), Bit `3`: `HT306_FLAG_BITDEPTH_32` (maks `1.166 B`), Bit `4`: `HT306_FLAG_VERBATIM_RAW` (fallback mentah `32b`/`24b`/`16b`/`12b`/`10b`), Bit `5..7`: `HT306_FLAG_SHIFT_MASK` (`shift_code * 2` pergeseran kanan kasar). |
| **`6`** | `num_frames` | `uint8_t` | Jumlah sampel per channel dalam paket (default: `48`). |
| **`7..12`** | `rice_k[6]` | `uint8_t[6]` | Bit `0..4`: parameter Golomb-Rice $k \in \lbrace 0, \dots, 22 \rbrace$ (`30` pada 32-bit); Bit `5..6`: `pred_code` (`0`=O4, `1`=O1, `2`=O2, `3`=O0); **Bit `[6:0] == 0x7F`**: lewati kanal hening (`0` bit payload); **Bit `7` flag kontrol**: `rice_k[0]` = `+1` *fine-shift* (`0..15` gabungan), `rice_k[1]` = *Front Mid-Side* (`FR = FR - FL`), `rice_k[5]` = *Surround Mid-Side* (`SR = SR - SL`), `rice_k[2,3,4]` = `0`. |
| **`13`** | `payload_crc8` | `uint8_t` | Checksum `CRC-8` (polinomial `0x07`, LUT `256 B`) yang dihitung atas **Header `[2..12]` + seluruh byte `payload`**. |
| **`14..31`** | `anchor[6]` | `18 Byte` | Sampel pertama (`Frame 0`) mentah 24-bit signed untuk ke-6 channel (`6 × 3 Byte`). |
| **`32..N`** | `bitstream` | Variabel | Aliran bit residual `Frame 1..47` yang dipadatkan dengan *Escaped Golomb-Rice*. |
