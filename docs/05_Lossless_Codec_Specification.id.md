# 5. Spesifikasi Matematis & Protokol Codec *Real-Time Lossless* (`48 / 96 kHz 24-bit 5.1`)

🌐 **Bahasa:** [English](./05_Lossless_Codec_Specification.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) · Berikutnya: **[6. Filter Pengaman Bandwidth USB & Hybrid ABR](./06_Adaptive_ABR_and_Safety_Filters.id.md)**

Dokumen ini menjabarkan spesifikasi matematis dan struktur paket yang diimplementasikan secara identik pada [`firmware/include/lossless_codec.h`](../firmware/include/lossless_codec.h), [`firmware/src/lossless_codec.c`](../firmware/src/lossless_codec.c), dan [`firmware/src/usb_descriptors.c`](../firmware/src/usb_descriptors.c).

---

## 5.1. Mengapa Diperlukan Kompresi *Real-Time Lossless*?

Antarmuka USB bawaan pada mikrokontroler `RP2350` / `RP2040` bekerja pada standar **USB 1.1 Full-Speed (`12 Mbps`)** dengan batas kapasitas praktis sekitar **`1.000 KB/detik`**:
* **Mode `48 kHz / 24-bit 5.1` (Mentah):** `48.000 × 6 × 3 Byte = 864 KB/detik` *(Muat di kabel USB Full-Speed)*.
* **Mode `96 kHz / 24-bit 5.1` (Mentah):** `96.000 × 6 × 3 Byte = 1.728 KB/detik` *(Melebihi batas fisik USB Full-Speed sebesar 72%)*.

Dengan **Codec Lossless Adaptif Multi-Tahap** (**`Order-4 / 1 / 2 / 0` Prediktor Linear + Pairwise Mid-Side Stereo + Silent-Channel Skip + Pergeseran Halus `1-Bit` / *Wasted-Bits* `16-in-24` + Escaped Golomb-Rice + Packed Verbatim Fallback**), aliran mentah `1.728,0 KB/detik` dipadatkan rata-rata menjadi ~**`716,1 KB/detik` (`41,4%`)** dengan **kemurnian matematis 100% (`0 bit error`)** saat ruang bandwidth mencukupi serta waktu buka kompresi `< 0,03 milidetik` di `Core 1` `RP2350-Zero`. Protokol paket yang sama menangani aliran **48 kHz** maupun **96 kHz** (dibedakan lewat `flags` Bit `0`). Jika derau terburuk melampaui kapasitas kabel USB 1.1, kendali laju dinamis pada sisi PC ditangani oleh **[06. Filter Pengaman Bandwidth & Hybrid ABR](./06_Adaptive_ABR_and_Safety_Filters.id.md)**.

---

## 5.2. Arsitektur Mikro-Frame `0,5 ms` (`48 Sampel / Channel`)

Setiap paket USB mengemas tepat **48 frame waktu** (`0,5 milidetik` pada `96 kHz`, atau `1,0 milidetik` pada `48 kHz`), total `288 sampel` (`6 channel × 48`).
* **Sampel ke-0 (`Anchor Frame`):** Dikirim mentah tanpa kompresi (`18 byte` untuk seluruh kanal aktif, mulai Offset `14`) agar setiap paket bersifat **100% independen (*stateless across packets*)**. Jika 1 paket rusak di kabel USB, paket berikutnya langsung pulih seketika tanpa galat prediktor.

---

## 5.3. Pipeline Encoder Multi-Tahap (`Order-4/1/2/0`, Shift, Mid-Side & Verbatim Guard)

