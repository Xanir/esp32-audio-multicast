// USB Descriptors — explicit byte arrays for UAC 1.0 speaker (no TinyUSB macros).
//
// Single configuration with one function grouped by IAD:
//   IAD 1: Audio Control IF 0 + Audio Streaming IF 1
//
// Building descriptors with raw bytes gives us exact control and avoids macro
// mismatches between ESP-IDF's TinyUSB fork (UAC 2.0-oriented) and our UAC 1.0
// target.  Only standard USB constants from TinyUSB headers are used; the
// descriptor bodies are hand-crafted.
//
// Descriptor sizes (compile-time verified):
//   Config:  9
//   IAD Audio: 8    + Audio blocks: 9(StdAC)+9(Hdr)+12(IT)+10(FU)+9(OT)
//                     + 9(StdAS0)+9(StdAS1)+7(ASGen)+11(Fmt)+9(EP)+7(CS) = 109
//   Total:    9 + 109 = 118

#include "tusb.h"
#include <string.h>

#if (CFG_TUD_AUDIO_VERSION == 0x0200)
#error "Darn it! The stack is still forcing UAC 2.0!"
#elif (CFG_TUD_AUDIO_VERSION == 0x0100)
#pragma message "Success! TinyUSB is compiled for UAC 1.0."
#endif

// Belt-and-suspenders: the Audio class driver MUST be compiled into the stack
#if !CFG_TUD_AUDIO
#error "CFG_TUD_AUDIO is 0! The Audio class driver will not be compiled."
#endif

#include "class/audio/audio.h"
#include "../include/audio_config.h"

// ---------------------------------------------------------------------------
// Standard USB constants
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

};

#define _U16_LE(v)  ((uint8_t)((v) & 0xFF)), ((uint8_t)(((v) >> 8) & 0xFF))

// ---------------------------------------------------------------------------
// Compile-time descriptor sizes
// ---------------------------------------------------------------------------
enum {
    // Configuration header
    _CONFIG_LEN                 = 9,

    // Audio control block: IAD + StdAC + CS Hdr + IT + FU + OT
    _AUDIO_IAD_LEN              = 8,
    _AUDIO_STD_AC_LEN           = 9,
    _AUDIO_CS_AC_HDR_LEN        = 9,
    _AUDIO_IT_LEN               = 12,
    _AUDIO_FU_LEN               = 10,
    _AUDIO_OT_LEN               = 9,
    _AUDIO_CTRL_TOTAL_LEN       = _AUDIO_IAD_LEN + _AUDIO_STD_AC_LEN
                                  + _AUDIO_CS_AC_HDR_LEN + _AUDIO_IT_LEN
                                  + _AUDIO_FU_LEN + _AUDIO_OT_LEN,

    // Audio streaming block: StdAS0 + StdAS1 + AS Gen + Format + EP + CS EP
    _AUDIO_STD_AS_INT0_LEN      = 9,
    _AUDIO_STD_AS_INT1_LEN      = 9,
    _AUDIO_AS_GEN_LEN           = 7,
    _AUDIO_FORMAT_LEN           = 11,
    _AUDIO_EP_LEN               = 9,
    _AUDIO_CS_EP_LEN            = 7,
    _AUDIO_AS_TOTAL_LEN         = _AUDIO_STD_AS_INT0_LEN + _AUDIO_STD_AS_INT1_LEN
                                  + _AUDIO_AS_GEN_LEN + _AUDIO_FORMAT_LEN
                                  + _AUDIO_EP_LEN + _AUDIO_CS_EP_LEN,

    CONFIG_TOTAL_LEN            = _CONFIG_LEN + _AUDIO_CTRL_TOTAL_LEN
                                  + _AUDIO_AS_TOTAL_LEN,

    // wTotalLength in CS AC Header: class-specific AC descriptors only
    AUDIO_CS_AC_WTOTALLEN       = _AUDIO_CS_AC_HDR_LEN + _AUDIO_IT_LEN
                                  + _AUDIO_FU_LEN + _AUDIO_OT_LEN,
};

#ifndef STRING_ARR_COUNT
#define STRING_ARR_COUNT  4
#endif

// ---------------------------------------------------------------------------
// Interface numbers
// ---------------------------------------------------------------------------
enum {
    ITF_NUM_AUDIO_CONTROL   = 0,
    ITF_NUM_AUDIO_STREAMING = 1,
    ITF_NUM_TOTAL            = 2,
};

// ---------------------------------------------------------------------------
// Endpoint addresses
// ---------------------------------------------------------------------------
enum {
    EPNUM_AUDIO_OUT    = 0x01,
};

// ---------------------------------------------------------------------------
// Device Descriptor
// ---------------------------------------------------------------------------
tusb_desc_device_t const desc_device_audio = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = _DESC_DEVICE,
    .bcdUSB             = 0x0110,
    .bDeviceClass       = 0x00,           // Class defined at interface level
    .bDeviceSubClass    = 0x00,
    .bDeviceProtocol    = 0x00,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = 0x303A,
    .idProduct          = 0x4004,
    .bcdDevice          = 0x0100,
    .iManufacturer      = 0x01,
    .iProduct           = 0x02,
    .iSerialNumber      = 0x03,
    .bNumConfigurations = 0x01,
};

