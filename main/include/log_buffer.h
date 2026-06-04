#ifndef LOG_BUFFER_H
#define LOG_BUFFER_H

#include <stddef.h>
#include "esp_log.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize the log buffer and redirect ESP_LOG output.
 * Call this early in app_main() before any logging occurs.
 * @param buffer_size Size of ring buffer in bytes (default 16KB)
 */
void log_buffer_init(size_t buffer_size);

/**
 * Get all logs currently in the ring buffer.
 * @param out_buffer Buffer to copy logs into (caller allocates)
 * @param max_len Maximum bytes to copy
 * @return Number of bytes copied
 */
size_t log_buffer_get(char* out_buffer, size_t max_len);

/**
 * Get the current size of buffered logs.
 * @return Number of bytes of log data available
 */
size_t log_buffer_size(void);

/**
 * Clear the log buffer.
 */
void log_buffer_clear(void);

#ifdef __cplusplus
}
#endif

#endif // LOG_BUFFER_H
