// USB Descriptors — explicit byte arrays for UAC 1.0 speaker (no TinyUSB macros).
//
// Building descriptors with raw bytes gives us exact control and avoids macro
// mismatches between ESP-IDF's TinyUSB fork (UAC 2.0-oriented) and our UAC 1.0
// target.  Only standard USB constants from TinyUSB headers are used; the
// descriptor bodies are hand-crafted.
//
// Descriptor sizes (compile-time verified):
//   Audio:     9 (Config) + 8 (IAD) + 9 (StdAC) + 9 (Hdr) + 12 (IT) + 10 (FU)
//            + 9 (OT) + 9 (StdAS0) + 9 (StdAS1) + 7 (ASGen) + 11 (Fmt) + 9 (EP) + 7 (CSEP)
//            = 118 bytes
//   Provisioning: 9 (Config) + 8 (IAD) + 9 (CDC IF) + 5 (Hdr) + 5 (CM) + 4 (ACM)
//               + 5 (Union) + 7 (NotifEP) + 9 (Data IF) + 7 (OutEP) + 7 (InEP)
//               = 75 bytes

#include "tusb.h"
#include <string.h>

#if (CFG_TUD_AUDIO_VERSION == 0x0200)
#error "Darn it! The stack is still forcing UAC 2.0!"
#elif (CFG_TUD_AUDIO_VERSION == 0x0100)
#pragma message "Success! TinyUSB is compiled for UAC 1.0."
#endif

// Belt-and-suspenders: the Audio class driver MUST be compiled into the stack
// for TinyUSB to understand our descriptors.
#if !CFG_TUD_AUDIO
#error "CFG_TUD_AUDIO is 0! The Audio class driver will not be compiled."
#endif

#include "class/audio/audio.h"
#include "class/cdc/cdc.h"
#include "../include/audio_config.h"

// ---------------------------------------------------------------------------
// Global flag — set by usb_audio.cpp based on GPIO 18
// ---------------------------------------------------------------------------
bool g_provisioning_mode = false;

// ---------------------------------------------------------------------------
// Standard USB constants (from TinyUSB headers — stable across versions)
// ---------------------------------------------------------------------------
enum {
    _DESC_DEVICE                = 0x01,
    _DESC_CONFIGURATION         = 0x02,
    _DESC_STRING                = 0x03,
    _DESC_INTERFACE             = 0x04,
    _DESC_ENDPOINT              = 0x05,
    _DESC_IAD                   = 0x0B,
    _DESC_CS_INTERFACE          = 0x24,
    _DESC_CS_ENDPOINT           = 0x25,

    _CLASS_AUDIO                = 0x01,
    _CLASS_CDC                  = 0x02,
    _CLASS_CDC_DATA             = 0x0A,
    _CLASS_MISC                 = 0xEF,
    _MISC_SUBCLASS_COMMON       = 0x02,
    _MISC_PROTOCOL_IAD           = 0x01,

    _XFER_ISOCHRONOUS           = 0x01,
    _XFER_BULK                  = 0x02,
    _XFER_INTERRUPT             = 0x03,
    _ISO_EP_ATT_ADAPTIVE        = 0x08,

    _CS_AC_HEADER               = 0x01,
    _CS_AC_INPUT_TERMINAL       = 0x02,
    _CS_AC_OUTPUT_TERMINAL      = 0x03,
    _CS_AC_FEATURE_UNIT         = 0x06,

    _CS_AS_GENERAL              = 0x01,
    _CS_AS_FORMAT_TYPE          = 0x02,
    _CS_EP_GENERAL              = 0x01,

    _TERM_TYPE_USB_STREAMING    = 0x0101,
    _TERM_TYPE_OUT_SPEAKER      = 0x0301,

    _CDC_DESC_HEADER            = 0x00,
    _CDC_DESC_CALL_MANAGEMENT   = 0x01,
    _CDC_DESC_ACM               = 0x02,
    _CDC_DESC_UNION             = 0x06,
    _CDC_SUBCLASS_ACM           = 0x02,
    _CDC_PROTOCOL_NONE          = 0x00,
};