### Mekanisme Kerja Encoder Per Blok (`48` Frame)
1. **Tahap 1 — Input & Deteksi Otomatis `16-in-24` / Pergeseran `1-Bit`:**
   * Menerima blok `48 × 6 = 288` sampel PCM 24-bit bertanda (`pcm_in`).
   * **Deteksi `16-in-24` Tanpa Rugi:** Bila `shift_bits_in == 0` dan mode *verbatim* tidak dipaksa, encoder menghitung operasi *bitwise-OR* seluruh `288` sampel (`all_or`). Jika blok tidak bernilai nol total dan `(all_or & 0xFF) == 0` (seluruh 8 bit LSB bawah adalah nol murni, misal audio 16-bit di wadah 24-bit), sistem otomatis menyetel `shift_bits = 8` tanpa kehilangan data.
   * **Pembulatan Simetris & Pengemasan Terpisah:** Untuk setiap `shift_bits` (`0..15`, baik `8` otomatis maupun permintaan ABR/Mode Experiment), tiap sampel dibulatkan simetris dengan `(s >= 0) ? ((s + 2^(shift-1)) >> shift) : -(((-s) + 2^(shift-1)) >> shift)` dan dibatasi rentang bertandanya. Nilai shift dikodekan tepat dalam dua field header: `shift_code = shift_bits >> 1` pada `flags[7:5]` (pergeseran genap `0, 2, ..., 14`) ditambah bit `+1` `fine_shift = shift_bits & 1` pada `rice_k[0]` Bit `7` (`0x80`).
2. **Tahap 2 — Deteksi Kanal Hening (`0x7F`):** Setiap kanal yang ke-48 sampelnya pasca-shift bernilai nol penuh diberi penanda `rice_k[ch] & 0x7F == 0x7F` (`HT306_RICE_SILENT_CH`), mengirim **0 byte anchor dan 0 bit payload** sambil menjaga Bit `7` tetap tersedia untuk flag kontrol.
3. **Tahap 3 — *Lossless Pairwise Mid-Side* (`FL/FR`, `SL/SR`):** Untuk pasangan stereo depan (`0/1`) dan belakang (`4/5`), encoder membandingkan biaya bit antara pengodean `R` mandiri melawan selisih modulo-24-bit `Side = sext24(R - L)`. Jika `Side` nol total (`L == R`), `R` ditandai `0x7F | side_bit`. Jika `Side` lebih hemat, encoder menyimpan deret `Side` dan menyalakan `rice_k[1]` Bit `7` (Depan) atau `rice_k[5]` Bit `7` (Belakang). Decoder memulihkan `R = sext24(L + Side)` presisi bit-demi-bit.
4. **Tahap 4 — Kompetisi 4 Prediktor Per Kanal (`pred_code` di `rice_k[c]` bit `[6:5]`):** Untuk sampel $n \in \lbrace 1, \dots, 47 \rbrace$, menguji seluruh 4 prediktor integer lalu memilih total bit terkecil:
   * `pred_code = 0` (**Order-4**, default): Transisi awal ($n = 1,2,3$): $x_c[0]$, $2x_c[1] - x_c[0]$, $3x_c[2] - 3x_c[1] + x_c[0]$; Kondisi tunak ($n \ge 4$):

$$\hat{x}_c[n] = 4x_c[n-1] - 6x_c[n-2] + 4x_c[n-3] - x_c[n-4]$$

   * `pred_code = 1` (**Order-1**): $\hat{x}_c[n] = x_c[n-1]$
   * `pred_code = 2` (**Order-2**): $\hat{x}_c[n] = 2x_c[n-1] - x_c[n-2]$ ($x_c[0]$ pada $n=1$)
   * `pred_code = 3` (**Order-0**): $\hat{x}_c[n] = 0$ (optimal untuk frekuensi tinggi tak berkorelasi)
   * Nilai selisih (*residual*) dalam aritmetika komplemen-2 24-bit:

$$e_c[n] = \mathrm{sext}_{24}\left(x_c[n] - \hat{x}_c[n]\right)$$

