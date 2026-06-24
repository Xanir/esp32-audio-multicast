#ifndef HTTP_AUDIO_SERVER_H
#define HTTP_AUDIO_SERVER_H

#include "audio_buffer.h"
#include "esp_err.h"

class HTTPAudioServer {
public:
    HTTPAudioServer(AudioBuffer* audio_buffer);
    ~HTTPAudioServer();

    esp_err_t start(uint16_t port = 0);
    void stop();
    bool isRunning();

private:
    AudioBuffer* buffer;
    bool running;
};

#endif
