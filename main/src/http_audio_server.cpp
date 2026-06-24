// Audio distribution skeleton — HTTP/esp_http_server removed.
// The actual transport will use raw UDP for minimum overhead.
// No hosting is implemented yet.

#include "http_audio_server.h"
#include "esp_log.h"

static const char* TAG = "HTTPSkeleton";

HTTPAudioServer::HTTPAudioServer(AudioBuffer* audio_buffer) {
    buffer = audio_buffer;
    running = false;
}

HTTPAudioServer::~HTTPAudioServer() {
    stop();
}

esp_err_t HTTPAudioServer::start(uint16_t port) {
    (void)port;
    if (running) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Networking skeleton — no transport active yet");
    ESP_LOGI(TAG, "UDP multicast distribution will be implemented here");

    running = true;
    return ESP_OK;
}

void HTTPAudioServer::stop() {
    if (!running) {
        return;
    }
    running = false;
    ESP_LOGI(TAG, "Stopped");
}

bool HTTPAudioServer::isRunning() {
    return running;
}
