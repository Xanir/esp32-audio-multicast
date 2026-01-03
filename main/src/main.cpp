#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "audio_buffer.h"
#include "http_audio_server.h"
#include "wifi_helper.h"
#include "usb_audio.h"

static const char* TAG = "Main";

// Audio buffer size: 64KB (approximately 340ms at 48kHz stereo)
#define AUDIO_BUFFER_SIZE (64 * 1024)

// Global objects
static AudioBuffer* audioBuffer = nullptr;
static HTTPAudioServer* httpServer = nullptr;
static WiFiHelper* wifi = nullptr;
static USBAudio* usbAudio = nullptr;

// Task to monitor system status
void status_task(void* arg) {
    while (true) {
        ESP_LOGI(TAG, "Buffer: %zu bytes | HTTP: %s",
                 audioBuffer->getAvailable(),
                 httpServer->isRunning() ? "Running" : "Stopped");

        vTaskDelay(pdMS_TO_TICKS(5000)); // Log every 5 seconds
    }
}

extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "===========================================");
    ESP_LOGI(TAG, "ESP32 WiFi Audio Multicast");
    ESP_LOGI(TAG, "===========================================");

    // Create audio buffer
    ESP_LOGI(TAG, "Creating audio buffer (%d bytes)...", AUDIO_BUFFER_SIZE);
    audioBuffer = new AudioBuffer(AUDIO_BUFFER_SIZE);

    // Initialize USB Audio
    ESP_LOGI(TAG, "Initializing USB Audio...");
    usbAudio = new USBAudio(audioBuffer);
    esp_err_t ret = usbAudio->init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize USB Audio");
        return;
    }

    // Initialize WiFi in AP mode
    ESP_LOGI(TAG, "Starting WiFi Access Point...");
    wifi = new WiFiHelper();
    ret = wifi->startAP();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start WiFi AP");
        return;
    }

    ESP_LOGI(TAG, "WiFi AP started - Connect to:");
    ESP_LOGI(TAG, "  SSID: %s", WIFI_SSID);
    ESP_LOGI(TAG, "  Password: %s", WIFI_PASS);
    ESP_LOGI(TAG, "  IP: %s", wifi->getIPAddress().c_str());

    // Start HTTP server
    ESP_LOGI(TAG, "Starting HTTP audio server...");
    httpServer = new HTTPAudioServer(audioBuffer);
    ret = httpServer->start(80);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return;
    }

    ESP_LOGI(TAG, "HTTP server started on port 80");
    ESP_LOGI(TAG, "Open browser to: http://%s", wifi->getIPAddress().c_str());

    ESP_LOGI(TAG, "===========================================");
    ESP_LOGI(TAG, "System ready!");
    ESP_LOGI(TAG, "1. Connect to WiFi: %s", WIFI_SSID);
    ESP_LOGI(TAG, "2. Open browser: http://%s", wifi->getIPAddress().c_str());
    ESP_LOGI(TAG, "3. Stream audio via HTTP endpoint");
    ESP_LOGI(TAG, "===========================================");

    // Create status monitoring task
    xTaskCreate(status_task, "status_task", 4096, NULL, 5, NULL);
}
