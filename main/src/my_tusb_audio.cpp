#include "my_tusb_audio.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

#include "soc/usb_wrap_struct.h"

extern "C" {
#include "esp_private/usb_phy.h"
#include "tusb.h"

// Force linker to retain descriptor callbacks from usb_descriptors.c
void usb_descriptor_retain_guard(void);

// Descriptor arrays — defined in usb_descriptors.c
extern const tusb_desc_device_t desc_device_audio;
extern const uint8_t desc_configuration[];
}

static const char* TAG = "USBAudio";

// ---------------------------------------------------------------------------
// UAC 2.0 COMPILE-TIME GUARD — UAC 2.0 descriptors must NEVER be served.
// If CFG_TUD_AUDIO_VERSION is somehow UAC 2.0, halt compilation.
// ---------------------------------------------------------------------------
#if CFG_TUD_AUDIO_VERSION != 0x0100
#error "UAC 2.0 IS BANNED! CFG_TUD_AUDIO_VERSION must be AUDIO_V1 (0x0100). Check tusb_config.h and CMakeLists.txt build_flags."
#endif

// USB device task — polls tud_task() at 1 ms intervals
static TaskHandle_t s_usb_task_handle = NULL;
static volatile bool s_mounted = false;

static void usb_device_task(void* param)
{
    (void)param;
    int loop_count = 0;
    int led_state = 0;
    while (true) {
        tud_task();
        vTaskDelay(pdMS_TO_TICKS(1));
        // Heartbeat LED: toggle every 500ms while waiting for mount.
        // Once mounted, LED stays OFF.
        if (++loop_count >= 500) {
            loop_count = 0;
            if (!s_mounted) {
                led_state ^= 1;
                gpio_set_level(GPIO_NUM_21, led_state ? 0 : 1);
            }
        }
    }
}

// TinyUSB mount/unmount callbacks — tells us when the host enumerates us
// LED: OFF = mounted (success!)
extern "C" void tud_mount_cb(void)
{
    s_mounted = true;
    gpio_set_level(GPIO_NUM_21, 1);  // LED OFF = mounted!
}

extern "C" void tud_umount_cb(void)
{
    s_mounted = false;
    // LED will resume blinking via task loop
}

// Global reference to buffer for USB callbacks
static AudioBuffer* g_audio_buffer = nullptr;

// ---------------------------------------------------------------------------
// Descriptor hex dump — prints the actual bytes the host will receive.
// Run once at boot to capture ground-truth descriptor contents.
// ---------------------------------------------------------------------------
static void dump_bytes(const char* label, const uint8_t* data, size_t len) {
    ESP_LOGI(TAG, "=== %s (%u bytes) ===", label, (unsigned)len);
    char line[80];
    for (size_t i = 0; i < len; i += 16) {
        int pos = snprintf(line, sizeof(line), "  %04zx: ", i);
        for (size_t j = 0; j < 16 && (i + j) < len; j++) {
            pos += snprintf(line + pos, sizeof(line) - pos,
                           "%02x ", data[i + j]);
        }
        ESP_LOGI(TAG, "%s", line);
    }
}

static void dump_all_descriptors(void) {
    const tusb_desc_device_t* dev = &desc_device_audio;
    const uint8_t* cfg = desc_configuration;
    uint16_t cfg_len = cfg[2] | (cfg[3] << 8);

    dump_bytes("Device Descriptor", (const uint8_t*)dev, sizeof(*dev));
    dump_bytes("Configuration Descriptor", cfg, cfg_len);

    // Also dump interface descriptor protocol bytes — the key debug field
    ESP_LOGI(TAG, "--- Interface protocol check ---");
    for (uint16_t off = 0; off < cfg_len; ) {
        uint8_t dlen = cfg[off];
        uint8_t dtype = cfg[off + 1];
        if (dtype == 0x04 /*Interface*/) {
            ESP_LOGI(TAG, "  IF #%u alt=%u class=0x%02x sub=0x%02x proto=0x%02x",
                     (unsigned)cfg[off+2], (unsigned)cfg[off+3],
                     (unsigned)cfg[off+5], (unsigned)cfg[off+6],
                     (unsigned)cfg[off+7]);
        } else if (dtype == 0x0B /*IAD*/) {
            ESP_LOGI(TAG, "  IAD first=%u count=%u class=0x%02x sub=0x%02x proto=0x%02x",
                     (unsigned)cfg[off+2], (unsigned)cfg[off+3],
                     (unsigned)cfg[off+4], (unsigned)cfg[off+5],
                     (unsigned)cfg[off+6]);
        } else if (dtype == 0x05 /*Endpoint*/) {
            uint8_t attr = cfg[off+3];
            ESP_LOGI(TAG, "  EP addr=0x%02x attr=0x%02x (sync=0x%02x) mps=%u",
                     (unsigned)cfg[off+2], (unsigned)attr,
                     (unsigned)(attr & 0x0C),
                     (unsigned)(cfg[off+4] | (cfg[off+5] << 8)));
        }
        off += dlen;
        if (dlen < 2) break;
    }
}