// ---------------------------------------------------------------------------
// Helper to write a 16-bit little-endian value as two uint8_t bytes
// ---------------------------------------------------------------------------
#define _U16_LE(v)  ((uint8_t)((v) & 0xFF)), ((uint8_t)(((v) >> 8) & 0xFF))

// ---------------------------------------------------------------------------
// Compile-time descriptor sizes
// ---------------------------------------------------------------------------
enum {
    // Audio configuration
    _AUDIO_CONFIG_LEN           = 9,
    _AUDIO_IAD_LEN              = 8,
    _AUDIO_STD_AC_LEN           = 9,
    _AUDIO_CS_AC_HDR_LEN        = 9,
    _AUDIO_IT_LEN               = 12,
    _AUDIO_FU_LEN               = 10,   // 2-ch Feature Unit (master + 2 ch)
    _AUDIO_OT_LEN               = 9,
    _AUDIO_CTRL_TOTAL_LEN       = _AUDIO_IAD_LEN + _AUDIO_STD_AC_LEN
                                  + _AUDIO_CS_AC_HDR_LEN + _AUDIO_IT_LEN
                                  + _AUDIO_FU_LEN + _AUDIO_OT_LEN,  // = 57

    _AUDIO_STD_AS_INT0_LEN      = 9,
    _AUDIO_STD_AS_INT1_LEN      = 9,
    _AUDIO_AS_GEN_LEN           = 7,
    _AUDIO_FORMAT_LEN           = 11,
    _AUDIO_EP_LEN               = 9,
    _AUDIO_CS_EP_LEN            = 7,
    _AUDIO_AS_TOTAL_LEN         = _AUDIO_STD_AS_INT0_LEN + _AUDIO_STD_AS_INT1_LEN
                                  + _AUDIO_AS_GEN_LEN + _AUDIO_FORMAT_LEN
                                  + _AUDIO_EP_LEN + _AUDIO_CS_EP_LEN,  // = 52

    CONFIG_AUDIO_TOTAL_LEN      = _AUDIO_CONFIG_LEN + _AUDIO_CTRL_TOTAL_LEN
                                  + _AUDIO_AS_TOTAL_LEN,  // = 118

    // wTotalLength in CS AC Header: class-specific AC descriptors only
    // Header(9) + InputTerminal(12) + FeatureUnit(10) + OutputTerminal(9)
    AUDIO_CS_AC_WTOTALLEN       = _AUDIO_CS_AC_HDR_LEN + _AUDIO_IT_LEN
                                  + _AUDIO_FU_LEN + _AUDIO_OT_LEN,  // = 40

    // Provisioning configuration
    _PROV_CONFIG_LEN            = 9,
    _PROV_IAD_LEN               = 8,
    _PROV_CDC_IF_LEN            = 9,
    _PROV_CDC_HDR_LEN           = 5,
    _PROV_CDC_CM_LEN            = 5,
    _PROV_CDC_ACM_LEN           = 4,
    _PROV_CDC_UNION_LEN         = 5,
    _PROV_CDC_NOTIF_EP_LEN      = 7,
    _PROV_CDC_DATA_IF_LEN       = 9,
    _PROV_CDC_DATA_OUT_EP_LEN   = 7,
    _PROV_CDC_DATA_IN_EP_LEN    = 7,

    CONFIG_PROVISIONING_TOTAL_LEN = _PROV_CONFIG_LEN + _PROV_IAD_LEN
        + _PROV_CDC_IF_LEN + _PROV_CDC_HDR_LEN + _PROV_CDC_CM_LEN
        + _PROV_CDC_ACM_LEN + _PROV_CDC_UNION_LEN + _PROV_CDC_NOTIF_EP_LEN
        + _PROV_CDC_DATA_IF_LEN + _PROV_CDC_DATA_OUT_EP_LEN
        + _PROV_CDC_DATA_IN_EP_LEN,  // = 75
};

