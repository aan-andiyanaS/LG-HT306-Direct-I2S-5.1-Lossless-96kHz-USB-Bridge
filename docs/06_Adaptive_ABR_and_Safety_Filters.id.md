# 6. Filter Pengaman Bandwidth USB & Hybrid ABR (`AdaptiveUsbBudgetController` & Mode Experiment)

🌐 **Bahasa:** [English](./06_Adaptive_ABR_and_Safety_Filters.md) | **Bahasa Indonesia**

[⬅️ Kembali ke README Utama](../README.id.md) · Sebelumnya: **[5. Spesifikasi Codec Lossless](./05_Lossless_Codec_Specification.id.md)** · Berikutnya: **[7. Firmware PIO 4-Lane I2S & DMA RP2350](./07_RP2350_PIO_I2S_and_DualCore_DMA.id.md)**

Spesifikasi ini mendokumentasikan mekanisme pengaman bandwidth sisi PC, sensor kemacetan driver USB, serta kuantizer manual pada [`pc_stream_app/src/audio_capture.cpp`](../pc_stream_app/src/audio_capture.cpp), [`pc_stream_app/src/audio_rate_dsp.h`](../pc_stream_app/src/audio_rate_dsp.h), dan [`pc_stream_app/src/usb_transport.cpp`](../pc_stream_app/src/usb_transport.cpp).

---

## 6.1. Mengapa Pengendali Laju Adaptif Hibrida Diperlukan

Antarmuka USB 1.1 Full-Speed (`12 Mbps`) memiliki batas fisik nyata di kisaran **`1.000 KB/s`** (termasuk overhead USB Host Controller / *Transaction Translator*). Meskipun audio multi-kanal tipikal terkompresi hingga rata-rata ~`716,1 KB/s`, derau penuh (*worst-case noise*) atau sinyal akustik sangat kompleks sesekali mendekati ukuran *verbatim* (`878 B` per blok `0,5 ms` = `1.715 KB/s` pada `96 kHz`), yang dapat menjenuhkan antrean *bulk* WinUSB atau menguras ring buffer `64 ms` (`128` blok) di mikrokontroler.

Alih-alih memangkas kedalaman bit secara permanen atau memotong puncak suara, aplikasi PC menjalankan **pipeline pengaman deterministik per blok `0,5 ms`** dengan plafon target **`<= 960 KB/s`**:
1. **Operasi Default Lossless (`24-bit`):** Mengirim PCM `24-bit` utuh (*bit-exact*) selama ruang bandwidth dan antrean buffer memadai (`shift = 0`).
2. **Penurunan Bertahap `1-Bit` (`23..16 bit`):** Menurunkan presisi `1-bit` demi `1-bit` (disertai *TPDF dither*) hanya bila sensor kemacetan aktif, dengan batas lantai tegas di **`16-bit` kualitas CD (`kMaxAutoShiftBits = 8`)**.
3. **Pemulihan Tenang (`1.500 ms` Hold + Uji Spekulatif):** Menahan kondisi stabil selama `1.500 ms` sebelum menguji kenaikan `1 bit` per tahap hingga kembali ke `24-bit` penuh.

---

## 6.2. Arbitrasi Gabungan 4 Sensor & Mesin Status Kedalaman Bit

Setiap blok `48`-frame mengevaluasi empat tingkat prioritas di dalam `AdaptiveUsbBudgetController::UpdateAfterEncode()` sebelum menetapkan `active_shift_bits` untuk sub-frame berikutnya (`P1` Darurat → `P2` Utang Cepat VBV → `P3` EWMA Lambat / Antrean Sedang → `P4` Pemulihan Tenang):

