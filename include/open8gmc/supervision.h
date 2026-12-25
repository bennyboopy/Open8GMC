#ifndef OPEN8GMC_SUPERVISION_H
#define OPEN8GMC_SUPERVISION_H

#include "open8gmc/firmware.h"
#include <stdint.h>

/* Host fixture capacity. No target task list or timing is implied. */
enum { OPEN8GMC_MAX_SUPERVISED_TASKS = 8 };

typedef enum {
    OPEN8GMC_RESET_NONE,
    OPEN8GMC_RESET_POWER_ON,
    OPEN8GMC_RESET_EXTERNAL,
    OPEN8GMC_RESET_CLOCK_LOSS,
    OPEN8GMC_RESET_LOCK_LOSS,
    OPEN8GMC_RESET_WATCHDOG,
    OPEN8GMC_RESET_DEBUG,
    OPEN8GMC_RESET_JTAG,
    OPEN8GMC_RESET_CHECKSTOP,
    OPEN8GMC_RESET_SOFTWARE_SYSTEM,
    OPEN8GMC_RESET_UNKNOWN
} Open8gmcResetCause;

typedef enum {
    OPEN8GMC_SUPERVISION_CONFIG         = 1u << 0,
    OPEN8GMC_SUPERVISION_FIRMWARE       = 1u << 1,
    OPEN8GMC_SUPERVISION_DISABLE        = 1u << 2,
    OPEN8GMC_SUPERVISION_INHIBIT        = 1u << 3,
    OPEN8GMC_SUPERVISION_POWER          = 1u << 4,
    OPEN8GMC_SUPERVISION_CLOCK          = 1u << 5,
    OPEN8GMC_SUPERVISION_RESET          = 1u << 6,
    OPEN8GMC_SUPERVISION_TIME           = 1u << 7,
    OPEN8GMC_SUPERVISION_STARTUP        = 1u << 8,
    OPEN8GMC_SUPERVISION_TASK_MISSING   = 1u << 9,
    OPEN8GMC_SUPERVISION_TASK_UNHEALTHY = 1u << 10,
    OPEN8GMC_SUPERVISION_TASK_TIME      = 1u << 11,
    OPEN8GMC_SUPERVISION_TASK_DEADLINE  = 1u << 12
} Open8gmcSupervisionFault;

typedef struct {
    uint64_t startup_deadline_us; /* Inclusive elapsed budget from init. */
    unsigned int task_count;
    uint64_t task_deadline_us[OPEN8GMC_MAX_SUPERVISED_TASKS];
} Open8gmcSupervisorConfig;

typedef struct {
    uint64_t completed_us;
    bool present, healthy;
} Open8gmcTaskObservation;

typedef struct {
    uint64_t now_us;
    bool startup_complete, power_good, clock_good, independent_inhibit_confirmed;
    Open8gmcResetCause reset_cause; /* One reset event per non-NONE observation. */
    Open8gmcTaskObservation tasks[OPEN8GMC_MAX_SUPERVISED_TASKS];
} Open8gmcSupervisionInput;

typedef struct {
    Open8gmcSupervisorConfig config;
    uint64_t started_us, last_step_us;
    uint64_t last_completion_us[OPEN8GMC_MAX_SUPERVISED_TASKS];
    unsigned int faults; /* First fault set, plus subsequent resets and failed disables. */
    unsigned int failed_tasks, progressed_tasks; /* Bit i for task slot i. */
    uint32_t reset_count;
    Open8gmcResetCause last_reset_cause;
    bool have_step, startup_complete, mock_service_eligible;
} Open8gmcSupervisor;

/* Use non-null storage and the same initialized, disable-only host firmware
 * throughout a serialized run. Init copies configuration and starts a new
 * synthetic run. It never clears firmware faults. A reset is a fault event.
 * Supply one snapshot per tick on a strictly increasing microsecond clock.
 * Step returns current health. Use healthy() at consumption to recheck time
 * and global inhibition, including before reading mock_service_eligible.
 * No watchdog, actuator or restart operation is provided. */
bool open8gmc_supervisor_init(Open8gmcSupervisor *s, Open8gmcFirmware *fw,
                              Open8gmcSupervisorConfig config, uint64_t start_us);
bool open8gmc_supervisor_step(Open8gmcSupervisor *s, Open8gmcFirmware *fw,
                              Open8gmcSupervisionInput input);
bool open8gmc_supervisor_healthy(const Open8gmcSupervisor *s, const Open8gmcFirmware *fw,
                                 uint64_t now_us);

#endif
