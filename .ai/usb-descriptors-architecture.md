# USB Descriptors (usb_descriptors.c)

## Layout

Single configuration (184 bytes) with two IAD-grouped functions:

```
Configuration Descriptor (9 bytes)
  wTotalLength: 184
  bNumInterfaces: 4

IAD 1: Audio (bFirstInterface=0, bInterfaceCount=2)
  Interface 0: Audio Control (class 0x01)
    CS AC Header (bcdADC=1.00)
    Input Terminal (ID 1, USB Streaming, 2 ch)
    Feature Unit (ID 2, Mute + Volume)
    Output Terminal (ID 3, Speaker)
  Interface 1: Audio Streaming (class 0x01)
    Alt 0: zero bandwidth
    Alt 1: 1 EP OUT (iso adaptive, 192 bytes)
    CS AS General (PCM)
    Type I Format (2 ch, 16-bit, 48 kHz)

IAD 2: CDC-ACM (bFirstInterface=2, bInterfaceCount=2)
  Interface 2: Communications (class 0x02, ACM)
    Header, Call Management, ACM, Union FDs
    EP IN (interrupt, 8 bytes)
  Interface 3: CDC Data (class 0x0A)
    EP OUT (bulk, 64 bytes)
    EP IN (bulk, 64 bytes)
```

## Descriptor Callback Wrap (DO NOT REMOVE)

The `espressif/tinyusb` core library's weak-default symbols take link
precedence. `--wrap` flags in `main/CMakeLists.txt` force the linker
to redirect calls to our `__wrap_tud_descriptor_*_cb` functions:
```cmake
target_link_options(${COMPONENT_TARGET} PRIVATE
    "-Wl,--wrap=tud_descriptor_device_cb"
    "-Wl,--wrap=tud_descriptor_configuration_cb"
    "-Wl,--wrap=tud_descriptor_string_cb"
)
```

The functions in `usb_descriptors.c` use `__wrap_` prefix to match.

## Key Constants

| Constant | Value | Notes |
|----------|-------|-------|
| `CONFIG_TOTAL_LEN` | 184 | 9 + 109 (audio) + 66 (CDC) |
| `CFG_TUD_AUDIO_FUNC_1_DESC_LEN` | 109 | IAD + StdAC + CS Hdr + IT + FU + OT + StdAS0/1 + AS Gen + Format + EP + CS EP |
| Audio EP size | 192 | 48k × 2 ch × 2 bytes / 1000 |
