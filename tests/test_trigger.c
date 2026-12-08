#include "open8gmc/trigger.h"

#include <assert.h>

static const Open8gmcTriggerConfig config = {
    .slots = 8, .missing = 2, .cam_tooth = 2, .reference_offset_mdeg = 1000,
    .firing_order = {1, 3, 4, 2}, .timeout = 500
};

static void first_gap(Open8gmcTrigger *t, uint64_t *now)
{
    open8gmc_trigger_crank(t, *now);
    *now += 100;
    open8gmc_trigger_crank(t, *now);
    *now += 300;
    open8gmc_trigger_crank(t, *now);
}

static void revolution(Open8gmcTrigger *t, uint64_t *now, const unsigned int periods[6],
                       bool cam)
{
    for (unsigned int tooth = 1; tooth <= 5; ++tooth) {
        *now += periods[tooth - 1];
        open8gmc_trigger_crank(t, *now);
        if (cam && tooth == 2) {
            open8gmc_trigger_cam(t, *now + 10);
        }
    }
    *now += periods[5];
    open8gmc_trigger_crank(t, *now);
}

static void test_sync_and_loss(void)
{
    const unsigned int steady[] = {100, 100, 100, 100, 100, 300};
    const unsigned int ramp[] = {97, 95, 92, 90, 87, 252};
    const unsigned int jitter[] = {88, 91, 87, 89, 90, 266};
    Open8gmcTrigger t;
    uint64_t now = 0;
    Open8gmcEnginePosition position;

    assert(open8gmc_trigger_init(&t, config));
    assert(!open8gmc_trigger_position(&t, now, 25, &position));
    first_gap(&t, &now);
    assert(t.state == OPEN8GMC_UNSYNCED);
    revolution(&t, &now, steady, false);
    assert(t.state == OPEN8GMC_CRANK_ONLY);
    assert(open8gmc_trigger_position(&t, now, 25, &position) && position.crank_mdeg == 1000);
    assert(!position.phase_valid && position.rpm == 75000.0);
    assert(open8gmc_trigger_position(&t, now + 25, 25, &position));
    assert(position.timestamp_us == now && position.age_us == 25);
    assert(!open8gmc_trigger_position(&t, now + 26, 25, &position));
    assert(!open8gmc_trigger_position(&t, now + 501, 1000, &position));
    assert(!open8gmc_trigger_position(&t, now - 1, 25, &position));
    revolution(&t, &now, ramp, true);
    assert(t.state == OPEN8GMC_CRANK_ONLY);
    revolution(&t, &now, jitter, false);
    revolution(&t, &now, jitter, true);
    assert(t.state == OPEN8GMC_FULL_SYNC);
    assert(open8gmc_trigger_position(&t, now, 25, &position) && position.phase_valid && position.cycle_mdeg == 361000);
    revolution(&t, &now, jitter, false);
    assert(open8gmc_trigger_position(&t, now, 25, &position) && position.crank_mdeg == 1000);
    revolution(&t, &now, jitter, false);
    assert(t.state == OPEN8GMC_LOST_SYNC);

    revolution(&t, &now, steady, false);
    assert(t.state == OPEN8GMC_CRANK_ONLY);
    open8gmc_trigger_cam(&t, now);
    assert(t.state == OPEN8GMC_LOST_SYNC);
    first_gap(&t, &now);
    revolution(&t, &now, steady, false);
    open8gmc_trigger_poll(&t, now + config.timeout);
    assert(t.state == OPEN8GMC_CRANK_ONLY);
    open8gmc_trigger_poll(&t, now + config.timeout + 1);
    assert(t.state == OPEN8GMC_LOST_SYNC);
}