```mermaid
flowchart TD
    M["Metrik Paket Keluar & Umpan Balik Hardware"] --> S1["Akumulator VBV Debt\n+packet_len - kuras 960 KB/s"]
    M --> S2["Filter EWMA Lambat\nRata-Rata Laju KB/s"]
    M --> S3["Sensor BBA RP2350\nusb_queued_blocks (EP 0x83)"]
    M --> S4["Sensor Stall QPC WinUSB\nUtang Tunggu OVERLAPPED"]

    S1 --> G1
    S2 --> G1
    S3 --> G1
    S4 --> G1

    G1{"P1 Kondisi Darurat?\n(Q < 12 atau Stall QPC Baru) & Laju >= 650 KB/s\n(Di luar masa jeda 250 ms)"}
    G2{"P2 / Beban Berat Cepat?\nVBV >= 16 KB (+2b) atau >= 8 KB (+1b)\natau (Q < 24 & Laju >= 700 KB/s)"}
    G3{"P3 Beban Berkelanjutan?\nEWMA > 1.040 KB/s (> 60 ms)"}

    DN["Turunkan Shift (+1 atau +2 bit)\nTerapkan TPDF Dither | Lantai = 16-Bit (shift <= 8)"]
    OK["Jalur Aman\nPerbarui Penghitung Pemulihan Zona Hijau"]

    G1 -->|"Ya"| DN
    G1 -->|"Tidak"| G2
    G2 -->|"Ya"| DN
    G2 -->|"Tidak"| G3
    G3 -->|"Ya"| DN
    G3 -->|"Tidak"| OK
```

```mermaid
stateDiagram-v2
    state "24-Bit Penuh" as Full24
    state "Fine-Shift ABR" as DynShift
    state "Jeda Bangun" as Grace
    state "Mode Experiment" as ExpMode

    [*] --> Full24
    Full24 --> DynShift: Overload
    DynShift --> DynShift: Turun atau Uji Naik
    DynShift --> Full24: shift = 0
    Full24 --> Grace: Bangun atau Mulai
    Grace --> Full24: 250 ms
    Full24 --> ExpMode: Aktifkan
    DynShift --> ExpMode: Aktifkan
    ExpMode --> Full24: Matikan
```

* **Definisi Status & Aturan Transisi:**
  * **`24-Bit Penuh` (`shift = 0`):** Jalur *bit-exact* `24-bit` utuh menuju encoder lossless. Masuk ke `Fine-Shift ABR` saat pemicu overload aktif (*cooldown* `40–120 ms`).
  * **`Fine-Shift ABR` (`23..16 bit` | `TPDF Aktif`):** Di dalam status ini, overload berkelanjutan menurunkan resolusi `+1` atau `+2` bit (`shift <= 8`, lantai `16-bit`). Saat laju stabil `<= 950 KB/s` (`<= 915 KB/s` dalam `600 ms` pasca-stall QPC) dan antrean `Q >= 42/128` bertahan `>= 1.500 ms`, sistem menguji naik `-1` bit hingga `shift = 0` kembali ke `24-Bit Penuh`.
  * **`Jeda Bangun` (`250 ms`):** Menahan pemicu darurat BBA selama `250 ms` saat pemutaran baru dimulai atau bangun dari *sleep* selagi buffer RP2350 terisi ulang.
  * **`Mode Experiment` (`1..24 bit`):** Melewati Hybrid ABR penuh untuk pengujian kedalaman bit tetap secara manual.

---

## 6.3. Cara Kerja & Rincian Tiap Modul Sub-Filter (`7` Modul)

### Sub-Filter 1: Gerbang Hening (`~600 ms`) & Jendela Jeda Bangun (`250 ms` *Resume Grace*)
**Tujuan:** Mencegah keheningan sistem menghasilkan lalu lintas USB tanpa guna, membersihkan status filter saat audio berhenti, dan meredam alarm buffer kosong palsu selagi SRAM RP2350 mengisi ulang pada awal pemutaran.
* **Cara Kerja (`audio_capture.cpp`):**
  1. Mengukur amplitudo puncak absolut per blok `48`-frame (`m_current_block_peak`). Jika `!is_sweep`, `allow_silence_gate == true`, dan `puncak < 1e-6f`, menaikkan penghitung `m_silent_blocks_streak`; adanya sinyal langsung mereset ke `0`.
  2. Bila `m_silent_blocks_streak > silence_limit` (`((output_rate / 48) * 6) / 10` = `1.200` blok @ `96 kHz` / `600` blok @ `48 kHz`, sekitar `600 ms`), aplikasi menguras batch USB tertunda, menyetel `m_was_in_silence_standby = true`, memanggil `m_usb_budget.Reset()`, mereset ASRC ke `0,0 ppm`, dan mengosongkan `last_queue_update_ms = 0` serta `usb_queued_blocks = 0`.
  3. Saat audio kembali aktif (`m_was_in_silence_standby == true`), mencatat `m_stream_resume_tick_ms = now_ms`. Selama `250 ms` berikutnya (`in_resume_grace = (now - resume_tick) < 250`), memaksa `has_q = false` agar penurunan darurat BBA ditahan hingga buffer terisi normal.

