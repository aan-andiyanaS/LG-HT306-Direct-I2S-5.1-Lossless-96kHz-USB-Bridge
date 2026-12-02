# 2. Mathematical Specification & Protocol of the Real-Time Lossless Codec (`96 kHz / 24-bit 5.1`)

🌐 **Language:** **English** | [Bahasa Indonesia](./02_Lossless_96kHz_Codec_Specification.id.md)

[⬅️ Back to Main README](../README.md)

This document provides the mathematical foundation and packet layout defined in [`firmware/include/lossless_codec.h`](../firmware/include/lossless_codec.h), [`firmware/src/lossless_codec.c`](../firmware/src/lossless_codec.c), and [`firmware/src/usb_descriptors.c`](../firmware/src/usb_descriptors.c).

---

## 2.1. Why Real-Time Lossless Compression is Required

The native USB hardware on the `RP2350` / `RP2040` family is compliant with **USB 1.1 Full-Speed (`12 Mbps`)**, giving a practical throughput ceiling of roughly **`1,000 KB/s`**:
* **`48 kHz / 24-bit 5.1` (Raw):** `48,000 × 6 × 3 Bytes = 864 KB/s` *(Fits comfortably inside USB 1.1 bandwidth)*.
* **`96 kHz / 24-bit 5.1` (Raw):** `96,000 × 6 × 3 Bytes = 1,728 KB/s` *(Exceeds USB 1.1 bandwidth by 72%)*.

Using our **Adaptive Multi-Stage Lossless Codec** (**Adaptive Linear Predictor `Order-4 / 1 / 2 / 0` + Pairwise Mid-Side Stereo + Silent-Channel Skip + 1-Bit Fine-Shift / Wasted-Bits + Escaped Golomb-Rice + Packed Verbatim Fallback**), the uncompressed `1,728.0 KB/s` stream is reduced to ~`716.1 KB/s` (`41.4%`) on average while maintaining **100% mathematical bit-exactness (`0 bit error`)** whenever bandwidth fits, and unpacking in `< 0.03 ms` on Cortex-M33 `Core 1`. The exact same codec handles both **48 kHz** and **96 kHz** streams (distinguished by header flags).

Because USB 1.1 Full-Speed has a real physical ceiling near `1,000 KB/s` (including USB Host Controller / Transaction Translator overhead), sending oversized bursts continuously would overflow the host transfer queue or starve the microcontroller buffer. Instead of truncating audio unconditionally, the PC host combines multi-stage lossless compression with a **Hybrid Adaptive USB Budget Controller (`VBV Leaky-Bucket` + `Slow EWMA` + `BBA Queue Feedback` + `QPC Driver TX Stall Sensor`)** that holds `<= 960 KB/s` (`24-bit` bit-exact whenever headroom allows, stepping down gracefully in 1-bit increments to a `16-bit` floor only during sustained worst-case saturation, with a bypassable **Mode Experiment** for controlled `1..24 bit` testing).

---

## 2.2. Micro-Frame Architecture: `0.5 ms` (`48 Samples / Channel`)

Every USB packet packages exactly **48 time frames** (`0.5 milliseconds` at `96 kHz`, or `1.0 millisecond` at `48 kHz`), totaling `288 samples` (`6 channels × 48`).
* **Sample 0 (`Anchor Frame`):** Transmitted completely raw without compression (`6 channels × 3 bytes = 18 bytes` at Offsets `14..31`).
* This guarantees that every packet is **100% stateless across packets** — if a packet is lost due to USB cable interference, the very next packet resynchronizes instantaneously without audio glitches.

---

## 2.3. Per-Channel Adaptive Linear Predictor (`Order-4 / 1 / 2 / 0`) & Wasted-Bits

For each sample index $n \in \lbrace 1, \dots, 47 \rbrace$ across every channel $c \in \lbrace 0, \dots, 5 \rbrace$, the encoder evaluates 4 predictor candidates and selects the lowest bit-cost per channel (`pred_code` packed in bits `[6:5]` of `rice_k[c]`):
* `pred_code = 0` (**Order-4**, backward-compatible default):
  * Warm-up ($n = 1, 2, 3$): $x_c[0]$, $2x_c[1] - x_c[0]$, $3x_c[2] - 3x_c[1] + x_c[0]$
  * Steady-state ($n \ge 4$):

