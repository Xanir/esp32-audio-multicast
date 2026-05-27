#pragma once

// Audio settings (application-level constants only)
// TinyUSB class driver configuration (CFG_TUD_AUDIO_*) lives exclusively in
// tusb_config.h so it is visible to both the TinyUSB library and application code.
// Redefining those macros here would silently override the correct values.
#define AUDIO_SAMPLE_RATE 48000
#define AUDIO_CHANNELS 2
#define AUDIO_BIT_DEPTH 16
