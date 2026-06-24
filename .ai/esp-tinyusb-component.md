# ESP-IDF TinyUSB Component Architecture — Reference

> **⚠️ BANNED COMPONENT**: `espressif/esp_tinyusb` (the ESP-IDF wrapper) is
> **BANNED** from this project. It does not support UAC 1.0 in any capacity —
> its built-in audio descriptor generation and class configuration target
> UAC 2.0 exclusively. See AGENTS.md Rule 3 for enforcement details.
>
> This file exists purely as **archival reference** to understand how the
> wrapper layer interacts with the TinyUSB core, so that migration away from
> it can be done safely. Do not treat anything in this file as guidance for
> adding or configuring `esp_tinyusb`.

How the `espressif__esp_tinyusb` wrapper layer interacts with the TinyUSB core
(`espressif__tinyusb`), how descriptor overrides work, how include-path shadowing
resolves config macros, and how class drivers are compiled and linked.

---

## Component Structure (ESP-IDF v6.0.1, esp-tinyusb v2.2.0)

In ESP-IDF, both TinyUSB components live under
`managed_components/` (resolved from the ESP-IDF component registry):

```
managed_components/
├── espressif__esp_tinyusb/          ← ESP-IDF wrapper layer
│   ├── include/tusb_config.h        ← Shadows project tusb_config.h
│   ├── include_private/descriptors_control.h
│   ├── descriptors_control.c        ← Custom/default descriptor dispatch
│   │     tinyusb_set_descriptors()  ← stores custom or Kconfig defaults
│   │     tud_descriptor_*_cb()      ← weak callbacks returning stored descriptors
│   ├── usb_descriptors.c            ← Kconfig-driven default descriptors
│   │     descriptor_fs_cfg_default   ← auto-built from CFG_TUD_CDC/MSC/NCM
│   │     descriptor_dev_default      ← auto-PID from enabled classes
│   ├── tinyusb.c                    ← Public API: tinyusb_driver_install()
│   │     (PHY → set_descriptors → tusb_init → tusb_run_task)
│   ├── tusb_tasks.c                 ← tusb_run_task() creates FreeRTOS task
│   └── CMakeLists.txt
│
└── espressif__tinyusb/              ← Upstream TinyUSB core
    └── src/class/audio/
        ├── audio_device.h           ← Callback declarations (weak symbols)
        ├── audio_device.c           ← Audio class driver
        └── audio.h                  ← UAC constants
```

The ESP-IDF wrapper (`esp_tinyusb`) provides the public API (`tinyusb_driver_install()`),
Kconfig integration, and default descriptors. The TinyUSB core (`espressif__tinyusb`)
provides the class drivers, USB stack, and DWC2 OTG controller driver.

**Version compatibility:** This project targets esp-tinyusb v2.2.0 (as declared
in `main/idf_component.yml`). This version changed callback signatures from
earlier TinyUSB forks (see the callback version comparison table in
`windows-usb-enumeration.md`). The `_isr` suffix on `tud_audio_rx_done_isr` is a
naming convention only — in ESP-IDF, the callback fires from FreeRTOS task context,
not a hardware ISR.

When updating esp-tinyusb to a newer version, always verify callback signatures in
`managed_components/espressif__tinyusb/src/class/audio/audio_device.h`.

---

## Descriptor Flow: Custom vs Default

When `tinyusb_driver_install()` is called with explicit descriptors via the
nested `tinyusb_config_t.descriptor` sub-struct (ESP-IDF v6 / esp_tinyusb v2.2.0):

```c
tinyusb_config_t tusb_cfg = {};
tusb_cfg.descriptor.device             = &desc_device_audio;       // our custom
tusb_cfg.descriptor.full_speed_config  = desc_configuration_audio; // our custom
tusb_cfg.descriptor.string             = string_desc_arr_audio;    // our custom
tusb_cfg.descriptor.string_count       = 5;                        // number of strings
tinyusb_driver_install(&tusb_cfg);
```

> **Note:** In esp-tinyusb v2.2.0, the wrapper's internal
> `tud_descriptor_string_cb()` handles ASCII→UTF-16LE conversion automatically.
> The application provides plain ASCII strings via `descriptor.string`;
> `descriptor.string_count` tells the wrapper how many entries to expect.

The flow through `descriptors_control.c` → `tinyusb_set_descriptors()`:

```
1. Check descriptor.device            → if NULL, use descriptor_dev_default (Kconfig PID)
                                         else, use provided pointer

2. Check descriptor.full_speed_config  → if NULL:
   - Unless HID/MIDI/DFU/BTH is compiled → use descriptor_fs_cfg_default
   - Else → require explicit (error if NULL)
   If provided → use the pointer directly (NO modification)

3. Check descriptor.string             → if NULL, use descriptor_str_default
                                         else, use provided pointer

4. Register in s_desc_cfg struct → served by tud_descriptor_*_cb() callbacks
```

**Critical detail:** When a custom `descriptor.full_speed_config` is provided, it is
used **verbatim** — TinyUSB does NOT append, modify, or composite additional interfaces.
The `CFG_TUD_CDC`/`CFG_TUD_MSC` macros DO NOT cause extra interfaces to be injected
into a custom descriptor; they only affect the Kconfig-driven defaults at
`descriptor_fs_cfg_default`.

---

## `tusb_config.h` Shadowing Mechanism

There are **two** `tusb_config.h` files in the include path:

