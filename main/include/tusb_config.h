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

#ifndef CFG_TUSB_OS
#define CFG_TUSB_OS OPT_OS_FREERTOS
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
#define CFG_TUD_CDC 0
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
// Function descriptor length for UAC 1.0 stereo speaker (2 ch OUT with Feature Unit)
// = IAD(8) + StdAC(9) + CS AC Hdr(9) + IT(12) + FU(10) + OT(9)
//   + StdAS Alt0(9) + StdAS Alt1(9) + AS Gen(7) + FormatType(11) + EP(9) + CS EP(7)
// Function descriptor length = total config - 9-byte config descriptor
// = 118 - 9 = 109 (IAD + all audio IFs + class-specific + EPs)
// TinyUSB subtracts TUD_AUDIO_DESC_IAD_LEN (8) internally when computing
// bounds from the AC interface pointer, so this value must NOT include
// the config descriptor; it starts from the IAD.
#ifndef CFG_TUD_AUDIO_FUNC_1_DESC_LEN
#define CFG_TUD_AUDIO_FUNC_1_DESC_LEN 109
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

// Audio format configuration - 48kHz, 16-bit, Stereo
#ifndef CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX
#define CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX 2
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX
#define CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX 2
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX
#define CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX 2
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX
#define CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX 16
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE
#define CFG_TUD_AUDIO_FUNC_1_SAMPLE_RATE 48000
#endif

// EP and buffer size - for 48kHz, stereo, 16-bit
// 48000 samples/sec * 2 channels * 2 bytes/sample = 192000 bytes/sec
// For 1ms frame: 192 bytes
#define CFG_TUD_AUDIO_EP_SZ_IN      192
#define CFG_TUD_AUDIO_EP_SZ_OUT     192

#ifndef CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX
#define CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX 2
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX
#define CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX 16
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX 192
#endif
#ifndef CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ 384
#endif

#ifdef __cplusplus
}
#endif

#endif // TUSB_CONFIG_H