### Sub-Filter 2: Bypass Mode Experiment & Kuantizer Manual (`1..24 bit`)
**Tujuan:** Menyediakan jalur uji presisi terkunci (`1..24 bit`) pada seluruh profil (termasuk Direct Studio) dengan melewati Hybrid ABR sepenuhnya.
* **Cara Kerja (`audio_capture.cpp` & `audio_rate_dsp.h`):**
  1. Membatasi `exp_target_bits` pada `[1..24]`, memanggil `m_usb_budget.Reset()`, dan menghitung `exp_shift_bits = clamp(24 - target_bits, 0, 15)`.
  2. **24-bit:** Meneruskan `pcm6ch_block` langsung tanpa dither dengan `shift_bits = 0`.
  3. **1-bit:** Mempertahankan `s == 0 -> 0` (menjaga fitur Silent-Skip `0x7F`), opsional menambah `NextTpdfDither(rng, 23)`, dan memetakan sampel non-nol ke level biner simetris *mid-riser* (`+/- 2^22`).
  4. **2..23-bit:** Mempertahankan `s == 0 -> 0`, opsional menambah `NextTpdfDither(rng, drop_bits)`, melakukan pembulatan simetris `(val +/- half) >> drop_bits`, meng-clamp ke `[-(2^(bits-1)), 2^(bits-1)-1]`, menggeser kiri (`q << drop_bits`), lalu men-encode memakai `exp_shift_bits`.

### Sub-Filter 3: Pelacak Utang Bandwidth VBV *Leaky-Bucket* (`wire_debt_bytes`)
**Tujuan:** Memantau kelebihan byte sesaat terhadap laju kuras aman USB (`960 KB/s`) agar lonjakan suara padat dapat ditangkap dalam `30..40 ms` sebelum buffer `64 ms` RP2350 kehabisan data.
* **Persamaan & Ambang Batas (`audio_rate_dsp.h`):**
  * `blocks_per_sec = output_rate / 48` (`2.000` @ `96 kHz`; `1.000` @ `48 kHz`)
  * `budget_bytes = (960,0 * 1024) / blocks_per_sec` (`480 B` @ `96 kHz`; `960 B` @ `48 kHz`)
  * Pembaruan saldo per paket:

$$\mathrm{wire\_debt} \leftarrow \mathrm{clamp}\!\left(\mathrm{wire\_debt} + (\mathrm{pkt\_bytes} - \mathrm{budget\_bytes}),\ 0,\ 49152\right)$$

  * **Pemicu (Prioritas 2):** Bila `wire_debt >= 8.192 B` (`~8 ms` antrean), `down_cooldown == 0`, dan `active_shift < 8`: menambah `active_shift` sebesar **`+2` bit** jika `wire_debt >= 16.384 B` (dan `shift + 2 <= 8`) atau **`+1` bit** jika tidak; memasang jeda `80/40` blok (`~40 ms`), membelah `wire_debt *= 0,5`, serta mereset `overload_blocks = stable_blocks = 0`.

### Sub-Filter 4: Filter Laju Rata-Rata Lambat EWMA (`ewma_kbs`)
**Tujuan:** Menghaluskan fluktuasi laju paket (`alpha = 0,02` @ `96 kHz` / `0,04` @ `48 kHz`) agar lonjakan sekejap tidak menurunkan bit-depth, sekaligus menyediakan batas lantai kebisingan sinyal pelan untuk pemicu lainnya.
* **Persamaan & Ambang Batas (`audio_rate_dsp.h`):**
  * Pada blok pertama: `ewma_kbs = pkt_kbs`; selanjutnya: `ewma_kbs += alpha * (pkt_kbs - ewma_kbs)`.
  * **Gerbang Lantai Sinyal Pelan:** Bila `ewma_kbs < 650,0 KB/s`, pemicu darurat Prioritas 1 diblokir; bila `< 700,0 KB/s`, pemicu BBA moderat diblokir.
  * **Beban Berkelanjutan (Prioritas 3):** Menambah `overload_blocks` selama `ewma_kbs > 1.040,0 KB/s` (selain itu reset ke `0`). Setelah `overload_blocks >= 120` (`96 kHz`) / `60` (`48 kHz`) (`~60 ms`), menurunkan `+1 bit` (`shift < 8`, `cooldown == 0`), memberi jeda `240/120` blok (`~120 ms`), dan membelah dua `wire_debt`.