#ifndef STRING_ARR_COUNT
#define STRING_ARR_COUNT  5  // number of string descriptors
#endif

// ---------------------------------------------------------------------------
// Interface numbers
// ---------------------------------------------------------------------------
enum {
    ITF_NUM_AUDIO_CONTROL   = 0,
    ITF_NUM_AUDIO_STREAMING = 1,
    ITF_NUM_AUDIO_TOTAL     = 2,
};

enum {
    ITF_NUM_CDC              = 0,
    ITF_NUM_CDC_DATA         = 1,
    ITF_NUM_PROV_TOTAL       = 2,
};

// ---------------------------------------------------------------------------
// Endpoint addresses
// ---------------------------------------------------------------------------
enum {
    EPNUM_AUDIO_OUT    = 0x01,
    EPNUM_CDC_NOTIF    = 0x81,
    EPNUM_CDC_OUT      = 0x02,
    EPNUM_CDC_IN       = 0x82,
};

// ---------------------------------------------------------------------------
// Device Descriptors
// ---------------------------------------------------------------------------
tusb_desc_device_t const desc_device_audio = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = _DESC_DEVICE,
    .bcdUSB             = 0x0110,       // USB 1.1
    .bDeviceClass       = _CLASS_MISC,              // 0xEF: required for IAD
    .bDeviceSubClass    = _MISC_SUBCLASS_COMMON,    // 0x02: Common Class
    .bDeviceProtocol    = _MISC_PROTOCOL_IAD,        // 0x01: IAD signaling
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = 0x303A,       // Espressif
    .idProduct          = 0x4004,
    .bcdDevice          = 0x0100,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01,
};

tusb_desc_device_t const desc_device_provisioning = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = _DESC_DEVICE,
    .bcdUSB             = 0x0110,
    .bDeviceClass       = _CLASS_MISC,
    .bDeviceSubClass    = _MISC_SUBCLASS_COMMON,
    .bDeviceProtocol    = _MISC_PROTOCOL_IAD,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = 0x303A,
    .idProduct          = 0x4002,
    .bcdDevice          = 0x0100,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01,
};

// ===================================================================
// AUDIO MODE CONFIGURATION DESCRIPTOR  (118 bytes, UAC 1.0 speaker)
// ===================================================================
//
// Terminal topology:  USB IN → InputTerminal(1) → FeatureUnit(2) → OutputTerminal(3)
//
// Layout:
//   Offset  Len  Description
//   ------  ---  --------------------------------------------
//     0      9   Configuration Descriptor
//     9      8   IAD
//    17      9   Standard AC Interface (if 0, alt 0, 0 ep)
//    26      9   CS AC Header
//    35     12   Input Terminal (ID 1: USB Streaming)
//    47     10   Feature Unit (ID 2: Mute + Volume)
//    57      9   Output Terminal (ID 3: Speaker, source=2)
//    66      9   Standard AS Interface Alt 0 (if 1, alt 0, 0 ep)
//    75      9   Standard AS Interface Alt 1 (if 1, alt 1, 1 ep)
//    84      7   CS AS General
//    91     11   Type I Format
//   102      9   Endpoint OUT (iso, adaptive)
//   111      7   CS Endpoint
//  Total: 118