$$\hat{x}_c[n] = 4x_c[n-1] - 6x_c[n-2] + 4x_c[n-3] - x_c[n-4]$$

* `pred_code = 1` (**Order-1**): $\hat{x}_c[n] = x_c[n-1]$
* `pred_code = 2` (**Order-2**): $\hat{x}_c[n] = 2x_c[n-1] - x_c[n-2]$ ($x_c[0]$ at $n=1$)
* `pred_code = 3` (**Order-0**): $\hat{x}_c[n] = 0$ (optimal for dense high-frequency transients)

When all 24-bit samples in a subframe share 8 zero LSBs (*16-in-24* sources), or when ABR requests a dynamic right-shift, the codec applies **`shift_bits` (`0..15`)** encoded cleanly across two fields: coarse shift (`shift_code * 2` in `flags[7:5]`) plus a `+1` fine-shift bit in `rice_k[0]` Bit `7` (`HT306_RICE_FINE_SHIFT_BIT = 0x80`). Additionally, three multi-stage lossless reductions compress multichannel audio before fallback:
* **Silent-Channel Skip (`0x7F`):** Any channel whose 48 samples are all zero sets `rice_k[ch] & 0x7F == 0x7F` (`HT306_RICE_SILENT_CH`), transmitting **0 anchor bytes and 0 bitstream bits** for that channel (essential for `2.0` stereo or quiet `Center/LFE/Surround` stems).
* **Lossless Pairwise Mid-Side Stereo (`FR = FR - FL`, `SR = SR - SL`):** For front (`0/1`) and surround (`4/5`) pairs, the encoder evaluates standard L/R vs modulo-24-bit `Side = R - L` encoding and sets `rice_k[1]` Bit `7` (`HT306_RICE_SIDE_FRONT_BIT`) or `rice_k[5]` Bit `7` (`HT306_RICE_SIDE_SURR_BIT`) whenever correlation saves bits—reversible bit-for-bit via `R = L + Side` (`sext24`).
* **Packed Verbatim Anti-Overflow Fallback:** When entropy-coded residuals exceed raw sample storage, the encoder switches cleanly to uncompressed verbatim framing (`HT306_FLAG_VERBATIM_RAW`) sized to active precision: **32-bit (`1,166 B`)**, **24-bit (`878 B`)**, **16-bit (`590 B`, `shift_bits 8..11`)**, **12-bit packed (`446 B`, 2 samples per 3 bytes, `shift_bits 12..13`)**, or **10-bit packed (`374 B`, 4 samples per 5 bytes, `shift_bits 14..15`)** at 48 frames.

### Main Codec Flow (`Adaptive Multi-Stage Overview`)

```mermaid
flowchart LR
    S1["1. Input Block\n(48 Frames x 6 Ch)"] --> S2["2. Right-Shift\n(0..15 bits)"]
    S2 --> S3["3. Silent Skip\n(0x7F Tag)"]
    S3 --> S4["4. Mid-Side\n(FL/FR, SL/SR)"]
    S4 --> S5["5. Linear Predictor\n& Rice Coding"]
    S5 --> S6["6. Size Guard\n(Rice vs Verbatim)"]
    S6 --> S7["7. Packet Output\n(14B Header + CRC-8)"]
```

#### Sub-Flow A: Silent-Channel Detection & Pairwise Mid-Side Transform

```mermaid
flowchart TD
    PAIR["Channel Pair Input\n(FL/FR or SL/SR, or C/LFE)"]
    IS_ZERO{"All 48 Samples == 0?"}
    TAG_SIL["Set rice_k[ch] = 0x7F\nEmit 0 Anchor & 0 Payload Bits"]
    IS_PAIR{"Paired Left/Right Channels?\n(Ch 0/1 or Ch 4/5)"}
    EVAL_MS["Compare Cost:\nIndependent L/R vs Modulo Side = (R - L)"]
    USE_MS{"Side Saves Bits?"}
    SET_BIT7["Set Side Bit-7 Flag\n(rice_k[1] or rice_k[5] = 0x80)\nEncode L and Side"]
    KEEP_LR["Keep Bit-7 = 0\nEncode Independent Channels"]

    PAIR --> IS_ZERO
    IS_ZERO -->|"Yes"| TAG_SIL
    IS_ZERO -->|"No"| IS_PAIR
    IS_PAIR -->|"No (C/LFE)"| KEEP_LR
    IS_PAIR -->|"Yes"| EVAL_MS --> USE_MS
    USE_MS -->|"Yes"| SET_BIT7
    USE_MS -->|"No"| KEEP_LR
```

