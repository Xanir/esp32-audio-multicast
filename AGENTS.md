# AGENTS.md — ESP32 Audio Multicast

## Project Overview

USB-to-WiFi audio bridge for the **Seeed Studio XIAO ESP32S3** (dual 240 MHz
RISC‑V cores, 8 MB flash, onboard PSRAM). A host PC streams audio over USB; the
ESP32S3 captures it and redistributes it to multiple WiFi clients via HTTP
chunked streaming.

### Target Audio Format

| Parameter      | Value       |
|----------------|-------------|
| Sample Rate    | 48 000 Hz   |
| Bit Depth      | 16-bit      |
| Channels       | 2 (stereo)  |
| USB Class      | UAC 1.0     |
| USB Direction  | OUT (host→device) |

**Data rate**: `48000 × 2 ch × 2 bytes = 192 000 bytes/s` ≈ **1.53 Mbps**

---

## Architecture (Dual-Core Design)

```
┌──────────────────────────────────────────────────────┐
│  Host PC (USB Host)                                   │
│  Plays audio → USB Audio Class 1.0 OUT endpoint       │
└─────────────────┬────────────────────────────────────┘
                  │  USB FS (12 Mbps)
                  │  Isochronous OUT EP (192 bytes/1ms frame)
                  ▼
┌──────────────────────────────────────────────────────┐
│  ESP32S3 Core 1 — USB Ingest                          │
│  ┌────────────────────────────────────────────────┐   │
│  │ tud_audio_rx_done_pre_read_cb()                 │   │
│  │   → tud_audio_read() into temp buffer           │   │
│  │   → AudioBuffer::write()                        │   │
│  └────────────────────────────────────────────────┘   │
│  TinyUSB task (priority 5, 4096 stack)                │
└─────────────────┬────────────────────────────────────┘
                  │  Shared PSRAM Ring Buffer
                  │  AudioBuffer (64 KB, mutex-protected)
                  ▼
┌──────────────────────────────────────────────────────┐
│  ESP32S3 Core 2 — WiFi Distribution                   │
│  ┌────────────────────────────────────────────────┐   │
│  │ HTTPAudioServer (esp_http_server)               │   │
│  │   /stream → chunked transfer (audio/wav)        │   │
│  │   /       → Web Audio API player                │   │
│  │   /status → JSON buffer fill                    │   │
│  └────────────────────────────────────────────────┘   │
│  WiFi AP mode: SSID "ESP32-Audio", up to 4 STA        │
└─────────────────┬────────────────────────────────────┘
                  │  HTTP chunked streaming
                  ▼
┌──────────────────────────────────────────────────────┐
│  Up to 5 WiFi clients (browser-based Web Audio API)   │
└──────────────────────────────────────────────────────┘
```

**Note**: Core affinity is not yet explicitly pinned; the architecture
description above represents the *intended* dual-core split. Currently
everything runs on the default core. Explicit task-to-core pinning is a
planned optimization.

---

## Project Structure

```
esp32-audio-multicast/
├── main/
│   ├── CMakeLists.txt              # Component registration
│   ├── idf_component.yml           # ESP-IDF component metadata
│   ├── include/
│   │   ├── audio_buffer.h          # Thread-safe PSRAM ring buffer (class)
│   │   ├── audio_config.h          # AUDIO_SAMPLE_RATE/CHANNELS/BIT_DEPTH macros
│   │   ├── http_audio_server.h     # HTTP server with /stream endpoint
│   │   ├── log_buffer.h            # In-memory log capture ring buffer
│   │   ├── tusb_config.h           # TinyUSB class driver configuration
│   │   ├── usb_audio.h             # USB Audio device init/deinit
│   │   └── wifi_helper.h           # WiFi AP/STA helper
│   └── src/
│       ├── audio_buffer.cpp        # Ring buffer: heap_caps_malloc (DMA-capable)
│       ├── http_audio_server.cpp   # HTTP handlers + inline HTML5 player
│       ├── log_buffer.cpp          # esp_log_set_vprintf redirect
│       ├── main.cpp                # app_main: init USB→WiFi→HTTP pipeline
│       ├── usb_audio.cpp           # TinyUSB driver install + audio callbacks
│       ├── usb_descriptors.c       # USB descriptors (Audio + CDC provisioning)
│       ├── wifi_helper.cpp         # NVS init, netif, WiFi AP/STA
│       └── boards/
│           └── seeed-xiao-esp32-s3.json  # Board pinout/upload config
├── test/
│   ├── test_usb_descriptors.c      # Off-target descriptor validation (clang/gcc)
│   ├── tinyusb.h / tusb.h          # Stub headers for host-side test
│   └── README.md                   # How to run the descriptor tests
├── platformio.ini                  # PlatformIO build config + TinyUSB -D flags
├── sdkconfig.defaults              # ESP-IDF sdkconfig overrides
├── sdkconfig.seeed_xiao_esp32s3    # Generated sdkconfig for the target
├── CMakeLists.txt                  # Top-level ESP-IDF CMake
├── LICENSE
└── README_DEBUG.md                 # Troubleshooting (WiFi, LED, Serial)
```

