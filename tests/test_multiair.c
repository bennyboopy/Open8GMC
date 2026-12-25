#include "open8gmc/multiair.h"

#include <assert.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>

static void test_conversion(void)
{
    uint64_t us;
    unsigned int angle;
    assert(open8gmc_multiair_time_us(720000, 6000, &us) && us == 20000);
    assert(open8gmc_multiair_angle_mdeg(us, 6000, &angle) && angle == 720000);
    assert(open8gmc_multiair_time_us(360000, 3000, &us) && us == 20000);
    assert(open8gmc_multiair_time_us(9, 1000, &us) && us == 2);
    assert(open8gmc_multiair_angle_mdeg(1, 250, &angle) && angle == 2);
    assert(open8gmc_multiair_time_us(720000, 120000000, &us) && us == 1);
    assert(!open8gmc_multiair_time_us(1, 6000, &us) && us == 0);
    assert(!open8gmc_multiair_angle_mdeg(1, 100, &angle) && angle == 0);
    assert(!open8gmc_multiair_time_us(0, 6000, &us));
    assert(!open8gmc_multiair_time_us(720001, 6000, &us));
    assert(!open8gmc_multiair_angle_mdeg(0, 6000, &angle));
    assert(!open8gmc_multiair_angle_mdeg(20001, 6000, &angle));
    assert(!open8gmc_multiair_time_us(360000, 6000, NULL));
    assert(!open8gmc_multiair_angle_mdeg(20000, 6000, NULL));

    /* One cycle at this rate is 2^64 us, beyond uint64_t. */
    assert(!open8gmc_multiair_time_us(720000, 120000000.0 / 0x1p64, &us));
    assert(open8gmc_multiair_time_us(720000, 120000000.0 / 0x1p63, &us));
    assert(us == (UINT64_C(1) << 63));
    assert(open8gmc_multiair_angle_mdeg(us, 120000000.0 / 0x1p63, &angle));
    assert(angle == 720000);
    const double bad_rpm[] = {0, -1, NAN, INFINITY, DBL_MIN, DBL_MAX};
    for (size_t i = 0; i < sizeof bad_rpm / sizeof bad_rpm[0]; ++i) {
        assert(!open8gmc_multiair_time_us(720000, bad_rpm[i], &us) && us == 0);
        assert(!open8gmc_multiair_angle_mdeg(UINT64_MAX, bad_rpm[i], &angle) && !angle);
    }
}

typedef struct {
    Open8gmcFirmware fw;
    Open8gmcTrigger trigger;
    Open8gmcEtpuResources resources;
    Open8gmcMultiAirCalibration config;
    Open8gmcMultiAirRequest request;
    uint64_t now_us;
} Fixture;

static bool disable(void *context)
{
    (void)context;
    return true;
}

static void revolution(Open8gmcTrigger *trigger)
{
    for (unsigned int i = 1; i <= 5; ++i) {
        open8gmc_trigger_crank(trigger, trigger->last_edge + 1250);
    }
    open8gmc_trigger_crank(trigger, trigger->last_edge + 3750);
}

static Fixture fixture(void)
{
    Fixture f = {
        .config = {
            .valid = true, .generation = 15, .mapping = {1000, true, 31},
            .advance_mdeg = 18000, .min_width_mdeg = 36000, .max_width_mdeg = 72000
        },
        .request = {
            .valid = true, .generation = 15, .start_mdeg = 710000, .end_mdeg = 26000,
            .driver = {.valid = true}
        }
    };
    assert(open8gmc_init(&f.fw, (Open8gmcHal){NULL, disable}));
    assert(open8gmc_etpu_allocate(&f.resources, f.config.mapping) == OPEN8GMC_ETPU_ALLOCATED);
    Open8gmcTriggerConfig wheel = {
        .slots = 8, .missing = 2, .cam_tooth = 0, .firing_order = {1, 2, 3, 4}, .timeout = 5000
    };
    assert(open8gmc_trigger_init(&f.trigger, wheel));
    open8gmc_trigger_crank(&f.trigger, 0);
    open8gmc_trigger_crank(&f.trigger, 1250);
    open8gmc_trigger_crank(&f.trigger, 5000);
    revolution(&f.trigger);
    open8gmc_trigger_cam(&f.trigger, f.trigger.last_edge + 20);
    assert(f.trigger.state == OPEN8GMC_CRANK_ONLY);
    f.request.driver.timestamp_us = f.now_us = f.trigger.last_edge + 20;
    return f;
}

static void synchronize(Fixture *f)
{
    revolution(&f->trigger);
    revolution(&f->trigger);
    f->request.driver.timestamp_us = f->now_us = f->trigger.last_edge + 20;
    open8gmc_trigger_cam(&f->trigger, f->now_us);
    assert(f->trigger.state == OPEN8GMC_FULL_SYNC);
}

static bool evaluate(const Fixture *f, Open8gmcMultiAirWindow *out)
{
    return open8gmc_multiair_window(&f->fw, &f->trigger, &f->resources,
                                   f->config, f->request, f->now_us, 100, out);
}

