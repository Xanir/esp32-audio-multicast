// USB Descriptors for Audio Device
#include "tinyusb.h"
#include "tusb.h"
#include "class/audio/audio.h"
#include "class/cdc/cdc.h"

// Global flag to switch between Audio and Provisioning (CDC) modes
// Set in usb_audio.cpp based on GPIO 18 state
bool g_provisioning_mode = false;

// Device Descriptor (Audio Mode)
tusb_desc_device_t const desc_device_audio = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0110,  // USB 1.1 (Full Speed only)
    .bDeviceClass = 0x00,
    .bDeviceSubClass = 0x00,
    .bDeviceProtocol = 0x00,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A,  // Espressif
    .idProduct = 0x4002,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01
};

// Device Descriptor (Provisioning Mode - CDC)
tusb_desc_device_t const desc_device_provisioning = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0110,  // USB 1.1 (Full Speed only)
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x303A,  // Espressif
    .idProduct = 0x4002,
    .bcdDevice = 0x0100,
    .iManufacturer = 0x01,
    .iProduct = 0x02,
    .iSerialNumber = 0x03,
    .bNumConfigurations = 0x01
};

// Configuration Descriptor (Audio Mode)
enum {
    ITF_NUM_AUDIO_CONTROL = 0,
    ITF_NUM_AUDIO_STREAMING,
    ITF_NUM_TOTAL_AUDIO
};

#define SAMPLE_RATE 48000
#define N_BYTES_PER_SAMPLE 2
#define N_BITS_PER_SAMPLE (N_BYTES_PER_SAMPLE * 8)

#define EPNUM_AUDIO_OUT 0x01

// UAC 1.0 (Audio 1.0) definitions
#define TUD_AUDIO_10_CTRL_DESC_LEN (TUD_AUDIO_DESC_IAD_LEN + TUD_AUDIO_DESC_STD_AC_LEN + 9 + 12 + 9)
#define TUD_AUDIO_10_AS_DESC_LEN (TUD_AUDIO_DESC_STD_AS_INT_LEN + TUD_AUDIO_DESC_STD_AS_INT_LEN + 7 + 11 + 9 + 7)

#define CONFIG_AUDIO_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_AUDIO_10_CTRL_DESC_LEN + TUD_AUDIO_10_AS_DESC_LEN)

uint8_t const desc_configuration_audio[] = {
    // Config Descriptor
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL_AUDIO, 0, CONFIG_AUDIO_TOTAL_LEN, 0x00, 100),

    // IAD
    TUD_AUDIO_DESC_IAD(ITF_NUM_AUDIO_CONTROL, 2, 0),

    // Audio Control Interface (Standard)
    TUD_AUDIO_DESC_STD_AC(ITF_NUM_AUDIO_CONTROL, 0, 0),

    // Audio Control Interface (Class-Specific Header) - UAC 1.0 format
    9, TUSB_DESC_CS_INTERFACE, AUDIO_CS_AC_INTERFACE_HEADER, U16_TO_U8S_LE(0x0100), U16_TO_U8S_LE(39), 1, (uint8_t)(ITF_NUM_AUDIO_STREAMING),  // wTotalLength=39: StdAC(9)+Hdr(9)+IT(12)+OT(9)

    // Input Terminal
    12, TUSB_DESC_CS_INTERFACE, AUDIO_CS_AC_INTERFACE_INPUT_TERMINAL, 0x01, U16_TO_U8S_LE(AUDIO_TERM_TYPE_USB_STREAMING), 0x00, 2, U16_TO_U8S_LE(0x0003), 0x00, 0x00,

    // Output Terminal
    9, TUSB_DESC_CS_INTERFACE, AUDIO_CS_AC_INTERFACE_OUTPUT_TERMINAL, 0x02, U16_TO_U8S_LE(AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER), 0x00, 0x01, 0x00,

    // Audio Streaming Interface (Alt 0)
    TUD_AUDIO_DESC_STD_AS_INT(ITF_NUM_AUDIO_STREAMING, 0, 0, 0),

    // Audio Streaming Interface (Alt 1)
    TUD_AUDIO_DESC_STD_AS_INT(ITF_NUM_AUDIO_STREAMING, 1, 1, 0),

    // Class-Specific AS General
    7, TUSB_DESC_CS_INTERFACE, AUDIO_CS_AS_INTERFACE_AS_GENERAL, 0x01, 0x01, U16_TO_U8S_LE(0x0001),

    // Type I Format
    11, TUSB_DESC_CS_INTERFACE, AUDIO_CS_AS_INTERFACE_FORMAT_TYPE, 0x01, 2, N_BYTES_PER_SAMPLE, N_BITS_PER_SAMPLE, 1, (uint8_t)((SAMPLE_RATE) & 0xFF), (uint8_t)((SAMPLE_RATE >> 8) & 0xFF), (uint8_t)((SAMPLE_RATE >> 16) & 0xFF),

    // Endpoint (adaptive sync: device adapts to host rate, no feedback EP needed)
    9, TUSB_DESC_ENDPOINT, EPNUM_AUDIO_OUT, (TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ADAPTIVE), U16_TO_U8S_LE(CFG_TUD_AUDIO_EP_SZ_OUT), 0x01, 0x00, 0x00,

    // Class-Specific AS Isochronous Audio Data Endpoint
    7, TUSB_DESC_CS_ENDPOINT, AUDIO_CS_EP_SUBTYPE_GENERAL, 0x01, 0x00, 0x00, 0x00
};

// Configuration Descriptor (Provisioning Mode - CDC)
enum {
    ITF_NUM_CDC = 0,
    ITF_NUM_CDC_DATA,
    ITF_NUM_TOTAL_PROVISIONING
};

#define EPNUM_CDC_NOTIF 0x81
#define EPNUM_CDC_OUT   0x02
#define EPNUM_CDC_IN    0x82

#define CONFIG_PROVISIONING_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN)

uint8_t const desc_configuration_provisioning[] = {
    // Config Descriptor
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL_PROVISIONING, 0, CONFIG_PROVISIONING_TOTAL_LEN, 0x00, 100),

    // CDC Descriptor
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64)
};

// String Descriptors (Audio)
char const* string_desc_arr_audio[] = {
    "\x09\x04",                // 0: Language ID (English US)
    "Generic",                 // 1: Manufacturer
    "USB Audio Device",        // 2: Product
    "0001",                    // 3: Serial Number
    "USB Audio",               // 4: Audio Interface
};

// String Descriptors (Provisioning)
char const* string_desc_arr_provisioning[] = {
    "\x09\x04",                // 0: Language ID (English US)
    "Generic",                 // 1: Manufacturer
    "Provisioning Mode",       // 2: Product
    "0001",                    // 3: Serial Number
    "CDC Serial",              // 4: CDC Interface
};

// Compile-time validation of descriptor sizes
_Static_assert(sizeof(desc_configuration_audio) == CONFIG_AUDIO_TOTAL_LEN, "Audio configuration descriptor size mismatch");
_Static_assert(sizeof(desc_configuration_provisioning) == CONFIG_PROVISIONING_TOTAL_LEN, "Provisioning configuration descriptor size mismatch");
