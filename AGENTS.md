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

### Rule 3: esp_tinyusb is BANNED; use espressif/usb_device_uac instead

The `espressif/esp_tinyusb` managed component (the ESP-IDF TinyUSB wrapper)
is **BANNED** from this project. It does not support UAC 1.0 in any capacity.

The project now uses **[`espressif/usb_device_uac`](https://github.com/espressif/esp-iot-solution/tree/master/components/usb/usb_device_uac)**
v1.3.1, which provides proper UAC 1.0 support by wrapping TinyUSB internally
with correct descriptor generation, PHY initialization, and audio streaming
callbacks. The component depends on `espressif/tinyusb` as an internal
dependency — this is fine because usb_device_uac handles the UAC 1.0 layer.

**Background**: `esp_tinyusb` provides Kconfig integration, default descriptor
generation, and a convenience API (`tinyusb_driver_install()`). Its built-in
audio descriptor support targets UAC 2.0 exclusively. `usb_device_uac` from
the `esp-iot-solution` repository provides the same convenience layer but with
proper UAC 1.0 support, including auto-generated descriptors from Kconfig.

**What this means in practice**:
- **DO NOT** add, re-add, or upgrade `espressif/esp_tinyusb` as a dependency
  in any `idf_component.yml` file
- **DO NOT** use `espressif/esp_tinyusb` Kconfig symbols (`CONFIG_TINYUSB_*`)
- **DO NOT** add `espressif/tinyusb` as a direct dependency — it is pulled
  in automatically by `usb_device_uac`
- **DO NOT** create custom `tusb_config.h` or hand-crafted UAC descriptors —
  `usb_device_uac` auto-generates everything from Kconfig
- **DO NOT** manually init the USB PHY, TinyUSB stack, or USB task —
  `uac_device_init()` handles all of this

**Enforcement**: Any addition of `espressif/esp_tinyusb` as a dependency will
be reverted. Any manual TinyUSB plumbing (PHY init, descriptor callbacks,
`tud_init()`, `tud_task()` loops, `--wrap` linker flags) that duplicates
what `usb_device_uac` already handles will be reverted.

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
│  │ uac_device_output_cb(buf, len)                 │   │
│  │   → AudioBuffer::write(buf, len)               │   │
│  └────────────────────────────────────────────────┘   │
│  usb_device_uac internal TinyUSB task (priority 5)     │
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
planned optimization. The usb_device_uac component creates its own
TinyUSB task internally (configurable via `CONFIG_UAC_TINYUSB_TASK_CORE`).

---

## Project Structure

See [`.ai/project-index.md`](.ai/project-index.md) for the canonical project file listing.

---

## USB Descriptors (Auto-Generated by usb_device_uac)

The device presents **one of two USB personalities** selected at boot by GPIO 18.
The modes are **mutually exclusive** — the device is never a composite device.
It is always either an Audio speaker OR a CDC serial device, never both at once.

| GPIO 18 | Mode                | USB Class Presented            |
|---------|---------------------|--------------------------------|
| HIGH    | **Audio (Speaker)** | UAC 1.0 only — appears as a USB speaker to the host |
| LOW     | **Provisioning**    | CDC ACM only — appears as a serial/COM port |

### Audio Mode Descriptors

**Descriptors are auto-generated by `usb_device_uac` from Kconfig settings.**
The component reads `CONFIG_UAC_*` symbols (`sdkconfig.defaults`) and generates
correct UAC 1.0 descriptors internally. No hand-crafted `uint8_t` arrays are
needed. The component handles all class-specific control requests (mute,
volume, sampling frequency) automatically.

Descriptor layout (generated by component):

```
Device Descriptor
  bcdUSB:             0x0110 (USB 1.1)
  idVendor/idProduct: Configurable via CONFIG_UAC_TUSB_VID/PID
  bMaxPacketSize0:    64

Configuration Descriptor (~118 bytes, audio-only)
  ├── Config (9 bytes)
  ├── IAD (8 bytes):            Audio, 2 interfaces, protocol=0x00 (UAC 1.0)
  ├── AudioControl IF (std):    ITF 0, alt 0, ep 0
  ├── AC Header (CS, 9 bytes):  UAC 1.0, wTotalLength=40
  ├── Input Terminal (CS, 12 bytes):  USB Streaming, 2 channels
  ├── Feature Unit (CS, 10 bytes):    Mute + Volume
  ├── Output Terminal (CS, 9 bytes):  Generic Speaker
  ├── AudioStreaming IF Alt 0 (std):  ITF 1, alt 0, ep 0  (zero bandwidth)
  ├── AudioStreaming IF Alt 1 (std):  ITF 1, alt 1, ep 1  (operational)
  ├── AS General (CS, 7 bytes):       PCM, Adaptive
  ├── Type I Format (CS, 11 bytes):   PCM, 2 ch, 16-bit, 48000 Hz
  ├── Endpoint OUT (9 bytes):         EP 1 OUT, Isochronous Adaptive, 192 bytes
  └── CS EP (7 bytes):                Audio EP general
```

### Customizing Descriptors

To use custom descriptors instead of auto-generated ones, set
`CONFIG_USB_DEVICE_UAC_AS_PART=y` in sdkconfig and provide your own
`tusb_config.h` and descriptor source. This is only needed for unusual
configurations like composite devices or CDC provisioning mode.

---

## Audio Configuration: Where Each Setting Is Defined

Audio parameters are now defined in **two places** (down from four):

### 1. `sdkconfig.defaults` (KCONFIG — primary, single source of truth)

```
CONFIG_UAC_SAMPLE_RATE=48000
CONFIG_UAC_SPEAKER_CHANNEL_NUM=2
CONFIG_UAC_MIC_CHANNEL_NUM=0
CONFIG_UAC_BIT_RESOLUTION_16=y
CONFIG_UAC_SPK_INTERVAL_MS=10
```
The `usb_device_uac` component reads these Kconfig symbols and auto-generates
correct USB descriptors and TinyUSB audio configuration internally. These are
the **only** settings that affect the actual USB descriptor bytes on the wire.

### 2. `audio_config.h` (APPLICATION — used by HTTP server)

```c
#define AUDIO_SAMPLE_RATE 48000
#define AUDIO_CHANNELS 2
#define AUDIO_BIT_DEPTH 16
```
Used by the HTTP status endpoint (`/status`) and by client-side JavaScript
(`AudioContext.sampleRate = 48000`, `Int16Array`, frame size = 4 bytes).
Must match the Kconfig values manually.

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
uac_device_output_cb(buf, len)            [usb_device_uac callback]
    │  receives audio data directly from TinyUSB
    ▼
AudioBuffer::write(buf, len)              [into PSRAM ring buffer]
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
REQUIRES soc nvs_flash esp_phy esp_wifi esp_event esp_netif
```

The `espressif/usb_device_uac` managed component handles all USB initialization
internally — it pulls in `espressif/tinyusb` as its own dependency. No TinyUSB
plumbing is needed in the application CMakeLists.txt.

### sdkconfig Key Settings

- `CONFIG_UAC_SAMPLE_RATE=48000` — 48 kHz
- `CONFIG_UAC_SPEAKER_CHANNEL_NUM=2` — stereo output
- `CONFIG_UAC_MIC_CHANNEL_NUM=0` — no microphone
- `CONFIG_UAC_BIT_RESOLUTION_16=y` — 16-bit audio
- `CONFIG_UAC_TUSB_VID=0x303A` / `CONFIG_UAC_TUSB_PID=0x4004` — custom USB IDs
- `CONFIG_UAC_TINYUSB_TASK_CORE=-1` — no core pinning
- `CONFIG_ESP_WIFI_SOFTAP_SUPPORT=y` — AP mode required
- `CONFIG_FREERTOS_HZ=100` — 100 Hz tick
- WiFi buffers increased for audio streaming (dynamic RX/TX = 32)
- LWIP TCP send/window buffers = 8192
- Bluetooth fully disabled to save flash
- IPv6, MQTT, MDNS, ESP-NOW disabled

---

## Important Implementation Notes

### USB Audio Callback

Audio data from the host is delivered via a single callback registered with
`uac_device_init()`:

```c
typedef esp_err_t (*uac_output_cb_t)(uint8_t *buf, size_t len, void *cb_ctx);
```

The component handles all TinyUSB-level details internally:
- USB PHY initialization (clocks, pad routing, JTAG PHY disable)
- TinyUSB stack init (`tud_init`)
- TinyUSB task creation
- UAC 1.0 descriptor auto-generation
- All class-specific control requests (mute, volume, sampling frequency)

Additional callbacks for mute and volume can be registered via:
- `uac_set_mute_cb_t` — `void (*)(uint32_t mute, void *cb_ctx)`
- `uac_set_volume_cb_t` — `void (*)(uint32_t volume, void *cb_ctx)`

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
When working on USB, descriptors, or Windows enumeration issues,
**check [`index.md`](.ai/index.md) first** — it maps each file to its
topic so you can load only what's relevant.

| File | When to load | Status |
|------|-------------|--------|
| `usb_device_uac-api.md` | Understanding the usb_device_uac component API, callbacks, Kconfig | Current |
| `windows-usb-enumeration.md` | Interpreting Wireshark USB captures, diagnosing Code 10 patterns | Current |
| `test_updates.md` | Adding new descriptor validations to the test suite | Needs update |
| `tinyusb-audio-callbacks.md` | Historical reference: raw TinyUSB callback system (pre-usb_device_uac) | ⚠️ ARCHIVAL |
| `tinyusb-config-system.md` | Historical reference: TinyUSB config layers (pre-usb_device_uac) | ⚠️ ARCHIVAL |
| `esp-tinyusb-component.md` | ⛔ BANNED component — archival reference only | ⛔ ARCHIVAL |
| `usb-descriptors-architecture.md` | Historical reference: hand-crafted descriptors (pre-usb_device_uac) | ⚠️ ARCHIVAL |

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
| `sdkconfig.defaults` | `CONFIG_UAC_SAMPLE_RATE`, `CONFIG_UAC_SPEAKER_CHANNEL_NUM`, `CONFIG_UAC_BIT_RESOLUTION_*` |
| `audio_config.h` | `AUDIO_SAMPLE_RATE`, `AUDIO_CHANNELS`, `AUDIO_BIT_DEPTH` |
| `http_audio_server.cpp` | JavaScript `sampleRate: 48000`, `Int16Array`, `frameSize = 4` |

### EP Size Formula
```
EP size = sample_rate × num_channels × bytes_per_sample / 1000
```
For 48 kHz, 2 ch, 16-bit: `48000 × 2 × 2 / 1000 = 192 bytes`
The usb_device_uac component calculates this automatically from Kconfig.
