#ifndef OPEN8GMC_THROTTLE_H
#define OPEN8GMC_THROTTLE_H

#include "open8gmc/firmware.h"
#include <stdint.h>

typedef struct {
    double electrical_min_v, electrical_max_v, closed_v, open_v;
} Open8gmcPositionCalibration;

typedef struct {
    double volts;
    uint64_t timestamp_us;
    bool valid;
} Open8gmcPositionSample;

typedef struct {
    Open8gmcPositionCalibration calibration[4]; /* APP1, APP2, TPS1, TPS2 */
    double agreement, tracking_error, slew_per_s, kp, ki, plant_rate_per_s, max_step_s;
    uint64_t max_age_us, max_skew_us;
} Open8gmcThrottleConfig;

typedef struct {
    Open8gmcPositionSample samples[4];
    uint64_t now_us;
    double dt_s, permitted_target;
    bool target_valid, driver_fault, reset;
} Open8gmcThrottleInput;

typedef enum {
    OPEN8GMC_THROTTLE_INHIBITED, OPEN8GMC_THROTTLE_READY,
    OPEN8GMC_THROTTLE_TRACKING, OPEN8GMC_THROTTLE_LATCHED
} Open8gmcThrottleState;

typedef struct {
    Open8gmcThrottleState state;
    double pedal, target, effort, plant_position, integral;
    bool effort_valid;
    bool have_step;
    uint64_t last_step_us;
} Open8gmcThrottle;

/* Zero-initialize state and initialize firmware before serialized calls.
 * The firmware fault latch and disable confirmation take precedence.
 * After the first call, dt_s must match the elapsed monotonic microseconds
 * within half a microsecond. Reinitialization is explicit. */
void open8gmc_throttle_step(Open8gmcThrottle *state, Open8gmcFirmware *firmware,
                            Open8gmcThrottleConfig config, Open8gmcThrottleInput input);

#endif