#### Sub-Flow B: Predictor Competition, Rice Escape & Packed Verbatim Guard

```mermaid
flowchart TD
    CH["Active Channel Sequence"] --> COMP["Evaluate 4 Predictors\n(Order-4, Order-1, Order-2, Order-0)"]
    COMP --> CLZ["ZigZag Map Signed Residual\nPick Optimal k via CLZ"]
    CLZ --> ESC{"Quotient q >= 15?"}
    ESC -->|"No (q < 15)"| R_NORM["Emit q Ones + '0'\n+ k-Bit Remainder r"]
    ESC -->|"Yes (Transient)"| R_ESC["Emit 15 Ones + '0'\n+ 25-Bit Raw Escape"]
    R_NORM --> SZ{"Total Rice Bytes\n< Raw Storage?"}
    R_ESC --> SZ
    SZ -->|"Yes"| OUT_RICE["Pack Anchor 0 + Rice Stream"]
    SZ -->|"No (Noise)"| OUT_VERB["Enable Verbatim Flag\nPack 32b / 24b / 16b / 12b / 10b"]
    OUT_RICE --> CRC["Seal Packet with CRC-8\n(Header[2..12] + Payload)"]
    OUT_VERB --> CRC
```

### Stage-by-Stage Codec Pipeline Breakdown:
1. **Input & 1-Bit Shift Selection:** Receives a `48-sample` (`0.5 ms` @ 96 kHz) 6-channel block. If lossless `16-in-24` zero LSBs are present or ABR requests bit-depth reduction, symmetric rounding shift (`0..15`) is applied before prediction.
2. **Per-Channel Zero Detection (`0x7F`):** Any inactive channel (for instance `C/LFE/SL/SR` during stereo playback) is flagged `0x7F` and consumes zero payload bits while preserving its header control bit (`bit 7`).
3. **Pairwise Mid-Side Transform:** Evaluates left/right correlation independently for Front (`FL/FR`) and Surround (`SL/SR`). When center-panned dialogue or mono ambiance dominates a pair, encoding difference `R - L` yields near-zero residuals with exact integer reversibility on RP2350 `Core 1`.
4. **Adaptive Predictor Competition & CLZ Rice:** Tests all 4 predictors (`Order-4`, `Order-1`, `Order-2`, `Order-0`) per active channel and picks whichever produces the smallest packed unary + `k`-bit remainder bitstream.
5. **Packed Verbatim Guarantee & CRC-8 Integrity:** If random noise resists compression, verbatim packing guarantees a strict packet cap (`<= 878 B` at 24-bit, `<= 590 B` at 16-bit, `<= 446 B` at 12-bit), sealed with a `CRC-8` checksum over bytes `2..12` plus payload.

The residual difference is evaluated using 24-bit signed 2's complement arithmetic:

$$e_c[n] = \mathrm{sext}_{24}\left(x_c[n] - \hat{x}_c[n]\right)$$

---

## 2.4. ZigZag Mapping & Escaped Golomb-Rice Coding

1. **ZigZag Mapping:** Maps signed residuals $e_c[n] \in [-2^{23}, 2^{23}-1]$ to unsigned integers $z \in [0, 2^{24}-1]$ so values centered near zero remain small positive numbers:

   $$z = (e \ll 1) \oplus (e \gg 31)$$

2. **Optimal Parameter $k$ Estimation via Hardware `CLZ`:**
   The Golomb-Rice parameter $k_c \in \lbrace 0, \dots, 22 \rbrace$ is derived from the mean steady-state residual ($n \ge 3$):

   $$k_c = \min\left(22,\ 31 - \mathrm{CLZ}(\bar{z}_c)\right)$$

   For warm-up samples $n \in \lbrace 1, 2 \rbrace$, $k_{\mathrm{warmup}} = k_c + 6$ is applied to absorb transient polynomial step deltas without inflating unary code lengths.