5. **Tahap 5 — Guard Ukuran (*Packed Verbatim* Anti-Overflow) & Segel `CRC-8`:** Jika hasil Golomb-Rice melampaui ukuran payload mentah (`raw_payload_len`) atau meluber dari kapasitas `BitWriter`, encoder beralih ke mode mentah terkemas (`HT306_FLAG_VERBATIM_RAW`) sesuai presisi aktif: **32-bit (`1.166 B`)**, **24-bit (`878 B`)**, **16-bit (`590 B`, `shift_bits 8..11`)**, **12-bit (`446 B`, 2 sampel/3 byte, `shift_bits 12..13`)**, atau **10-bit (`374 B`, 4 sampel/5 byte, `shift_bits 14..15`)** per 48 frame, lalu menutup paket dengan `CRC-8` atas byte `[2..12]` + payload.

#### Alur Keputusan A: Deteksi Kanal Hening & Transformasi Mid-Side Berpasangan

```mermaid
flowchart TD
    PAIR["Input Pasangan Kanal\n(FL/FR, SL/SR, atau C/LFE)"]
    IS_ZERO{"Ke-48 Sampel == 0?"}
    TAG_SIL["Setel rice_k[ch] = 0x7F\nKirim 0 Byte Anchor & 0 Bit Payload"]
    IS_PAIR{"Pasangan Stereo Kiri/Kanan?\n(Ch 0/1 atau Ch 4/5)"}
    EVAL_MS["Bandingkan Biaya Bit:\nL/R Terpisah vs Side = (R - L) mod 24-bit"]
    USE_MS{"Mode Side Lebih Hemat?"}
    SET_BIT7["Aktifkan Bit-7 Side Flag\n(rice_k[1] / rice_k[5] = 0x80)\nEncode L dan Side"]
    KEEP_LR["Pertahankan Bit-7 = 0\nEncode Kanal Terpisah"]

    PAIR --> IS_ZERO
    IS_ZERO -->|"Ya"| TAG_SIL
    IS_ZERO -->|"Tidak"| IS_PAIR
    IS_PAIR -->|"Tidak (C/LFE)"| KEEP_LR
    IS_PAIR -->|"Ya"| EVAL_MS --> USE_MS
    USE_MS -->|"Ya"| SET_BIT7
    USE_MS -->|"Tidak"| KEEP_LR
```

#### Alur Keputusan B: Kompetisi Prediktor, Rice Escape & Packed Verbatim Guard

```mermaid
flowchart TD
    CH["Deret Sampel Kanal Aktif"] --> COMP["Uji 4 Prediktor\n(Order-4, Order-1, Order-2, Order-0)"]
    COMP --> CLZ["Pemetaan ZigZag Residual\nPilih k Optimal via Instruksi CLZ"]
    CLZ --> ESC{"Kuosien q >= 15?"}
    ESC -->|"Tidak (q < 15)"| R_NORM["Tulis q Bit '1' + Stop '0'\n+ Sisa r sebanyak k Bit"]
    ESC -->|"Ya (Transien)"| R_ESC["Tulis 15 Bit '1' + Stop '0'\n+ Nilai Mentah 25-Bit"]
    R_NORM --> SZ{"Ukuran Rice\n< Sampel Mentah?"}
    R_ESC --> SZ
    SZ -->|"Ya"| OUT_RICE["Kemas Anchor 0 + Bitstream Rice"]
    SZ -->|"Tidak (Noise)"| OUT_VERB["Aktifkan Flag Verbatim\nKemas 32b / 24b / 16b / 12b / 10b"]
    OUT_RICE --> CRC["Tutup Paket dengan CRC-8\n(Header[2..12] + Payload)"]
    OUT_VERB --> CRC
```

---

## 5.4. Pemetaan ZigZag & *Escaped Golomb-Rice Coding*

1. **ZigZag Mapping:** Mengubah angka bertanda $e_c[n] \in [-2^{23}, 2^{23}-1]$ menjadi bilangan tak bertanda $z \in [0, 2^{24}-1]$ agar selisih kecil tetap bernilai positif kecil:

   $$z = (e \ll 1) \oplus (e \gg 31)$$

