#include "ht306_usb.h"
#include "lossless_codec.h"
#include "i2s_engine.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

#if defined(PICO_BUILD) || defined(PICO_RP2350) || defined(PICO_RP2040)
#include "pico/stdlib.h"
#include "hardware/timer.h"
#include "tusb.h"
#define HT306_USB_RAM_FUNC(fn) __not_in_flash_func(fn)
#else
#define HT306_USB_RAM_FUNC(fn) fn
#endif

#define HT306_USB_VID                 0x2E8AU
#define HT306_USB_PID                 0x4306U
#define HT306_USB_BCD                 0x0210U  /* USB 2.1: wajib agar host meminta BOS */

/* Endpoint CDC ACM (Serial Monitor / Heartbeat / Diagnostik) */
#define EPNUM_CDC_CMD                 0x81U
#define EPNUM_CDC_DATA_OUT            0x02U
#define EPNUM_CDC_DATA_IN             0x82U

/* Endpoint Vendor (High-Throughput Lossless 96kHz Pipe) */
#define EPNUM_VENDOR_OUT              0x03U
#define EPNUM_VENDOR_IN               0x83U

/**
 * Mesin Perakitan Paket Stream USB (Reassembler untuk potongan 64-Byte pada USB Bulk Endpoint).
 * Membaca `sync_word` (Offset 0..1 = 0xA55A) dan `packet_len` (Offset 2..3) langsung dari
 * struktur `HT306_LosslessHeader_t`.
 */
static uint8_t  g_rx_accum_buf[HT306_MAX_PACKET_BYTES];
static uint16_t g_rx_accum_pos  = 0U;
static uint16_t g_rx_target_len = 0U;

void HT306_USB_RAM_FUNC(ht306_usb_reset_reassembler)(void) {
    g_rx_accum_pos  = 0U;
    g_rx_target_len = 0U;
}

void HT306_USB_RAM_FUNC(ht306_usb_process_vendor_stream)(const uint8_t *buf, uint32_t count) {
    const uint16_t min_pkt_len = (uint16_t)sizeof(HT306_LosslessHeader_t);

    uint32_t i = 0U;
    while (i < count) {
        if (g_rx_accum_pos >= 4U && g_rx_target_len >= min_pkt_len && g_rx_target_len <= HT306_MAX_PACKET_BYTES) {
            uint32_t need = (uint32_t)(g_rx_target_len - g_rx_accum_pos);
            uint32_t avail = count - i;
            uint32_t to_copy = (avail < need) ? avail : need;
            memcpy(&g_rx_accum_buf[g_rx_accum_pos], &buf[i], to_copy);
            g_rx_accum_pos = (uint16_t)(g_rx_accum_pos + to_copy);
            i += to_copy;

            if (g_rx_accum_pos == g_rx_target_len) {
                (void)ht306_usb_enqueue_lossless_packet(g_rx_accum_buf, g_rx_target_len);
                g_rx_accum_pos  = 0U;
                g_rx_target_len = 0U;
            }
            continue;
        }

        uint8_t b = buf[i++];

        if (g_rx_accum_pos == 0U) {
            if (b == (uint8_t)(HT306_SYNC_WORD & 0xFFU)) {
                g_rx_accum_buf[g_rx_accum_pos++] = b;
            }
            continue;
        }

        if (g_rx_accum_pos == 1U) {
            if (b == (uint8_t)(HT306_SYNC_WORD >> 8U)) {
                g_rx_accum_buf[g_rx_accum_pos++] = b;
            } else if (b == (uint8_t)(HT306_SYNC_WORD & 0xFFU)) {
                g_rx_accum_buf[0] = b;
                g_rx_accum_pos = 1U;
            } else {
                g_rx_accum_pos = 0U;
            }
            continue;
        }

        g_rx_accum_buf[g_rx_accum_pos++] = b;

        if (g_rx_accum_pos == 4U) {
            g_rx_target_len = (uint16_t)g_rx_accum_buf[2] | ((uint16_t)g_rx_accum_buf[3] << 8U);
            if (g_rx_target_len < min_pkt_len || g_rx_target_len > HT306_MAX_PACKET_BYTES) {
                if (g_rx_target_len == HT306_SYNC_WORD) {
                    /* Byte [2..3] adalah sync_word pembuka paket baru -> geser ke [0..1] */
                    g_rx_accum_buf[0] = (uint8_t)(HT306_SYNC_WORD & 0xFFU);
                    g_rx_accum_buf[1] = (uint8_t)(HT306_SYNC_WORD >> 8U);
                    g_rx_accum_pos = 2U;
                } else if (b == (uint8_t)(HT306_SYNC_WORD & 0xFFU)) {
                    /* Byte terakhir [3] adalah awal sync_word baru */
                    g_rx_accum_buf[0] = b;
                    g_rx_accum_pos = 1U;
                } else {
                    g_rx_accum_pos = 0U;
                }
                g_rx_target_len = 0U;
            }
        }
    }
}

