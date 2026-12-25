#include "open8gmc/supervision.h"

#include <assert.h>

typedef struct {
    unsigned int requests;
    bool fail;
} Mock;

static bool disable(void *context)
{
    Mock *mock = context;
    ++mock->requests;
    return !mock->fail;
}

/* Synthetic time budgets in microseconds. */
static const Open8gmcSupervisorConfig config = {
    .startup_deadline_us = 20, .task_count = 2, .task_deadline_us = {5, 10}
};

static Open8gmcSupervisionInput sample(uint64_t now)
{
    return (Open8gmcSupervisionInput){
        .now_us = now, .startup_complete = true, .power_good = true,
        .clock_good = true, .independent_inhibit_confirmed = true,
        .tasks = {{now, true, true}, {now, true, true}}
    };
}

static void begin(Open8gmcSupervisor *s, Open8gmcFirmware *fw, Mock *mock, uint64_t start)
{
    *mock = (Mock){0};
    assert(open8gmc_init(fw, (Open8gmcHal){mock, disable}));
    assert(open8gmc_supervisor_init(s, fw, config, start));
    assert(!open8gmc_supervisor_healthy(s, fw, start) && !s->mock_service_eligible);
}

static void test_progress(void)
{
    Open8gmcSupervisor s;
    Open8gmcFirmware fw;
    Mock mock;
    begin(&s, &fw, &mock, 0);
    Open8gmcSupervisionInput in = sample(0);
    assert(open8gmc_supervisor_step(&s, &fw, in));
    assert(open8gmc_supervisor_healthy(&s, &fw, 0) && s.mock_service_eligible);
    assert(!open8gmc_supervisor_healthy(&s, &fw, 1));
    in.now_us = 5;
    assert(open8gmc_supervisor_step(&s, &fw, in) && !s.mock_service_eligible);
    in.now_us = 6;
    in.tasks[0].completed_us = 5;
    assert(open8gmc_supervisor_step(&s, &fw, in) && !s.mock_service_eligible);
    in.now_us = 10;
    in.tasks[1].completed_us = 10;
    assert(open8gmc_supervisor_step(&s, &fw, in) && s.mock_service_eligible);
    in.now_us = 11;
    in.tasks[0].completed_us = 10;
    assert(open8gmc_supervisor_step(&s, &fw, in) && !s.mock_service_eligible);
    assert(mock.requests == 1 && !fw.faults);
}

static void test_startup_and_time(void)
{
    Open8gmcSupervisor s;
    Open8gmcFirmware fw;
    Mock mock;
    begin(&s, &fw, &mock, 100);
    Open8gmcSupervisionInput in = sample(110);
    in.startup_complete = false;
    in.tasks[0].present = false;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(!s.faults && !fw.faults && !s.mock_service_eligible);
    assert(open8gmc_supervisor_step(&s, &fw, sample(120)));
    in.now_us = 121;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(s.faults == OPEN8GMC_SUPERVISION_STARTUP);

    begin(&s, &fw, &mock, 100);
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(s.faults == OPEN8GMC_SUPERVISION_STARTUP);
    begin(&s, &fw, &mock, 100);
    assert(!open8gmc_supervisor_step(&s, &fw, sample(121)));
    assert(s.faults == OPEN8GMC_SUPERVISION_STARTUP);

    begin(&s, &fw, &mock, 100);
    assert(!open8gmc_supervisor_step(&s, &fw, sample(99)));
    assert(s.faults == OPEN8GMC_SUPERVISION_TIME);
    begin(&s, &fw, &mock, 100);
    assert(open8gmc_supervisor_step(&s, &fw, sample(110)));
    assert(!open8gmc_supervisor_step(&s, &fw, sample(109)));
    assert(s.faults == OPEN8GMC_SUPERVISION_TIME);
    begin(&s, &fw, &mock, 100);
    assert(open8gmc_supervisor_step(&s, &fw, sample(110)));
    assert(!open8gmc_supervisor_step(&s, &fw, sample(110)));
    assert(s.faults == OPEN8GMC_SUPERVISION_TIME && !s.mock_service_eligible);

    begin(&s, &fw, &mock, UINT64_MAX - 10);
    assert(open8gmc_supervisor_step(&s, &fw, sample(UINT64_MAX - 5)));
    assert(open8gmc_supervisor_step(&s, &fw, sample(UINT64_MAX)));
    assert(!open8gmc_supervisor_step(&s, &fw, sample(0)));
    assert(s.faults == OPEN8GMC_SUPERVISION_TIME);
}

