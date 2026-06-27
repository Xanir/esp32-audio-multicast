# Project File Index

Local mini-RAG: maps every non-ignored project file to its contents so the agent
can quickly find relevant information without re-reading everything.

> **Legend**: `H` = Header, `I` = Implementation, `C` = Config, `T` = Test/Stub, `D` = Doc

| File | Kind | Description | Load when |
|------|------|-------------|-----------|
| [`AGENTS.md`](../AGENTS.md) | D | **Root-level project guide** — dual-core architecture overview, USB-to-WiFi audio bridge design, audio format table (48 kHz / 16-bit / stereo), project directory structure, USB descriptor auto-generation via `usb_device_uac`, audio config sync points (sdkconfig + audio_config.h), AudioBuffer/PSRAM data flow, `uac_device_init()` callback API, GPIO 18 mode detection (Audio vs Provisioning), WiFi AP config, buffer sizing rationale, EP size formula, known issues and TODOs. | Understanding the project at a high level; onboarding; modifying audio format |
| [`CMakeLists.txt`](../CMakeLists.txt) | C | **Top-level ESP-IDF CMake project** — 3 lines: sets minimum CMake 3.16, includes `project.cmake` from IDF, project name `esp32-audio-multicast`. | Building the project; understanding the ESP-IDF project entry point |
| [`LICENSE`](../LICENSE) | D | GNU General Public License v3.0. | Legal/compliance checks |
| [`README_DEBUG.md`](../README_DEBUG.md) | D | **Troubleshooting guide** — WiFi credential setup via compile-time defines (`SET_WIFI_CREDENTIALS`), LED on GPIO 21 (active low), Serial Monitor caveats (USB CDC conflicts), external USB-UART adapter usage, 30-second connection timeout behavior. | Debugging WiFi connection failures; understanding boot behavior and LED indicator |
| [`sdkconfig.defaults`](../sdkconfig.defaults) | C | **ESP-IDF sdkconfig defaults** — enables `usb_device_uac` settings (`CONFIG_UAC_SAMPLE_RATE=48000`, `CONFIG_UAC_SPEAKER_CHANNEL_NUM=2`, `CONFIG_UAC_MIC_CHANNEL_NUM=0`, `CONFIG_UAC_BIT_RESOLUTION_16=y`, custom VID/PID/strings), disables USB Serial/JTAG and CDC, routes console to UART, disables Bluetooth/IPv6, increases LWIP buffers for HTTP streaming (TCP snd/wnd = 8192), WiFi SoftAP support with dynamic RX/TX buffers = 32, FreeRTOS 100 Hz tick, debug logging and compiler flags. | Reproducing the build configuration; understanding which ESP-IDF features are stripped to save flash; checking LWIP and WiFi buffer sizing |
| [`sdkconfig.seeed_xiao_esp32s3`](../sdkconfig.seeed_xiao_esp32s3) | C | **Auto-generated full sdkconfig** — ~700+ lines of resolved config from defaults + board + component Kconfig. Contains all SOC feature flags, peripheral drivers, clock tree, PSRAM config, and flash layout. | Debugging build failures related to specific Kconfig symbols; verifying that a setting actually took effect; checking ESP-IDF version-specific details |
| [`.gitignore`](../.gitignore) | C | Git ignore rules — excludes `.vscode/`, `build/`, `managed_components/`, `sdkconfig`, `sdkconfig.old`, `sdkconfig.*.old`, `dependencies.lock`, `creds/`, IDE files, Python artifacts, compiled objects (`.o .obj .elf .bin .map`), logs, `.env`, `*.local`. | Understanding which files are excluded from version control |
| [`.aiexclude`](../.aiexclude) | C | AI agent ignore rules — excludes debug/release build dirs, IDE folders, `node_modules/`, `build/`, `dist/`, `vendor/`, secrets files (`.env`, `*.key`, `*.pem`, `*.p12`, `*.cer`, `client_secret*`), IDE metadata. | Understanding which files the coding agent should skip |
| [`.zed/tasks.json`](../.zed/tasks.json) | C | **Zed editor task definitions** — tasks: Build (Docker `idf.py build`), Flash (native Windows `idf.py flash`), Flash (Docker), Test USB Descriptors (clang), Test USB Descriptors (gcc). | Running builds/tests from within Zed |

## `main/` — Application Source

