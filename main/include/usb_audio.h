#pragma once

#include "esp_err.h"
#include "audio_buffer.h"

class USBAudio {
public:
    USBAudio(AudioBuffer* audio_buffer);
    ~USBAudio();

    esp_err_t init();
    esp_err_t deinit();

private:
    AudioBuffer* buffer;
    bool initialized;
};
