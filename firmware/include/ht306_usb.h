#ifndef HT306_USB_H
#define HT306_USB_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Paket Feedback Level Ring Buffer I2S dari RP2350 ke PC Host (Vendor IN EP 0x83, 8 Byte).
 */
#define HT306_FEEDBACK_MAGIC          0x5A3CU
#define HT306_FB_FLAG_RATE_96K        (1U << 0)
#define HT306_FB_FLAG_STREAMING       (1U << 1)
#define HT306_FB_FLAG_INT_CLK_LOCKED  (1U << 2)

#if defined(_MSC_VER)
#pragma pack(push, 1)
typedef struct {
#else
typedef struct __attribute__((packed)) {
#endif
    uint16_t magic;         /* 0x5A3C */
    uint16_t queued_blocks; /* Jumlah blok I2S yang masih antre di ring buffer */
    uint16_t ring_capacity; /* Kapasitas total ring buffer (128 blok) */
    uint8_t  flags;         /* HT306_FB_FLAG_* */
    uint8_t  crc8;          /* CRC-8 (poly 0x07) atas byte [0..6] */
#if defined(_MSC_VER)
} HT306_FeedbackPacket_t;
#pragma pack(pop)
#else
} HT306_FeedbackPacket_t;
#endif

#if defined(__cplusplus)
static_assert(sizeof(HT306_FeedbackPacket_t) == 8U, "HT306_FeedbackPacket_t must be 8 bytes");
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(sizeof(HT306_FeedbackPacket_t) == 8U, "HT306_FeedbackPacket_t must be 8 bytes");
#endif

/**
 * Memasukkan paket Lossless dari USB Endpoint ke antrian Core 1 Unpacker.
 */
bool ht306_usb_enqueue_lossless_packet(const uint8_t *usb_data, uint16_t len);

/**
 * Mengembalikan jumlah slot kosong tersisa pada antrian paket Core 0 -> Core 1
 * (digunakan untuk USB Bulk NAK backpressure alami).
 */
uint32_t ht306_usb_packet_queue_free_slots(void);

/**
 * Mereset state reassembler aliran USB Bulk (dipanggil saat unmount/suspend/idle timeout).
 */
void ht306_usb_reset_reassembler(void);

/**
 * Memproses aliran byte dari Endpoint Vendor USB (menyusun potongan 64-byte menjadi frame Lossless utuh).
 */
void ht306_usb_process_vendor_stream(const uint8_t *buf, uint32_t count);

/**
 * Menjalankan state machine TinyUSB dan menguras FIFO Endpoint Vendor secara langsung (Core 0).
 */
void ht306_usb_task(void);

/**
 * Mengembalikan true jika host meminta reboot ke mode BOOTSEL melalui CDC 1200-baud touch.
 */
bool ht306_usb_bootsel_requested(void);

/**
 * Mengirim pesan teks diagnostik ke Serial Monitor (CDC ACM / COM Port).
 */
void ht306_usb_log(const char *msg);
void ht306_usb_log_printf(const char *fmt, ...);

/**
 * Mengirim feedback status ring buffer I2S (EP 0x83 IN) ke PC Host untuk micro-ASRC.
 */
void ht306_usb_send_feedback(uint16_t queued_blocks, uint16_t ring_capacity, uint8_t flags, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* HT306_USB_H */