#if defined(PICO_BUILD) || defined(PICO_RP2350) || defined(PICO_RP2040)

enum {
    ITF_NUM_CDC = 0,
    ITF_NUM_CDC_DATA,
    ITF_NUM_VENDOR,
    ITF_NUM_TOTAL
};

/* Composite Device Descriptor (MISC / IAD untuk CDC ACM + Vendor Bulk) */
static const tusb_desc_device_t g_desc_device = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = HT306_USB_BCD,
    .bDeviceClass       = TUSB_CLASS_MISC,
    .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol    = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = HT306_USB_VID,
    .idProduct          = HT306_USB_PID,
    .bcdDevice          = 0x0101,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01
};

const uint8_t *tud_descriptor_device_cb(void) {
    return (const uint8_t *)&g_desc_device;
}

#define CONFIG_TOTAL_LEN  (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_VENDOR_DESC_LEN)

static const uint8_t g_desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 250),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_CMD, 8, EPNUM_CDC_DATA_OUT, EPNUM_CDC_DATA_IN, 64),
    TUD_VENDOR_DESCRIPTOR(ITF_NUM_VENDOR, 5, EPNUM_VENDOR_OUT, EPNUM_VENDOR_IN, 64)
};

const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return g_desc_configuration;
}

/* ---- BOS + Microsoft OS 2.0 (auto-bind winusb.sys ke Interface Vendor) ---- */

#define HT306_VENDOR_CODE_MS_OS_20    0x01U   /* bRequest yang diumumkan di BOS */
#define MS_OS_20_DESCRIPTOR_INDEX     0x07U   /* wIndex untuk request descriptor set */
#define MS_OS_20_SET_HEADER_LEN       10U
#define MS_OS_20_SUBSET_HEADER_CFG    8U
#define MS_OS_20_SUBSET_HEADER_FUNC   8U
#define MS_OS_20_FEATURE_COMPAT_ID    20U
#define MS_OS_20_FEATURE_REG_PROPERTY 132U
#define MS_OS_20_DESC_LEN             (MS_OS_20_SET_HEADER_LEN + MS_OS_20_SUBSET_HEADER_CFG + \
                                       MS_OS_20_SUBSET_HEADER_FUNC + MS_OS_20_FEATURE_COMPAT_ID + \
                                       MS_OS_20_FEATURE_REG_PROPERTY)
#define BOS_TOTAL_LEN                 (TUD_BOS_DESC_LEN + TUD_BOS_MICROSOFT_OS_DESC_LEN)

_Static_assert(MS_OS_20_DESC_LEN == 178U, "MS OS 2.0 descriptor set harus 178 byte");
_Static_assert(BOS_TOTAL_LEN == 33U, "BOS harus 5 + 28 = 33 byte");
_Static_assert(CONFIG_TOTAL_LEN == (9U + 66U + 23U), "Panjang configuration descriptor berubah");

static const uint8_t g_desc_bos[] = {
    TUD_BOS_DESCRIPTOR(BOS_TOTAL_LEN, 1),
    TUD_BOS_MS_OS_20_DESCRIPTOR(MS_OS_20_DESC_LEN, HT306_VENDOR_CODE_MS_OS_20)
};
_Static_assert(sizeof(g_desc_bos) == BOS_TOTAL_LEN, "BOS blob tidak sesuai wTotalLength");

