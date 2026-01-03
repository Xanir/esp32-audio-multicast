#ifndef AUDIO_BUFFER_H
#define AUDIO_BUFFER_H

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <stdint.h>
#include <stddef.h>

class AudioBuffer {
private:
    uint8_t* buffer;
    size_t buffer_size;
    size_t write_pos;
    size_t read_pos;
    size_t available;
    SemaphoreHandle_t mutex;

public:
    AudioBuffer(size_t size);
    ~AudioBuffer();

    // Write data to buffer, returns bytes written
    size_t write(const uint8_t* data, size_t len);

    // Read data from buffer, returns bytes read
    size_t read(uint8_t* data, size_t len);

    // Peek data without removing it
    size_t peek(uint8_t* data, size_t len);

    // Get available bytes to read
    size_t getAvailable();

    // Get free space
    size_t getFreeSpace();

    // Clear buffer
    void clear();
};

#endif
