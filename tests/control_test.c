// gcc -std=c11 -Wall -Wextra -Werror -ICore/Inc tests/control_test.c Core/Src/control.c -o /tmp/test && /tmp/test
#include "control.h"
#include <assert.h>
#include <stdio.h>

static Control c;
static Measurements sample = {.vdda_mv=3300, .vin_mv=29000};

static void ticks(int count, bool down)
{
    while (count--) {
        Control_Sample(&c, &sample);
        Control_Tick(&c, 3, down);
    }
}

static void turn(int dir)
{
    unsigned first = dir > 0 ? 2U : 1U;
    Control_Tick(&c, first, false);
    Control_Tick(&c, 3, false); // contact bounce
    Control_Tick(&c, first, false);
    Control_Tick(&c, 0, false);
    Control_Tick(&c, 3-first, false);
    Control_Tick(&c, 3, false);
}

static void start(void)
{
    Control_Init(&c, 3);
    sample.vin_mv = 29000;
    sample.vout_mv = 0;
    ticks(40, false);
    ticks(999, true);
    assert(c.state == OFF);
    ticks(1, true);
    assert(c.state == RUNNING && c.command_mv == 5000);
    sample.vout_mv = 5000;
    ticks(100, false);
}

int main(void)
{
    Control_Init(&c, 3);
    ticks(2000, true);
    assert(c.state == OFF && c.target_v == 5);
    ticks(50, false);
    ticks(50, true);
    assert(c.state == OFF);
    turn(1);
    assert(c.target_v == 6);
    turn(-1);
    assert(c.target_v == 5);
    Control_Tick(&c, 0, false);
    Control_Tick(&c, 3, false);
    assert(c.target_v == 5);
    for (int i=0; i<60; i++) turn(1);
    assert(c.target_v == 40);
    for (int i=0; i<60; i++) turn(-1);
    assert(c.target_v == 5);
    for (unsigned v=5; v<=40; ++v) {
        c.command_mv = 1000*v;
        int pa5 = (int)((Control_DacCode(&c)*3300+2047)/4095);
        assert(pa5 == (int)v*75-100);
    }

    start();
    turn(1);
    assert(c.target_v == 6);
    ticks(100, false);
    assert(c.command_mv == 6000);
    sample.vout_mv = 6000;
    turn(-1);
    ticks(100, false);
    assert(c.command_mv == 5000);
    ticks(1, true);
    assert(c.state == OFF);
    ticks(1500, true);
    assert(c.state == OFF);

    start();
    for (int i=0; i<60; ++i) Control_Tick(&c,3,false);
    assert(c.state == SENSE_FAULT);
    ticks(100, false);
    assert(c.state == SENSE_FAULT);
    ticks(1, true);
    assert(c.state == OFF);
    start();
    Control_Sample(&c, NULL);
    assert(c.state == SENSE_FAULT);
    start();
    sample.vout_mv = 10000;
    ticks(1, false);
    assert(c.state == TRACK_FAULT);
    start();
    sample.vout_mv = 0;
    ticks(1, false);
    assert(c.state == TRACK_FAULT);
    start();
    sample.vin_mv = 9000;
    ticks(1, false);
    assert(c.state == SUPPLY_FAULT);
    start();
    sample.vout_mv = 3000;
    ticks(260, false);
    assert(c.state == TRACK_FAULT);
    start();
    ticks(1, true);
    ticks(50, false);
    ticks(1000, true);
    assert(c.state == TRACK_FAULT); // residual voltage prevents restart
    // Sweep both directions, modeling a converter following the DAC with
    // feedback sampled every 16 ms during a display update.
    start();
    for (int dir=1; dir>=-1; dir-=2) {
        for (int step=0; step<35; ++step) {
            turn(dir);
            for (int i=0; i<112; ++i) {
                if (i%16 == 0) {
                    sample.vout_mv = c.command_mv;
                    Control_Sample(&c, &sample);
                }
                Control_Tick(&c, 3, false);
                assert(c.state == RUNNING);
            }
            assert(c.command_mv == (unsigned)c.target_v * 1000);
        }
        assert(c.target_v == (dir > 0 ? 40 : 5));
    }
    puts("control tests passed");
}