3. **Escaped Golomb-Rice Bit Packing:**
   The unsigned residual $z$ is split into quotient $q = \lfloor z / 2^k \rfloor$ (`q = z >> k`) and remainder $r = z \bmod 2^k$ (`r = z & ((1 << k) - 1)`):
   * **Normal Encoding** ($q < 15$): Emit $q$ ones, followed by a terminating `0` stop bit, followed by the $k$-bit remainder $r$.
   * **Transient / Explosion Escape** ($q \ge 15$): Emit `15` ones followed by a `0` stop bit, followed by the full raw value of $z$ as **25 raw bits**. This escape mechanism guarantees that even full-scale white noise or extreme movie explosions will never trigger buffer overflow.

---

## 2.5. Lossless Safety Filter Pipeline (`AdaptiveUsbBudgetController` Hybrid ABR & Experiment Mode)

Streaming `96 kHz / 24-bit 5.1` audio over `12 Mbps` USB 1.1 Full-Speed requires continuous real-time protection against host bandwidth saturation and USB scheduling stalls. Instead of applying aggressive hard limits or permanent bit reduction, the PC companion runs a deterministic decision pipeline per `0.5 ms` subframe:

### Main Safety Flow (Overview)

```mermaid
flowchart LR
    B1["1. Input Block\n(PCM 24-bit)"] --> B2{"2. Experiment Mode\nEnabled?"}
    B2 -->|"Yes"| B3["Manual Quantizer\n(1..24 bit)"]
    B2 -->|"No"| B4["ABR Quantizer\n(24..16 bit)"]
    B3 --> B5["3. Adaptive Codec\nEncode Packet"]
    B4 --> B5
    B5 --> B6["4. Hybrid Link Sensors\n(VBV / EWMA / BBA / QPC)"]
    B6 --> B7["5. Step & Hysteresis Control\n(Update Next Block Shift)"]
    B5 --> B8["6. 8-Slot WinUSB TX\n(EP 0x03 OUT)"]
```

#### Sub-Flow A: Bandwidth & Stall Sensor Evaluation (Downward Trigger Logic)

```mermaid
flowchart TD
    M["Encoded Packet Metrics & Hardware Feedback"] --> S1["VBV Debt Accumulator\n+packet_len - 960 KB/s drain"]
    M --> S2["Slow EWMA Filter\nAverage USB Throughput"]
    M --> S3["RP2350 BBA Sensor\nusb_queued_blocks (EP 0x83)"]
    M --> S4["QPC WinUSB Sensor\nOVERLAPPED TX Wait Debt"]

    S1 --> G1
    S2 --> G1
    S3 --> G1
    S4 --> G1

    G1{"Emergency Condition?\nQ < 12 & Rate >= 650 KB/s\n(Outside 250 ms Grace)"}
    G2{"Fast Overload Condition?\nVBV >= 16 KB (2-bit) or >= 8 KB\nor (Q < 24 & Rate >= 700 KB/s)"}
    G3{"Sustained Overload?\nEWMA > 1,040 KB/s (> 60 ms)\nor QPC Stall >= 10 ms / 16 ms"}

    DN["Trigger Shift Step-Down (+1 or +2 bit)\nApply TPDF Dither | Enforce 16-Bit Floor"]
    OK["No Overload Detected\nEvaluate Recovery Hold"]

    G1 -->|"Yes"| DN
    G1 -->|"No"| G2
    G2 -->|"Yes"| DN
    G2 -->|"No"| G3
    G3 -->|"Yes"| DN
    G3 -->|"No"| OK
```

#### Sub-Flow B: ABR Resolution & Hysteresis State Machine

