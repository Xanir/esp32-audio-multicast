# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

file(GLOB app_sources "src/*.cpp" "src/*.c")

# Get the library target name for the managed tinyusb component
idf_component_get_property(tusb_lib espressif__tinyusb COMPONENT_LIB)

# Register the main component with all sources including USB
idf_component_register(SRCS ${app_sources}
                       INCLUDE_DIRS "include" "${CMAKE_CURRENT_BINARY_DIR}"
                       REQUIRES soc nvs_flash tinyusb esp_phy esp_wifi esp_event esp_netif
                       PRIV_REQUIRES esp_driver_gpio)

# 3. CRITICAL: Add YOUR descriptor source file directly to the tinyusb library target.
# This forces the linker to use YOUR implementation of tud_descriptor_*_cb inside the library.
if(tusb_lib)
    # Add your config directory so the library sees your tusb_config.h
    target_include_directories(${tusb_lib} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

    target_sources(${tusb_lib} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/usb_descriptors.c")


    # 3. CRITICAL: Apply compile definitions to the LIBRARY, not just main
    # Your descriptors need CFG_TUD_AUDIO defined when they compile inside the lib
    target_compile_definitions(${tusb_lib} PUBLIC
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
endif()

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

# Generate a linker map for debugging
target_link_options(${COMPONENT_TARGET} PRIVATE
    "-Wl,-Map=${CMAKE_BINARY_DIR}/esp32_audio_multicast.map"
)