static const uint8_t g_desc_ms_os_20[] = {
    /* Set header: wLength, wDescriptorType=SET_HEADER(0), dwWindowsVersion=Win 8.1+, wTotalLength */
    U16_TO_U8S_LE(MS_OS_20_SET_HEADER_LEN), U16_TO_U8S_LE(0x0000),
    U32_TO_U8S_LE(0x06030000), U16_TO_U8S_LE(MS_OS_20_DESC_LEN),
    /* Configuration subset (konfigurasi indeks 0) */
    U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_CFG), U16_TO_U8S_LE(0x0001), 0x00, 0x00,
    U16_TO_U8S_LE(MS_OS_20_DESC_LEN - MS_OS_20_SET_HEADER_LEN),
    /* Function subset: hanya Interface Vendor (ITF_NUM_VENDOR) */
    U16_TO_U8S_LE(MS_OS_20_SUBSET_HEADER_FUNC), U16_TO_U8S_LE(0x0002), ITF_NUM_VENDOR, 0x00,
    U16_TO_U8S_LE(MS_OS_20_DESC_LEN - MS_OS_20_SET_HEADER_LEN - MS_OS_20_SUBSET_HEADER_CFG),
    /* Compatible ID feature: "WINUSB" + subCompatibleID kosong */
    U16_TO_U8S_LE(MS_OS_20_FEATURE_COMPAT_ID), U16_TO_U8S_LE(0x0003),
    'W', 'I', 'N', 'U', 'S', 'B', 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    /* Registry Property: DeviceInterfaceGUIDs -> "{CDB3B5AD-293B-4663-AA36-1AAE46463776}" */
    U16_TO_U8S_LE(MS_OS_20_FEATURE_REG_PROPERTY), U16_TO_U8S_LE(0x0004),
    U16_TO_U8S_LE(0x0007), /* wPropertyDataType = REG_MULTI_SZ (7) */
    U16_TO_U8S_LE(0x002A), /* wPropertyNameLength = 42 bytes (21 wchar termasuk null) */
    'D', 0x00, 'e', 0x00, 'v', 0x00, 'i', 0x00, 'c', 0x00, 'e', 0x00,
    'I', 0x00, 'n', 0x00, 't', 0x00, 'e', 0x00, 'r', 0x00, 'f', 0x00,
    'a', 0x00, 'c', 0x00, 'e', 0x00, 'G', 0x00, 'U', 0x00, 'I', 0x00,
    'D', 0x00, 's', 0x00, 0x00, 0x00,
    U16_TO_U8S_LE(0x0050), /* wPropertyDataLength = 80 bytes (40 wchar termasuk double null) */
    '{', 0x00, 'C', 0x00, 'D', 0x00, 'B', 0x00, '3', 0x00, 'B', 0x00,
    '5', 0x00, 'A', 0x00, 'D', 0x00, '-', 0x00, '2', 0x00, '9', 0x00,
    '3', 0x00, 'B', 0x00, '-', 0x00, '4', 0x00, '6', 0x00, '6', 0x00,
    '3', 0x00, '-', 0x00, 'A', 0x00, 'A', 0x00, '3', 0x00, '6', 0x00,
    '-', 0x00, '1', 0x00, 'A', 0x00, 'A', 0x00, 'E', 0x00, '4', 0x00,
    '6', 0x00, '4', 0x00, '6', 0x00, '3', 0x00, '7', 0x00, '7', 0x00,
    '6', 0x00, '}', 0x00, 0x00, 0x00, 0x00, 0x00
};
_Static_assert(sizeof(g_desc_ms_os_20) == MS_OS_20_DESC_LEN, "MS OS 2.0 blob tidak sesuai wTotalLength");

const uint8_t *tud_descriptor_bos_cb(void) {
    return g_desc_bos;
}

/* Hanya melayani request MS OS 2.0; semua request vendor lain -> STALL. */
bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const *request) {
    if (request->bRequest == HT306_VENDOR_CODE_MS_OS_20 &&
        request->wIndex == MS_OS_20_DESCRIPTOR_INDEX &&
        request->bmRequestType_bit.direction == TUSB_DIR_IN) {
        if (stage == CONTROL_STAGE_SETUP) {
            return tud_control_xfer(rhport, request, (void *)(uintptr_t)g_desc_ms_os_20, sizeof(g_desc_ms_os_20));
        }
        return true;
    }
    return false;
}

static const char * const g_string_desc_arr[] = {
    (const char[]){ 0x09, 0x04 },
    "LG HT306 Custom Digital Mod",
    "LG HT306 5.1 Surround Direct-I2S (RP2350-Zero)",
    "HT306-RP2350Z-96K",
    "HT306 Diagnostics Serial Monitor",
    "HT306 96kHz Lossless Direct Pipe"
};

static uint16_t g_desc_str[48];

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    uint8_t chr_count;

    if (index == 0U) {
        memcpy(&g_desc_str[1], g_string_desc_arr[0], 2U);
        chr_count = 1U;
    } else {
        if (index >= (sizeof(g_string_desc_arr) / sizeof(g_string_desc_arr[0]))) {
            return NULL;
        }
        const char *str = g_string_desc_arr[index];
        chr_count = (uint8_t)strlen(str);
        if (chr_count > 47U) {
            chr_count = 47U;
        }
        for (uint8_t i = 0U; i < chr_count; ++i) {
            g_desc_str[1U + i] = (uint16_t)str[i];
        }
    }

    g_desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8U) | (2U * chr_count + 2U));
    return g_desc_str;
}

static uint32_t g_rx_last_byte_us = 0U;
static volatile bool g_bootsel_requested = false;
static volatile uint32_t g_last_fb_consumed_ms = 0U;
static volatile bool g_fb_consumed_ever = false;

void tud_umount_cb(void) {
    ht306_usb_reset_reassembler();
    ht306_i2s_set_host_asrc_active(false);
    g_fb_consumed_ever = false;
}

void tud_suspend_cb(bool remote_wakeup_en) {
    (void)remote_wakeup_en;
    ht306_usb_reset_reassembler();
    ht306_i2s_set_host_asrc_active(false);
    g_fb_consumed_ever = false;
}

