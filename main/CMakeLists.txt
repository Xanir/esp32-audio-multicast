# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

file(GLOB app_sources "src/*.cpp" "src/*.c")

# Get the library target name for the managed tinyusb component
idf_component_get_property(tusb_lib espressif__tinyusb COMPONENT_LIB)

# Register the main component with all sources including USB
idf_component_register(SRCS ${app_sources}
                       INCLUDE_DIRS "include" "${CMAKE_CURRENT_BINARY_DIR}"
                       REQUIRES soc nvs_flash espressif__tinyusb esp_wifi esp_event esp_netif
                       PRIV_REQUIRES esp_driver_gpio)

# Ensure CFG_TUD_AUDIO is defined project-wide before any TinyUSB headers
# (avoids tusb_option.h defaulting it to 0 in C++26 mode)
target_compile_definitions(${COMPONENT_TARGET} PUBLIC
    CFG_TUD_AUDIO=1
    CFG_TUD_AUDIO_VERSION=0x0100
    CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_RX=2
    CFG_TUD_AUDIO_FUNC_1_CHANNEL_PER_FIFO_RX=2
    CFG_TUD_AUDIO_FUNC_1_N_BYTES_PER_SAMPLE_RX=2
    CFG_TUD_AUDIO_FUNC_1_RESOLUTION_RX=16
    CFG_TUD_AUDIO_FUNC_1_FORMAT_1_N_BYTES_PER_SAMPLE_RX=2
    CFG_TUD_AUDIO_FUNC_1_FORMAT_1_RESOLUTION_RX=16
    CFG_TUD_AUDIO_EP_SZ_OUT=192
    CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX=192
    CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ=384
    CFG_TUD_AUDIO_FUNC_1_DESC_LEN=109
    CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ=64
    CFG_TUD_AUDIO_ENABLE_EP_OUT=1
)

# Suppress volatile deprecation warning in osal_none.h (TinyUSB managed component)
# Use a generator expression to apply this flag ONLY to C++ files.
target_compile_options(${COMPONENT_TARGET} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-volatile>
)

# Add our 'main/include' directory to the include path of the tinyusb library
if(tusb_lib)
    target_include_directories(${tusb_lib} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
endif()

# Global compile definitions — needed by TinyUSB core component (espressif__tinyusb)
# which is a transitive dependency and won't see PUBLIC definitions from main.
add_compile_definitions(CFG_TUD_AUDIO=1)

# Bullshit required becuase TinyUSB libraries code takes priority over any and all overrides
# Redirect TinyUSB's weak symbol calls to your wrapped functions
target_link_options(${COMPONENT_TARGET} PRIVATE
    "-Wl,-Map=${CMAKE_BINARY_DIR}/esp32_audio_multicast.map"
    "-Wl,--wrap=tud_descriptor_device_cb"
    "-Wl,--wrap=tud_descriptor_configuration_cb"
    "-Wl,--wrap=tud_descriptor_string_cb"
)
