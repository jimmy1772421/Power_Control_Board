#include "telemetry.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    Control c = {.target_v=20, .command_mv=19000, .state=RUNNING, .discharging=true};
    Measurements m = {.vin_mv=29022, .vout_mv=19800, .current_ma=123, .vdda_mv=3300};
    char b[512];
    size_t n = Telemetry_Format(b,sizeof b,7,1000,990,&m,&c);
    assert(n == strlen(b) && b[n-1] == '\n' && b[n-2] == '\r');
    puts(b);
    c.state = SENSE_FAULT;
    assert(Telemetry_Format(b,sizeof b,8,1100,990,NULL,&c));
    puts(b);
    assert(Telemetry_Format(b,8,9,1200,990,&m,&c) == 0);
    assert(b[0] == 0);
    m.vin_mv=m.vout_mv=m.current_ma=m.vdda_mv=0xffffffff;
    assert(Telemetry_Format(b,sizeof b,0xffffffff,0xffffffff,0xffffffff,&m,&c));
    puts(b);
    assert(!Telemetry_Format(NULL,512,0,0,0,&m,&c));
    assert(!Telemetry_Format(b,sizeof b,0,0,0,&m,NULL));
}
