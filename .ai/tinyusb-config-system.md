# TinyUSB Configuration System — Reference

How the three configuration layers interact: build flags (`-D`), header defaults
(`tusb_config.h`), and sdkconfig. Getting this wrong causes silent descriptor or
driver mismatches.

---

## Three-Layer Configuration Priority

```
HIGHEST   CMakeLists.txt -D flags       ← always wins (preprocessor -D)
  │
  ├──     main/include/tusb_config.h    ← #ifndef guards (fallback defaults)
  │
  ▼       sdkconfig / sdkconfig.defaults ← TinyUSB Kconfig (may be ignored
LOWEST                                      when explicit descriptors used)
```

### Layer 1: Build Flags (`-D` via CMakeLists.txt)

```cmake
# In main/CMakeLists.txt:
target_compile_definitions(${COMPONENT_TARGET} PUBLIC
    CFG_TUD_AUDIO=1
    CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX=2
    CFG_TUD_AUDIO_EP_SZ_OUT=192
    CFG_TUD_AUDIO_FUNC_1_DESC_LEN=109
    CFG_TUD_AUDIO_ENABLE_EP_OUT=1
    ...
)
```

These are passed directly to the compiler as `-D` flags. They are processed
**before any `#include`**, so they always take effect regardless of include
order. This is the authoritative source of truth.

**Note:** The `PUBLIC` visibility (ESP-IDF v6.0+ pattern) ensures all
components that depend on `main` also see these definitions — critical for
TinyUSB source files compiled by the `espressif__tinyusb` component.

**Not all audio macros are `-D` flags.** `CFG_TUD_AUDIO_VERSION` and
`CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE` are defined only in `tusb_config.h`
(Layer 2) because they have stable fallback values that don't need to
override the wrapper's shadow header.

### Layer 2: `main/include/tusb_config.h` (Header Defaults)

```c
#ifndef CFG_TUD_AUDIO
#define CFG_TUD_AUDIO 1
#endif
```

Uses `#ifndef` guards — only supplies a value if it wasn't already defined
by a `-D` flag. These are **fallback defaults**. When changing audio format
parameters, **both** this file and `main/CMakeLists.txt` must be updated to stay
in sync, otherwise a build without the right `-D` flags will use stale defaults.

### Layer 3: sdkconfig (Kconfig)

```ini
CONFIG_TINYUSB_AUDIO_ENABLED1=y
CONFIG_TINYUSB_CDC_ENABLED=n
CONFIG_TINYUSB_DESC_CUSTOM_VID=0x303A
CONFIG_TINYUSB_DESC_CUSTOM_PID=0x4002
```

Generated from `sdkconfig.defaults` by the ESP-IDF build system. Controls:
- Which TinyUSB class drivers are compiled into the binary (`CONFIG_TINYUSB_AUDIO_ENABLED1`)
- Default VID/PID/strings (used only when **not** providing explicit descriptors)
- Task stack size and priority for the TinyUSB task

**Important:** When `tinyusb_driver_install()` is called with explicit
`descriptor.device` and `descriptor.full_speed_config` pointers, the sdkconfig
VID/PID/string values are **ignored** in favor of the explicit descriptors.
The sdkconfig class enables (`CONFIG_TINYUSB_AUDIO_ENABLED1`) still matter
because they control which driver code is compiled.

---

## Key Audio Configuration Macros

These are the macros that define the audio format. Changing sample rate,
channels, or bit depth requires updating **all** of these across both
`main/CMakeLists.txt` and `tusb_config.h`, plus the explicit descriptor bytes
in `usb_descriptors.c`.