---

## USB Descriptors (Dual-Mode)

The device presents **two USB personalities** selected at boot by GPIO 18:

| GPIO 18 | Mode              | Descriptors Used                   |
|---------|-------------------|------------------------------------|
| HIGH    | **Audio Mode**    | `desc_device_audio`, UAC 1.0 config|
| LOW     | Provisioning Mode | `desc_device_provisioning`, CDC    |

### Audio Mode Descriptor Layout

```
Device Descriptor
  bcdUSB:             0x0110 (USB 1.1)
  idVendor/idProduct: 0x303A / 0x4002 (Espressif)
  bMaxPacketSize0:    64

Configuration Descriptor (total = TUD_CONFIG_DESC_LEN + IAD + AC + AS)
  ├── Config (9 bytes)
  ├── IAD (8 bytes):            Audio, 2 interfaces
  ├── AudioControl IF (std):    ITF 0, alt 0, ep 0
  ├── AC Header (CS, 9 bytes):  UAC 1.0, wTotalLength=39
  ├── Input Terminal (CS, 12 bytes):  USB Streaming, 2 channels
  ├── Output Terminal (CS, 9 bytes):  Generic Speaker
  ├── AudioStreaming IF Alt 0 (std):  ITF 1, alt 0, ep 0  (zero bandwidth)
  ├── AudioStreaming IF Alt 1 (std):  ITF 1, alt 1, ep 1  (operational)
  ├── AS General (CS, 7 bytes):       Adaptive source, PCM
  ├── Type I Format (CS, 11 bytes):   PCM, 2 ch, 16-bit, 48000 Hz
  ├── Endpoint OUT (9 bytes):         EP 1 OUT, Isochronous, Adaptive, 192 bytes
  └── CS EP (7 bytes):                Audio EP general
```

**Key descriptor details** (`usb_descriptors.c`):

| Field                        | Value                     |
|------------------------------|---------------------------|
| `N_BYTES_PER_SAMPLE`         | `2` (16-bit)              |
| `N_BITS_PER_SAMPLE`          | `16`                      |
| `SAMPLE_RATE`                | `48000`                   |
| `CFG_TUD_AUDIO_EP_SZ_OUT`    | `192` (48k × 2ch × 2B × 1ms frame) |
| Endpoint type                | Isochronous OUT, Adaptive (no feedback EP needed) |
| EP address                   | `0x01`                    |
| `CONFIG_AUDIO_TOTAL_LEN`     | `TUD_CONFIG_DESC_LEN + 63 + 43` = 115 bytes |

A compile-time `_Static_assert` validates `sizeof(desc_configuration_audio) ==
CONFIG_AUDIO_TOTAL_LEN`.

---

## Audio Configuration: Where Each Setting Is Defined

There are **three places** where audio parameters are defined — it's important
to know which one actually takes effect:

### 1. `platformio.ini` build_flags (COMMAND-LINE — highest priority)
```ini
-DCFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX=2
-DCFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX=2
-DCFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX=2
-DCFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX=16
-DCFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX=2
-DCFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX=16
-DCFG_TUD_AUDIO_EP_SZ_OUT=192
-DCFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX=192
-DCFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ=384
-DCFG_TUD_AUDIO_FUNC_1_DESC_LEN=108
-DCFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ=64
-DCFG_TUD_AUDIO_ENABLE_EP_OUT=1
```
**These `-D` flags always win.** They are processed before any header file.

### 2. `tusb_config.h` (HEADER — fallback defaults)
Contains `#ifndef` guards so it only supplies values when not already defined
by the `-D` build flags in `platformio.ini`. When changing audio format, update
both files to keep them in sync.

