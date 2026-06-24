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

## Hard Rules (Binding on All AI Agents)

These rules are enforceable policy — not suggestions. Violations will be reverted.

### Rule 1: No files at the project root

**DO NOT create any file at `esp32-audio-multicast/` (the project root).**

Every file generated for testing, debugging, prototyping, analysis, logging,
exporting, or any other auxiliary purpose MUST be placed under:

> **`.ai/playground/`**

This includes but is not limited to: throwaway sketches, test scripts, Wireshark
exports, log exports, scratch builds, analysis output, CSV/JSON dumps,
experimental configuration files, hex dumps, and any other temporary or
auxiliary files.

**Allowed exceptions** (these are the only files permitted at root):
- `sdkconfig.*`, `dependencies.lock` — build system
- `CMakeLists.txt` — top-level CMake
- `AGENTS.md`, `LICENSE`, `README_DEBUG.md` — documentation
- `.gitignore`, `.aiexclude` — project configuration

**Enforcement**: If an agent creates a file at the root level not in the
exception list, that is a policy violation. The file must be deleted and
recreated under `.ai/playground/` instead.

### Rule 2: Prefer existing facilities

Before creating a new file anywhere in the project, check whether an existing
file or mechanism already serves the purpose. Do not add redundant files.

### Rule 3: esp_tinyusb is BANNED

The `espressif/esp_tinyusb` managed component (the ESP-IDF TinyUSB wrapper)
is **BANNED** from this project. It does not support UAC 1.0 in any capacity.

**Background**: `esp_tinyusb` provides Kconfig integration, default descriptor
generation, and a convenience API (`tinyusb_driver_install()`). Its built-in
audio descriptor support targets UAC 2.0 exclusively. This project requires
UAC 1.0 (USB Audio Class 1.0) for broad host OS compatibility (Windows,
macOS, Linux), so the wrapper's audio facilities are unusable.

**What this means in practice**:
- **DO NOT** add, re-add, or upgrade `espressif/esp_tinyusb` as a dependency
  in any `idf_component.yml` file
- **DO NOT** add `esp_tinyusb` to any `REQUIRES` list in CMakeLists.txt
- **DO NOT** use `espressif/esp_tinyusb` Kconfig symbols (`CONFIG_TINYUSB_*`)
  for audio-related configuration
- **DO NOT** rely on `esp_tinyusb` default audio descriptors or class-driver
  configuration — all UAC 1.0 descriptors are hand-crafted as explicit
  `uint8_t` arrays in `usb_descriptors.c`

**What IS allowed**: Direct use of the upstream TinyUSB core library
(`espressif/tinyusb`, not `espressif/esp_tinyusb`) for low-level USB stack
facilities (DWC2 controller driver, class driver callbacks, etc.), provided
no UAC 2.0 assumptions from the wrapper layer leak in.

**Note on HiFiPhile's fork**: HiFiPhile's UAC 1.0 additions to TinyUSB have
been merged upstream into hathach/tinyusb and are present in the
`espressif/tinyusb` v0.19.0 managed component via `CFG_TUD_AUDIO_VERSION
AUDIO_V1`. HiFiPhile's own fork lacks an ESP32-S3 port (`src/portable/espressif/`
does not exist), so it cannot be used directly on this hardware without
significant porting work. The compile-time guard in `usb_audio.cpp` ensures
UAC 2.0 can never be compiled.

**Enforcement**: Any addition of `espressif/esp_tinyusb` as a dependency or
use of its audio facilities will be reverted.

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

See [`.ai/project-index.md`](.ai/project-index.md) for the canonical project file listing.

---

## USB Descriptors (Dual-Mode, Mutually Exclusive)

The device presents **one of two USB personalities** selected at boot by GPIO 18.
The modes are **mutually exclusive** — the device is never a composite device.
It is always either an Audio speaker OR a CDC serial device, never both at once.

| GPIO 18 | Mode                | USB Class Presented            |
|---------|---------------------|--------------------------------|
| HIGH    | **Audio (Speaker)** | UAC 1.0 only — appears as a USB speaker to the host |
| LOW     | **Provisioning**    | CDC ACM only — appears as a serial/COM port |

### Audio Mode Descriptor Layout

**Descriptors are built with explicit uint8_t arrays — no TinyUSB macros.**
This avoids macro mismatches between the ESP-IDF TinyUSB fork (UAC 2.0-oriented)
and our UAC 1.0 target. Only standard USB constants from TinyUSB headers are used.

