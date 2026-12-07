#include "open8gmc/throttle.h"

#include <assert.h>
#include <math.h>

static bool disable(void *context)
{
    ++*(unsigned int *)context;
    return true;
}

int main(void)
{
    unsigned int requests = 0;
    Open8gmcFirmware fw;
    assert(open8gmc_init(&fw, (Open8gmcHal){&requests, disable}));
    Open8gmcThrottleConfig c = {
        .calibration = {{0, 5, 0.5, 4.5}, {0, 5, 0.25, 2.25},
                        {0, 5, 0.5, 4.5}, {0, 5, 4.5, 0.5}},
        .agreement = 0.05, .tracking_error = 0.4, .slew_per_s = 2,
        .kp = 10, .ki = 5, .plant_rate_per_s = 1, .max_step_s = 0.1,
        .max_age_us = 10, .max_skew_us = 2
    };
    Open8gmcThrottleInput input = {
        .samples = {{2.5, 100, true}, {1.25, 100, true},
                    {0.5, 100, true}, {4.5, 100, true}},
        .now_us = 105, .dt_s = 0.1, .permitted_target = 0.8, .target_valid = true
    };
    Open8gmcThrottle state = {0};
    open8gmc_throttle_step(&state, &fw, c, input);
    assert(state.state == OPEN8GMC_THROTTLE_READY && state.pedal == 0.5 && !state.effort_valid);
    open8gmc_throttle_step(&state, &fw, c, input);
    assert(state.state == OPEN8GMC_THROTTLE_TRACKING);
    assert(state.target == 0.2 && state.effort == 1 && state.integral == 0);
    assert(fabs(state.plant_position - 0.1) < 1e-12);
    Open8gmcThrottle tracking = state;
    input.samples[1].volts = 2.25;
    open8gmc_throttle_step(&state, &fw, c, input);
    assert(state.state == OPEN8GMC_THROTTLE_LATCHED && !state.effort_valid);
    input.samples[1].volts = 1.25;
    open8gmc_throttle_step(&state, &fw, c, input);
    assert(state.state == OPEN8GMC_THROTTLE_LATCHED && requests == 3);

    for (int fault = 0; fault < 8; ++fault) {
        state = tracking;
        Open8gmcThrottleInput in = input;
        Open8gmcThrottleConfig config = c;
        switch (fault) {
        case 0: in.now_us = 111; break;
        case 1: in.samples[2].timestamp_us = 97; break;
        case 2: in.samples[3].volts = 5.1; break;
        case 3: in.dt_s = 0; break;
        case 4: in.driver_fault = true; break;
        case 5: in.reset = true; break;
        case 6: config.calibration[3].open_v = config.calibration[3].closed_v; break;
        case 7: state.target = 0.9; break;
        }
        open8gmc_throttle_step(&state, &fw, config, in);
        assert(state.state == OPEN8GMC_THROTTLE_LATCHED && !state.effort_valid);
    }
    return 0;
}