| File | Kind | Description | Load when |
|------|------|-------------|-----------|
| [`main/CMakeLists.txt`](../main/CMakeLists.txt) | C | **Component CMake registration** — globs `src/*.cpp`, includes `include/` and build dir, depends on `soc nvs_flash esp_phy esp_wifi esp_event esp_netif`. **No TinyUSB plumbing** — `usb_device_uac` handles everything internally. | Adding new source files; changing component dependencies |
| [`main/idf_component.yml`](../main/idf_component.yml) | C | **Managed component dependency** — requires `espressif/usb_device_uac: "^1.3.0"`. This component pulls in `espressif/tinyusb` as its own dependency. | Understanding the USB Audio component version; dependency resolution |
| [`main/src/idf_component.yml`](../main/src/idf_component.yml) | C | **Duplicate dependency file** — requires `espressif/cjson: "*"` and `espressif/usb_device_uac: "^1.3.0"`. Sits in `src/` where CMake globs find `.cpp` only, so this file has no effect on builds but may confuse the component manager. | Understanding dependency history; cleaning up stale files |

### `main/include/` — Headers

| File | Kind | Description | Load when |
|------|------|-------------|-----------|
| [`main/include/audio_buffer.h`](../main/include/audio_buffer.h) | H | **Ring buffer class** — `AudioBuffer` with `write()`, `read()`, `peek()`, `getAvailable()`, `getFreeSpace()`, `clear()`. Uses FreeRTOS mutex. PSRAM-allocated via `heap_caps_malloc(MALLOC_CAP_DMA)`. | Understanding the shared memory API between USB and HTTP tasks; modifying buffer operations |
| [`main/include/audio_config.h`](../main/include/audio_config.h) | H | **Application-level audio constants** — `AUDIO_SAMPLE_RATE = 48000`, `AUDIO_CHANNELS = 2`, `AUDIO_BIT_DEPTH = 16`. Must match Kconfig values in `sdkconfig.defaults`. | Changing audio format in the application layer; referenced by HTTP server status endpoint and client JS |
| [`main/include/http_audio_server.h`](../main/include/http_audio_server.h) | H | **HTTP audio server class** — `HTTPAudioServer` wrapping `esp_http_server`. Methods: `start(port)`, `stop()`, `isRunning()`. Accepts an `AudioBuffer*` for streaming. | Understanding the HTTP server interface; adding new HTTP endpoints |
| [`main/include/log_buffer.h`](../main/include/log_buffer.h) | H | **In-memory log ring buffer** — C API: `log_buffer_init()`, `log_buffer_get()`, `log_buffer_size()`, `log_buffer_clear()`. Redirects `ESP_LOG` via `esp_log_set_vprintf()`. | Debugging via in-memory log capture; adding log retrieval to HTTP status endpoint |
| [`main/include/my_tusb_audio.h`](../main/include/my_tusb_audio.h) | H | **USB Audio device class** — `USBAudio` with `init()` and `deinit()`. Accepts an `AudioBuffer*`. Wraps `uac_device_init()` internally. | Understanding the USB initialization interface |
| [`main/include/wifi_helper.h`](../main/include/wifi_helper.h) | H | **WiFi helper class** — default credentials (`ESP32-Audio` / `audio123`). Methods: `startAP()`, `startSTA()`, `stop()`, `isConnected()`, `getIPAddress()`. | Modifying WiFi SSID/password; understanding WiFi API |

### `main/src/` — Implementation

| File | Kind | Description | Load when |
|------|------|-------------|-----------|
| [`main/src/main.cpp`](../main/src/main.cpp) | I | **Entry point (`app_main`)** — creates 64 KB AudioBuffer, initializes USB Audio via `USBAudio::init()` (which calls `uac_device_init()`), starts WiFi AP (SSID: `ESP32-Audio`), starts HTTP server on port 80, creates status monitoring task (logs buffer fill every 5 s). | Understanding the boot sequence and initialization order |
| [`main/src/my_tusb_audio.cpp`](../main/src/my_tusb_audio.cpp) | I | **USB audio implementation** — wraps `uac_device_init()` with `uac_device_config_t`. Registers `output_cb` (writes audio data to ring buffer), `set_mute_cb`, `set_volume_cb`. Configures diagnostic LED on GPIO 21. The component handles all TinyUSB/PHY/task/descriptor boilerplate internally. | Debugging USB enumeration; modifying audio callbacks; understanding the new simplified USB init flow |
| [`main/src/usb_descriptors.c.bak`](../main/src/usb_descriptors.c.bak) | I | ⚠️ **ARCHIVED** — hand-crafted USB descriptors (pre-usb_device_uac). No longer compiled. Kept for historical reference. | Understanding the old descriptor format; migration reference |
| [`main/src/audio_buffer.cpp`](../main/src/audio_buffer.cpp) | I | **Ring buffer implementation** — PSRAM allocation via `heap_caps_malloc(MALLOC_CAP_DMA)`, FreeRTOS mutex protection, byte-by-byte copy loop (optimization opportunity for `memcpy`), overflow detection with warning log. | Understanding ring buffer thread safety; optimizing buffer performance |
| [`main/src/http_audio_server.cpp`](../main/src/http_audio_server.cpp) | I | **HTTP server implementation** — 3 endpoints: `/` (HTML5 Web Audio API player with Play/Stop, 48 kHz `AudioContext`, `Int16Array` frame decomposition), `/stream` (chunked PCM raw audio, 4 KB chunks, waits for buffer threshold), `/status` (JSON: sample rate, channels, bit depth, buffer fill). Max 8 URI handlers, 8 KB task stack. | Changing the web client player; modifying streaming behavior; adding new endpoints |
| [`main/src/wifi_helper.cpp`](../main/src/wifi_helper.cpp) | I | **WiFi implementation** — NVS init with erase-on-version-mismatch, `esp_netif_init()`, event loop, AP mode (channel 1, WPA2-PSK, max 4 stations) or STA mode with auto-reconnect, event handlers for station join/leave, IP acquisition. | Modifying WiFi behavior; debugging AP/STA connection issues |
| [`main/src/log_buffer.cpp`](../main/src/log_buffer.cpp) | I | **Log capture implementation** — chainable `esp_log_set_vprintf()` redirect to ring buffer (up to 256-byte lines), mutex-protected, wraps at capacity, null-terminated output. | Debugging without serial console; adding log export to HTTP endpoint |