### Sub-Filter 5: Filter Telemetri Antrean RP2350 (`EP 0x83` BBA)
**Tujuan:** Membaca tingkat keterisian nyata buffer SRAM RP2350 (`usb_queued_blocks` dari kapasitas `128` blok setiap `20 ms`) untuk merespons hambatan pengiriman host-ke-MCU secara langsung.
* **Gerbang & Zona Keputusan (`audio_capture.cpp` & `audio_rate_dsp.h`):**
  1. **Kesegaran & Anti-Duplikasi:** Data dipakai hanya jika `!in_resume_grace` dan umur data `< 1.500 ms` (`has_q`). Pemicu penurunan juga mensyaratkan `q_ts_ms != last_q_step_ts_ms` (`IsQueueActionable`) agar satu paket telemetri `20 ms` tidak memicu penurunan ganda di blok `0,5 ms` berturut-turut.
  2. **`Q < 12` & `ewma >= 650` (`q_emergency`):** Memicu Darurat Prioritas 1 (`+2` bit bila `ewma > 1020`, atau `+1` bit), cooldown `40 ms`, menyimpan `last_q_step_ts_ms`.
  3. **`12 <= Q < 24` & `ewma >= 700` (`q_moderate`):** Memicu penurunan segera `+1 bit` pada Prioritas 3, cooldown `120 ms`, menyimpan `last_q_step_ts_ms`.
  4. **`24 <= Q < 42`:** Menahan presisi aktif (memblokir uji pemulihan naik).
  5. **`Q >= 42`:** Antrean hardware sehat (mengizinkan penghitung waktu naik bit).

### Sub-Filter 6: Sensor Kemacetan Driver WinUSB (`QPC OVERLAPPED` TX Stall)
Mengukur waktu tunggu kernel Windows memakai `QueryPerformanceCounter` saat memutar `8` slot asinkron *bulk* TX, mendeteksi hambatan penjadwal USB host (`xHCI` / Hub) lebih awal sebelum SRAM sempat kosong:

```mermaid
flowchart TD
    TX_PRE["Pilih Slot Asinkron WinUSB Berikutnya\n(1 dari 8 Slot OVERLAPPED)"] --> PEND{"slot.pending\n== true?"}
    PEND -->|"Tidak (Slot Bebas)"| DECAY["m_tx_wait_debt_us =\nmax(0, debt - 3.000 us)"]
    PEND -->|"Ya (Antrean Host Penuh)"| WAIT["QueryPerformanceCounter Mulai/Selesai\nWaitForSingleObject(event, 260 ms) -> wait_us"]

    WAIT --> THR_W{"wait_us >= 1.000 us\n(>= 1 ms Tunggu Nyata)?"}
    THR_W -->|"Tidak (< 1 ms)"| DECAY
    THR_W -->|"Ya"| ADD_W["m_tx_wait_debt_us =\nmin(debt + wait_us, 60.000 us)"]

    ADD_W --> STALL{"debt >= 10.000 us (10 ms)\nATAU wait_us >= 16.000 us (16 ms)?"}
    STALL -->|"Tidak"| SUBMIT["Kirim Bulk TX WinUSB Berikutnya"]
    STALL -->|"Ya"| STAMP_TX["Catat m_last_tx_stall_ms = now_ms\nBelah Dua m_tx_wait_debt_us /= 2"]

    STAMP_TX --> CAPT["Evaluasi Thread Audio:\nrecent_tx_stall = (now - tx_stall_ts) < 600 ms\nBila ewma >= 650 & ts != last_tx_stall_ts -> Turun Prioritas 1\nBlokir Pemulihan Naik Bit Selama 600 ms"]
```