uint8_t const desc_configuration_audio[CONFIG_AUDIO_TOTAL_LEN] = {
    // ---- Configuration Descriptor (9 bytes) ----
    9,                                              // bLength
    _DESC_CONFIGURATION,                            // bDescriptorType
    _U16_LE(CONFIG_AUDIO_TOTAL_LEN),                // wTotalLength = 118
    ITF_NUM_AUDIO_TOTAL,                            // bNumInterfaces = 2
    1,                                              // bConfigurationValue
    0,                                              // iConfiguration
    0x80,                                           // bmAttributes (bus-powered)
    50,                                             // bMaxPower = 100 mA

    // ---- IAD (8 bytes) ----
    8,                                              // bLength
    _DESC_IAD,                                      // bDescriptorType
    ITF_NUM_AUDIO_CONTROL,                          // bFirstInterface = 0
    2,                                              // bInterfaceCount = 2
    _CLASS_AUDIO,                                   // bFunctionClass
    0x00,                                           // bFunctionSubClass
    0x00,                                           // bFunctionProtocol
    0,                                              // iFunction

    // ---- Standard AC Interface (9 bytes) ----
    9,                                              // bLength
    _DESC_INTERFACE,                                // bDescriptorType
    ITF_NUM_AUDIO_CONTROL,                          // bInterfaceNumber = 0
    0,                                              // bAlternateSetting
    0,                                              // bNumEndpoints = 0
    _CLASS_AUDIO,                                   // bInterfaceClass
    0x01,                                           // bInterfaceSubClass (AUDIOCONTROL)
    0x00,                                           // bInterfaceProtocol
    0,                                              // iInterface

    // ---- CS AC Header (9 bytes, UAC 1.0) ----
    9,                                              // bLength
    _DESC_CS_INTERFACE,                             // bDescriptorType
    _CS_AC_HEADER,                                  // bDescriptorSubType
    _U16_LE(0x0100),                                // bcdADC = 1.00
    _U16_LE(AUDIO_CS_AC_WTOTALLEN),                 // wTotalLength = 40
    1,                                              // bInCollection = 1
    ITF_NUM_AUDIO_STREAMING,                        // baInterfaceNr[0] = 1

    // ---- Input Terminal (12 bytes) ----
    12,                                             // bLength
    _DESC_CS_INTERFACE,                             // bDescriptorType
    _CS_AC_INPUT_TERMINAL,                          // bDescriptorSubType
    0x01,                                           // bTerminalID = 1
    _U16_LE(_TERM_TYPE_USB_STREAMING),              // wTerminalType = 0x0101
    0x00,                                           // bAssocTerminal
    2,                                              // bNrChannels = 2 (stereo)
    _U16_LE(0x0003),                                // wChannelConfig = L+R
    0x00,                                           // iChannelNames
    0x00,                                           // iTerminal

    // ---- Feature Unit (10 bytes, 2-channel with master) ----
    10,                                             // bLength = 7+(ch+1)*1 = 10
    _DESC_CS_INTERFACE,                             // bDescriptorType
    _CS_AC_FEATURE_UNIT,                            // bDescriptorSubType
    0x02,                                           // bUnitID = 2
    0x01,                                           // bSourceID = 1 (→ Input Terminal)
    0x01,                                           // bControlSize = 1 byte per element
    0x03,                                           // bmaControls[0] master: Mute + Volume
    0x03,                                           // bmaControls[1] ch1:   Mute + Volume
    0x03,                                           // bmaControls[2] ch2:   Mute + Volume
    0x00,                                           // iFeature

    // ---- Output Terminal (9 bytes) ----
    9,                                              // bLength
    _DESC_CS_INTERFACE,                             // bDescriptorType
    _CS_AC_OUTPUT_TERMINAL,                         // bDescriptorSubType
    0x03,                                           // bTerminalID = 3
    _U16_LE(_TERM_TYPE_OUT_SPEAKER),                // wTerminalType = 0x0301
    0x00,                                           // bAssocTerminal
    0x02,                                           // bSourceID = 2 (→ Feature Unit)
    0x00,                                           // iTerminal

    // ---- Standard AS Interface Alt 0 (9 bytes, zero bandwidth) ----
    9,                                              // bLength
    _DESC_INTERFACE,                                // bDescriptorType
    ITF_NUM_AUDIO_STREAMING,                        // bInterfaceNumber = 1
    0,                                              // bAlternateSetting = 0
    0,                                              // bNumEndpoints = 0
    _CLASS_AUDIO,                                   // bInterfaceClass
    0x02,                                           // bInterfaceSubClass (AUDIOSTREAMING)
    0x00,                                           // bInterfaceProtocol
    0,                                              // iInterface

    // ---- Standard AS Interface Alt 1 (9 bytes, operational) ----
    9,                                              // bLength
    _DESC_INTERFACE,                                // bDescriptorType
    ITF_NUM_AUDIO_STREAMING,                        // bInterfaceNumber = 1
    1,                                              // bAlternateSetting = 1
    1,                                              // bNumEndpoints = 1
    _CLASS_AUDIO,                                   // bInterfaceClass
    0x02,                                           // bInterfaceSubClass (AUDIOSTREAMING)
    0x00,                                           // bInterfaceProtocol
    0,                                              // iInterface

    // ---- CS AS General (7 bytes) ----
    7,                                              // bLength
    _DESC_CS_INTERFACE,                             // bDescriptorType
    _CS_AS_GENERAL,                                 // bDescriptorSubType
    0x01,                                           // bTerminalLink = 1 (→ Input Terminal)
    0x01,                                           // bDelay = 1 frame
    _U16_LE(0x0001),                                // wFormatTag = PCM

    // ---- Type I Format Descriptor (11 bytes) ----
    11,                                             // bLength
    _DESC_CS_INTERFACE,                             // bDescriptorType
    _CS_AS_FORMAT_TYPE,                             // bDescriptorSubType
    0x01,                                           // bFormatType = TYPE_I (PCM)
    2,                                              // bNrChannels = 2
    2,                                              // bSubframeSize = 2 bytes (16-bit)
    16,                                             // bBitResolution = 16
    1,                                              // bSamFreqType = 1 discrete rate
    _U16_LE(48000 & 0xFFFF),                        // tSamFreq[0] low 16 bits
    ((uint8_t)((48000 >> 16) & 0xFF)),              // tSamFreq[0] high 8 bits

    // ---- Endpoint OUT (9 bytes, isochronous adaptive) ----
    9,                                              // bLength
    _DESC_ENDPOINT,                                 // bDescriptorType
    EPNUM_AUDIO_OUT,                                // bEndpointAddress = 0x01 (EP1 OUT)
    (_XFER_ISOCHRONOUS | _ISO_EP_ATT_ADAPTIVE),     // bmAttributes (iso + adaptive)
    _U16_LE(CFG_TUD_AUDIO_EP_SZ_OUT),               // wMaxPacketSize = 192
    1,                                              // bInterval = 1 ms
    0,                                              // bRefresh
    0,                                              // bSynchAddress

    // ---- CS Endpoint (7 bytes) ----
    7,                                              // bLength
    _DESC_CS_ENDPOINT,                              // bDescriptorType
    _CS_EP_GENERAL,                                 // bDescriptorSubType
    0x01,                                           // bmAttributes (sampling freq control)
    0x00,                                           // bLockDelayUnits
    _U16_LE(0x0000),                                // wLockDelay = 0
};

