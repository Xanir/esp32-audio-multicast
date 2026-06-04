# Troubleshooting Guide

## 1. WiFi Connection & Credentials
The most likely reason for the device hanging (and the URL not working) is incorrect or missing WiFi credentials. 
The device was stuck waiting for a connection indefinitely.

I have modified `main/src/main.cpp` to include a configuration section at the top:

```cpp
// #define SET_WIFI_CREDENTIALS
// #define NEW_WIFI_SSID "YourWiFiSSID"
// #define NEW_WIFI_PASS "YourWiFiPassword"
```

**Steps to Fix:**
1. Open `main/src/main.cpp`.
2. Uncomment the 3 lines above.
3. Replace `"YourWiFiSSID"` and `"YourWiFiPassword"` with your actual WiFi details.
4. **Build and Upload** the code to your ESP32.
5. Watch the Serial Monitor (see below).
6. Once connected, you can comment those lines out again and re-upload if you wish (the credentials are saved in NVS memory).

## 2. LED Indicator
**Correction:** The **Seeed XIAO ESP32S3** board **DOES** have a built-in user LED on **GPIO 21**.

* The code defines `ERROR_LED_GPIO 21`.
* This LED is **Active Low** (0 = ON, 1 = OFF).
* I have updated the code to turn this LED **ON** immediately at startup so you can verify power/boot.
* It will then blink while connecting to WiFi.


**Solution:** Rely on the Serial Monitor logs.

## 3. Serial Monitor & Logs
Since the LED might not be visible, you must check the logs to see what is happening.
However, because this project acts as a USB Audio device, the standard USB Serial Console might be disabled or conflicting.
If you do not see logs:
1. Try using an external USB-UART adapter connected to pins D6 (TX) and D7 (RX).
2. Or blindly trust the WiFi credential fix above.
3. If it connects, the mDNS URL `http://esp32-audio-multicast.local/` should start working.

## 4. Modified Behavior
I have updated `main.cpp` to:
* **Blink** the LED (GPIO 21) while connecting to WiFi (if you attach one).
* **Timeout** after 30 seconds if connection fails, instead of hanging forever.
* Log "WiFi connection timed out!" if it fails.