// USB Audio callback - invoked in ISR context when audio OUT data is received
extern "C" bool tud_audio_rx_done_isr(uint8_t rhport, uint16_t n_bytes_received, uint8_t func_id, uint8_t ep_out, uint8_t cur_alt_setting)
{
    (void)rhport;
    (void)func_id;
    (void)ep_out;
    (void)cur_alt_setting;

    if (g_audio_buffer && n_bytes_received > 0) {
        // Allocate temporary buffer for received data
        uint8_t temp_buffer[CFG_TUD_AUDIO_EP_SZ_OUT];

        // Read data from TinyUSB
        uint16_t bytes_read = tud_audio_read(temp_buffer, n_bytes_received);

        // Write to circular buffer
        if (bytes_read > 0) {
            size_t written = g_audio_buffer->write(temp_buffer, bytes_read);
            if (written < bytes_read) {
                ESP_LOGW(TAG, "Buffer overflow: %zu bytes written, %zu bytes dropped", written, bytes_read - written);
            }
        }
        return true;
    }
    return false;
}

#define AUDIO_SAMPLE_RATE 48000

// USB Audio control callbacks

// Feature Unit control handlers (Mute + Volume on unit ID 2)
//
// UAC 1.0 class-specific request codes used by Windows:
//   bRequest=1  GET_CUR  (current value)
//   bRequest=2  GET_MIN  (minimum value — maps to UAC 2.0 AUDIO_CS_REQ_RANGE)
//   bRequest=3  GET_MAX  (maximum value)
//   bRequest=4  GET_RES  (resolution step)
//
// Volume values are 16-bit signed integers in 1/256 dB units.
//   0      =   0 dB
//   256    =  +1 dB
//  -256    =  -1 dB
//  -25600  = -100 dB
static bool handle_fu_get(uint8_t rhport, tusb_control_request_t const * req)
{
    uint8_t cs = (req->wValue >> 8) & 0xFF;   // Control Selector
    uint8_t cn = req->wValue & 0xFF;          // Channel Number

    switch (cs) {
    case AUDIO_FU_CTRL_MUTE: {
        if (req->bRequest != AUDIO_CS_REQ_CUR) return false; // MUTE only supports CUR
        uint8_t val = 0; // 0 = not muted
        ESP_LOGI(TAG, "FU GET_CUR MUTE ch=%u \u2192 %u", (unsigned)cn, (unsigned)val);
        return tud_control_xfer(rhport, req, &val, 1);
    }

    case AUDIO_FU_CTRL_VOLUME: {
        if (req->bRequest == AUDIO_CS_REQ_CUR) {
            // Return 0 dB = 0x0000 (2 bytes, LE)
            uint8_t val[2] = { 0x00, 0x00 };
            ESP_LOGI(TAG, "FU GET_CUR VOLUME ch=%u \u2192 0 dB", (unsigned)cn);
            return tud_control_xfer(rhport, req, val, 2);
        }
        if (req->bRequest == 2) { // UAC 1.0 GET_MIN
            // Return minimum volume: -100 dB = -25600 = 0x9C00 (signed 16-bit LE)
            int16_t min_vol = -25600;
            ESP_LOGI(TAG, "FU GET_MIN VOLUME ch=%u \u2192 -100 dB", (unsigned)cn);
            return tud_control_xfer(rhport, req, &min_vol, 2);
        }
        if (req->bRequest == 3) { // UAC 1.0 GET_MAX
            // Return maximum volume: 0 dB = 0x0000
            int16_t max_vol = 0;
            ESP_LOGI(TAG, "FU GET_MAX VOLUME ch=%u \u2192 0 dB", (unsigned)cn);
            return tud_control_xfer(rhport, req, &max_vol, 2);
        }
        if (req->bRequest == 4) { // UAC 1.0 GET_RES
            // Return resolution: 1 dB = 256 = 0x0100
            uint16_t res = 256;
            ESP_LOGI(TAG, "FU GET_RES VOLUME ch=%u \u2192 1 dB", (unsigned)cn);
            return tud_control_xfer(rhport, req, &res, 2);
        }
        return false; // Unsupported bRequest
    }

    default:
        return false;
    }
}