static void test_task_failures(void)
{
    Open8gmcSupervisor s;
    Open8gmcFirmware fw;
    Mock mock;
    const unsigned int cases[] = {
        OPEN8GMC_SUPERVISION_TASK_MISSING, OPEN8GMC_SUPERVISION_TASK_UNHEALTHY,
        OPEN8GMC_SUPERVISION_TASK_TIME, OPEN8GMC_SUPERVISION_TASK_TIME,
        OPEN8GMC_SUPERVISION_TASK_DEADLINE, OPEN8GMC_SUPERVISION_TASK_DEADLINE
    };
    for (unsigned int i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        begin(&s, &fw, &mock, 100);
        assert(open8gmc_supervisor_step(&s, &fw, sample(105)));
        Open8gmcSupervisionInput in = sample(110);
        switch (i) {
        case 0: in.tasks[0].present = false; break;
        case 1: in.tasks[0].healthy = false; break;
        case 2: in.tasks[0].completed_us = 111; break;
        case 3: in.tasks[0].completed_us = 104; break;
        case 4: in.now_us = 111; in.tasks[0].completed_us = 105; break;
        case 5: in = sample(111); break; /* Fresh after a missed deadline. */
        }
        assert(!open8gmc_supervisor_step(&s, &fw, in));
        assert(s.faults == cases[i] && s.failed_tasks == 1 && !s.mock_service_eligible);
        assert(!open8gmc_supervisor_healthy(&s, &fw, in.now_us));
        assert(fw.faults == OPEN8GMC_FAULT_REPORTED && mock.requests == 2);
        assert(!open8gmc_supervisor_step(&s, &fw, sample(112)));
        assert(s.faults == cases[i] && !s.mock_service_eligible);
    }
    begin(&s, &fw, &mock, 100);
    Open8gmcSupervisionInput in = sample(101);
    in.tasks[0].completed_us = 99;
    in.tasks[1].present = false;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(s.failed_tasks == 3);
    assert(s.faults == (OPEN8GMC_SUPERVISION_TASK_TIME | OPEN8GMC_SUPERVISION_TASK_MISSING));
}

static void test_power_clock_and_reset(void)
{
    Open8gmcSupervisor s;
    Open8gmcFirmware fw;
    Mock mock;
    const unsigned int cases[] = {
        OPEN8GMC_SUPERVISION_POWER, OPEN8GMC_SUPERVISION_CLOCK, OPEN8GMC_SUPERVISION_RESET
    };
    for (unsigned int i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        begin(&s, &fw, &mock, 0);
        assert(open8gmc_supervisor_step(&s, &fw, sample(1)));
        Open8gmcSupervisionInput in = sample(2);
        switch (i) {
        case 0: in.power_good = false; break;
        case 1: in.clock_good = false; break;
        case 2: in.reset_cause = OPEN8GMC_RESET_POWER_ON; break;
        }
        assert(!open8gmc_supervisor_step(&s, &fw, in));
        assert(s.faults == cases[i] && !s.mock_service_eligible && fw.faults);
        assert(!open8gmc_supervisor_step(&s, &fw, sample(3)));
        assert(!open8gmc_supervisor_healthy(&s, &fw, 3));
    }
}

