#include "http_audio_server.h"
#include "esp_log.h"
#include "audio_config.h"
#include "usb_audio.h"
#include <string.h>

static const char* TAG = "HTTPAudioServer";

// Global reference for handlers
static AudioBuffer* g_server_buffer = nullptr;

// HTML page for the audio player
static const char* index_html = R"html(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32 Audio Stream</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { font-family: Arial; text-align: center; padding: 20px; background: #f0f0f0; }
        .container { max-width: 600px; margin: 0 auto; background: white; padding: 30px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }
        h1 { color: #333; }
        button { padding: 15px 30px; font-size: 16px; margin: 10px; cursor: pointer; border: none; border-radius: 5px; background: #4CAF50; color: white; }
        button:hover { background: #45a049; }
        button:disabled { background: #ccc; cursor: not-allowed; }
        #status { margin: 20px 0; padding: 10px; border-radius: 5px; }
        .playing { background: #4CAF50; color: white; }
        .stopped { background: #f44336; color: white; }
        .buffering { background: #ff9800; color: white; }
    </style>
</head>
<body>
    <div class="container">
        <h1>ESP32 Audio Stream</h1>
        <div id="status" class="stopped">Stopped</div>
        <button id="playBtn" onclick="startAudio()">Play Audio</button>
        <button id="stopBtn" onclick="stopAudio()" disabled>Stop Audio</button>
    </div>
    <script>
        let audioContext;
        let sourceNode;
        let isPlaying = false;

        async function startAudio() {
            try {
                audioContext = new (window.AudioContext || window.webkitAudioContext)({
                    sampleRate: 48000
                });

                const response = await fetch('/stream');
                const reader = response.body.getReader();

                document.getElementById('status').className = 'buffering';
                document.getElementById('status').textContent = 'Buffering...';
                document.getElementById('playBtn').disabled = true;
                document.getElementById('stopBtn').disabled = false;
                isPlaying = true;

                // Process audio stream
                let buffer = new Uint8Array(0);

                while (isPlaying) {
                    const {value, done} = await reader.read();
                    if (done) break;

                    // Append new data
                    const newBuffer = new Uint8Array(buffer.length + value.length);
                    newBuffer.set(buffer);
                    newBuffer.set(value, buffer.length);
                    buffer = newBuffer;

                    // Process complete frames (4 bytes per frame: 2 channels * 2 bytes)
                    const frameSize = 4;
                    const frameCount = Math.floor(buffer.length / frameSize);

                    if (frameCount > 0) {
                        const audioData = new Int16Array(frameCount * 2);
                        for (let i = 0; i < frameCount * 2; i++) {
                            audioData[i] = (buffer[i*2+1] << 8) | buffer[i*2];
                        }

                        // Create audio buffer
                        const audioBuffer = audioContext.createBuffer(2, frameCount, 48000);
                        const leftChannel = audioBuffer.getChannelData(0);
                        const rightChannel = audioBuffer.getChannelData(1);

                        for (let i = 0; i < frameCount; i++) {
                            leftChannel[i] = audioData[i * 2] / 32768.0;
                            rightChannel[i] = audioData[i * 2 + 1] / 32768.0;
                        }

                        // Play audio
                        sourceNode = audioContext.createBufferSource();
                        sourceNode.buffer = audioBuffer;
                        sourceNode.connect(audioContext.destination);
                        sourceNode.start();

                        document.getElementById('status').className = 'playing';
                        document.getElementById('status').textContent = 'Playing';

                        // Keep remaining bytes
                        buffer = buffer.slice(frameCount * frameSize);
                    }
                }
            } catch (error) {
                console.error('Audio error:', error);
                document.getElementById('status').className = 'stopped';
                document.getElementById('status').textContent = 'Error: ' + error.message;
                stopAudio();
            }
        }

        function stopAudio() {
            isPlaying = false;
            if (sourceNode) {
                sourceNode.stop();
            }
            if (audioContext) {
                audioContext.close();
            }
            document.getElementById('status').className = 'stopped';
            document.getElementById('status').textContent = 'Stopped';
            document.getElementById('playBtn').disabled = false;
            document.getElementById('stopBtn').disabled = true;
        }
    </script>
</body>
</html>
)html";

// Handler for root path
static esp_err_t index_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, index_html, strlen(index_html));
    return ESP_OK;
}

// Handler for audio stream
static esp_err_t stream_handler(httpd_req_t *req) {
    ESP_LOGI(TAG, "Client connected for streaming");

    // Set headers for streaming
    httpd_resp_set_type(req, "audio/wav");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "Connection", "keep-alive");

    uint8_t chunk[4096];
    size_t bytes_read;

    // Stream audio data
    while (true) {
        if (!g_server_buffer) {
            break;
        }

        // Wait for data if buffer is empty
        while (g_server_buffer->getAvailable() < sizeof(chunk)) {
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        bytes_read = g_server_buffer->read(chunk, sizeof(chunk));

        if (bytes_read > 0) {
            if (httpd_resp_send_chunk(req, (const char*)chunk, bytes_read) != ESP_OK) {
                ESP_LOGI(TAG, "Client disconnected");
                break;
            }
        }
    }

    // End chunked response
    httpd_resp_send_chunk(req, NULL, 0);
    ESP_LOGI(TAG, "Streaming ended");

    return ESP_OK;
}

// Handler for status/info
static esp_err_t status_handler(httpd_req_t *req) {
    char response[256];
    size_t available = g_server_buffer ? g_server_buffer->getAvailable() : 0;

    snprintf(response, sizeof(response),
             "{\"sampleRate\":%d,\"channels\":%d,\"bitDepth\":%d,\"bufferFill\":%zu}",
             AUDIO_SAMPLE_RATE, AUDIO_CHANNELS, AUDIO_BIT_DEPTH, available);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, response, strlen(response));
    return ESP_OK;
}

HTTPAudioServer::HTTPAudioServer(AudioBuffer* audio_buffer) {
    buffer = audio_buffer;
    g_server_buffer = audio_buffer;
    server = NULL;
    running = false;
}

HTTPAudioServer::~HTTPAudioServer() {
    stop();
}

esp_err_t HTTPAudioServer::start(uint16_t port) {
    if (running) {
        return ESP_OK;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = port;
    config.max_uri_handlers = 8;
    config.stack_size = 8192;

    ESP_LOGI(TAG, "Starting HTTP server on port %d", port);

    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start HTTP server");
        return ESP_FAIL;
    }

    // Register URI handlers
    httpd_uri_t index_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = index_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &index_uri);

    httpd_uri_t stream_uri = {
        .uri = "/stream",
        .method = HTTP_GET,
        .handler = stream_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &stream_uri);

    httpd_uri_t status_uri = {
        .uri = "/status",
        .method = HTTP_GET,
        .handler = status_handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &status_uri);

    running = true;
    ESP_LOGI(TAG, "HTTP Audio Server started successfully");

    return ESP_OK;
}

void HTTPAudioServer::stop() {
    if (!running || !server) {
        return;
    }

    httpd_stop(server);
    server = NULL;
    g_server_buffer = nullptr;
    running = false;
    ESP_LOGI(TAG, "HTTP Audio Server stopped");
}

bool HTTPAudioServer::isRunning() {
    return running;
}
