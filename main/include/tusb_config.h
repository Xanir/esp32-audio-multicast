// TinyUSB Configuration Header
#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

// Board specific configuration
#define CFG_TUSB_MCU OPT_MCU_ESP32S3

// RHPort number used for device
#define BOARD_TUD_RHPORT 0

// RHPort max operational speed
#define BOARD_TUD_MAX_SPEED OPT_MODE_FULL_SPEED

//--------------------------------------------------------------------
// COMMON CONFIGURATION
//--------------------------------------------------------------------

// Defined by compiler flags
#ifndef CFG_TUSB_DEBUG
#define CFG_TUSB_DEBUG 0
#endif

// Enable Device stack
#define CFG_TUD_ENABLED 1

// Default is max speed that hardware controller could support with on-chip PHY
#define CFG_TUD_MAX_SPEED BOARD_TUD_MAX_SPEED

//--------------------------------------------------------------------
// DEVICE CONFIGURATION
//--------------------------------------------------------------------

#ifndef CFG_TUD_ENDPOINT0_SIZE
#define CFG_TUD_ENDPOINT0_SIZE 64
#endif

//------------- CLASS -------------//
#define CFG_TUD_CDC 0
#define CFG_TUD_MSC 0
#define CFG_TUD_HID 0
#define CFG_TUD_MIDI 0
#define CFG_TUD_VENDOR 0
#define CFG_TUD_AUDIO 1

// Audio Class Configuration
// Function descriptor length - calculated for stereo speaker (2 channel output)
// Includes IAD, AC interface, Clock Source, Input Terminal, Output Terminal, Feature Unit,
// AS interfaces (2), Type I Format, ISO EP, and CS ISO EP descriptors
#define CFG_TUD_AUDIO_FUNC_1_DESC_LEN (8 + 9 + 9 + 8 + 17 + 12 + 18 + 9 + 9 + 16 + 6 + 7 + 8)
#define CFG_TUD_AUDIO_FUNC_1_N_AS_INT 1
#define CFG_TUD_AUDIO_FUNC_1_CTRL_N_CHANNELS_TX 0
#define CFG_TUD_AUDIO_FUNC_1_CTRL_N_CHANNELS_RX 2

// Control request buffer size
#define CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ 64

#define CFG_TUD_AUDIO_ENABLE_EP_OUT 1
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ 192
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX 192

// Audio format configuration - 48kHz, 16-bit, Stereo
#define CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX 2
#define CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX 2
#define CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX 2
#define CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX 16
#define CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE 48000

// EP and buffer size - for 48kHz, stereo, 16-bit
// 48000 samples/sec * 2 channels * 2 bytes/sample = 192000 bytes/sec
// For 1ms frame: 192 bytes
#ifndef CFG_TUD_AUDIO_EP_SZ_OUT
#define CFG_TUD_AUDIO_EP_SZ_OUT 192
#endif

#define CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX 2
#define CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX 16
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX CFG_TUD_AUDIO_EP_SZ_OUT
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ (CFG_TUD_AUDIO_EP_SZ_OUT * 2)

#ifdef __cplusplus
}
#endif

#endif // TUSB_CONFIG_H
