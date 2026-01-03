#include "audio_buffer.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include <string.h>

static const char* TAG = "AudioBuffer";

AudioBuffer::AudioBuffer(size_t size) {
    buffer_size = size;
    buffer = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
    if (!buffer) {
        ESP_LOGE(TAG, "Failed to allocate buffer of size %zu", size);
        buffer_size = 0;
    }
    write_pos = 0;
    read_pos = 0;
    available = 0;
    mutex = xSemaphoreCreateMutex();
    ESP_LOGI(TAG, "Created audio buffer of %zu bytes", size);
}

AudioBuffer::~AudioBuffer() {
    if (buffer) {
        heap_caps_free(buffer);
    }
    if (mutex) {
        vSemaphoreDelete(mutex);
    }
}

size_t AudioBuffer::write(const uint8_t* data, size_t len) {
    if (!buffer || !data) return 0;

    xSemaphoreTake(mutex, portMAX_DELAY);

    size_t free_space = buffer_size - available;
    size_t to_write = (len > free_space) ? free_space : len;

    for (size_t i = 0; i < to_write; i++) {
        buffer[write_pos] = data[i];
        write_pos = (write_pos + 1) % buffer_size;
    }

    available += to_write;

    xSemaphoreGive(mutex);

    if (to_write < len) {
        ESP_LOGW(TAG, "Buffer overflow, dropped %zu bytes", len - to_write);
    }

    return to_write;
}

size_t AudioBuffer::read(uint8_t* data, size_t len) {
    if (!buffer || !data) return 0;

    xSemaphoreTake(mutex, portMAX_DELAY);

    size_t to_read = (len > available) ? available : len;

    for (size_t i = 0; i < to_read; i++) {
        data[i] = buffer[read_pos];
        read_pos = (read_pos + 1) % buffer_size;
    }

    available -= to_read;

    xSemaphoreGive(mutex);

    return to_read;
}

size_t AudioBuffer::peek(uint8_t* data, size_t len) {
    if (!buffer || !data) return 0;

    xSemaphoreTake(mutex, portMAX_DELAY);

    size_t to_read = (len > available) ? available : len;
    size_t temp_pos = read_pos;

    for (size_t i = 0; i < to_read; i++) {
        data[i] = buffer[temp_pos];
        temp_pos = (temp_pos + 1) % buffer_size;
    }

    xSemaphoreGive(mutex);

    return to_read;
}

size_t AudioBuffer::getAvailable() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    size_t avail = available;
    xSemaphoreGive(mutex);
    return avail;
}

size_t AudioBuffer::getFreeSpace() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    size_t free_space = buffer_size - available;
    xSemaphoreGive(mutex);
    return free_space;
}

void AudioBuffer::clear() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    write_pos = read_pos = available = 0;
    xSemaphoreGive(mutex);
    ESP_LOGI(TAG, "Buffer cleared");
}
