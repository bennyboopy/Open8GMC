#ifndef OPEN8GMC_TRIGGER_H
#define OPEN8GMC_TRIGGER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OPEN8GMC_UNSYNCED,
    OPEN8GMC_CRANK_ONLY,
    OPEN8GMC_FULL_SYNC,
    OPEN8GMC_LOST_SYNC
} Open8gmcSyncState;

typedef struct {
    unsigned int slots;
    unsigned int missing;
    unsigned int cam_tooth;
    unsigned int reference_offset_mdeg;
    unsigned int firing_order[4];
    uint64_t timeout; /* Microseconds. */
} Open8gmcTriggerConfig;

typedef struct {
    Open8gmcTriggerConfig config;
    Open8gmcSyncState state;
    bool configured;
    bool have_edge;
    bool have_gap;
    bool have_cam;
    uint64_t last_edge;
    uint64_t last_cam;
    uint64_t previous_period;
    unsigned int tooth;
    unsigned int revolutions_since_cam;
} Open8gmcTrigger;

bool open8gmc_trigger_init(Open8gmcTrigger *trigger, Open8gmcTriggerConfig config);
void open8gmc_trigger_crank(Open8gmcTrigger *trigger, uint64_t timestamp);
void open8gmc_trigger_cam(Open8gmcTrigger *trigger, uint64_t timestamp);
void open8gmc_trigger_poll(Open8gmcTrigger *trigger, uint64_t now);

typedef struct {
    uint64_t timestamp_us;
    uint64_t age_us;
    uint64_t phase_timestamp_us; /* Latest cam evidence, meaningful with phase_valid. */
    double rpm;
    unsigned int crank_mdeg;
    unsigned int cycle_mdeg;
    bool phase_valid;
} Open8gmcEnginePosition;

/* All input timestamps are monotonic microseconds. A valid result includes
 * 360-degree crank angle and speed. Cycle angle requires phase_valid.
 * Timestamp and age describe the crank edge. The separate phase timestamp
 * can be later than that edge. Failure clears a provided result.
 * Cylinder identity is unavailable. */
bool open8gmc_trigger_position(const Open8gmcTrigger *trigger,
                              uint64_t now_us, uint64_t max_age_us,
                              Open8gmcEnginePosition *position);

#endif