// ===================================================================
// PROVISIONING MODE CONFIGURATION DESCRIPTOR  (75 bytes, CDC ACM)
// ===================================================================
//
// Layout:
//   Offset  Len  Description
//   ------  ---  --------------------------------------------
//     0      9   Configuration Descriptor
//     9      8   IAD
//    17      9   CDC Comm Interface
//    26      5   CDC Header Func Desc
//    31      5   CDC Call Mgmt Func Desc
//    36      4   CDC ACM Func Desc
//    40      5   CDC Union Func Desc
//    45      7   CDC Notify EP (IN, interrupt)
//    52      9   CDC Data Interface
//    61      7   CDC Data OUT EP (bulk)
//    68      7   CDC Data IN EP (bulk)
//  Total: 75

uint8_t const desc_configuration_provisioning[CONFIG_PROVISIONING_TOTAL_LEN] = {
    // ---- Configuration Descriptor (9 bytes) ----
    9,
    _DESC_CONFIGURATION,
    _U16_LE(CONFIG_PROVISIONING_TOTAL_LEN),         // wTotalLength = 75
    ITF_NUM_PROV_TOTAL,                             // bNumInterfaces = 2
    1,                                              // bConfigurationValue
    0,                                              // iConfiguration
    0x80,                                           // bmAttributes
    50,                                             // bMaxPower = 100 mA

    // ---- IAD (8 bytes) ----
    8,
    _DESC_IAD,
    ITF_NUM_CDC,                                    // bFirstInterface = 0
    2,                                              // bInterfaceCount = 2
    _CLASS_CDC,                                     // bFunctionClass
    _CDC_SUBCLASS_ACM,                              // bFunctionSubClass (ACM)
    _CDC_PROTOCOL_NONE,                             // bFunctionProtocol
    0,                                              // iFunction

    // ---- CDC Comm Interface (9 bytes) ----
    9,
    _DESC_INTERFACE,
    ITF_NUM_CDC,                                    // bInterfaceNumber = 0
    0,                                              // bAlternateSetting
    1,                                              // bNumEndpoints = 1
    _CLASS_CDC,                                     // bInterfaceClass
    _CDC_SUBCLASS_ACM,                              // bInterfaceSubClass (ACM)
    _CDC_PROTOCOL_NONE,                             // bInterfaceProtocol
    4,                                              // iInterface

    // ---- CDC Header Functional Descriptor (5 bytes) ----
    5,
    _DESC_CS_INTERFACE,
    _CDC_DESC_HEADER,
    _U16_LE(0x0120),                                // bcdCDC = 1.20

    // ---- CDC Call Management Functional Descriptor (5 bytes) ----
    5,
    _DESC_CS_INTERFACE,
    _CDC_DESC_CALL_MANAGEMENT,
    0x00,                                           // bmCapabilities (no call mgmt)
    (uint8_t)(ITF_NUM_CDC_DATA),                    // bDataInterface = 1

    // ---- CDC ACM Functional Descriptor (4 bytes) ----
    4,
    _DESC_CS_INTERFACE,
    _CDC_DESC_ACM,
    0x06,                                           // bmCapabilities (line coding + serial state)

    // ---- CDC Union Functional Descriptor (5 bytes) ----
    5,
    _DESC_CS_INTERFACE,
    _CDC_DESC_UNION,
    ITF_NUM_CDC,                                    // bControlInterface = 0
    ITF_NUM_CDC_DATA,                               // bSubordinateInterface = 1

    // ---- CDC Notification Endpoint (7 bytes, IN, interrupt) ----
    7,
    _DESC_ENDPOINT,
    EPNUM_CDC_NOTIF,                                // bEndpointAddress = 0x81 (EP1 IN)
    _XFER_INTERRUPT,                                // bmAttributes
    _U16_LE(8),                                     // wMaxPacketSize = 8
    1,                                              // bInterval = 1 ms

    // ---- CDC Data Interface (9 bytes) ----
    9,
    _DESC_INTERFACE,
    ITF_NUM_CDC_DATA,                               // bInterfaceNumber = 1
    0,                                              // bAlternateSetting
    2,                                              // bNumEndpoints = 2
    _CLASS_CDC_DATA,                                // bInterfaceClass
    0x00,                                           // bInterfaceSubClass
    0x00,                                           // bInterfaceProtocol
    0,                                              // iInterface

    // ---- CDC Data OUT Endpoint (7 bytes, bulk) ----
    7,
    _DESC_ENDPOINT,
    EPNUM_CDC_OUT,                                  // bEndpointAddress = 0x02 (EP2 OUT)
    _XFER_BULK,                                     // bmAttributes
    _U16_LE(64),                                    // wMaxPacketSize = 64
    0,                                              // bInterval

    // ---- CDC Data IN Endpoint (7 bytes, bulk) ----
    7,
    _DESC_ENDPOINT,
    EPNUM_CDC_IN,                                   // bEndpointAddress = 0x82 (EP2 IN)
    _XFER_BULK,                                     // bmAttributes
    _U16_LE(64),                                    // wMaxPacketSize = 64
    0,                                              // bInterval
};

