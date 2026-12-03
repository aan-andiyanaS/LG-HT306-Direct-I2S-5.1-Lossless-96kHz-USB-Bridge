# 5. Mathematical Specification & Protocol of the Real-Time Lossless Codec (`48 / 96 kHz 24-bit 5.1`)

🌐 **Language:** **English** | [Bahasa Indonesia](./05_Lossless_Codec_Specification.id.md)

[⬅️ Back to Main README](../README.md) · Next: **[6. Adaptive ABR & Bandwidth Safety Filters](./06_Adaptive_ABR_and_Safety_Filters.md)**

This document specifies the packet layout and compression math implemented identically across [`firmware/include/lossless_codec.h`](../firmware/include/lossless_codec.h), [`firmware/src/lossless_codec.c`](../firmware/src/lossless_codec.c), and [`firmware/src/usb_descriptors.c`](../firmware/src/usb_descriptors.c).

---

## 5.1. Why Real-Time Lossless Compression is Required

The native USB hardware on the `RP2350` / `RP2040` family operates at **USB 1.1 Full-Speed (`12 Mbps`)**, yielding a practical sustained ceiling near **`1,000 KB/s`**:
* **`48 kHz / 24-bit 5.1` (Raw):** `48,000 × 6 × 3 Bytes = 864 KB/s` *(Fits inside USB 1.1 bandwidth)*.
* **`96 kHz / 24-bit 5.1` (Raw):** `96,000 × 6 × 3 Bytes = 1,728 KB/s` *(Exceeds USB 1.1 bandwidth by 72%)*.

Using our **Adaptive Multi-Stage Lossless Codec** (**`Order-4 / 1 / 2 / 0` Linear Predictors + Pairwise Mid-Side Stereo + Silent-Channel Skip + `1-Bit` Fine-Shift / `16-in-24` Wasted-Bits + Escaped Golomb-Rice + Packed Verbatim Fallback**), the `1,728.0 KB/s` raw stream drops to ~`716.1 KB/s` (`41.4%`) on average with **100% mathematical bit-exactness (`0 bit error`)** whenever headroom permits, and unpacks in `< 0.03 ms` on Cortex-M33 `Core 1`. Both **48 kHz** and **96 kHz** streams share this exact packet protocol (distinguished via `flags` Bit `0`). When sustained worst-case noise exceeds USB 1.1 limits, host-side rate control is handled by **[06. Adaptive ABR & Safety Filters](./06_Adaptive_ABR_and_Safety_Filters.md)**.

---

## 5.2. Micro-Frame Architecture: `0.5 ms` (`48 Samples / Channel`)

Every USB packet packages **48 consecutive time frames** (`0.5 ms` at `96 kHz`, or `1.0 ms` at `48 kHz`), totaling `288 samples` (`6 channels × 48`).
* **Sample 0 (`Anchor Frame`):** Stored uncompressed (`18 bytes` across active channels, starting at offset `14`) so every packet is **100% stateless across packet boundaries**. If a packet is corrupted or dropped on the USB wire, the next packet resynchronizes immediately without lingering predictor error.

---

## 5.3. Multi-Stage Encoder Pipeline (`Order-4/1/2/0`, Shift, Mid-Side & Verbatim Guard)

### Step-by-Step Codec Mechanics (How Each `48`-Frame Block is Encoded)
1. **Stage 1 — Input & Automatic `16-in-24` / `1-Bit` Shift Quantization:**
   * Receives `48 × 6 = 288` signed 24-bit PCM samples (`pcm_in`).
   * **Lossless `16-in-24` Auto-Detection:** When `shift_bits_in == 0` and verbatim forcing is off, the encoder runs a bitwise-OR across the lower bits of all `288` samples (`all_or`). If the block is non-zero and `(all_or & 0xFF) == 0` (meaning all 8 LSBs are identically zero, e.g., 16-bit audio in a 24-bit container), it automatically sets `shift_bits = 8` for lossless zero-bit removal.
   * **Symmetric Half-Rounding & Split-Field Packing:** For any active `shift_bits` (`0..15`, whether lossless `8` or requested by ABR/Experiment Mode), each sample is rounded symmetrically via `(s >= 0) ? ((s + 2^(shift-1)) >> shift) : -(((-s) + 2^(shift-1)) >> shift)` and clamped to active signed bounds. The shift count is split cleanly across two header fields: `shift_code = shift_bits >> 1` into `flags[7:5]` (even shifts `0, 2, ..., 14`) plus `fine_shift = shift_bits & 1` into `rice_k[0]` Bit `7` (`0x80`).
