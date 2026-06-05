# USB Descriptor Desktop Tests

This directory contains a standalone test runner for validating `usb_descriptors.c` without needing to flash the ESP32 hardware.

## Prerequisites
- `clang` or `gcc` installed on your host machine.

## How to Run
From this directory, run:

```bash
clang -I. test_usb_descriptors.c -o test_usb
./test_usb
```

## What it tests
1. **Audio Mode (GPIO 18 HIGH)**: Verifies the Device Descriptor reports the correct Product ID and the Configuration Descriptor includes the 24-bit Audio interfaces.
2. **Provisioning Mode (GPIO 18 LOW)**: Verifies the Device Descriptor reports the correct Class (MISC/IAD) and the Configuration Descriptor includes the CDC Serial interfaces.
3. **Strings**: Verifies that product strings switch correctly between "USB Audio Device" and "Provisioning Mode".
4. **Compile-time Sizes**: The test runner (and the main project) uses `_Static_assert` to ensure that the physical byte arrays match the reported total lengths.



RUN curl -L https://github.com/.../cloudflare-speed-cli-linux.tar.gz | tar -xz -C /usr/local/bin



RUN curl -L -o /usr/local/bin/cloudflare-speed-cli \
    https://github.com/kavehtehrani/cloudflare-speed-cli/releases/latest/download/cloudflare-speed-cli-x86_64-unknown-linux-gnu.tar.gz \
    && tar -xzf cloudflare-speed-cli-x86_64-unknown-linux-gnu.tar.gz -C /usr/local/bin \
    && rm cloudflare-speed-cli-x86_64-unknown-linux-gnu.tar.gz \
    && chmod +x /usr/local/bin/cloudflare-speed-cli