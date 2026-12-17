#ifndef POWER_CONTROL_H
#define POWER_CONTROL_H

#include "measurements.h"

enum { MIN_VOLTS = 5, MAX_VOLTS = 40 };
typedef enum { OFF, RUNNING, SUPPLY_FAULT, SENSE_FAULT, TRACK_FAULT, DISPLAY_FAULT, DISCHARGE_FAULT } OutputState;

typedef struct {
    OutputState state;
    int target_v;
    int edges;
    unsigned previous_ab;
    unsigned held_ms, released_ms, sample_age, running_ms, mismatch_ms;
    bool ready, sample_ok, discharging;
    unsigned discharge_ms;
    uint32_t discharge_ceiling_mv;
    uint32_t command_mv, vdda_mv, vout_mv;
} Control;

void Control_Init(Control *c, unsigned ab);
void Control_Sample(Control *c, const Measurements *m);
void Control_Tick(Control *c, unsigned ab, bool pressed);
uint32_t Control_DacCode(const Control *c);

#endif