2. **Penentuan Parameter Optimal $k$ dengan Instruksi Hardware `CLZ`:**
   Parameter Golomb-Rice $k_c \in \lbrace 0, \dots, 22 \rbrace$ diturunkan dari rata-rata residual kondisi tunak ($n \ge 3$ untuk Order-4, atau seluruh $n \ge 1$ pada Order `0/1/2`):

   $$k_c = \min\left(22,\ 31 - \mathrm{CLZ}(\bar{z}_c)\right)$$

   Untuk transisi awal Order-4 ($n \in \lbrace 1, 2 \rbrace$), dipakai $k_{\mathrm{warmup}} = k_c + 6$ (`base_k <= 16`) agar lonjakan polinomial awal tidak memperbesar panjang kode unary.

3. **Kode Bit *Escaped Golomb-Rice*:**
   Nilai $z$ dipecah menjadi kuosien $q = \lfloor z / 2^k \rfloor$ (`q = z >> k`) dan sisa $r = z \bmod 2^k$ (`r = z & ((1 << k) - 1)`):
   * **Normal ($q < 15$):** Tulis $q$ bit `1`, 1 bit `0` (*stop bit*), lalu $r$ sebanyak $k$ bit.
   * **Transient Escape ($q \ge 15$):** Tulis `15` bit `1` + bit `0`, diikuti `25` bit mentah (`33` bit pada mode 32-bit) dari $z$ agar sinyal ledakan terburuk tetap terikat batas ukuran paket.

---

## 5.5. Struktur Paket USB (`HT306_LosslessHeader_t` — Header 14-Byte)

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
| **`5`** | `flags` | `uint8_t` | Bit `0`: `HT306_FLAG_RATE_96KHZ` (`1` = `96 kHz`, `0` = `48 kHz`), Bit `1`: `HT306_FLAG_BITDEPTH_24` (maks `878 B`), Bit `2`: `HT306_FLAG_CHANNELS_8` (ditolak), Bit `3`: `HT306_FLAG_BITDEPTH_32` (maks `1.166 B`), Bit `4`: `HT306_FLAG_VERBATIM_RAW` (fallback mentah `32b`/`24b`/`16b`/`12b`/`10b`), Bit `5..7`: `HT306_FLAG_SHIFT_MASK` (`shift_code * 2` pergeseran kanan kasar). |
| **`6`** | `num_frames` | `uint8_t` | Jumlah sampel per channel per paket (default: `48`). |
| **`7..12`** | `rice_k[6]` | `uint8_t[6]` | Bit `0..4`: parameter Golomb-Rice $k \in \lbrace 0, \dots, 22 \rbrace$ (`30` pada 32-bit); Bit `5..6`: `pred_code` (`0`=O4, `1`=O1, `2`=O2, `3`=O0); **Bit `[6:0] == 0x7F`**: lewati kanal hening (`0` bit payload); **Bit `7` flag kontrol**: `rice_k[0]` = `+1` *fine-shift* (`0..15` gabungan), `rice_k[1]` = *Front Mid-Side* (`FR = FR - FL`), `rice_k[5]` = *Surround Mid-Side* (`SR = SR - SL`), `rice_k[2,3,4]` = `0`. |
| **`13`** | `payload_crc8` | `uint8_t` | Checksum `CRC-8` (polinomial `0x07`, LUT `256 B`) atas **Header `[2..12]` + seluruh byte `payload`**. |
| **`14..31`** | `anchor[6]` | `18 Byte` | Sampel awal Frame 0 (PCM 24-bit signed) untuk seluruh kanal aktif. |
| **`32..N`** | `bitstream` | Variabel | Aliran bit residual *Escaped Golomb-Rice* untuk `Frame 1..47`. |
