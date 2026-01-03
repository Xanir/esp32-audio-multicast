#ifndef HTTP_AUDIO_SERVER_H
#define HTTP_AUDIO_SERVER_H

#include "audio_buffer.h"
#include "esp_err.h"
#include "esp_http_server.h"

class HTTPAudioServer {
private:
    AudioBuffer* buffer;
    httpd_handle_t server;
    bool running;

public:
    HTTPAudioServer(AudioBuffer* audio_buffer);
    ~HTTPAudioServer();

    esp_err_t start(uint16_t port = 80);
    void stop();
    bool isRunning();
};

#endif
