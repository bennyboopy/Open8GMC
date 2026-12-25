#include "open8gmc/supervision.h"

static unsigned int firmware_faults(const Open8gmcFirmware *fw)
{
    unsigned int faults = fw->faults ? OPEN8GMC_SUPERVISION_FIRMWARE : 0;
    if (!fw->outputs_confirmed_disabled ||
        (fw->faults & OPEN8GMC_FAULT_DISABLE_UNCONFIRMED)) {
        faults |= OPEN8GMC_SUPERVISION_DISABLE;
    }
    return faults;
}

static bool latch(Open8gmcSupervisor *s, Open8gmcFirmware *fw)
{
    s->mock_service_eligible = false;
    s->progressed_tasks = 0;
    open8gmc_report_fault(fw);
    s->faults |= firmware_faults(fw) & OPEN8GMC_SUPERVISION_DISABLE;
    return false;
}

static bool valid_config(Open8gmcSupervisorConfig c)
{
    if (!c.startup_deadline_us || !c.task_count || c.task_count > OPEN8GMC_MAX_SUPERVISED_TASKS) {
        return false;
    }
    for (unsigned int i = 0; i < c.task_count; ++i) {
        if (!c.task_deadline_us[i]) {
            return false;
        }
    }
    return true;
}

bool open8gmc_supervisor_init(Open8gmcSupervisor *s, Open8gmcFirmware *fw,
                              Open8gmcSupervisorConfig c, uint64_t start_us)
{
    *s = (Open8gmcSupervisor){
        .config = c, .started_us = start_us, .last_step_us = start_us,
        .faults = firmware_faults(fw)
    };
    if (!valid_config(c)) {
        s->faults |= OPEN8GMC_SUPERVISION_CONFIG;
    }
    if (s->faults) {
        return latch(s, fw);
    }
    return true;
}

bool open8gmc_supervisor_healthy(const Open8gmcSupervisor *s, const Open8gmcFirmware *fw,
                                 uint64_t now_us)
{
    return s->startup_complete && !s->faults && now_us == s->last_step_us &&
           !firmware_faults(fw);
}

static unsigned int task_faults(const Open8gmcSupervisor *s, unsigned int i,
                                Open8gmcTaskObservation task, uint64_t now_us)
{
    if (!task.present) {
        return OPEN8GMC_SUPERVISION_TASK_MISSING;
    }
    unsigned int faults = task.healthy ? 0 : OPEN8GMC_SUPERVISION_TASK_UNHEALTHY;
    uint64_t prev = s->last_completion_us[i];
    uint64_t deadline = s->config.task_deadline_us[i];
    if (task.completed_us < s->started_us || task.completed_us > now_us ||
        (s->startup_complete && task.completed_us < prev)) {
        return faults | OPEN8GMC_SUPERVISION_TASK_TIME;
    }
    /* A fresh completion cannot hide an overlong gap since the last one. */
    if (now_us - task.completed_us > deadline ||
        (s->startup_complete && task.completed_us - prev > deadline)) {
        faults |= OPEN8GMC_SUPERVISION_TASK_DEADLINE;
    }
    return faults;
}

bool open8gmc_supervisor_step(Open8gmcSupervisor *s, Open8gmcFirmware *fw,
                              Open8gmcSupervisionInput in)
{
    bool latched = s->faults != 0;
    s->mock_service_eligible = false;
    if (in.reset_cause != OPEN8GMC_RESET_NONE) {
        s->last_reset_cause = (unsigned int)in.reset_cause <= OPEN8GMC_RESET_UNKNOWN
            ? in.reset_cause : OPEN8GMC_RESET_UNKNOWN;
        if (s->reset_count != UINT32_MAX) {
            ++s->reset_count;
        }
        s->faults |= OPEN8GMC_SUPERVISION_RESET;
    }
    /* Preserve the initiating reasons across disable retries and resets. */
    if (latched) {
        return latch(s, fw);
    }
    s->faults |= firmware_faults(fw);
    if (!in.independent_inhibit_confirmed) {
        s->faults |= OPEN8GMC_SUPERVISION_INHIBIT;
    }
    if (!in.power_good) {
        s->faults |= OPEN8GMC_SUPERVISION_POWER;
    }
    if (!in.clock_good) {
        s->faults |= OPEN8GMC_SUPERVISION_CLOCK;
    }
    if (in.now_us < s->last_step_us || (s->have_step && in.now_us == s->last_step_us)) {
        s->faults |= OPEN8GMC_SUPERVISION_TIME;
        return latch(s, fw);
    }
    s->have_step = true;
    s->last_step_us = in.now_us;
    if (!valid_config(s->config)) {
        s->faults |= OPEN8GMC_SUPERVISION_CONFIG;
        return latch(s, fw);
    }
    if ((!s->startup_complete && in.now_us - s->started_us > s->config.startup_deadline_us) ||
        (s->startup_complete && !in.startup_complete)) {
        s->faults |= OPEN8GMC_SUPERVISION_STARTUP;
    }
    if (in.startup_complete) {
        for (unsigned int i = 0; i < s->config.task_count; ++i) {
            unsigned int faults = task_faults(s, i, in.tasks[i], in.now_us);
            if (faults) {
                s->faults |= faults;
                s->failed_tasks |= 1u << i;
            }
        }
    }
    if (s->faults) {
        return latch(s, fw);
    }
    if (!in.startup_complete) {
        return false;
    }
    for (unsigned int i = 0; i < s->config.task_count; ++i) {
        if (!s->startup_complete || in.tasks[i].completed_us > s->last_completion_us[i]) {
            s->progressed_tasks |= 1u << i;
        }
        s->last_completion_us[i] = in.tasks[i].completed_us;
    }
    s->startup_complete = true;
    if (s->progressed_tasks == (1u << s->config.task_count) - 1u) {
        s->mock_service_eligible = true;
        s->progressed_tasks = 0;
    }
    return true;
}