// ---------------------------------------------------------------------------
// String Descriptors
// ---------------------------------------------------------------------------
char const* string_desc_arr_audio[] = {
    "\x09\x04",                // 0: Language ID (English US)
    "Generic",                 // 1: Manufacturer
    "USB Audio Device",        // 2: Product
    "0001",                    // 3: Serial Number
    "USB Audio",               // 4: Audio Interface
};

char const* string_desc_arr_provisioning[] = {
    "\x09\x04",                // 0: Language ID (English US)
    "Generic",                 // 1: Manufacturer
    "Provisioning Mode",       // 2: Product
    "0001",                    // 3: Serial Number
    "CDC Serial",              // 4: CDC Interface
};

// ---------------------------------------------------------------------------
// Compile-time validation
// ---------------------------------------------------------------------------
_Static_assert(sizeof(desc_configuration_audio) == CONFIG_AUDIO_TOTAL_LEN,
               "Audio configuration descriptor size mismatch");
_Static_assert(sizeof(desc_configuration_provisioning) == CONFIG_PROVISIONING_TOTAL_LEN,
               "Provisioning configuration descriptor size mismatch");
_Static_assert(CFG_TUD_AUDIO_EP_SZ_OUT == AUDIO_SAMPLE_RATE * AUDIO_CHANNELS * (AUDIO_BIT_DEPTH / 8) / 1000,
               "CFG_TUD_AUDIO_EP_SZ_OUT must equal SAMPLE_RATE \u00d7 CHANNELS \u00d7 (BIT_DEPTH/8) / 1000");

