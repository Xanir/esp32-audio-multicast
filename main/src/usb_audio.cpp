#include "usb_audio.h"
#include "esp_log.h"
#include "driver/gpio.h"

extern "C" {
// tinyusb.h → tusb.h → conditionally includes class/audio/audio_device.h
// when CFG_TUD_AUDIO=1 (set in platformio.ini build_flags).
// Do NOT include audio_device.h directly: it checks for CFG_TUD_AUDIO_FUNC_*
// macros that must already be defined, and those come from build_flags.
#include "tinyusb.h"

// Descriptor data defined in usb_descriptors.c
extern bool g_provisioning_mode;
extern const tusb_desc_device_t desc_device_audio;
extern const uint8_t desc_configuration_audio[];
extern char const* string_desc_arr_audio[];

extern const tusb_desc_device_t desc_device_provisioning;
extern const uint8_t desc_configuration_provisioning[];
extern char const* string_desc_arr_provisioning[];
}

static const char* TAG = "USBAudio";

// Global reference to buffer for USB callbacks
static AudioBuffer* g_audio_buffer = nullptr;

// USB Audio callback - called when audio data is received
void tud_audio_rx_done_pre_read_cb(uint8_t rhport, uint16_t n_bytes_received, uint8_t func_id, uint8_t ep_out, uint8_t cur_alt_setting)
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
    }
}

#define AUDIO_SAMPLE_RATE 48000

// USB Audio control callbacks
bool tud_audio_set_req_itf_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t func_id)
{
    (void)rhport;
    (void)p_request;
    (void)func_id;

    // UAC 1.0: We don't have any interface-level controls (like Feature Units) currently.
    return false; // Not handled
}

bool tud_audio_set_req_ep_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t func_id, uint8_t ep_addr)
{
    (void)rhport;
    (void)func_id;
    (void)ep_addr;

    // Handle UAC 1.0 Sampling Frequency Control
    if (p_request->bRequest == AUDIO_CS_REQ_CUR && p_request->wValue == (AUDIO_CS_CTRL_SAM_FREQ << 8)) {
        return true; // Acknowledge SET_CUR sampling frequency
    }

    return false; // Not handled
}

bool tud_audio_get_req_itf_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t func_id)
{
    (void)rhport;
    (void)p_request;
    (void)func_id;

    // UAC 1.0: We don't have any interface-level controls (like Feature Units) currently.
    return false;
}

bool tud_audio_get_req_ep_cb(uint8_t rhport, tusb_control_request_t const * p_request, uint8_t func_id, uint8_t ep_addr)
{
    (void)rhport;
    (void)func_id;
    (void)ep_addr;

    // Handle UAC 1.0 Sampling Frequency Control (MANDATORY for Windows)
    if (p_request->bRequest == AUDIO_CS_REQ_CUR && p_request->wValue == (AUDIO_CS_CTRL_SAM_FREQ << 8)) {
        uint8_t temp[3];
        temp[0] = (uint8_t)(AUDIO_SAMPLE_RATE & 0xFF);
        temp[1] = (uint8_t)((AUDIO_SAMPLE_RATE >> 8) & 0xFF);
        temp[2] = (uint8_t)((AUDIO_SAMPLE_RATE >> 16) & 0xFF);
        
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

    ESP_LOGI(TAG, "Detecting mode from GPIO 18...");

    // Initialize GPIO 18 as input with pull-up
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << 18),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);

    // Give it a tiny moment to settle
    vTaskDelay(pdMS_TO_TICKS(10));

    // Active low: if GPIO 18 is grounded, enter provisioning mode
    g_provisioning_mode = (gpio_get_level(GPIO_NUM_18) == 0);

    if (g_provisioning_mode) {
        ESP_LOGI(TAG, "GPIO 18 is LOW - Entering Provisioning Mode (CDC)");
    } else {
        ESP_LOGI(TAG, "GPIO 18 is HIGH - Entering Audio Mode");
    }

    // TinyUSB configuration — pass custom descriptors so the esp_tinyusb
    // component callbacks (descriptors_control.c) serve them to the host.
    // string_descriptor_count must match the number of entries in string_desc_arr.
    tinyusb_config_t tusb_cfg = {};
    tusb_cfg.device_descriptor = g_provisioning_mode ? &desc_device_provisioning : &desc_device_audio;
    tusb_cfg.string_descriptor = g_provisioning_mode ? string_desc_arr_provisioning : string_desc_arr_audio;
    tusb_cfg.string_descriptor_count = 5;
    tusb_cfg.external_phy = false;
    tusb_cfg.configuration_descriptor = g_provisioning_mode ? desc_configuration_provisioning : desc_configuration_audio;
    tusb_cfg.self_powered = false;
    tusb_cfg.vbus_monitor_io = 0;

    // Initialize TinyUSB
    esp_err_t ret = tinyusb_driver_install(&tusb_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install TinyUSB driver");
        return ret;
    }

    ESP_LOGI(TAG, "TinyUSB driver installed");
    initialized = true;
    return ESP_OK;
}

esp_err_t USBAudio::deinit() {
    if (!initialized) {
        return ESP_OK;
    }

    // Deinitialize TinyUSB
    esp_err_t ret = tinyusb_driver_uninstall();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to uninstall TinyUSB driver");
        return ret;
    }

    initialized = false;
    g_audio_buffer = nullptr;
    ESP_LOGI(TAG, "TinyUSB driver uninstalled");
    return ESP_OK;
}