| Macro | Value (48kHz stereo 16-bit) | Defined In | Meaning |
|---|---|---|---|
| `CFG_TUD_AUDIO` | 1 | `-D` (CMakeLists.txt) | Enable audio class driver |
| `CFG_TUD_AUDIO_VERSION` | `AUDIO_V1` (0x0100) | tusb_config.h | UAC version (1.0) |
| `CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX` | 2 | `-D` (CMakeLists.txt) | Number of channels |
| `CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX` | 2 | `-D` (CMakeLists.txt) | Bytes per sample (2 = 16-bit) |
| `CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX` | 16 | `-D` (CMakeLists.txt) | Bit resolution |
| `CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE` | 48000 | tusb_config.h | Sample rate in Hz |
| `CFG_TUD_AUDIO_EP_SZ_OUT` | 192 | `-D` (CMakeLists.txt) | Endpoint max packet size (bytes/ms frame) |
| `CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX` | 192 | `-D` (CMakeLists.txt) | Max EP size (must match `_EP_SZ_OUT`) |
| `CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ` | 384 | `-D` (CMakeLists.txt) | Software FIFO buffer (typically 2× EP size) |
| `CFG_TUD_AUDIO_FUNC_1_DESC_LEN` | 109 | `-D` (CMakeLists.txt) | Function descriptor length (config total − 9) |
| `CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ` | 64 | `-D` (CMakeLists.txt) | Control request buffer size |
| `CFG_TUD_AUDIO_FUNC_1_N_AS_INT` | 1 | tusb_config.h | Number of alternate settings on streaming IF |
| `CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX` | 2 | `-D` (CMakeLists.txt) | Channels per FIFO |
| `CFG_TUD_AUDIO_ENABLE_EP_OUT` | 1 | `-D` (CMakeLists.txt) | Enable OUT endpoint (host→device) |

**Key insight:** Macros defined only in `tusb_config.h` (not `-D`) rely on the
`#ifndef` guard pattern. Since the ESP-IDF wrapper's `tusb_config.h` shadows the
project's, these values may be overridden by the wrapper. `CFG_TUD_AUDIO_VERSION`
and `CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE` are stable across wrapper versions and
safe as header-only defaults.

### EP Size Formula

```
CFG_TUD_AUDIO_EP_SZ_OUT = sample_rate × num_channels × bytes_per_sample / 1000
                        = 48000 × 2 × 2 / 1000
                        = 192
```

The division by 1000 is because USB FS sends one isochronous packet per 1ms frame.
At 48kHz, that's 48 samples/frame × 2 channels × 2 bytes/sample = 192 bytes/frame.

### `CFG_TUD_AUDIO_FUNC_1_DESC_LEN` Calculation

```
DESC_LEN = total_config_bytes − config_descriptor_bytes (9)
         = 118 − 9
         = 109
```

This starts from the IAD (offset 9) and includes everything to the end of the
config descriptor. The config descriptor (9 bytes) is excluded because TinyUSB
internally sets `_audiod_fct[i].p_desc` to point at the first **interface**
descriptor (the AC Interface), not at the config descriptor start.

### Why 118 Causes a Bug (Internal `p_desc_end` Calculation)

TinyUSB's SET INTERFACE handler in `audio_device.c` computes descriptor bounds:

```c
// audio_device.c, audiod_set_interface():
// p_desc points to the AC Interface (not the config start)
uint8_t const *p_desc = tu_desc_next(audio->p_desc);      // → CS AC Header
p_desc += ((audio_desc_cs_ac_interface_t const *)p_desc)->wTotalLength;  // skip AC block
uint8_t const *p_desc_end = audio->p_desc + audio->desc_length
                            - TUD_AUDIO_DESC_IAD_LEN;    // TUD_AUDIO_DESC_IAD_LEN = 8
```

Where `audio->desc_length = CFG_TUD_AUDIO_FUNC_1_DESC_LEN` and
`audio->p_desc` = pointer to AC Interface (offset 17 in config).

| `FUNC_1_DESC_LEN` | `p_desc_end` formula | Effective range | Past array end? |
|---|---|---|---|
| **118** (old, WRONG) | `17 + 118 − 8 = 127` | offsets 66–126 | **Yes** — reads 10 bytes of garbage |
| **109** (correct) | `17 + 109 − 8 = 118` | offsets 66–117 | **No** — bounds exactly at array end |

