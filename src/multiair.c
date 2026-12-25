#include "open8gmc/multiair.h"

#include <math.h>

enum { CYCLE_MDEG = 720000 };

static bool fresh(uint64_t timestamp_us, uint64_t now_us, uint64_t max_age_us)
{
    return timestamp_us <= now_us && now_us - timestamp_us <= max_age_us;
}

bool open8gmc_multiair_observation_valid(Open8gmcMultiAirObservation sample,
                                        uint64_t now_us, uint64_t max_age_us)
{
    return sample.valid && fresh(sample.timestamp_us, now_us, max_age_us) &&
           sample.cycle_mdeg < CYCLE_MDEG && isfinite(sample.lift_m) && sample.lift_m >= 0;
}

bool open8gmc_multiair_time_us(unsigned int span_mdeg, double rpm, uint64_t *duration_us)
{
    if (!duration_us) {
        return false;
    }
    *duration_us = 0;
    if (!span_mdeg || span_mdeg > CYCLE_MDEG || !isfinite(rpm)) {
        return false;
    }
    /* 60,000,000 us/rev divided by 360,000 mdeg/rev gives 500/3.
     * Bound both the division and the integer cast, including tiny RPM. */
    double at_one_rpm = span_mdeg * 500.0 / 3.0;
    if (rpm <= at_one_rpm / 0x1p64 || rpm > at_one_rpm) {
        return false;
    }
    double rounded = round(at_one_rpm / rpm);
    if (rounded >= 0x1p64) {
        return false;
    }
    *duration_us = (uint64_t)rounded;
    return true;
}

bool open8gmc_multiair_angle_mdeg(uint64_t duration_us, double rpm, unsigned int *span_mdeg)
{
    if (!span_mdeg) {
        return false;
    }
    *span_mdeg = 0;
    double us = (double)duration_us;
    if (!duration_us || !isfinite(rpm) || rpm <= 0 || rpm > 120000000.0 / us) {
        return false;
    }
    double angle = us * rpm * 3.0 / 500.0;
    if (angle < 1 || angle > CYCLE_MDEG) {
        return false;
    }
    *span_mdeg = (unsigned int)round(angle);
    return true;
}

static bool owns_channel(const Open8gmcEtpuResources *resources, Open8gmcEtpuMapping mapping)
{
    if (!resources || !mapping.native_channel_resolved ||
        mapping.native_channel >= OPEN8GMC_ETPU_CHANNEL_COUNT) {
        return false;
    }
    Open8gmcEtpuOwner owner = resources->channels[mapping.native_channel];
    return owner.allocated && owner.logical_event_id == mapping.logical_event_id;
}

bool open8gmc_multiair_window(const Open8gmcFirmware *fw,
                             const Open8gmcTrigger *trigger,
                             const Open8gmcEtpuResources *resources,
                             Open8gmcMultiAirCalibration c,
                             Open8gmcMultiAirRequest request,
                             uint64_t now_us, uint64_t max_age_us,
                             Open8gmcMultiAirWindow *window)
{
    if (!window) {
        return false;
    }
    *window = (Open8gmcMultiAirWindow){0};
    if (!fw || fw->faults != OPEN8GMC_FAULT_NONE || !fw->outputs_confirmed_disabled ||
        !request.driver.valid || request.driver.fault ||
        !fresh(request.driver.timestamp_us, now_us, max_age_us) ||
        !c.valid || !request.valid || request.generation != c.generation ||
        !owns_channel(resources, c.mapping) || c.advance_mdeg >= CYCLE_MDEG ||
        !c.min_width_mdeg || c.min_width_mdeg > c.max_width_mdeg ||
        c.max_width_mdeg >= CYCLE_MDEG ||
        request.start_mdeg >= CYCLE_MDEG || request.end_mdeg >= CYCLE_MDEG) {
        return false;
    }

    unsigned int width = (request.end_mdeg + CYCLE_MDEG - request.start_mdeg) % CYCLE_MDEG;
    Open8gmcEnginePosition position;
    uint64_t duration_us;
    if (width < c.min_width_mdeg || width > c.max_width_mdeg || !trigger ||
        !open8gmc_trigger_position(trigger, now_us, max_age_us, &position) ||
        !position.phase_valid || !open8gmc_multiair_time_us(width, position.rpm, &duration_us)) {
        return false;
    }

    *window = (Open8gmcMultiAirWindow){
        .valid = true,
        .start_mdeg = (request.start_mdeg + CYCLE_MDEG - c.advance_mdeg) % CYCLE_MDEG,
        .end_mdeg = (request.end_mdeg + CYCLE_MDEG - c.advance_mdeg) % CYCLE_MDEG,
        .duration_us = duration_us
    };
    return true;
}