| File | Purpose | Priority |
|------|---------|----------|
| `managed_components/espressif__esp_tinyusb/include/tusb_config.h` | ESP-IDF wrapper defaults, maps `CFG_TUD_*` to `CONFIG_TINYUSB_*` sdkconfig | **WINS** (found first) |
| `main/include/tusb_config.h` | Project fallback defaults | Fallback only |

The ESP-IDF build system adds the component's `include/` directory to the include
path. When TinyUSB source files `#include "tusb_config.h"`, the compiler finds the
ESP-IDF wrapper's version first. The project's version is only reached if the
wrapper's version doesn't exist or doesn't define a particular symbol (via `#ifndef`
guards reacting to missing definitions).

This is why **`-D` flags in `main/CMakeLists.txt` are essential**: they are processed
before any `#include`, so they bypass both `tusb_config.h` files entirely.

---

## `CFG_TUD_*` → `CONFIG_TINYUSB_*` Mapping

The ESP-IDF wrapper's `tusb_config.h` maps TinyUSB class-driver macros to Kconfig:

```c
// From espressif__esp_tinyusb/include/tusb_config.h

#ifndef CONFIG_TINYUSB_CDC_ENABLED
#   define CONFIG_TINYUSB_CDC_ENABLED 0          // fallback if not in sdkconfig
#endif
#ifndef CONFIG_TINYUSB_CDC_COUNT
#   define CONFIG_TINYUSB_CDC_COUNT 0
#endif

#define CFG_TUD_CDC      CONFIG_TINYUSB_CDC_COUNT    // = 0 when CDC disabled
#define CFG_TUD_MSC      CONFIG_TINYUSB_MSC_ENABLED
#define CFG_TUD_HID      CONFIG_TINYUSB_HID_COUNT
#define CFG_TUD_MIDI     CONFIG_TINYUSB_MIDI_COUNT
#define CFG_TUD_VENDOR   CONFIG_TINYUSB_VENDOR_COUNT
// ... etc
```

**Note:** `CFG_TUD_AUDIO` is NOT defined in the wrapper's `tusb_config.h`. It must
come from either the project's `tusb_config.h` or (preferably) the `-D` build flag
in `main/CMakeLists.txt`. The audio class driver has its own configuration macros in
`audio_device.h` that also use `#ifndef` guards.

When `CONFIG_TINYUSB_CDC_ENABLED=n` in sdkconfig, `CONFIG_TINYUSB_CDC_COUNT` defaults
to 0 (via the `#ifndef` fallback in the wrapper's `tusb_config.h`), making
`CFG_TUD_CDC=0`. This means the CDC class driver code in `cdc_device.c` is compiled
out via `#if (CFG_TUD_ENABLED && CFG_TUD_CDC)` guards.

---

## Auto-PID Computation

When `CONFIG_TINYUSB_DESC_USE_DEFAULT_PID=1` (the Kconfig default for new projects),
the default device descriptor computes PID from enabled classes:

```c
#define USB_TUSB_PID (0x4000 | _PID_MAP(CDC,0) | _PID_MAP(MSC,1) | _PID_MAP(HID,2) |
                      _PID_MAP(MIDI,3) | _PID_MAP(AUDIO,4) | _PID_MAP(VENDOR,5))
```

With `CFG_TUD_CDC=0, CFG_TUD_AUDIO=1`: PID = `0x4000 | (0<<0) | (1<<4)` = `0x4010`.

**However**, this auto-PID is only used when the **default** device descriptor is
selected (`descriptor.device == NULL` in `tinyusb_config_t`). When explicit
descriptors are provided, the custom `idProduct` field is used directly.

---

## How Class Driver Code Gets Compiled

The ESP-IDF wrapper pulls in TinyUSB core source files based on Kconfig:

1. `CMakeLists.txt` checks `CONFIG_TINYUSB_AUDIO_ENABLED1` → if `y`, adds
   `espressif__tinyusb/src/class/audio/audio_device.c` to the build
2. Inside `audio_device.c`, `#if (CFG_TUD_AUDIO)` guards the entire file
3. `CFG_TUD_AUDIO` is set by the `-D` flag → audio driver is compiled
4. Similarly, `CONFIG_TINYUSB_CDC_ENABLED=n` → CDC driver NOT compiled
   regardless of any `CFG_TUD_CDC` fallback

The `CFG_TUD_*` macros primarily control:
- Whether class driver code is `#if`-compiled into the binary
- Default descriptor generation (when no custom descriptors are provided)
- Internal driver initialization (array sizes, FIFO allocation)

When custom descriptors are used, `CFG_TUD_*` still affects driver compilation
and initialization, but NOT the descriptor bytes sent to the host.

---

## Include-Path Resolution

For ESP-IDF builds, the include path order is approximately:

1. `-I` from `main/CMakeLists.txt` `target_compile_definitions` (if any)
2. Component `include/` directories (alphabetical by component name)
3. Framework ESP-IDF `components/` directories

Since `espressif__esp_tinyusb` sorts before `main` alphabetically, its
`tusb_config.h` is found first when TinyUSB sources do `#include "tusb_config.h"`.

---

## Key Takeaway

The `-D` flags in `main/CMakeLists.txt` are the **only reliable way** to set TinyUSB
configuration macros. Both `tusb_config.h` files (the wrapper's and the project's)
are subject to include-path shadowing and `#ifndef` guard interactions that make
their behavior hard to predict without careful analysis of the build order.