```mermaid
stateDiagram-v2
    [*] --> Full24Bit: Stream Start (shift = 0)

    Full24Bit: Full 24-Bit Lossless (shift = 0)\nBit-exact pass-through to lossless encoder
    DynamicShift: Dynamic 1-Bit Fine-Shift (23..16 bit)\nTPDF Dither ON | Floor = 16-bit (shift <= 8)
    ResumeGrace: Wake / Resume Grace Window (250 ms)\nBBA emergency drops muted during initial refill
    ExperimentMode: Manual Mode Experiment (1..24 bit)\nHybrid ABR bypassed completely

    Full24Bit --> DynamicShift: Overload Trigger (Respecting 40-120 ms Cooldown)
    DynamicShift --> DynamicShift: Sustained Overload -> +1 / +2 bit (<= 8)
    DynamicShift --> Full24Bit: Shift decrements back to 0 (24-bit restored)
    DynamicShift --> DynamicShift: Rate <= 950 KB/s (<= 915 if QPC stall < 600ms)\n& Q >= 42/128 held >= 1,500 ms -> Step Up -1 bit

    Full24Bit --> ResumeGrace: System Wake / Stream Resume
    ResumeGrace --> Full24Bit: 250 ms Elapsed

    Full24Bit --> ExperimentMode: User Enables Experiment Mode
    DynamicShift --> ExperimentMode: User Enables Experiment Mode
    ExperimentMode --> Full24Bit: User Disables / Switches to Direct Studio
```

### Detailed Explanation of Each Filter Stage (Technical & Accessible)

| Component / Stage | Operating Principle (Plain Technical Explanation) | Exact Thresholds & Constraints |
| :--- | :--- | :--- |
| **1. Experiment Mode Override (`experiment_mode`)** | Manual override switch in the UI for controlled listening tests or bandwidth experiments across all profiles (including Direct Studio). When enabled, automatic ABR decisions are bypassed so engineers can isolate exact codec behavior at any depth from `1-bit` to `24-bit`, with or without TPDF dither. | Depth range `1..24 bit`; `shift_bits` clamped `[0..15]`; optional Xorshift32 TPDF dither (`NextTpdfDither`). |
| **2. VBV Leaky-Bucket Debt Tracker (`wire_debt_bytes`)** | Models physical USB bus transmission capacity like an accounting ledger of queued bytes. Every transmitted packet adds `packet_len` to the debt counter, while elapsed audio time drains bytes at the constant sustainable USB target rate (`960 KB/s`). Sudden musical transients only accumulate debt briefly; sustained noise causes debt to cross trigger limits. | Drain rate **`960.0 KB/s`**; 1-bit fast step-down at **`8,192 B`** (`~8 ms` backlog); 2-bit severe step-down at **`16,384 B`** (`~16 ms` backlog); debt cap **`49,152 B`**; cooldown **`80/40` blocks (`~40 ms`)**. |
| **3. Slow EWMA Bitrate Filter (`kStepDownCeilingKbs`)** | Exponentially weighted moving average of wire throughput over time. Prevents brief single-frame spikes from triggering resolution drops unless average throughput remains continuously above USB 1.1 safe capacity for over `60 ms`. | Overload ceiling **`1,040.0 KB/s`** sustained for **`120/60` blocks (`~60 ms`)**; overload cooldown **`240/120` blocks (`~120 ms`)**; guarded by minimum bitrate checks (`700 KB/s` normal / `650 KB/s` emergency) so quiet silence never triggers drops. |
| **4. RP2350 BBA Ring-Buffer Feedback (`EP 0x83`)** | Reads real hardware fill level (`usb_queued_blocks` out of `128` total blocks in RP2350 SRAM) reported back by the microcontroller every `20 ms`. Reacts directly if USB packet arrival lags behind I2S playback consumption. | Warning threshold **`Q < 24`** (`< 12 ms` @ 96k); Emergency threshold **`Q < 12`** (`< 6 ms` @ 96k); Healthy threshold required to climb back up: **`Q >= 42`**. Excluded during the initial **`250 ms` `in_resume_grace`** window after wake/start. |
| **5. QPC WinUSB `OVERLAPPED` TX Stall Sensor** | Measures high-resolution Windows `QueryPerformanceCounter` waiting intervals when all `8` asynchronous WinUSB bulk slots are busy. Detects OS USB scheduler congestion (`xHCI` / Transaction Translator stalls) before the microcontroller ring buffer actually empties. | Accumulates stall wait debt (`m_tx_wait_debt_us`) when wait occurs: trigger threshold **`>= 10 ms` cumulative** or **`>= 16 ms` single wait**; decays **`-3 ms`** per clean transfer; enforces **`600 ms`** hold delay + stricter **`915.0 KB/s`** step-up ceiling after any stall event. |
| **6. 1-Bit Fine Quantizer + TPDF Dither & 16-Bit Floor** | When any guard activates, resolution trims downward smoothly in **`1-bit` steps** (with triangular probability density function dither so rounding error turns into low-level broadband noise rather than harmonic distortion). Automatic reduction strictly stops at **`16-bit`** (`kMaxAutoShiftBits = 8`), guaranteeing CD-grade dynamic range floor under worst-case stress. | Automatic shift range **`0..8 bits`** (**`24-bit` down to `16-bit`** floor); exact 1-bit encoding via `flags[7:5]` + `rice_k[0]` Bit `7`. |
| **7. Predictive Step-Up Probe (`1,500 ms` Hold)** | Once transients subside, ABR does not immediately jump back to `24-bit` (which would cause oscillation). It holds steady until wire rate falls below `950 KB/s` (`915 KB/s` after recent stall) and RP2350 buffer fill is healthy (`>= 42/128`) for **`1,500 ms`** (`3,000` @ 96k / `1,500` @ 48k blocks), then steps up `1-bit` at a time until **100% 24-bit bit-exact** is restored. | Step-up ceiling **`950.0 KB/s`** (idle/`600ms` post-stall: **`915.0 KB/s`**); stability hold **`3,000` / `1,500` blocks (`~1,500 ms`)**. |