// ===================================================================
// AUDIO-ONLY CONFIGURATION DESCRIPTOR  (118 bytes)
//   UAC 1.0 Speaker (stereo, 48 kHz, 16-bit)
// ===================================================================
//
// Terminal topology:  USB IN → InputTerminal(1) → FeatureUnit(2) → OutputTerminal(3)
//
// Layout:
//   Offset  Len  Description
//   ------  ---  --------------------------------------------
//     0      9   Configuration Descriptor
//     9      8   IAD (Audio, IF 0-1)
//    17      9   Standard AC Interface (IF 0, alt 0)
//    26      9   CS AC Header
//    35     12   Input Terminal (ID 1: USB Streaming)
//    47     10   Feature Unit (ID 2: Mute + Volume)
//    57      9   Output Terminal (ID 3: Speaker, source=2)
//    66      9   Standard AS Interface Alt 0 (IF 1, alt 0)
//    75      9   Standard AS Interface Alt 1 (IF 1, alt 1)
//    84      7   CS AS General
//    91     11   Type I Format
//   102      9   Endpoint OUT
//   111      7   CS Endpoint
//  Total: 118

uint8_t const desc_configuration[CONFIG_TOTAL_LEN] = {
    // ---- Configuration Descriptor (9 bytes) ----
    9,
    _DESC_CONFIGURATION,
    _U16_LE(CONFIG_TOTAL_LEN),                      // wTotalLength = 118
    ITF_NUM_TOTAL,                                  // bNumInterfaces = 2
    1,                                              // bConfigurationValue
    0,                                              // iConfiguration
    0x80,                                           // bmAttributes (bus-powered)
    250,                                             // bMaxPower = 100 mA

    // ---- IAD (8 bytes) — Audio: interfaces 0-1 ----
    8,
    _DESC_IAD,
    ITF_NUM_AUDIO_CONTROL,                          // bFirstInterface = 0
    2,                                              // bInterfaceCount = 2
    _CLASS_AUDIO,                                   // bFunctionClass
    0x00,                                           // bFunctionSubClass
    0x00,                                           // bFunctionProtocol
    0,                                              // iFunction

    // ---- Standard AC Interface (9 bytes) ----
    9,
    _DESC_INTERFACE,
    ITF_NUM_AUDIO_CONTROL,                          // bInterfaceNumber = 0
    0,                                              // bAlternateSetting
    0,                                              // bNumEndpoints = 0
    0x01,                                   // bInterfaceClass
    0x01,                                           // bInterfaceSubClass (AUDIOCONTROL)
    0x20,                                           // bInterfaceProtocol (0x20=UAC2 — required by managed component audiod_open)
    0,                                              // iInterface

    // ---- CS AC Header (9 bytes, UAC 1.0) ----
    9,
    _DESC_CS_INTERFACE,
    _CS_AC_HEADER,
    _U16_LE(0x0100),                                // bcdADC = 1.00
    _U16_LE(AUDIO_CS_AC_WTOTALLEN),                 // wTotalLength = 40
    1,                                              // bInCollection = 1
    ITF_NUM_AUDIO_STREAMING,                        // baInterfaceNr[0] = 1

    // ---- Input Terminal (12 bytes) ----
    12,
    _DESC_CS_INTERFACE,
    _CS_AC_INPUT_TERMINAL,
    0x01,                                           // bTerminalID = 1
    _U16_LE(_TERM_TYPE_USB_STREAMING),              // wTerminalType = 0x0101
    0x00,                                           // bAssocTerminal
    2,                                              // bNrChannels = 2 (stereo)
    _U16_LE(0x0003),                                // wChannelConfig = L+R
    0x00,                                           // iChannelNames
    0x00,                                           // iTerminal

    // ---- Feature Unit (10 bytes, 2-channel with master) ----
    10,
    _DESC_CS_INTERFACE,
    _CS_AC_FEATURE_UNIT,
    0x02,                                           // bUnitID = 2
    0x01,                                           // bSourceID = 1 (→ Input Terminal)
    0x01,                                           // bControlSize = 1 byte per element
    0x03,                                           // bmaControls[0] master: Mute + Volume
    0x03,                                           // bmaControls[1] ch1:   Mute + Volume
    0x03,                                           // bmaControls[2] ch2:   Mute + Volume
    0x00,                                           // iFeature

    // ---- Output Terminal (9 bytes) ----
    9,
    _DESC_CS_INTERFACE,
    _CS_AC_OUTPUT_TERMINAL,
    0x03,                                           // bTerminalID = 3
    _U16_LE(_TERM_TYPE_OUT_SPEAKER),                // wTerminalType = 0x0301
    0x00,                                           // bAssocTerminal
    0x02,                                           // bSourceID = 2 (→ Feature Unit)
    0x00,                                           // iTerminal

    // ---- Standard AS Interface Alt 0 (9 bytes, zero bandwidth) ----
    9,
    _DESC_INTERFACE,
    ITF_NUM_AUDIO_STREAMING,                        // bInterfaceNumber = 1
    0,                                              // bAlternateSetting = 0
    0,                                              // bNumEndpoints = 0
    _CLASS_AUDIO,                                   // bInterfaceClass
    0x02,                                           // bInterfaceSubClass (AUDIOSTREAMING)
    0x00,                                           // bInterfaceProtocol
    0,                                              // iInterface

    // ---- Standard AS Interface Alt 1 (9 bytes, operational) ----
    9,
    _DESC_INTERFACE,
    ITF_NUM_AUDIO_STREAMING,                        // bInterfaceNumber = 1
    1,                                              // bAlternateSetting = 1
    1,                                              // bNumEndpoints = 1
    _CLASS_AUDIO,                                   // bInterfaceClass
    0x02,                                           // bInterfaceSubClass (AUDIOSTREAMING)
    0x00,                                           // bInterfaceProtocol
    0,                                              // iInterface

    // ---- CS AS General (7 bytes) ----
    7,
    _DESC_CS_INTERFACE,
    _CS_AS_GENERAL,
    0x01,                                           // bTerminalLink = 1 (→ Input Terminal)
    0x01,                                           // bDelay = 1 frame
    _U16_LE(0x0001),                                // wFormatTag = PCM

    // ---- Type I Format Descriptor (11 bytes) ----
    11,
    _DESC_CS_INTERFACE,
    _CS_AS_FORMAT_TYPE,
    0x01,                                           // bFormatType = TYPE_I (PCM)
    2,                                              // bNrChannels = 2
    2,                                              // bSubframeSize = 2 bytes (16-bit)
    16,                                             // bBitResolution = 16
    1,                                              // bSamFreqType = 1 discrete rate
    _U16_LE(48000 & 0xFFFF),                        // tSamFreq[0] low 16 bits
    ((uint8_t)((48000 >> 16) & 0xFF)),              // tSamFreq[0] high 8 bits

    // ---- Endpoint OUT (9 bytes, isochronous adaptive) ----
    9,
    _DESC_ENDPOINT,
    EPNUM_AUDIO_OUT,                                // bEndpointAddress = 0x01 (EP1 OUT)
    (uint8_t)(_XFER_ISOCHRONOUS | _ISO_EP_ATT_ADAPTIVE), // bmAttributes = 0x09 (Isochronous | Adaptive)
    _U16_LE(CFG_TUD_AUDIO_EP_SZ_OUT),               // wMaxPacketSize = 192
    1,                                              // bInterval = 1 ms
    0,                                              // bRefresh
    0,                                              // bSynchAddress

    // ---- CS Endpoint (7 bytes) ----
    7,
    _DESC_CS_ENDPOINT,
    _CS_EP_GENERAL,
    0x01,                                           // bmAttributes (sampling freq control)
    0x00,                                           // bLockDelayUnits
    _U16_LE(0x0000),                                // wLockDelay = 0

};