2. **Stage 2 — Silent-Channel Skip (`0x7F`):** Any channel whose 48 post-shift samples are all zero sets `rice_k[ch] & 0x7F == 0x7F` (`HT306_RICE_SILENT_CH`), emitting **0 anchor bytes and 0 payload bits** while keeping Bit `7` free for control flags.
3. **Stage 3 — Lossless Pairwise Mid-Side (`FL/FR`, `SL/SR`):** For front (`0/1`) and surround (`4/5`) stereo pairs, evaluates whether encoding modulo-24-bit `Side = sext24(R - L)` saves bits over independent `R`. If `Side` is all-zero (`L == R`), marks `R` as `0x7F | side_bit`. Otherwise stores `R`'s transformed sequence and sets `rice_k[1]` Bit `7` (Front) or `rice_k[5]` Bit `7` (Surround). Decoder restores `R = sext24(L + Side)` bit-for-bit.
4. **Stage 4 — Per-Channel 4-Predictor Competition (`pred_code` in `rice_k[c]` bits `[6:5]`):** For samples $n \in \lbrace 1, \dots, 47 \rbrace$, tests all 4 integer predictors and picks the candidate with minimum packed bit cost:
   * `pred_code = 0` (**Order-4**, default): Warm-up ($n = 1,2,3$): $x_c[0]$, $2x_c[1] - x_c[0]$, $3x_c[2] - 3x_c[1] + x_c[0]$; Steady-state ($n \ge 4$):

$$\hat{x}_c[n] = 4x_c[n-1] - 6x_c[n-2] + 4x_c[n-3] - x_c[n-4]$$

   * `pred_code = 1` (**Order-1**): $\hat{x}_c[n] = x_c[n-1]$
   * `pred_code = 2` (**Order-2**): $\hat{x}_c[n] = 2x_c[n-1] - x_c[n-2]$ ($x_c[0]$ at $n=1$)
   * `pred_code = 3` (**Order-0**): $\hat{x}_c[n] = 0$ (optimal for dense uncorrelated high frequencies)
   * Residual difference in 24-bit two's complement arithmetic:

$$e_c[n] = \mathrm{sext}_{24}\left(x_c[n] - \hat{x}_c[n]\right)$$

5. **Stage 5 — Size Guard (`Packed Verbatim` Anti-Overflow) & `CRC-8` Seal:** If Golomb-Rice coding would exceed uncompressed raw payload size (`raw_payload_len`) or overflow the `BitWriter` cap, the encoder switches cleanly to uncompressed verbatim framing (`HT306_FLAG_VERBATIM_RAW`) sized to active bit precision: **32-bit (`1,166 B`)**, **24-bit (`878 B`)**, **16-bit (`590 B`, `shift_bits 8..11`)**, **12-bit packed (`446 B`, 2 samples/3 bytes, `shift_bits 12..13`)**, or **10-bit packed (`374 B`, 4 samples/5 bytes, `shift_bits 14..15`)** at `48` frames, then seals the packet with `CRC-8` over header bytes `[2..12]` plus payload.

#### Decision Flow A: Silent-Channel Detection & Pairwise Mid-Side Transform