## `test/` — Desktop Descriptor Tests

| File | Kind | Description | Load when |
|------|------|-------------|-----------|
| [`test/test_descriptors/test_main.c`](../test/test_descriptors/test_main.c) | T | ⚠️ **NEEDS UPDATE** — standalone USB descriptor validator for the old hand-crafted descriptor system. Descriptors are now auto-generated by `usb_device_uac`. | Historical reference; updating for auto-generated descriptor validation |
| [`test/test_descriptors/tinyusb.h`](../test/test_descriptors/tinyusb.h) | T | **Empty stub header** — allows `#include "tinyusb.h"` in test build (the real header is ESP-IDF-only). | Compiling the test runner |
| [`test/test_descriptors/tusb.h`](../test/test_descriptors/tusb.h) | T | **Empty stub header** — allows `#include "tusb.h"` in test build. | Compiling the test runner |
| [`test/test_descriptors/README.md`](../test/test_descriptors/README.md) | D | **Test documentation** — describes the USB descriptor test runner, prerequisites (clang/gcc), how to run, what it tests. | Learning how to run the descriptor tests |
| [`test/test_descriptors/class/audio/audio.h`](../test/test_descriptors/class/audio/audio.h) | T | **Empty stub header** — placeholder for TinyUSB audio class types in test build. | Compiling the test runner |
| [`test/test_descriptors/class/cdc/cdc.h`](../test/test_descriptors/class/cdc/cdc.h) | T | **Empty stub header** — placeholder for TinyUSB CDC class types in test build. | Compiling the test runner |

## `.ai/` — AI Context Files (this directory)

| File | Kind | Description | Load when |
|------|------|-------------|-----------|
| [`.ai/index.md`](index.md) | D | **AI context index** — maps all `.ai/` documentation files to their topics with current/archival status. | Finding the right AI context file for a given problem |
| [`.ai/esp-tinyusb-component.md`](esp-tinyusb-component.md) | D | ⛔ **ARCHIVAL** — ESP-IDF TinyUSB component architecture reference. No longer applicable (project uses `usb_device_uac`). | Historical reference only |
| [`.ai/usb_device_uac-api.md`](usb_device_uac-api.md) | D | **Current** — `usb_device_uac` v1.3.1 API: callback types, Kconfig mapping, init flow, task configuration. | Understanding the USB Audio device driver API |
| [`.ai/tinyusb-audio-callbacks.md`](tinyusb-audio-callbacks.md) | D | ⚠️ **ARCHIVAL** — raw TinyUSB audio callback reference (pre-usb_device_uac). Callbacks now abstracted by `uac_device_config_t`. | Historical reference |
| [`.ai/tinyusb-config-system.md`](tinyusb-config-system.md) | D | ⚠️ **ARCHIVAL** — three-layer TinyUSB config priority (build flags → tusb_config.h → sdkconfig). Config now via `CONFIG_UAC_*` Kconfig only. | Historical reference |
| [`.ai/windows-usb-enumeration.md`](windows-usb-enumeration.md) | D | **Current** — Windows UAC 1.0 enumeration sequence, six Code 10 failure patterns with Wireshark signatures, ROM bootloader handoff. | Debugging Windows Code 10 errors; analyzing USB captures |
| [`.ai/test_updates.md`](test_updates.md) | D | Gap analysis of desktop descriptor tests: 29 missing validations. **Needs update** for auto-generated descriptors. | Adding new test validations |
| [`.ai/project-index.md`](project-index.md) | D | **This file** — comprehensive project file index covering all non-ignored files. | Navigating the project; finding the right file for a task |