static bool handle_fu_set(uint8_t rhport, tusb_control_request_t const * req)
{
    uint8_t cs = (req->wValue >> 8) & 0xFF;
    uint8_t cn = req->wValue & 0xFF;

    switch (cs) {
    case AUDIO_FU_CTRL_MUTE:
        if (req->bRequest != AUDIO_CS_REQ_CUR) return false;
        ESP_LOGI(TAG, "FU SET_CUR MUTE ch=%u (accepted)", (unsigned)cn);
        return true;  // Accept, no data to stall
    case AUDIO_FU_CTRL_VOLUME:
        // Accept any SET request for Volume (CUR, MIN, MAX, RES)
        if (req->bRequest == AUDIO_CS_REQ_CUR) {
            ESP_LOGI(TAG, "FU SET_CUR VOLUME ch=%u (accepted)", (unsigned)cn);
            return true;
        }
        if (req->bRequest == 2 || req->bRequest == 3 || req->bRequest == 4) {
            ESP_LOGD(TAG, "FU SET_%s VOLUME ch=%u (accepted)",
                     req->bRequest == 2 ? "MIN" : (req->bRequest == 3 ? "MAX" : "RES"),
                     (unsigned)cn);
            return true;
        }
        return false;
    default:
        return false;
    }
}

extern "C" bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t *pBuff)
{
    (void)pBuff;
    uint8_t entity = (p_request->wIndex >> 8) & 0xFF;
    ESP_LOGI(TAG, "SET_REQ_ENTITY entity=%u cs=%u ch=%u req=%u",
             (unsigned)entity,
             (unsigned)((p_request->wValue >> 8) & 0xFF),
             (unsigned)(p_request->wValue & 0xFF),
             (unsigned)p_request->bRequest);

    if (entity == 2) {  // Our Feature Unit
        return handle_fu_set(rhport, p_request);
    }
    return false;
}

extern "C" bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const * p_request)
{
    uint8_t entity = (p_request->wIndex >> 8) & 0xFF;
    ESP_LOGI(TAG, "GET_REQ_ENTITY entity=%u cs=%u ch=%u req=%u",
             (unsigned)entity,
             (unsigned)((p_request->wValue >> 8) & 0xFF),
             (unsigned)(p_request->wValue & 0xFF),
             (unsigned)p_request->bRequest);

    if (entity == 2) {  // Our Feature Unit
        return handle_fu_get(rhport, p_request);
    }
    return false;
}

extern "C" bool tud_audio_set_req_itf_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t *pBuff)
{
    (void)rhport;
    (void)pBuff;

    // UAC 1.0: Sampling Frequency Control is on the AudioStreaming INTERFACE,
    // not the endpoint. The request has recipient=INTERFACE, entityID=0.
    if (p_request->bRequest == AUDIO_CS_REQ_CUR &&
        ((p_request->wValue >> 8) & 0xFF) == AUDIO_CS_CTRL_SAM_FREQ) {
        ESP_LOGI(TAG, "IF SET_CUR SAMPLING FREQ (accepted)");
        return true;
    }

    return false; // Other interface-level controls not supported
}

extern "C" bool tud_audio_get_req_itf_cb(uint8_t rhport, tusb_control_request_t const * p_request)
{
    (void)rhport;

    // UAC 1.0: Sampling Frequency Control is on the AudioStreaming INTERFACE
    if (p_request->bRequest == AUDIO_CS_REQ_CUR &&
        ((p_request->wValue >> 8) & 0xFF) == AUDIO_CS_CTRL_SAM_FREQ) {
        uint8_t temp[3];
        temp[0] = (uint8_t)(AUDIO_SAMPLE_RATE & 0xFF);
        temp[1] = (uint8_t)((AUDIO_SAMPLE_RATE >> 8) & 0xFF);
        temp[2] = (uint8_t)((AUDIO_SAMPLE_RATE >> 16) & 0xFF);
        ESP_LOGI(TAG, "IF GET_CUR SAMPLING FREQ \u2192 %u Hz", (unsigned)AUDIO_SAMPLE_RATE);
        return tud_control_xfer(rhport, p_request, temp, sizeof(temp));
    }

    return false; // Other interface-level controls not supported
}

extern "C" bool tud_audio_set_req_ep_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t *pBuff)
{
    (void)rhport;
    (void)pBuff;

    // UAC 1.0: Sampling Frequency is on the AS INTERFACE, not the endpoint.
    // This EP callback is a fallback for hosts that target the endpoint.
    if (p_request->bRequest == AUDIO_CS_REQ_CUR &&
        ((p_request->wValue >> 8) & 0xFF) == AUDIO_CS_CTRL_SAM_FREQ) {
        ESP_LOGD(TAG, "EP SET_CUR SAMPLING FREQ (fallback, accepted)");
        return true;
    }

    return false; // Not handled
}

