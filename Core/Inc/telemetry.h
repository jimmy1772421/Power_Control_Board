#ifndef POWER_CONTROL_BOARD_TELEMETRY_H
#define POWER_CONTROL_BOARD_TELEMETRY_H
#include <stddef.h>
#include "control.h"

// Caller takes a coherent Control snapshot. NULL measurements means invalid.
size_t Telemetry_Format(char *buffer, size_t capacity, uint32_t sequence,
                        uint32_t now, uint32_t sample_ms,
                        const Measurements *m, const Control *c);
// Nonblocking. Drops this frame if disconnected or USB is busy.
bool Telemetry_Send(uint32_t now, uint32_t sample_ms,
                    const Measurements *m, const Control *c);
#endif