### Sub-Filter 7: Kuantizer Halus 1-Bit + TPDF Dither + Uji Pemulihan Spekulatif (`1.500 ms`)
Menyuntikkan derau *triangular* berlevel rendah `Xorshift32` (`u1 - u2` dalam rentang `(-2^sb, +2^sb)`, dilewati saat sampel nol `s == 0` atau kondisi darurat `sb >= 12`) sekaligus memvalidasi pemulihan presisi lewat **uji *encode* spekulatif** sebelum benar-benar menaikkan bit-depth:

```mermaid
flowchart TD
    GATES{"Syarat Zona Hijau Terpenuhi?\nshift > 0 & cooldown == 0 & !recent_tx_stall &\ndebt <= 1.024 B & Q >= 42 & ewma < 915 KB/s"}
    GATES -->|"Tidak"| DEC_ST["Bila stable_blocks > 0: stable_blocks--\nEncode Normal pada chosen_sb"]
    GATES -->|"Ya"| INC_ST["Naikkan stable_blocks hingga batas\n3.000 @ 96k / 1.500 @ 48k (~1.500 ms)"]

    INC_ST --> READY{"stable_blocks >=\nTahan 1.500 ms?"}
    READY -->|"Tidak"| NORM_ENC["Jalur Encode Normal pada chosen_sb"]
    READY -->|"Ya"| PROBE["Uji Encode Spekulatif\npada cand_sb = chosen_sb - 1 (+1 Bit)"]

    PROBE --> CHK_CAND{"cand_kbs <= 950,0 KB/s?"}
    CHK_CAND -->|"Ya (Headroom Aman)"| COMMIT["Tetapkan Naik Bit (active_shift--)\nReset stable_blocks & overload_blocks\nKirim Paket Uji Secara Langsung!"]
    CHK_CAND -->|"Tidak (Terlalu Padat)"| REJECT["Tolak Kenaikan & Putar Balik Timer\nstable_blocks = up_hold / 2 (~750 ms)\nEncode Ulang Aman pada chosen_sb"]

    NORM_ENC --> DITH_GATE{"skip_dither?\n(sb == 0 ATAU s == 0 ATAU\n[sb >= 12 & Darurat])"}
    REJECT --> DITH_GATE
    DITH_GATE -->|"Ya"| RAW_CODEC["Teruskan Sampel Langsung ke Codec"]
    DITH_GATE -->|"Tidak"| ADD_DITH["Tambah NextTpdfDither = u1 - u2 (Xorshift32)\nClamp [-8.388.608 .. +8.388.607] -> Codec"]
```

---

## 6.4. Tabel Ringkas Parameter Tiap Sub-Filter

| Modul Filter | Masukan Utama | Batas, Clamping & Pewaktu di Kode |
| :--- | :--- | :--- |
| **1. Silence Gate & Jeda** | Puncak Blok & Tick | Hening `< 1e-6f` selama `~600 ms` (`1.200`/`600` blk); jeda bangun **`250 ms`**. |
| **2. Mode Experiment** | `experiment_mode` | Presisi manual **`1..24 bit`**; `shift_bits [0..15]`; reset ABR & opsi TPDF. |
| **3. VBV *Leaky-Bucket*** | `pkt_bytes` | Kuras **`960 KB/s`**; `+1 bit` di **`8.192 B`**, `+2 bit` di **`16.384 B`**; maks `49.152 B`; jeda `~40 ms`. |
| **4. Filter EWMA Lambat** | `pkt_kbs` | `alpha = 0,02/0,04`; plafon **`1.040 KB/s`** (`~60 ms`); lantai **`650 / 700 KB/s`**; jeda `~120 ms`. |
| **5. Telemetri RP2350 BBA** | `EP 0x83` (`Q / 128`) | Darurat **`Q < 12`**, Waspada **`Q < 24`**, Sehat **`Q >= 42`**, Umur `< 1.500 ms`. |
| **6. Sensor Stall WinUSB QPC** | `WaitForSingleObject` | `>= 1 ms` tambah utang (maks `60 ms`); picu **`>= 10 ms` utang** / **`>= 16 ms` tunggal**; luruh `-3 ms`; kunci **`600 ms`**. |
| **7. Kuantizer TPDF & Uji Naik** | Trial `cand_sb - 1` | Syarat tenang `< 915 KB/s` selama **`~1.500 ms`**; lulus uji **`<= 950 KB/s`** (gagal mundur `50%`); lantai **`16-bit`**. |