extern "C" bool tud_audio_get_req_ep_cb(uint8_t rhport, tusb_control_request_t const * p_request)
{
    (void)rhport;

    // UAC 1.0: Sampling Frequency is on the AS INTERFACE, not the endpoint.
    // This EP callback is a fallback for hosts that target the endpoint.
    if (p_request->bRequest == AUDIO_CS_REQ_CUR &&
        ((p_request->wValue >> 8) & 0xFF) == AUDIO_CS_CTRL_SAM_FREQ) {
        uint8_t temp[3];
        temp[0] = (uint8_t)(AUDIO_SAMPLE_RATE & 0xFF);
        temp[1] = (uint8_t)((AUDIO_SAMPLE_RATE >> 8) & 0xFF);
        temp[2] = (uint8_t)((AUDIO_SAMPLE_RATE >> 16) & 0xFF);
        ESP_LOGD(TAG, "EP GET_CUR SAMPLING FREQ %u Hz (fallback)", (unsigned)AUDIO_SAMPLE_RATE);
        return tud_control_xfer(rhport, p_request, temp, sizeof(temp));
    }

    return false; // Not handled
}

USBAudio::USBAudio(AudioBuffer* audio_buffer) {
    buffer = audio_buffer;
    g_audio_buffer = audio_buffer;
    initialized = false;
}

USBAudio::~USBAudio() {
    deinit();
}

esp_err_t USBAudio::init() {
    if (initialized) {
        return ESP_OK;
    }

    // DIAGNOSTIC: configure GPIO 21
    gpio_config_t diag_led = {
        .pin_bit_mask = (1ULL << 21),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&diag_led);
    gpio_set_level(GPIO_NUM_21, 1);  // LED OFF while init is in progress

    // -------------------------------------------------------------
    // Initialize the ESP32-S3's internal USB OTG PHY via the ESP-IDF
    // driver.  This switches the USB pads from the ROM bootloader's
    // USB-Serial-JTAG PHY to the DWC2 UTMI+ PHY, enables the AHB
    // clock, de-asserts reset, and disables the JTAG PHY to avoid
    // contention on D+/D-.
    // -------------------------------------------------------------
    usb_phy_config_t phy_config = {};
    phy_config.controller = USB_PHY_CTRL_OTG;
    phy_config.target = USB_PHY_TARGET_INT;
    phy_config.otg_mode = USB_OTG_MODE_DEVICE;
    phy_config.otg_speed = USB_PHY_SPEED_UNDEFINED;

    usb_phy_handle_t phy_handle;
    esp_err_t phy_err = usb_new_phy(&phy_config, &phy_handle);
    if (phy_err != ESP_OK) {
        ESP_LOGE(TAG, "usb_new_phy failed: %s", esp_err_to_name(phy_err));
        // Fast LED blink: PHY init failure
        while (1) {
            gpio_set_level(GPIO_NUM_21, 0);
            vTaskDelay(pdMS_TO_TICKS(125));
            gpio_set_level(GPIO_NUM_21, 1);
            vTaskDelay(pdMS_TO_TICKS(125));
        }
    }

    // Force linker to retain our descriptor callbacks (see usb_descriptors.c)
    usb_descriptor_retain_guard();

    // Give the DWC2 core control of the D+ pull-up BEFORE tud_init().
    // usb_new_phy() sets pad_pull_override = 1 (USB_WRAP drives D+),
    // but the DWC2 core must control D+ during its own init sequence
    // so it can properly complete SET_CONFIGURATION handshakes later.
    USB_WRAP.otg_conf.pad_pull_override = 0;

    bool ok = tud_init(BOARD_TUD_RHPORT);
    if (!ok) {
        ESP_LOGE(TAG, "tud_init failed");
        return ESP_FAIL;
    }

    // Start the USB device task that polls tud_task() at 1 ms intervals.
    // Without this, TinyUSB never processes USB events and the ROM
    // bootloader's USB-Serial-JTAG descriptor remains active.
    BaseType_t task_created = xTaskCreate(
        usb_device_task,
        "usbd",
        4096,
        NULL,
        5,    // priority (same as TinyUSB typical config)
        &s_usb_task_handle);
    if (task_created != pdPASS) {
        return ESP_FAIL;
    }

    gpio_set_level(GPIO_NUM_21, 0);  // LED ON — init succeeded, waiting for mount
    initialized = true;
    return ESP_OK;
}

esp_err_t USBAudio::deinit() {
    if (!initialized) {
        return ESP_OK;
    }

    if (s_usb_task_handle) {
        vTaskDelete(s_usb_task_handle);
        s_usb_task_handle = NULL;
    }

    initialized = false;
    g_audio_buffer = nullptr;
    ESP_LOGI(TAG, "USB device task stopped");
    return ESP_OK;
}