// ---------------------------------------------------------------------------
// TinyUSB Descriptor Callbacks — override weak defaults in the TinyUSB core.
// The managed espressif/tinyusb core declares these as TU_ATTR_WEAK;
// our strong definitions here take precedence at link time.
// ---------------------------------------------------------------------------
// TinyUSB Descriptor Callbacks — __wrap_* prefix required by the
// --wrap linker flags in main/CMakeLists.txt. The managed core library's
// symbols take link precedence; the wrap redirects all calls to these.
// ---------------------------------------------------------------------------

uint8_t const * __wrap_tud_descriptor_device_cb(void)
{
    return (uint8_t const *)(g_provisioning_mode
        ? &desc_device_provisioning : &desc_device_audio);
}

uint8_t const * __wrap_tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return g_provisioning_mode
        ? desc_configuration_provisioning : desc_configuration_audio;
}

static uint16_t _desc_str[32];

uint16_t const * __wrap_tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    char const **arr = g_provisioning_mode
        ? string_desc_arr_provisioning : string_desc_arr_audio;

    if (index == 0) {
        memcpy(&_desc_str[1], arr[0], 2);
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
    } else if (index < STRING_ARR_COUNT) {
        char const *s = arr[index];
        uint8_t len = (uint8_t)strlen(s);
        if (len > 30) len = 30;
        for (uint8_t i = 0; i < len; i++) {
            _desc_str[1 + i] = (uint16_t)s[i];
        }
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * len + 2));
    } else {
        return NULL;
    }
    return _desc_str;
}

// Retain guard — forces the linker to keep this object file and all
// three descriptor callbacks by creating a live reference from code
// that IS reached (called from my_tusb_audio.cpp).
void usb_descriptor_retain_guard(void) {
    volatile const void* keep[] = {
        __wrap_tud_descriptor_device_cb,
        __wrap_tud_descriptor_configuration_cb,
        __wrap_tud_descriptor_string_cb,
        desc_configuration_audio,
        desc_configuration_provisioning,
        &desc_device_audio,
        &desc_device_provisioning,
    };
    (void)keep;
}
