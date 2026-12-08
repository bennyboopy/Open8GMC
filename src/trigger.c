#include "open8gmc/trigger.h"

bool open8gmc_trigger_init(Open8gmcTrigger *t, Open8gmcTriggerConfig c)
{
    *t = (Open8gmcTrigger){.config = c};
    if (c.slots < 4 || c.slots > 360 || c.missing == 0 || c.missing > c.slots - 3 ||
        c.cam_tooth >= c.slots - c.missing || c.reference_offset_mdeg >= 360000 ||
        c.timeout == 0) {
        return false;
    }
    unsigned int seen = 0;
    for (unsigned int i = 0; i < 4; ++i) {
        unsigned int cylinder = c.firing_order[i];
        if (cylinder < 1 || cylinder > 4 || (seen & (1u << cylinder))) {
            return false;
        }
        seen |= 1u << cylinder;
    }
    t->configured = true;
    return true;
}

static void lose_sync(Open8gmcTrigger *t)
{
    *t = (Open8gmcTrigger){
        .config = t->config, .configured = t->configured, .state = OPEN8GMC_LOST_SYNC
    };
}

static bool edge_expired(const Open8gmcTrigger *t, uint64_t now)
{
    if (now < t->last_edge || (t->have_cam && now < t->last_cam)) {
        return true;
    }
    uint64_t age = now - t->last_edge;
    bool cam_due = t->have_cam && t->revolutions_since_cam == 2 &&
                   t->tooth == t->config.cam_tooth;
    return age > t->config.timeout || (cam_due && age > t->previous_period);
}

void open8gmc_trigger_poll(Open8gmcTrigger *t, uint64_t now)
{
    if (t->have_edge && edge_expired(t, now)) {
        lose_sync(t);
    }
}

void open8gmc_trigger_crank(Open8gmcTrigger *t, uint64_t timestamp)
{
    if (!t->configured) {
        return;
    }
    open8gmc_trigger_poll(t, timestamp);
    if (!t->have_edge) {
        t->have_edge = true;
        t->last_edge = timestamp;
        return;
    }
    if (timestamp == t->last_edge) {
        lose_sync(t);
        return;
    }

    uint64_t period = timestamp - t->last_edge;
    t->last_edge = timestamp;
    if (t->previous_period == 0) {
        t->previous_period = period;
        return;
    }

    double ratio = (double)period / (double)t->previous_period;
    double gap_ratio = t->config.missing + 1.0;
    bool gap = ratio >= gap_ratio - 0.5 && ratio <= gap_ratio + 0.5;
    unsigned int teeth = t->config.slots - t->config.missing;
    if (gap) {
        if (t->have_gap && t->tooth != teeth - 1) {
            lose_sync(t);
            return;
        }
        if (t->have_cam && ++t->revolutions_since_cam > 2) {
            lose_sync(t);
            return;
        }
        if (t->have_gap && t->state != OPEN8GMC_FULL_SYNC) {
            t->state = OPEN8GMC_CRANK_ONLY;
        }
        t->have_gap = true;
        t->tooth = 0;
    } else {
        if (ratio < 0.65 || ratio >= 1.5 ||
            (t->have_gap && ++t->tooth >= teeth) ||
            (t->have_cam && t->revolutions_since_cam == 2 &&
             t->tooth > t->config.cam_tooth)) {
            lose_sync(t);
            return;
        }
        t->previous_period = period;
    }
}

void open8gmc_trigger_cam(Open8gmcTrigger *t, uint64_t timestamp)
{
    open8gmc_trigger_poll(t, timestamp);
    if (t->state != OPEN8GMC_CRANK_ONLY && t->state != OPEN8GMC_FULL_SYNC) {
        return;
    }
    if (timestamp - t->last_edge > t->previous_period ||
        t->tooth != t->config.cam_tooth ||
        (t->have_cam && t->revolutions_since_cam != 2)) {
        lose_sync(t);
        return;
    }
    if (t->have_cam) {
        t->state = OPEN8GMC_FULL_SYNC;
    }
    t->have_cam = true;
    t->last_cam = timestamp;
    t->revolutions_since_cam = 0;
}

bool open8gmc_trigger_position(const Open8gmcTrigger *t,
                              uint64_t now_us, uint64_t max_age_us,
                              Open8gmcEnginePosition *position)
{
    if (!position) {
        return false;
    }
    *position = (Open8gmcEnginePosition){0};
    if ((t->state != OPEN8GMC_CRANK_ONLY && t->state != OPEN8GMC_FULL_SYNC) ||
        edge_expired(t, now_us) || now_us - t->last_edge > max_age_us) {
        return false;
    }
    unsigned int angle = t->tooth * 360000u / t->config.slots +
                         t->config.reference_offset_mdeg;
    bool phase_valid = t->state == OPEN8GMC_FULL_SYNC;
    *position = (Open8gmcEnginePosition){
        .timestamp_us = t->last_edge,
        .age_us = now_us - t->last_edge,
        .phase_timestamp_us = phase_valid ? t->last_cam : 0,
        .rpm = 60000000.0 / ((double)t->previous_period * t->config.slots),
        .crank_mdeg = angle % 360000u,
        .cycle_mdeg = phase_valid
            ? (angle + (t->revolutions_since_cam % 2) * 360000u) % 720000u
            : 0,
        .phase_valid = phase_valid
    };
    return true;
}