```
Device Descriptor
  bcdUSB:             0x0110 (USB 1.1)
  idVendor/idProduct: 0x303A / 0x4004 (Espressif)
  bMaxPacketSize0:    64

Configuration Descriptor (118 bytes total)
  ├── Config (9 bytes)
  ├── IAD (8 bytes):            Audio, 2 interfaces, protocol=0x00 (UAC 1.0)
  ├── AudioControl IF (std):    ITF 0, alt 0, ep 0
  ├── AC Header (CS, 9 bytes):  UAC 1.0, wTotalLength=40
  ├── Input Terminal (CS, 12 bytes):  USB Streaming, 2 channels
  ├── Feature Unit (CS, 10 bytes):    Mute + Volume (unit ID 2)
  ├── Output Terminal (CS, 9 bytes):  Generic Speaker (source=2)
  ├── AudioStreaming IF Alt 0 (std):  ITF 1, alt 0, ep 0  (zero bandwidth)
  ├── AudioStreaming IF Alt 1 (std):  ITF 1, alt 1, ep 1  (operational)
  ├── AS General (CS, 7 bytes):       Adaptive source, PCM
  ├── Type I Format (CS, 11 bytes):   PCM, 2 ch, 16-bit, 48000 Hz
  ├── Endpoint OUT (9 bytes):         EP 1 OUT, Isochronous, Adaptive, 192 bytes
  └── CS EP (7 bytes):                Audio EP general
```

★ **wTotalLength = 40**. Per UAC 1.0 spec, wTotalLength counts only
class-specific AC descriptors: Header(9) + InputTerminal(12) + FeatureUnit(10)
+ OutputTerminal(9). The standard AC interface descriptor is NOT class-specific
and must NOT be included. A Feature Unit is required for Windows usbaudio.sys
compatibility.

**Key descriptor details** (`usb_descriptors.c`):

| Field                        | Value                     |
|------------------------------|---------------------------|
| Channels                     | `2` (stereo)                          |
| Bit depth                    | `16`                                  |
| Sample rate                  | `48000`                               |
| `CFG_TUD_AUDIO_EP_SZ_OUT`    | `192` (48k × 2ch × 2B × 1ms frame)    |
| Endpoint type                | Isochronous OUT, Adaptive             |
| EP address                   | `0x01`                                |
| `CONFIG_AUDIO_TOTAL_LEN`     | `118` (9+8+9+9+12+10+9+9+9+7+11+9+7)    |

Compile-time `_Static_assert` validates the array size matches `CONFIG_AUDIO_TOTAL_LEN`.

---

## Audio Configuration: Where Each Setting Is Defined

There are **three places** where audio parameters are defined — it's important
to know which one actually takes effect:

### 1. `main/CMakeLists.txt` build_flags (COMMAND-LINE — highest priority)
```cmake
target_compile_definitions(${COMPONENT_TARGET} PRIVATE
    CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX=2
    CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX=2
    CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX=2
    CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX=16
    CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX=2
    CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX=16
    CFG_TUD_AUDIO_EP_SZ_OUT=192
    CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX=192
    CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ=384
    CFG_TUD_AUDIO_FUNC_1_DESC_LEN=109
    CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ=64
    CFG_TUD_AUDIO_ENABLE_EP_OUT=1
)
```
**These `-D` flags always win.** They are processed before any header file.

### 2. `tusb_config.h` (HEADER — fallback defaults)
Contains `#ifndef` guards so it only supplies values when not already defined
by the `-D` build flags. When changing audio format, update
both files to keep them in sync.

### 3. `usb_descriptors.c` (RUNTIME — descriptor bytes on the wire)
All descriptor bytes are explicit uint8_t arrays. Audio parameters are hardcoded
in the descriptor bytes:
- Sample rate: `48000` (embedded in Type I Format descriptor, offset 88-90)
- Channels: `2` (in Input Terminal, Type I Format)
- Bit depth: `16` (in Type I Format: bSubframeSize=2, bBitResolution=16)
- EP size: `CFG_TUD_AUDIO_EP_SZ_OUT` (= 192, from `-D` flag)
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

### Framework: ESP-IDF (via Docker)

Builds run inside `espressif/idf:release-v6.0` Docker container:
```bash
docker run --rm -v $PWD:/project -w /project espressif/idf:release-v6.0 idf.py build
```

### Key Build Flags

| Flag | Purpose |
|------|---------|
| `-Og` | Optimize for debugging |
| `-ffunction-sections -fdata-sections -Wl,--gc-sections` | Dead code elimination |
| `-DCORE_DEBUG_LEVEL=4` | ESP_LOG_DEBUG |
| `-DCFG_TUD_AUDIO=1` | Enable USB Audio class in TinyUSB |

### Component Dependencies (`main/CMakeLists.txt`)

```
REQUIRES soc nvs_flash espressif__tinyusb esp_wifi esp_event esp_netif
```

#### Descriptor Callback Wrap (DO NOT REMOVE)

The managed `espressif__tinyusb` core library's link order takes precedence
over user-defined symbols. To force our UAC 1.0 descriptors to be served,
`--wrap` linker flags redirect TinyUSB's internal calls to our functions:

