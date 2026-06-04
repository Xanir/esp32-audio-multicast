#include "log_buffer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

static const char* TAG = "LogBuffer";

// Ring buffer for logs
static char* log_ring_buffer = NULL;
static size_t log_buffer_capacity = 0;
static size_t log_write_pos = 0;
static size_t log_data_size = 0;  // Actual data in buffer
static SemaphoreHandle_t log_mutex = NULL;

// Original vprintf function to chain to
static vprintf_like_t original_vprintf = NULL;

// Custom vprintf that captures logs to ring buffer
static int log_vprintf(const char* fmt, va_list args) {
    // First, call the original handler so logs still go to UART
    int ret = 0;
    if (original_vprintf) {
        va_list args_copy;
        va_copy(args_copy, args);
        ret = original_vprintf(fmt, args_copy);
        va_end(args_copy);
    }

    // Now also store in our ring buffer
    if (log_ring_buffer && log_mutex) {
        char temp_buf[256];  // Temp buffer for formatting
        int len = vsnprintf(temp_buf, sizeof(temp_buf), fmt, args);
        
        if (len > 0) {
            if (len >= (int)sizeof(temp_buf)) {
                len = sizeof(temp_buf) - 1;  // Truncated
            }

            if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                // Write to ring buffer
                for (int i = 0; i < len; i++) {
                    log_ring_buffer[log_write_pos] = temp_buf[i];
                    log_write_pos = (log_write_pos + 1) % log_buffer_capacity;
                }
                
                // Update data size (cap at capacity)
                log_data_size += len;
                if (log_data_size > log_buffer_capacity) {
                    log_data_size = log_buffer_capacity;
                }
                
                xSemaphoreGive(log_mutex);
            }
        }
    }

    return ret;
}

extern "C" {

void log_buffer_init(size_t buffer_size) {
    if (log_ring_buffer != NULL) {
        return;  // Already initialized
    }

    log_buffer_capacity = buffer_size;
    log_ring_buffer = (char*)malloc(buffer_size);
    if (!log_ring_buffer) {
        printf("Failed to allocate log buffer\n");
        return;
    }
    
    memset(log_ring_buffer, 0, buffer_size);
    log_write_pos = 0;
    log_data_size = 0;

    log_mutex = xSemaphoreCreateMutex();
    if (!log_mutex) {
        free(log_ring_buffer);
        log_ring_buffer = NULL;
        printf("Failed to create log mutex\n");
        return;
    }

    // Redirect ESP_LOG output to our custom handler
    original_vprintf = esp_log_set_vprintf(log_vprintf);
    
    ESP_LOGI(TAG, "Log buffer initialized (%d bytes)", (int)buffer_size);
}

size_t log_buffer_get(char* out_buffer, size_t max_len) {
    if (!log_ring_buffer || !log_mutex || !out_buffer || max_len == 0) {
        return 0;
    }

    size_t copied = 0;
    
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        size_t data_to_copy = (log_data_size < max_len - 1) ? log_data_size : max_len - 1;
        
        if (data_to_copy > 0) {
            // Calculate read start position
            size_t read_pos;
            if (log_data_size >= log_buffer_capacity) {
                // Buffer has wrapped, read from write_pos (oldest data)
                read_pos = log_write_pos;
            } else {
                // Buffer hasn't wrapped, read from beginning
                read_pos = 0;
            }
            
            // Copy data out
            for (size_t i = 0; i < data_to_copy; i++) {
                out_buffer[i] = log_ring_buffer[read_pos];
                read_pos = (read_pos + 1) % log_buffer_capacity;
            }
            copied = data_to_copy;
        }
        
        out_buffer[copied] = '\0';  // Null terminate
        xSemaphoreGive(log_mutex);
    }

    return copied;
}

size_t log_buffer_size(void) {
    if (!log_mutex) return 0;
    
    size_t size = 0;
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        size = log_data_size;
        xSemaphoreGive(log_mutex);
    }
    return size;
}

void log_buffer_clear(void) {
    if (!log_ring_buffer || !log_mutex) return;
    
    if (xSemaphoreTake(log_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        memset(log_ring_buffer, 0, log_buffer_capacity);
        log_write_pos = 0;
        log_data_size = 0;
        xSemaphoreGive(log_mutex);
    }
}

} // extern "C"