void HT306_USB_RAM_FUNC(tud_vendor_tx_cb)(uint8_t itf, uint32_t sent_bytes) {
    (void)itf;
    if (sent_bytes > 0U) {
        g_fb_consumed_ever = true;
        g_last_fb_consumed_ms = to_ms_since_boot(get_absolute_time());
        ht306_i2s_set_host_asrc_active(true);
    }
}

void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *p_line_coding) {
    (void)itf;
    if (p_line_coding != NULL && p_line_coding->bit_rate == 1200U) {
        g_bootsel_requested = true;
    }
}

bool HT306_USB_RAM_FUNC(ht306_usb_bootsel_requested)(void) {
    return g_bootsel_requested;
}

void HT306_USB_RAM_FUNC(ht306_usb_task)(void) {
    tud_task();

    if (tud_vendor_available() == 0U && g_rx_accum_pos > 0U &&
        (uint32_t)(time_us_32() - g_rx_last_byte_us) >= 50000U) {
        ht306_usb_reset_reassembler();
    }

    bool read_any = false;
    uint32_t free_slots;
    const uint32_t min_pkt_len = (uint32_t)sizeof(HT306_LosslessHeader_t);
    while (tud_vendor_available() > 0U && (free_slots = ht306_usb_packet_queue_free_slots()) >= 1U) {
        /* Guarantee max packets completable from one read (1 + (req-1)/min_pkt_len) <= free_slots */
        uint8_t chunk[256];
        uint32_t max_safe = free_slots * min_pkt_len;
        uint32_t req = (max_safe >= (uint32_t)sizeof(chunk)) ? (uint32_t)sizeof(chunk)
                     : (max_safe >= 64U) ? 64U : max_safe;
        uint32_t n = tud_vendor_read(chunk, req);
        if (n == 0U) {
            break;
        }
        read_any = true;
        ht306_usb_process_vendor_stream(chunk, n);
    }

    if (read_any && g_rx_accum_pos > 0U) {
        g_rx_last_byte_us = time_us_32();
    }
}

void ht306_usb_log(const char *msg) {
    if (msg == NULL) return;
    if (tud_cdc_connected()) {
        uint32_t len = (uint32_t)strlen(msg);
        uint32_t pos = 0U;
        while (pos < len) {
            uint32_t avail = tud_cdc_write_available();
            if (avail == 0U) break;
            uint32_t chunk = (len - pos < avail) ? (len - pos) : avail;
            uint32_t written = tud_cdc_write(msg + pos, chunk);
            if (written == 0U) break;
            pos += written;
            tud_cdc_write_flush();
        }
    }
}

void ht306_usb_log_printf(const char *fmt, ...) {
    if (fmt == NULL) return;
    if (tud_cdc_connected()) {
        char buf[256];
        va_list args;
        va_start(args, fmt);
        int n = vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        if (n > 0) {
            ht306_usb_log(buf);
        }
    }
}

void HT306_USB_RAM_FUNC(ht306_usb_send_feedback)(
    uint16_t queued_blocks,
    uint16_t ring_capacity,
    uint8_t flags,
    uint32_t now_ms)
{
    /* Kirim maks 1 paket in-flight hanya saat TX FIFO kosong agar tidak ada antrean stale di Direct Studio;
     * g_host_asrc_active hanya dinaikkan oleh tud_vendor_tx_cb() saat host benar-benar menarik EP 0x83 IN. */
    if (tud_vendor_mounted() && tud_vendor_write_available() == CFG_TUD_VENDOR_TX_BUFSIZE) {
        HT306_FeedbackPacket_t pkt;
        pkt.magic         = HT306_FEEDBACK_MAGIC;
        pkt.queued_blocks = queued_blocks;
        pkt.ring_capacity = ring_capacity;
        pkt.flags         = flags;
        pkt.crc8          = ht306_crc8_update(0x00U, (const uint8_t *)&pkt, sizeof(pkt) - 1U);

        (void)tud_vendor_write(&pkt, sizeof(pkt));
        tud_vendor_write_flush();
    }

    if (!g_fb_consumed_ever || (uint32_t)(now_ms - g_last_fb_consumed_ms) >= 500U) {
        ht306_i2s_set_host_asrc_active(false);
    }
}

#else

void ht306_usb_task(void) {}
bool ht306_usb_bootsel_requested(void) { return false; }
void ht306_usb_log(const char *msg) { (void)msg; }
void ht306_usb_log_printf(const char *fmt, ...) { (void)fmt; }
void ht306_usb_send_feedback(uint16_t queued_blocks, uint16_t ring_capacity, uint8_t flags, uint32_t now_ms) {
    (void)queued_blocks;
    (void)ring_capacity;
    (void)flags;
    (void)now_ms;
}

#endif