```cmake
target_link_options(${COMPONENT_TARGET} PRIVATE
    "-Wl,--wrap=tud_descriptor_device_cb"
    "-Wl,--wrap=tud_descriptor_configuration_cb"
    "-Wl,--wrap=tud_descriptor_string_cb"
)
```

These flags cause the linker to rename `tud_descriptor_*_cb` →
`__wrap_tud_descriptor_*_cb` for all callers. Our descriptor callbacks in
`usb_descriptors.c` MUST use the `__wrap_` prefix to match. Removing these
flags will cause the device to serve default CDC+Vendor descriptors instead
of our UAC 1.0 audio descriptors.

### sdkconfig Key Settings

- `CONFIG_TINYUSB_AUDIO_ENABLED1=y` — USB Audio class enabled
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
are **not** registered explicitly — TinyUSB finds them via C-linkage weak symbols.

**Critical**: All callbacks MUST be declared with `extern "C"` linkage.
TinyUSB headers declare them as `extern "C"` weak functions; if defined with
C++ linkage (name mangling) in a `.cpp` file, the linker will NOT override the
weak defaults and TinyUSB will use empty stubs instead. This causes mandatory
UAC 1.0 control requests (e.g., `GET_CUR SAMPLING FREQUENCY`) to STALL, which
Windows interprets as a device error and triggers a bus reset / re-enumeration.

### Mode Detection via GPIO 18
On boot (`USBAudio::init()`), GPIO 18 is read:
- **HIGH** (pull-up) → Audio Mode (USB Audio device — appears as a speaker)
- **LOW** (grounded externally) → Provisioning Mode (CDC serial device — appears as a COM port)

This is a hardware-level configuration — no software toggle at runtime.
The device will **never** enumerate as a composite device with both Audio and CDC
interfaces simultaneously. Only one set of descriptors (audio or provisioning)
is served, based on the GPIO 18 reading at boot.

> **Note**: On boot, the ESP32-S3 ROM bootloader briefly presents as a CDC-ACM
device for firmware download before jumping to the application. The host will see
a brief enumeration followed by a disconnect/reconnect when the application
starts. This ROM bootloader behavior is normal and cannot be disabled without
burning efuses (which would prevent USB firmware download).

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

The `test/test_descriptors/` directory contains a USB descriptor validator
that can be run via the Zed test tasks or manually:

```bash
cd test
clang -I. test_main.c -o test_usb && ./test_usb
```

Tests validate:
- Audio Mode descriptors (device, configuration, strings)
- Provisioning Mode (CDC) descriptors
- `_Static_assert` size checks match actual array sizes
- Descriptor field values (sample rate, bit depth, endpoint attributes)

---

## AI Context Files (`.ai/`)

The `.ai/` directory contains deep-reference files for the coding agent.
When working on TinyUSB, USB descriptors, or Windows enumeration issues,
**check [`index.md`](.ai/index.md) first** — it maps each file to its
topic so you can load only what's relevant.

| File | When to load |
|------|-------------|
| `tinyusb-audio-callbacks.md` | Debugging callback linkage, STALLs, Code 10 after enumeration |
| `tinyusb-config-system.md` | Changing audio format, build flags, or `CFG_TUD_*` macros |
| `windows-usb-enumeration.md` | Interpreting Wireshark USB captures, diagnosing Code 10 patterns |
| `test_updates.md` | Adding new descriptor validations to the test suite |

### Playground Files (`.ai/playground/`)

See **[Rule 1](#rule-1-no-files-at-the-project-root)** in the Hard Rules section
above — this is the **mandatory** location for all temporary and auxiliary files.
Do not create such files anywhere else, especially not at the project root.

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

4. **No flow control on USB OUT**: If the ESP32S3 ring buffer fills up, USB
audio data is dropped. A future improvement would be to NAK the isochronous
endpoint when the buffer is near full (though UAC 1.0 isochronous streaming
has limited back-pressure).

---

## Modifying Audio Format

| File | What to change |
|------|---------------|
| `main/CMakeLists.txt` | `-DCFG_TUD_AUDIO_FUNC_1_*` build flags |
| `tusb_config.h` | `#define CFG_TUD_AUDIO_FUNC_1_*` defaults |
| `usb_descriptors.c` | Explicit bytes in Input Terminal, Type I Format, Endpoint descriptors |
| `audio_config.h` | `AUDIO_SAMPLE_RATE`, `AUDIO_CHANNELS`, `AUDIO_BIT_DEPTH` |
| `http_audio_server.cpp` | JavaScript `sampleRate: 48000`, `Int16Array`, `frameSize = 4` |
| `test/test_usb_descriptors.c` | Descriptor validation constants |

### EP Size Formula
```
CFG_TUD_AUDIO_EP_SZ_OUT = sample_rate × num_channels × bytes_per_sample / 1000
```
For 48 kHz, 2 ch, 16-bit: `48000 × 2 × 2 / 1000 = 192 bytes`