static void test_malformed_edges(void)
{
    const unsigned int steady[] = {100, 100, 100, 100, 100, 300};
    Open8gmcTrigger t;
    uint64_t now = 0;
    assert(open8gmc_trigger_init(&t, config));
    first_gap(&t, &now);
    revolution(&t, &now, steady, false);
    open8gmc_trigger_crank(&t, now + 50);
    assert(t.state == OPEN8GMC_LOST_SYNC);

    now += 1000;
    first_gap(&t, &now);
    revolution(&t, &now, steady, false);
    open8gmc_trigger_crank(&t, now + 200);
    assert(t.state == OPEN8GMC_LOST_SYNC);

    assert(open8gmc_trigger_init(&t, config));
    now = UINT64_MAX - 1000;
    first_gap(&t, &now);
    open8gmc_trigger_crank(&t, 0);
    assert(t.state == OPEN8GMC_LOST_SYNC);

    Open8gmcTriggerConfig invalid = config;
    invalid.firing_order[3] = invalid.firing_order[2];
    assert(!open8gmc_trigger_init(&t, invalid));
    open8gmc_trigger_crank(&t, 1);
    assert(!t.have_edge);
}

static void test_sixty_minus_two(void)
{
    Open8gmcTriggerConfig wheel = config;
    wheel.slots = 60;
    Open8gmcTrigger t;
    uint64_t now = 0;
    assert(open8gmc_trigger_init(&t, wheel));
    first_gap(&t, &now);
    for (unsigned int tooth = 1; tooth < 58; ++tooth) {
        now += 100;
        open8gmc_trigger_crank(&t, now);
    }
    now += 300;
    open8gmc_trigger_crank(&t, now);
    assert(t.state == OPEN8GMC_CRANK_ONLY);
    Open8gmcEnginePosition position;
    assert(open8gmc_trigger_position(&t, now, 25, &position));
    assert(position.rpm == 10000.0 && !position.phase_valid);

    /* A cam event on the right tooth in consecutive revolutions is wrong-cycle. */
    for (unsigned int rev = 0; rev < 2; ++rev) {
        for (unsigned int tooth = 1; tooth < 58; ++tooth) {
            now += 100;
            open8gmc_trigger_crank(&t, now);
            if (tooth == wheel.cam_tooth) {
                open8gmc_trigger_cam(&t, now + 10);
                if (rev == 1) {
                    assert(t.state == OPEN8GMC_LOST_SYNC);
                    return;
                }
            }
        }
        now += 300;
        open8gmc_trigger_crank(&t, now);
    }
}

static void test_cam_boundary(unsigned int cam_tooth)
{
    const unsigned int steady[] = {100, 100, 100, 100, 100, 300};
    Open8gmcTriggerConfig wheel = config;
    wheel.cam_tooth = cam_tooth;
    Open8gmcTrigger t;
    uint64_t now = 0;
    assert(open8gmc_trigger_init(&t, wheel));
    first_gap(&t, &now);
    revolution(&t, &now, steady, false);

    Open8gmcEnginePosition position;
    for (unsigned int rev = 0; rev <= 4; ++rev) {
        for (unsigned int tooth = 0; tooth <= 5; ++tooth) {
            if (tooth == cam_tooth && (rev == 0 || rev == 2)) {
                open8gmc_trigger_cam(&t, now + 10);
                if (rev == 2) {
                    assert(open8gmc_trigger_position(&t, now + 10, 20, &position));
                    assert(position.phase_valid && position.timestamp_us == now);
                    assert(position.phase_timestamp_us == now + 10);
                    assert(position.cycle_mdeg == 1000 + cam_tooth * 45000);
                }
            }
            if (tooth == cam_tooth && rev == 4) {
                assert(open8gmc_trigger_position(&t, now + 100, 200, &position));
                assert(position.phase_valid);
                assert(!open8gmc_trigger_position(&t, now + 101, 200, &position));
                assert(!position.phase_valid && position.rpm == 0);
                open8gmc_trigger_poll(&t, now + 101);
                assert(t.state == OPEN8GMC_LOST_SYNC);
                return;
            }
            now += tooth == 5 ? 300 : 100;
            open8gmc_trigger_crank(&t, now);
        }
        if (rev == 2) {
            assert(open8gmc_trigger_position(&t, now, 20, &position));
            assert(position.phase_valid && position.cycle_mdeg == 361000);
        }
    }
}

int main(void)
{
    test_sync_and_loss();
    test_malformed_edges();
    test_sixty_minus_two();
    test_cam_boundary(0);
    test_cam_boundary(5);
    return 0;
}
