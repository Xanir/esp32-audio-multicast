# This file was automatically generated for projects
# without default 'CMakeLists.txt' file.

file(GLOB app_sources "src/*.cpp")

# Register the main component
idf_component_register(SRCS ${app_sources}
                       INCLUDE_DIRS "include" "${CMAKE_CURRENT_BINARY_DIR}"
                       REQUIRES soc nvs_flash esp_phy esp_wifi esp_event esp_netif
                       PRIV_REQUIRES esp_driver_gpio)

# Suppress volatile deprecation warning in osal_none.h (TinyUSB managed component)
# Use a generator expression to apply this flag ONLY to C++ files.
target_compile_options(${COMPONENT_TARGET} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-volatile>
)

# Generate a linker map for debugging
target_link_options(${COMPONENT_TARGET} PRIVATE
    "-Wl,-Map=${CMAKE_BINARY_DIR}/esp32_audio_multicast.map"
)