static void reject(const Fixture *f)
{
    Open8gmcMultiAirWindow out = {true, 1, 2, 3};
    assert(!evaluate(f, &out));
    assert(!out.valid && !out.start_mdeg && !out.end_mdeg && !out.duration_us);
}

static void test_wrap_and_sync(void)
{
    Fixture f = fixture();
    reject(&f); /* crank reference alone */
    synchronize(&f);
    Open8gmcMultiAirWindow out;
    assert(evaluate(&f, &out) && out.valid && out.duration_us == 1000);
    assert(out.start_mdeg == 692000 && out.end_mdeg == 8000);
    assert(!evaluate(&f, NULL));

    /* Both limits are inclusive. Sweep every possible phase of the upper limit. */
    for (unsigned int start = 0; start < 720000; ++start) {
        f.request.start_mdeg = start;
        f.request.end_mdeg = (start + 72000) % 720000;
        assert(evaluate(&f, &out) && out.valid && out.duration_us == 2000);
        assert(out.start_mdeg < 720000 && out.end_mdeg < 720000);
        assert((out.start_mdeg + 18000) % 720000 == start);
        assert((out.end_mdeg + 18000) % 720000 == f.request.end_mdeg);
    }

    f.now_us = f.trigger.last_edge + 100;
    assert(evaluate(&f, &out));
    ++f.now_us;
    reject(&f); /* crank expired, driver still fresh */
    f.request.driver.timestamp_us = f.now_us = f.trigger.last_edge;
    reject(&f); /* phase confirmation later than the read */
    revolution(&f.trigger);
    revolution(&f.trigger);
    f.request.driver.timestamp_us = f.now_us = f.trigger.last_edge + 1251;
    /* The cam deadline expires before the crank timeout, even without polling. */
    assert(!open8gmc_multiair_window(&f.fw, &f.trigger, &f.resources, f.config,
                                     f.request, f.now_us, 5000, &out) && !out.valid);
    open8gmc_trigger_poll(&f.trigger, f.now_us);
    assert(f.trigger.state == OPEN8GMC_LOST_SYNC);
    reject(&f);
}

static void test_rejection(void)
{
    Fixture base = fixture();
    synchronize(&base);
    for (unsigned int fault = 0; fault < 17; ++fault) {
        Fixture f = base;
        switch (fault) {
        case 0: f.config = (Open8gmcMultiAirCalibration){0}; break;
        case 1: f.config.valid = false; break;
        case 2: f.config.advance_mdeg = 720000; break;
        case 3: f.config.min_width_mdeg = 0; break;
        case 4: f.config.max_width_mdeg = 1; break;
        case 5: f.config.max_width_mdeg = 720000; break;
        case 6: f.request.valid = false; break;
        case 7: ++f.request.generation; break;
        case 8: f.request.start_mdeg = UINT_MAX; break;
        case 9: f.request.end_mdeg = 720000; break;
        case 10: f.request.end_mdeg = f.request.start_mdeg; break;
        case 11: --f.request.end_mdeg; break;
        case 12: f.request.end_mdeg = 62001; break;
        case 13: f.request.driver.valid = false; break;
        case 14: f.request.driver.fault = true; break;
        case 15: f.request.driver.timestamp_us -= 101; break;
        case 16: ++f.request.driver.timestamp_us; break;
        }
        reject(&f);
    }

    Fixture f = base;
    f.config.mapping.native_channel_resolved = false;
    reject(&f);
    f.config.mapping.native_channel_resolved = true;
    f.config.mapping.native_channel = OPEN8GMC_ETPU_CHANNEL_COUNT;
    reject(&f);
    f.config.mapping.native_channel = 0;
    reject(&f);
    f = base;
    ++f.config.mapping.logical_event_id;
    assert(open8gmc_etpu_allocate(&f.resources, f.config.mapping) == OPEN8GMC_ETPU_CONFLICT);
    reject(&f);

    f = base;
    open8gmc_report_fault(&f.fw);
    assert(f.fw.outputs_confirmed_disabled);
    reject(&f);
    f = base;
    f.fw.outputs_confirmed_disabled = false;
    reject(&f);
    assert(!open8gmc_init(&f.fw, (Open8gmcHal){0}));
    reject(&f);
}

static void test_independent_observation(void)
{
    Open8gmcMultiAirObservation sample = {true, 10, 719999, 0};
    assert(open8gmc_multiair_observation_valid(sample, 20, 10));
    assert(!open8gmc_multiair_observation_valid(sample, 21, 10));
    assert(!open8gmc_multiair_observation_valid(sample, 9, 10));
    sample.lift_m = NAN;
    assert(!open8gmc_multiair_observation_valid(sample, 10, 0));
    sample.lift_m = -1;
    assert(!open8gmc_multiair_observation_valid(sample, 10, 0));
    sample.lift_m = 0.001;
    sample.cycle_mdeg = 720000;
    assert(!open8gmc_multiair_observation_valid(sample, 10, 0));
    sample.cycle_mdeg = 0;
    sample.valid = false;
    assert(!open8gmc_multiair_observation_valid(sample, 10, 0));
}

int main(void)
{
    test_conversion();
    test_wrap_and_sync();
    test_rejection();
    test_independent_observation();
    return 0;
}
