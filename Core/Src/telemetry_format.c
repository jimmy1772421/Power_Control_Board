#include "telemetry.h"
#include <stdio.h>

static const char *status(const Control *c)
{
    switch(c->state) {
        case OFF: return "OFF";
        case RUNNING: return c->discharging ? "FALL" : "ON";
        case SUPPLY_FAULT: return "VIN_ERR";
        case SENSE_FAULT: return "ADC_ERR";
        case TRACK_FAULT: return "OUT_ERR";
        case DISPLAY_FAULT: return "OLED_ERR";
        case DISCHARGE_FAULT: return "DRAIN_ERR";
        default: return "UNKNOWN";
    }
}

size_t Telemetry_Format(char *buffer, size_t capacity, uint32_t sequence,
                        uint32_t now, uint32_t sample_ms,
                        const Measurements *m, const Control *c)
{
    if (!buffer || !capacity || !c) return 0;
    char values[180] = "null";
    if (m) {
        int n = snprintf(values, sizeof values,
            "{\"vin_mv\":%lu,\"vout_mv\":%lu,\"iout_ma\":%lu,\"vdda_mv\":%lu}",
            (unsigned long)m->vin_mv, (unsigned long)m->vout_mv,
            (unsigned long)m->current_ma, (unsigned long)m->vdda_mv);
        if (n < 0 || (size_t)n >= sizeof values) return 0;
    }
    int n = snprintf(buffer, capacity,
        "{\"v\":1,\"seq\":%lu,\"ms\":%lu,\"sample_ms\":%lu,"
        "\"set_mv\":%lu,\"command_mv\":%lu,\"state\":\"%s\","
        "\"enabled\":%s,\"measurements\":%s}\r\n",
        (unsigned long)sequence, (unsigned long)now, (unsigned long)sample_ms,
        (unsigned long)c->target_v * 1000UL, (unsigned long)c->command_mv,
        status(c), c->state == RUNNING ? "true" : "false", values);
    if (n < 0 || (size_t)n >= capacity) {
        buffer[0] = '\0';
        return 0;
    }
    return (size_t)n;
}
