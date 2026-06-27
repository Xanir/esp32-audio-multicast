# AI Context Index

Local mini-RAG: maps project documentation files to their contents so the agent
can quickly find relevant information without re-reading everything.

| File | Description | Categories |
|------|-------------|------------|
| [esp-tinyusb-component.md](esp-tinyusb-component.md) | ⛔ **BANNED COMPONENT — archival reference only.** `espressif/esp_tinyusb` is banned (UAC 2.0 only; this project uses UAC 1.0 via `espressif/usb_device_uac`). Documents wrapper-vs-core architecture, `tusb_config.h` shadowing, `CFG_TUD_*` mapping, auto-PID. | tinyusb, esp-idf, build-system, descriptors, banned, archival |
| [usb_device_uac-api.md](usb_device_uac-api.md) | **Current — primary USB reference.** `espressif/usb_device_uac` v1.3.1 component API, callback types (`uac_output_cb_t`, `uac_input_cb_t`, `uac_set_mute_cb_t`, `uac_set_volume_cb_t`), Kconfig symbols, descriptor auto-generation, task configuration, `skip_tinyusb_init` flag. | usb_device_uac, api, callbacks, kconfig, current |
| [test_updates.md](test_updates.md) | Gap analysis of `test/test_usb_descriptors.c`: 29 missing validations organized by descriptor type. **Needs update** for usb_device_uac auto-generated descriptors. | descriptor-tests, audio-usb, validation, todo |
| [tinyusb-audio-callbacks.md](tinyusb-audio-callbacks.md) | ⚠️ **ARCHIVAL.** Raw TinyUSB callback reference: weak-symbol linking, callback names/signatures, UAC 1.0 vs UAC 2.0 dispatch, ISR vs task context. No longer applicable — `usb_device_uac` abstracts all callbacks. | tinyusb, audio-usb, callbacks, archival |
| [tinyusb-config-system.md](tinyusb-config-system.md) | ⚠️ **ARCHIVAL.** Three-layer config priority (build_flags → tusb_config.h → sdkconfig), EP size formula, `CFG_TUD_*` macros. No longer applicable — config is now Kconfig-only via `CONFIG_UAC_*`. | tinyusb, config, build-system, archival |
| [windows-usb-enumeration.md](windows-usb-enumeration.md) | Windows UAC 1.0 enumeration sequence, Code 10 failure patterns A-G with Wireshark signatures and fixes, ROM bootloader handoff. Still useful for debugging. | windows, usb, enumeration, wireshark, debugging, current |