### 3. `usb_descriptors.c` (RUNTIME — descriptor bytes on the wire)
```c
#define N_BYTES_PER_SAMPLE 2
#define N_BITS_PER_SAMPLE 16
#define SAMPLE_RATE 48000
```
These define the *actual descriptor bytes* sent to the USB host. They must
match the TinyUSB configuration or the host OS will reject or misconfigure
the device.

### 4. `audio_config.h` (APPLICATION — used by HTTP server)
```c
#define AUDIO_SAMPLE_RATE 48000
#define AUDIO_CHANNELS 2
#define AUDIO_BIT_DEPTH 16
```
Used by the HTTP status endpoint (`/status`) and by client-side JavaScript
(`AudioContext.sampleRate = 48000`, `Int16Array`, frame size = 4 bytes).

---

## Key Data Structures & Flow

### AudioBuffer (PSRAM Ring Buffer)

```cpp
class AudioBuffer {
    uint8_t* buffer;        // heap_caps_malloc(…, MALLOC_CAP_DMA | MALLOC_CAP_8BIT)
    size_t   buffer_size;   // 64 KB default (~340 ms at 192 KB/s)
    size_t   write_pos;     // Core 1 writes here
    size_t   read_pos;      // Core 2 reads here
    size_t   available;     // Bytes available to read
    SemaphoreHandle_t mutex; // FreeRTOS mutex (taken for every op)
};
```

- Allocated with `MALLOC_CAP_DMA` so it lives in **PSRAM** (8 MB on Xiao S3).
- Current implementation copies byte-by-byte in a loop — a future optimization
  would use `memcpy` with wrap-around handling.
- Overflow: if ring buffer is full, new data is dropped (logged as warning).

### USB → Buffer → HTTP Data Flow

```
Host USB OUT EP (192 B/ms frame)
    │
    ▼
tud_audio_rx_done_pre_read_cb()          [TinyUSB ISR context]
    │  n_bytes_received (typ. 192)
    ▼
tud_audio_read(temp_buffer, n_bytes)      [copies from TinyUSB FIFO]
    │
    ▼
AudioBuffer::write(temp_buffer, n_bytes)  [into PSRAM ring buffer]
    ║
    ║  (shared mutex-protected buffer)
    ║
    ▼
HTTP /stream handler                      [esp_http_server task]
    │  waits for getAvailable() >= 4096
    ▼
AudioBuffer::read(chunk, 4096)
    │
    ▼
httpd_resp_send_chunk(chunk, 4096)       [chunked HTTP transfer]
    │
    ▼
Browser: fetch('/stream') → Web Audio API
```

---

## Build System

### Framework: ESP-IDF via PlatformIO

```ini
[env:seeed_xiao_esp32s3]
platform = espressif32
board = seeed-xiao-esp32-s3
framework = espidf
board_build.flash_size = 8MB
board_build.partitions = partitions_singleapp_large.csv
```

### Key Build Flags

| Flag | Purpose |
|------|---------|
| `-Os` | Optimize for size |
| `-ffunction-sections -fdata-sections -Wl,--gc-sections` | Dead code elimination |
| `-DCORE_DEBUG_LEVEL=3` | ESP_LOG_INFO |
| `-DCFG_TUD_AUDIO=1` | Enable USB Audio class in TinyUSB |

### Component Dependencies (`main/CMakeLists.txt`)

```
REQUIRES soc nvs_flash esp_http_server esp_tinyusb
```

### sdkconfig Key Settings

- `CONFIG_TINYUSB_AUDIO_ENABLED=y` — USB Audio class enabled
- `CONFIG_TINYUSB_CDC_ENABLED=n` — CDC disabled (only used in provisioning mode)
- `CONFIG_ESP_WIFI_SOFTAP_SUPPORT=y` — AP mode required
- `CONFIG_FREERTOS_HZ=1000` — 1 kHz tick for responsive scheduling
- WiFi buffers increased for audio streaming (dynamic RX/TX = 32)
- LWIP TCP send/window buffers = 8192
- Bluetooth fully disabled to save flash
- IPv6, MQTT, MDNS, ESP-NOW disabled

---

## Important Implementation Notes