---

## 2.6. Packet Structure (`HT306_LosslessHeader_t` — 14-Byte Header)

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

| Byte Offset | Field Name | Type | Description |
| :---: | :--- | :---: | :--- |
| **`0..1`** | `sync_word` | `uint16_t` | Synchronization preamble (`0xA55A`, Little-Endian: `0x5A, 0xA5`). |
| **`2..3`** | `packet_len` | `uint16_t` | Total packet length in bytes (`header + payload`) for 64-byte USB Bulk stream reassembly. |
| **`4`** | `sequence` | `uint8_t` | Packet sequence index (`0..255`) for drop detection. |
| **`5`** | `flags` | `uint8_t` | Bit `0`: `HT306_FLAG_RATE_96KHZ` (`1` = `96 kHz`, `0` = `48 kHz`), Bit `1`: `HT306_FLAG_BITDEPTH_24` (default `24-bit` PC transport, verbatim `878 B`), Bit `2`: `HT306_FLAG_CHANNELS_8` (rejected by decoder), Bit `3`: `HT306_FLAG_BITDEPTH_32` (`1,166 B` max), Bit `4`: `HT306_FLAG_VERBATIM_RAW` (`32b`/`24b`/`16b`/`12b`/`10b` raw fallback), Bit `5..7`: `HT306_FLAG_SHIFT_MASK` (`shift_code * 2` coarse right-shift). |
| **`6`** | `num_frames` | `uint8_t` | Number of time frames per channel in the packet (default: `48`). |
| **`7..12`** | `rice_k[6]` | `uint8_t[6]` | Bits `0..4`: Golomb-Rice $k \in \lbrace 0, \dots, 22 \rbrace$ (`30` for 32-bit); Bits `5..6`: `pred_code` (`0`=O4, `1`=O1, `2`=O2, `3`=O0); **Bits `[6:0] == 0x7F`**: silent channel skip (`0` bits payload); **Bit `7` control flags**: `rice_k[0]` = `+1` fine-shift (`0..15` combined), `rice_k[1]` = Front Mid-Side (`FR = FR - FL`), `rice_k[5]` = Surround Mid-Side (`SR = SR - SL`), `rice_k[2,3,4]` = `0`. |
| **`13`** | `payload_crc8` | `uint8_t` | `CRC-8` checksum (polynomial `0x07`, `256 B` LUT) calculated across **Header `[2..12]` + all `payload` bytes**. |
| **`14..31`** | `anchor[6]` | `18 Bytes` | Uncompressed initial sample (`Frame 0`) in 24-bit signed PCM for all 6 channels. |
| **`32..N`** | `bitstream` | Variable | Compressed Golomb-Rice residual stream for `Frames 1..47`. |