The config array is 118 bytes (offsets 0–117). With `DESC_LEN=118`, the SET
INTERFACE handler parses 10 bytes past the array, reading whatever memory follows
in `.rodata`. This garbage gets interpreted as descriptor bytes, causing
unpredictable endpoint matching failures or STALLs. Windows usbaudio.sys
interprets the STALL as a device error → bus reset → re-enumeration loop
(Code 10).

**Note:** The `audiod_verify_ep_exists()` function does NOT subtract
`TUD_AUDIO_DESC_IAD_LEN`, so its `p_desc_end` is always 8 bytes further.
This doesn't cause issues because the endpoint is found well before the
boundary, and the loop exits on match before reaching garbage bytes.

---

## Descriptor Array vs Config Macros — Cross-Validation

The descriptor bytes in `usb_descriptors.c` are **explicit uint8_t arrays** —
no TinyUSB macros are used to generate them. This avoids macro mismatches
between the ESP-IDF TinyUSB fork (UAC 2.0-oriented) and our UAC 1.0 target.

However, this creates a **synchronization risk**: the TinyUSB configuration
macros and the explicit descriptor bytes can drift apart. The following
must be manually kept in sync:

| Descriptor Field | Config Macro | If They Drift |
|---|---|---|
| `wMaxPacketSize` (EP) | `CFG_TUD_AUDIO_EP_SZ_OUT` | Host allocates wrong transfer size → data corruption or no data |
| `tSamFreq[0]` (Format) | `CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE` | Host sends wrong rate → audio plays at wrong speed |
| `bNrChannels` (Format + IT) | `CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX` | Channel count mismatch → audio garbled |
| `bSubframeSize` (Format) | `CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX` | Bit depth mismatch → audio garbled |
| Config `wTotalLength` | `CFG_TUD_AUDIO_FUNC_1_DESC_LEN` + 9 | TinyUSB parses wrong byte range → driver misconfigured |

The `_Static_assert` checks in `usb_descriptors.c` validate array sizes
match computed totals, and an additional `_Static_assert` cross-validates
`CFG_TUD_AUDIO_EP_SZ_OUT` against `AUDIO_SAMPLE_RATE × AUDIO_CHANNELS ×
(AUDIO_BIT_DEPTH/8) / 1000` to catch EP size mismatches at compile time.

### Application-Level Defines (Fourth Sync Point)

> **`main/src/usb_audio.cpp`** (line 110): `#define AUDIO_SAMPLE_RATE 48000`

This is a **local** `#define` that shadows the global `AUDIO_SAMPLE_RATE` from
`main/include/audio_config.h`. It is used in the `tud_audio_get_req_itf_cb` and
`tud_audio_get_req_ep_cb` callbacks to respond to the host's GET_CUR SAMPLING
FREQUENCY request.

| Source File | Macro | Value |
|---|---|---|
| `main/CMakeLists.txt` | (not defined) | — |
| `tusb_config.h` | `CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE` | 48000 (fallback) |
| `audio_config.h` | `AUDIO_SAMPLE_RATE` | 48000 |
| **`usb_audio.cpp`** | `#define AUDIO_SAMPLE_RATE` | **48000 (local)** |
| `http_audio_server.cpp` | `AUDIO_SAMPLE_RATE` (from `audio_config.h`) | 48000 |
| `usb_descriptors.c` | Descriptor bytes (LE24 at offset 88) | 48000 |

**Risk:** If you change sample rate in the header defaults but forget to update
the local `#define` in `usb_audio.cpp`, the `GET_CUR SAMPLING FREQ` response
will return the wrong rate to the host. Windows `usbaudio.sys` may reject the
mismatch and fail with Code 10.

---

## Build System Notes

- Framework: **ESP-IDF** (not Arduino)
- The `espressif__esp_tinyusb` component is a dependency declared in
  `main/CMakeLists.txt` via `REQUIRES esp_tinyusb`
- The component's own `tusb_config.h` shadows the project-level one in some
  include paths, which is why the `-D` flags in `main/CMakeLists.txt` are essential
- `sdkconfig.defaults` feeds the sdkconfig overrides
