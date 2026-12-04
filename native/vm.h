#pragma once
#include <stddef.h>
#include <stdint.h>
/* Executes one trusted, packaged global script and drains pending jobs.
 * Zero indicates success. The caller owns the buffer throughout the call. */
__attribute__((visibility("default")))
int cqj_run_bytecode(const uint8_t *data, size_t length);