static void test_fault_precedence(void)
{
    Open8gmcSupervisor s;
    Open8gmcFirmware fw;
    Mock mock;
    begin(&s, &fw, &mock, 0);
    assert(open8gmc_supervisor_step(&s, &fw, sample(1)));
    open8gmc_report_fault(&fw);
    assert(fw.outputs_confirmed_disabled && !open8gmc_supervisor_healthy(&s, &fw, 1));
    assert(!open8gmc_supervisor_step(&s, &fw, sample(2)));
    assert(s.faults == OPEN8GMC_SUPERVISION_FIRMWARE && !s.mock_service_eligible);
    assert(!open8gmc_supervisor_init(&s, &fw, config, 2));

    begin(&s, &fw, &mock, 0);
    mock.fail = true;
    assert(!open8gmc_enter_safe_state(&fw));
    mock.fail = false;
    assert(!open8gmc_supervisor_step(&s, &fw, sample(0)));
    assert(fw.outputs_confirmed_disabled && (s.faults & OPEN8GMC_SUPERVISION_DISABLE));

    begin(&s, &fw, &mock, 0);
    Open8gmcSupervisionInput in = sample(1);
    in.independent_inhibit_confirmed = false;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(fw.outputs_confirmed_disabled && s.faults == OPEN8GMC_SUPERVISION_INHIBIT);
    assert(open8gmc_init(&fw, (Open8gmcHal){&mock, disable}));
    assert(!open8gmc_supervisor_step(&s, &fw, sample(2)));
    assert(fw.faults && !s.mock_service_eligible);

    begin(&s, &fw, &mock, 0);
    mock.fail = true;
    in = sample(1);
    in.power_good = false;
    in.clock_good = false;
    in.reset_cause = OPEN8GMC_RESET_WATCHDOG;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(!fw.outputs_confirmed_disabled && (fw.faults & OPEN8GMC_FAULT_DISABLE_UNCONFIRMED));
    assert(s.faults == (OPEN8GMC_SUPERVISION_POWER | OPEN8GMC_SUPERVISION_CLOCK |
                        OPEN8GMC_SUPERVISION_RESET | OPEN8GMC_SUPERVISION_DISABLE));
    assert(s.last_reset_cause == OPEN8GMC_RESET_WATCHDOG && s.reset_count == 1);
    mock.fail = false;
    in = sample(2);
    in.reset_cause = OPEN8GMC_RESET_EXTERNAL;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(s.last_reset_cause == OPEN8GMC_RESET_EXTERNAL && s.reset_count == 2);
    assert(fw.outputs_confirmed_disabled && !s.mock_service_eligible);
    assert(!open8gmc_supervisor_step(&s, &fw, sample(3)));
    assert(s.reset_count == 2 && (s.faults & OPEN8GMC_SUPERVISION_RESET));

    begin(&s, &fw, &mock, 0);
    in = sample(1);
    in.reset_cause = (Open8gmcResetCause)99;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(s.last_reset_cause == OPEN8GMC_RESET_UNKNOWN && s.reset_count == 1);
    s.reset_count = UINT32_MAX;
    in.now_us = 2;
    assert(!open8gmc_supervisor_step(&s, &fw, in) && s.reset_count == UINT32_MAX);
}

static void test_configuration(void)
{
    Open8gmcSupervisor s;
    Open8gmcFirmware fw;
    Mock mock;
    begin(&s, &fw, &mock, 0);
    s = (Open8gmcSupervisor){0}; /* No supervisor initialization. */
    assert(!open8gmc_supervisor_step(&s, &fw, sample(0)));
    assert(s.faults == OPEN8GMC_SUPERVISION_CONFIG && fw.faults);

    begin(&s, &fw, &mock, 0);
    Open8gmcSupervisorConfig full = config;
    Open8gmcSupervisionInput in = sample(0);
    full.task_count = OPEN8GMC_MAX_SUPERVISED_TASKS;
    for (unsigned int i = 0; i < full.task_count; ++i) {
        full.task_deadline_us[i] = 1;
        in.tasks[i] = (Open8gmcTaskObservation){0, true, true};
    }
    assert(open8gmc_supervisor_init(&s, &fw, full, 0));
    assert(open8gmc_supervisor_step(&s, &fw, in) && s.mock_service_eligible);
    in.now_us = 1;
    in.tasks[full.task_count - 1].present = false;
    assert(!open8gmc_supervisor_step(&s, &fw, in));
    assert(s.failed_tasks == 1u << (full.task_count - 1));

    for (unsigned int i = 0; i < 4; ++i) {
        begin(&s, &fw, &mock, 0);
        Open8gmcSupervisorConfig invalid = config;
        switch (i) {
        case 0: invalid.startup_deadline_us = 0; break;
        case 1: invalid.task_count = 0; break;
        case 2: invalid.task_count = OPEN8GMC_MAX_SUPERVISED_TASKS + 1; break;
        case 3: invalid.task_deadline_us[1] = 0; break;
        }
        assert(!open8gmc_supervisor_init(&s, &fw, invalid, 0));
        assert(s.faults == OPEN8GMC_SUPERVISION_CONFIG && fw.faults);
        assert(!open8gmc_supervisor_step(&s, &fw, sample(1)));
        assert(!s.mock_service_eligible);
    }
}

int main(void)
{
    test_progress();
    test_startup_and_time();
    test_task_failures();
    test_power_clock_and_reset();
    test_fault_precedence();
    test_configuration();
    return 0;
}