// ---------------------------------------------------------------------------
// String Descriptors
// ---------------------------------------------------------------------------
char const* string_desc_arr[] = {
    "\x09\x04",                // 0: Language ID (English US)
    "Generic",                 // 1: Manufacturer
    "USB Audio Device",        // 2: Product
    "0001",                    // 3: Serial Number
};

// ---------------------------------------------------------------------------
// Compile-time validation
// ---------------------------------------------------------------------------
_Static_assert(sizeof(desc_configuration) == CONFIG_TOTAL_LEN,
               "Configuration descriptor size mismatch");
_Static_assert(CFG_TUD_AUDIO_EP_SZ_OUT == AUDIO_SAMPLE_RATE * AUDIO_CHANNELS * (AUDIO_BIT_DEPTH / 8) / 1000,
               "CFG_TUD_AUDIO_EP_SZ_OUT must equal SAMPLE_RATE * CHANNELS * (BIT_DEPTH/8) / 1000");

// ---------------------------------------------------------------------------
// Descriptor callbacks — TinyUSB calls these to serve descriptors to the host
// ---------------------------------------------------------------------------

uint8_t const * tud_descriptor_bos_cb(void) {
    return NULL;  // USB 1.1: no BOS descriptor required
}

uint8_t const * tud_descriptor_device_cb(void)
{
    return (uint8_t const *)&desc_device_audio;
}

uint8_t const * tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return desc_configuration;
}

static uint16_t _desc_str[32];

uint16_t const * tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    if (index == 0) {
        memcpy(&_desc_str[1], string_desc_arr[0], 2);
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
    } else if (index < STRING_ARR_COUNT) {
        char const *s = string_desc_arr[index];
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

// Retain guard — forces the linker to keep this object file
void usb_descriptor_retain_guard(void) {
    volatile const void* keep[] = {
        tud_descriptor_device_cb,
        tud_descriptor_configuration_cb,
        tud_descriptor_string_cb,
        desc_configuration,
        &desc_device_audio,
    };
    (void)keep;
}
