#include "control.h"

// LM5177 hardware feedback setting, measured with tracking disconnected.
// The power-stage trimmer must stay fixed after calibration.
enum { FULL_SCALE_MV = 40000, START_MV = MIN_VOLTS * 1000,
       ARM_MS = 1000, RELEASE_MS = 30, SAMPLE_TIMEOUT_MS = 60 };
_Static_assert(MAX_VOLTS * 1000 <= FULL_SCALE_MV, "Setpoint exceeds feedback limit");

void Control_Init(Control *c, unsigned ab)
{
    *c = (Control){.target_v = MIN_VOLTS, .command_mv = START_MV,
                   .previous_ab = ab, .vdda_mv = 3300};
}

// PB0 = A, PB1 = B. One full quadrature cycle per PEC11R detent.
// Backtracking cancels contact bounce. Reject a skipped state.
static void rotate(Control *c, unsigned ab)
{
    // With pull-ups, A closing before B gives 3 -> 2 -> 0 -> 1 -> 3.
    static const int8_t delta[16] = {
         0,  1, -1,  0,
        -1,  0,  0,  1,
         1,  0,  0, -1,
         0, -1,  1,  0
    };
    unsigned old = c->previous_ab;
    c->previous_ab = ab;
    if ((old ^ ab) == 3) {
        c->edges = 0;
        return;
    }
    c->edges += delta[4 * old + ab];
    if (c->edges == 4 || c->edges == -4) {
        int next = c->target_v + c->edges / 4;
        if (next >= MIN_VOLTS && next <= MAX_VOLTS) c->target_v = next;
        c->edges = 0;
    }
}

void Control_Sample(Control *c, const Measurements *m)
{
    c->sample_ok = false;
    if (!m || m->vdda_mv < 3000 || m->vdda_mv > 3550) {
        if (c->state == RUNNING) c->state = SENSE_FAULT;
        return;
    }
    c->vdda_mv = m->vdda_mv;
    c->vout_mv = m->vout_mv;
    // R16/R17 set UVLO near 10.5 V. This is a bench input window.
    if (m->vin_mv < 11000 || m->vin_mv > 31000) {
        if (c->state == RUNNING) c->state = SUPPLY_FAULT;
        return;
    }
    c->sample_age = 0;
    c->sample_ok = true;
    if (c->state != RUNNING) return;

    // Retain the previous voltage ceiling during a commanded decrease.
    // As the measured output falls, tighten that ceiling monotonically.
    // Never learn a higher ceiling from an unexpectedly high measurement.
    uint32_t ceiling = c->command_mv + 1500;
    if (c->discharging && c->discharge_ceiling_mv > ceiling)
        ceiling = c->discharge_ceiling_mv;

    // Supervision only. Never increase drive to compensate for a lost sense lead.
    if (m->vout_mv > ceiling ||
        (c->running_ms >= 100 && m->vout_mv < 2000)) {
        c->state = TRACK_FAULT;
    } else if (m->vout_mv + 1500 >= c->command_mv) {
        c->mismatch_ms = 0;
    }
    if (c->discharging) {
        uint32_t measured_ceiling = m->vout_mv + 1500;
        if (measured_ceiling < c->discharge_ceiling_mv)
            c->discharge_ceiling_mv = measured_ceiling;
        if (m->vout_mv <= c->command_mv + 500) {
            c->discharging = false;
            c->discharge_ms = 0;
        }
    }
}

// Called every 1 ms, including during blocking OLED/USB operations.
void Control_Tick(Control *c, unsigned ab, bool pressed)
{
    rotate(c, ab);
    if (c->sample_age < SAMPLE_TIMEOUT_MS) ++c->sample_age;
    if (c->sample_age >= SAMPLE_TIMEOUT_MS) {
        c->sample_ok = false;
        if (c->state == RUNNING) c->state = SENSE_FAULT;
    }

    // A held switch at boot, or after a stop, cannot arm the converter.
    if (!pressed) {
        c->held_ms = 0;
        if (c->released_ms < RELEASE_MS) ++c->released_ms;
        if (c->released_ms == RELEASE_MS) c->ready = true;
    } else {
        c->released_ms = 0;
        if (c->ready && c->state != OFF) {
            c->state = OFF;
            c->ready = false;
        } else if (c->ready && ++c->held_ms == ARM_MS) {
            c->ready = false;
            if (!c->sample_ok) c->state = SUPPLY_FAULT;
            else if (c->vout_mv > 1000) c->state = TRACK_FAULT;
            else {
                c->state = RUNNING;
                c->running_ms = c->mismatch_ms = 0;
            }
        }
    }

    if (c->state != RUNNING) {
        c->command_mv = START_MV;
        c->discharging = false;
        c->discharge_ms = 0;
        return;
    }
    // Hold 5 V through startup, then slew at 10 V/s in either direction.
    if (c->running_ms < 100) {
        ++c->running_ms;
        return;
    }
    if (++c->mismatch_ms > 250) {
        c->state = TRACK_FAULT;
        return;
    }
    if (c->discharging && ++c->discharge_ms >= 60000) {
        c->state = DISCHARGE_FAULT;
        return;
    }
    uint32_t goal = (uint32_t)c->target_v * 1000;
    if (c->command_mv < goal) c->command_mv += 10;
    if (c->command_mv > goal) {
        if (!c->discharging) {
            c->discharging = true;
            c->discharge_ms = 0;
            c->discharge_ceiling_mv = c->command_mv + 1500;
        }
        c->command_mv -= 10;
    }
}

uint32_t Control_DacCode(const Control *c)
{
    // R15 = 10k, R16 || R17 = 5k. Nominal 10 uA SS source into
    // 10k || 5k adds 33.3 mV at ATRK (100 mV referred to PA5).
    uint32_t pa5_mv = (3000U * c->command_mv + FULL_SCALE_MV/2) / FULL_SCALE_MV - 100U;
    return (pa5_mv * 4095U + c->vdda_mv/2) / c->vdda_mv;
}
