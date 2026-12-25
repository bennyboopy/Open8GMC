#include "open8gmc/throttle.h"

#include <math.h>
#include <stddef.h>

static double clamp(double x, double min, double max)
{
    return fmin(fmax(x, min), max);
}

static bool in_range(double x, double min, double max)
{
    return isfinite(x) && x >= min && x <= max;
}

static bool normalize(Open8gmcPositionCalibration c, Open8gmcPositionSample s, double *out)
{
    if (!s.valid || !isfinite(c.electrical_min_v) || !isfinite(c.electrical_max_v) ||
        !in_range(c.closed_v, c.electrical_min_v, c.electrical_max_v) ||
        !in_range(c.open_v, c.electrical_min_v, c.electrical_max_v) ||
        !in_range(s.volts, c.electrical_min_v, c.electrical_max_v)) {
        return false;
    }
    double span = c.open_v - c.closed_v;
    if (!isfinite(span) || span == 0) {
        return false;
    }
    *out = (s.volts - c.closed_v) / span;
    return in_range(*out, 0, 1);
}

static void inhibit(Open8gmcThrottle *s, Open8gmcFirmware *fw, bool latch)
{
    s->state = latch ? OPEN8GMC_THROTTLE_LATCHED : OPEN8GMC_THROTTLE_INHIBITED;
    s->effort_valid = false;
    s->effort = 0;
    s->integral = 0;
    if (latch) {
        open8gmc_report_fault(fw);
    } else {
        open8gmc_enter_safe_state(fw);
    }
}

void open8gmc_throttle_step(Open8gmcThrottle *s, Open8gmcFirmware *fw,
                            Open8gmcThrottleConfig c, Open8gmcThrottleInput in)
{
    if (s->state == OPEN8GMC_THROTTLE_LATCHED || in.reset || in.driver_fault ||
        fw->faults != OPEN8GMC_FAULT_NONE || !fw->outputs_confirmed_disabled) {
        inhibit(s, fw, true);
        return;
    }
    if (!isfinite(c.max_step_s) || !in_range(in.dt_s, 0, c.max_step_s) || in.dt_s == 0 ||
        (s->have_step && (in.now_us <= s->last_step_us ||
                          fabs(in.dt_s - (double)(in.now_us - s->last_step_us) / 1000000.0)
                              > 0.0000005))) {
        inhibit(s, fw, true);
        return;
    }
    s->have_step = true;
    s->last_step_us = in.now_us;
    if (!in.target_valid) {
        inhibit(s, fw, s->state == OPEN8GMC_THROTTLE_TRACKING);
        return;
    }

    double ratio[4];
    uint64_t earliest = in.now_us, latest = 0;
    for (size_t i = 0; i < 4; ++i) {
        Open8gmcPositionSample sample = in.samples[i];
        if (sample.timestamp_us > in.now_us || in.now_us - sample.timestamp_us > c.max_age_us ||
            !normalize(c.calibration[i], sample, &ratio[i])) {
            inhibit(s, fw, true);
            return;
        }
        if (sample.timestamp_us < earliest) {
            earliest = sample.timestamp_us;
        }
        if (sample.timestamp_us > latest) {
            latest = sample.timestamp_us;
        }
    }
    if (latest - earliest > c.max_skew_us ||
        !in_range(c.agreement, 0, 1) || !in_range(c.tracking_error, 0, 1) ||
        fabs(ratio[0] - ratio[1]) > c.agreement || fabs(ratio[2] - ratio[3]) > c.agreement ||
        !in_range(in.permitted_target, 0, 1) || !isfinite(c.slew_per_s) || c.slew_per_s <= 0 ||
        !isfinite(c.plant_rate_per_s) || c.plant_rate_per_s <= 0 ||
        !isfinite(c.kp) || c.kp < 0 || !isfinite(c.ki) || c.ki < 0) {
        inhibit(s, fw, true);
        return;
    }

    s->pedal = ratio[0];
    if (s->state == OPEN8GMC_THROTTLE_INHIBITED) {
        s->target = ratio[2];
        s->plant_position = ratio[2];
        s->state = OPEN8GMC_THROTTLE_READY;
        return;
    }
    if (fabs(s->target - ratio[2]) > c.tracking_error) {
        inhibit(s, fw, true);
        return;
    }

    double slew = c.slew_per_s * in.dt_s;
    double rate = c.plant_rate_per_s * in.dt_s;
    double target = s->target + clamp(in.permitted_target - s->target, -slew, slew);
    double error = target - ratio[2];
    double integral = s->integral + error * in.dt_s * c.ki;
    double proposed = error * c.kp + integral;
    if (!isfinite(slew) || !isfinite(rate) || !isfinite(proposed)) {
        inhibit(s, fw, true);
        return;
    }
    /* Limit this step's effort independently of the state carried forward.
     * While saturated, let the stored integral unwind only as far as zero. */
    if (fabs(proposed) > 1) {
        integral = clamp(integral, fmin(0, s->integral), fmax(0, s->integral));
    }
    s->integral = integral;
    s->target = target;
    s->effort = clamp(proposed, -1, 1);
    s->plant_position = clamp(s->plant_position + s->effort * rate, 0, 1);
    s->effort_valid = true;
    s->state = OPEN8GMC_THROTTLE_TRACKING;
}
