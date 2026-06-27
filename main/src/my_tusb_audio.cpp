#include "my_tusb_audio.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "usb_device_uac.h"

static const char* TAG = "USBAudio";

// Global reference to buffer for audio callback
static AudioBuffer* g_audio_buffer = nullptr;

// ---------------------------------------------------------------------------
// UAC device callbacks
// ---------------------------------------------------------------------------

// Speaker output callback — receives audio data from USB host
static esp_err_t uac_device_output_cb(uint8_t *buf, size_t len, void *cb_ctx)
{
    (void)cb_ctx;
    if (g_audio_buffer && len > 0) {
        size_t written = g_audio_buffer->write(buf, len);
        if (written < len) {
            ESP_LOGW(TAG, "Buffer overflow: %zu/%zu bytes written", written, len);
        }
    }
    return ESP_OK;
}

// Mute callback — host requests mute/unmute
static void uac_device_set_mute_cb(uint32_t mute, void *cb_ctx)
{
    (void)cb_ctx;
    ESP_LOGI(TAG, "Host set mute: %" PRIu32, mute);
}

// Volume callback — host requests volume change
static void uac_device_set_volume_cb(uint32_t volume, void *cb_ctx)
{
    (void)cb_ctx;
    ESP_LOGI(TAG, "Host set volume: %" PRIu32, volume);
}

// ---------------------------------------------------------------------------
// USBAudio class
// ---------------------------------------------------------------------------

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

    // Configure diagnostic LED on GPIO 21
    gpio_config_t diag_led = {
        .pin_bit_mask = (1ULL << 21),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&diag_led);
    gpio_set_level(GPIO_NUM_21, 1);  // LED OFF while init is in progress

    // Initialize the UAC device.
    // The usb_device_uac component handles:
    //   - USB PHY initialization (clocks, pad routing, JTAG PHY disable)
    //   - TinyUSB stack init (tud_init)
    //   - TinyUSB task creation
    //   - UAC 1.0 descriptor auto-generation (based on sdkconfig)
    //   - Audio streaming callbacks
    uac_device_config_t config = {};
    config.output_cb = uac_device_output_cb;          // Speaker: host → ESP32
    config.input_cb = NULL;                            // No microphone
    config.set_mute_cb = uac_device_set_mute_cb;
    config.set_volume_cb = uac_device_set_volume_cb;
    config.cb_ctx = NULL;

    esp_err_t err = uac_device_init(&config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "uac_device_init failed: %s", esp_err_to_name(err));
        // Fast LED blink: init failure
        while (1) {
            gpio_set_level(GPIO_NUM_21, 0);
            vTaskDelay(pdMS_TO_TICKS(125));
            gpio_set_level(GPIO_NUM_21, 1);
            vTaskDelay(pdMS_TO_TICKS(125));
        }
    }

    gpio_set_level(GPIO_NUM_21, 0);  // LED ON — init succeeded
    initialized = true;
    return ESP_OK;
}

esp_err_t USBAudio::deinit() {
    if (!initialized) {
        return ESP_OK;
    }

    initialized = false;
    g_audio_buffer = nullptr;
    ESP_LOGI(TAG, "USB Audio device stopped");
    return ESP_OK;
}