### TinyUSB Callback Registration
Audio callbacks (`tud_audio_rx_done_pre_read_cb`, `tud_audio_set_req_ep_cb`,
etc.) are defined in `usb_audio.cpp` and linked by TinyUSB at runtime. They
are **not** registered explicitly — TinyUSB finds them via weak symbols or
direct linkage. The callbacks must use `extern "C"` linkage (which they do,
being in a `.cpp` file that includes the C headers).

### Mode Detection via GPIO 18
On boot (`USBAudio::init()`), GPIO 18 is read:
- **HIGH** (pull-up) → Audio Mode (USB Audio descriptors)
- **LOW** (grounded externally) → Provisioning Mode (USB CDC descriptors)

This is a hardware-level configuration — no software toggle at runtime.

### Buffer Sizing
- **64 KB** is ~340 ms of audio at 192 KB/s.
- For lower latency, reduce size. For more jitter tolerance, increase.
- The HTTP `/stream` handler reads in 4 KB chunks after waiting for enough data.

### HTTP Streaming
- The `/stream` endpoint sends raw 16-bit stereo PCM data as `audio/wav`.
- Browser client uses Web Audio API (`AudioContext`, `createBuffer`,
  `createBufferSource`) to decode and play.
- Frame layout: 4 bytes per sample pair (L chan 2 bytes LE, R chan 2 bytes LE).
- No WAV header — raw PCM for lowest overhead.

### WiFi AP Configuration
- SSID: `ESP32-Audio`, Password: `audio123`
- Max 4 simultaneous station connections
- Channel 1, WPA2-PSK
- AP IPv4: typically `192.168.4.1`

---

## Desktop Testing (No Hardware Required)

The `test/` directory contains a host-side descriptor validator:

```bash
cd test
clang -I. test_usb_descriptors.c -o test_usb
./test_usb
```

Tests validate:
- Audio Mode descriptors (device, configuration, strings)
- Provisioning Mode (CDC) descriptors
- `_Static_assert` size checks match actual array sizes
- Descriptor field values (sample rate, bit depth, endpoint attributes)

---

## Known Issues & TODOs

1. **Ring buffer copy performance**: `AudioBuffer::write()` and `read()` use
   byte-by-byte loops. For production, these should use `memcpy` with two
   segments when wrapping around the buffer boundary.

2. **No explicit dual-core pinning yet**: `app_main` does not pin tasks to
   specific cores. TinyUSB runs on its own task (priority 5), and the HTTP
   server runs on the esp_http_server task. Core affinity should be added:
   - Core 0: TinyUSB task + audio callbacks
   - Core 1: HTTP server + WiFi stack

3. **Up to 5 client target**: The current HTTP server handles one `/stream`
   client per connection. Supporting 5 concurrent clients requires either:
   - Multiple HTTP connections (browser limit: ~6 per origin), or
   - UDP multicast with a lightweight protocol

4. **No flow control on USB IN**: If the ESP32S3 ring buffer fills up, USB
   audio data is dropped. A future improvement would be to NAK the isochronous
   endpoint when the buffer is near full (though UAC 1.0 isochronous streaming
   has limited back-pressure).

5. **UAC 1.0 limitations**: No volume/mute control (no Feature Unit
   descriptor), no clock synchronization beyond adaptive endpoint mode.

---

## Modifying Audio Format

To change sample rate, bit depth, or channel count, update **all** of these:

| File | What to change |
|------|---------------|
| `platformio.ini` | `-DCFG_TUD_AUDIO_FUNC_1_*` build flags |
| `tusb_config.h` | `#define CFG_TUD_AUDIO_FUNC_1_*` defaults |
| `usb_descriptors.c` | `N_BYTES_PER_SAMPLE`, `N_BITS_PER_SAMPLE`, `SAMPLE_RATE` |
| `audio_config.h` | `AUDIO_SAMPLE_RATE`, `AUDIO_CHANNELS`, `AUDIO_BIT_DEPTH` |
| `http_audio_server.cpp` | JavaScript `sampleRate: 48000`, `Int16Array`, `frameSize = 4` |
| `test/test_usb_descriptors.c` | Descriptor validation constants |

### EP Size Formula
```
CFG_TUD_AUDIO_EP_SZ_OUT = sample_rate × num_channels × bytes_per_sample / 1000
```
For 48 kHz, 2 ch, 16-bit: `48000 × 2 × 2 / 1000 = 192 bytes`
