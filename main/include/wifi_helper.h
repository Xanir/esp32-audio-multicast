#ifndef WIFI_HELPER_H
#define WIFI_HELPER_H

#include "esp_err.h"
#include <string>

// WiFi credentials - modify these for your network
#define WIFI_SSID "ESP32-Audio"
#define WIFI_PASS "audio123"

class WiFiHelper {
private:
    bool initialized;
    bool connected;
    std::string ip_address;

public:
    WiFiHelper();
    ~WiFiHelper();

    // Start WiFi in AP mode
    esp_err_t startAP(const char* ssid = WIFI_SSID, const char* password = WIFI_PASS);

    // Start WiFi in Station mode
    esp_err_t startSTA(const char* ssid, const char* password);

    void stop();
    bool isConnected();
    std::string getIPAddress();
};

#endif
