# USB Descriptor Validator — Host-Side Test

This test validates the USB descriptor byte arrays in `main/src/usb_descriptors.c`
using the Unity test framework.

## How to Run

```bash
# From the project root — runs native (zero-hardware)
pio test

# Or to run on connected ESP32 hardware:
pio test --environment seeed_xiao_esp32s3
```
1. **Audio Mode (GPIO 18 HIGH)**: Verifies the Device Descriptor reports the correct
   Product ID and the Configuration Descriptor includes the 24-bit Audio interfaces.
2. **Provisioning Mode (GPIO 18 LOW)**: Verifies the Device Descriptor reports the correct
   Class (MISC/IAD) and the Configuration Descriptor includes the CDC Serial interfaces.
3. **Strings**: Verifies that product strings switch correctly between
   "USB Audio Device" and "Provisioning Mode".
4. **Compile-time Sizes**: The test runner (and the main project) uses `_Static_assert`
   to ensure that the physical byte arrays match the reported total lengths.