```mermaid
flowchart TD
    PAIR["Channel Pair Input\n(FL/FR, SL/SR, or C/LFE)"]
    IS_ZERO{"All 48 Samples == 0?"}
    TAG_SIL["Set rice_k[ch] = 0x7F\nEmit 0 Anchor & 0 Payload Bits"]
    IS_PAIR{"Paired Left/Right Channels?\n(Ch 0/1 or Ch 4/5)"}
    EVAL_MS["Compare Bit Cost:\nIndependent L/R vs Modulo Side = (R - L)"]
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

#### Decision Flow B: Predictor Competition, Rice Escape & Packed Verbatim Guard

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

---

## 5.4. ZigZag Mapping & Escaped Golomb-Rice Coding

1. **ZigZag Mapping:** Converts signed residuals $e_c[n] \in [-2^{23}, 2^{23}-1]$ into unsigned integers $z \in [0, 2^{24}-1]$ so near-zero residuals become small positive values:

   $$z = (e \ll 1) \oplus (e \gg 31)$$

2. **Optimal Parameter $k$ Estimation via Hardware `CLZ`:**
   Golomb-Rice parameter $k_c \in \lbrace 0, \dots, 22 \rbrace$ is estimated from steady-state residual mean ($n \ge 3$ for Order-4, or all $n \ge 1$ for Orders `0/1/2`):

   $$k_c = \min\left(22,\ 31 - \mathrm{CLZ}(\bar{z}_c)\right)$$

   For Order-4 warm-up samples ($n \in \lbrace 1, 2 \rbrace$), $k_{\mathrm{warmup}} = k_c + 6$ (`base_k <= 16`) absorbs transient polynomial start deltas without inflating unary bit runs.

3. **Escaped Golomb-Rice Bit Packing:**
   Unsigned residual $z$ is split into quotient $q = \lfloor z / 2^k \rfloor$ (`q = z >> k`) and remainder $r = z \bmod 2^k$ (`r = z & ((1 << k) - 1)`):
   * **Normal ($q < 15$):** Emit $q$ ones, a `0` stop bit, and the $k$-bit remainder $r$.
   * **Transient Escape ($q \ge 15$):** Emit `15` ones + `0` stop bit, followed by `25` raw bits (`33` bits in 32-bit mode) of $z$, ensuring worst-case transients never exceed bounded packet limits.

---

## 5.5. Packet Structure (`HT306_LosslessHeader_t` — 14-Byte Header)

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
| **`5`** | `flags` | `uint8_t` | Bit `0`: `HT306_FLAG_RATE_96KHZ` (`1` = `96 kHz`, `0` = `48 kHz`), Bit `1`: `HT306_FLAG_BITDEPTH_24` (`878 B` max), Bit `2`: `HT306_FLAG_CHANNELS_8` (rejected), Bit `3`: `HT306_FLAG_BITDEPTH_32` (`1,166 B` max), Bit `4`: `HT306_FLAG_VERBATIM_RAW` (`32b`/`24b`/`16b`/`12b`/`10b` fallback), Bit `5..7`: `HT306_FLAG_SHIFT_MASK` (`shift_code * 2` coarse right-shift). |
| **`6`** | `num_frames` | `uint8_t` | Time frames per channel (default: `48`). |
| **`7..12`** | `rice_k[6]` | `uint8_t[6]` | Bits `0..4`: Golomb-Rice $k \in \lbrace 0, \dots, 22 \rbrace$ (`30` for 32-bit); Bits `5..6`: `pred_code` (`0`=O4, `1`=O1, `2`=O2, `3`=O0); **Bits `[6:0] == 0x7F`**: silent channel skip (`0` bits payload); **Bit `7` control flags**: `rice_k[0]` = `+1` fine-shift (`0..15` combined), `rice_k[1]` = Front Mid-Side (`FR = FR - FL`), `rice_k[5]` = Surround Mid-Side (`SR = SR - SL`), `rice_k[2,3,4]` = `0`. |
| **`13`** | `payload_crc8` | `uint8_t` | `CRC-8` checksum (polynomial `0x07`, `256 B` LUT) over **Header `[2..12]` + all `payload` bytes**. |
| **`14..31`** | `anchor[6]` | `18 Bytes` | Uncompressed Frame 0 initial sample (24-bit signed PCM) across active channels. |
| **`32..N`** | `bitstream` | Variable | Escaped Golomb-Rice residual bitstream for `Frames 1..47`. |
