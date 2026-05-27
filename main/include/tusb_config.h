// TinyUSB Configuration Header
#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

// Board specific configuration
#ifndef CFG_TUSB_MCU
#define CFG_TUSB_MCU OPT_MCU_ESP32S3
#endif

// RHPort number used for device
#ifndef BOARD_TUD_RHPORT
#define BOARD_TUD_RHPORT 0
#endif

// RHPort max operational speed
#ifndef BOARD_TUD_MAX_SPEED
#define BOARD_TUD_MAX_SPEED OPT_MODE_FULL_SPEED
#endif

//--------------------------------------------------------------------
// COMMON CONFIGURATION
//--------------------------------------------------------------------

// Defined by compiler flags
#ifndef CFG_TUSB_DEBUG
#define CFG_TUSB_DEBUG 0
#endif

// Enable Device stack
#ifndef CFG_TUD_ENABLED
#define CFG_TUD_ENABLED 1
#endif

// Default is max speed that hardware controller could support with on-chip PHY
#ifndef CFG_TUD_MAX_SPEED
#define CFG_TUD_MAX_SPEED BOARD_TUD_MAX_SPEED
#endif

//--------------------------------------------------------------------
// DEVICE CONFIGURATION
//--------------------------------------------------------------------

#ifndef CFG_TUD_ENDPOINT0_SIZE
#define CFG_TUD_ENDPOINT0_SIZE 64
#endif

//------------- CLASS -------------//
#ifndef CFG_TUD_CDC
#define CFG_TUD_CDC 1
#endif
#ifndef CFG_TUD_MSC
#define CFG_TUD_MSC 0
#endif
#ifndef CFG_TUD_HID
#define CFG_TUD_HID 0
#endif
#ifndef CFG_TUD_MIDI
#define CFG_TUD_MIDI 0
#endif
#ifndef CFG_TUD_VENDOR
#define CFG_TUD_VENDOR 0
#endif
#ifndef CFG_TUD_AUDIO
#define CFG_TUD_AUDIO 1
#endif

#ifndef CFG_TUD_AUDIO_VERSION
#define CFG_TUD_AUDIO_VERSION AUDIO_V1
#endif

// Audio Class Configuration
// Function descriptor length - calculated for stereo speaker (2 channel output)
// Includes IAD, AC interface, Clock Source, Input Terminal, Output Terminal,
// AS interfaces (2), Type I Format, ISO EP, and CS ISO EP descriptors
#ifndef CFG_TUD_AUDIO_FUNC_1_DESC_LEN
#define CFG_TUD_AUDIO_FUNC_1_DESC_LEN (8 + 9 + 9 + 8 + 17 + 12 + 9 + 9 + 16 + 6 + 7 + 8)
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_N_AS_INT
#define CFG_TUD_AUDIO_FUNC_1_N_AS_INT 1
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_CTRL_N_CHANNELS_TX
#define CFG_TUD_AUDIO_FUNC_1_CTRL_N_CHANNELS_TX 0
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_CTRL_N_CHANNELS_RX
#define CFG_TUD_AUDIO_FUNC_1_CTRL_N_CHANNELS_RX 2
#endif

// Control request buffer size
#ifndef CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ
#define CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ 64
#endif

#ifndef CFG_TUD_AUDIO_ENABLE_EP_OUT
#define CFG_TUD_AUDIO_ENABLE_EP_OUT 1
#endif

// Audio format configuration - 48kHz, 24-bit, Stereo
#ifndef CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX
#define CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX 2
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX
#define CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX 2
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX
#define CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX 3
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX
#define CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX 24
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE
#define CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE 48000
#endif

// EP and buffer size - for 48kHz, stereo, 24-bit
// 48000 samples/sec * 2 channels * 3 bytes/sample = 288000 bytes/sec
// For 1ms frame: 288 bytes
#ifndef CFG_TUD_AUDIO_EP_SZ_OUT
#define CFG_TUD_AUDIO_EP_SZ_OUT 288
#endif

#ifndef CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX
#define CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX 3
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX
#define CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX 24
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX 288
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ 576
#endif

#ifdef __cplusplus
}
#endif

#endif // TUSB_CONFIG_H
