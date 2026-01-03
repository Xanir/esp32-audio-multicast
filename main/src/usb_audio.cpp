#include "usb_audio.h"
#include "audio_config.h"
#include "esp_log.h"

extern "C" {
#include "tinyusb.h"
#include "class/audio/audio_device.h"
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
        uint8_t temp_buffer[192];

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

    ESP_LOGI(TAG, "Initializing TinyUSB for Audio");

    // TinyUSB configuration
    const tinyusb_config_t tusb_cfg = {
        .device_descriptor = nullptr,
        .string_descriptor = nullptr,
        .string_descriptor_count = 0,
        .external_phy = false,
        .configuration_descriptor = nullptr,
        .self_powered = false,
        .vbus_monitor_io = 0,
    };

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
