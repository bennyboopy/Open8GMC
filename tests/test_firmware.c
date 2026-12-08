#include "open8gmc/firmware.h"

#include <assert.h>

typedef struct {
    bool outputs_enabled;
    bool disable_succeeds;
    unsigned int disable_requests;
} MockOutputs;

static bool disable_outputs(void *context)
{
    MockOutputs *outputs = context;
    ++outputs->disable_requests;
    if (outputs->disable_succeeds) {
        outputs->outputs_enabled = false;
    }
    return outputs->disable_succeeds;
}

static void test_initialization_and_safe_state(void)
{
    MockOutputs outputs = {.outputs_enabled = true, .disable_succeeds = true};
    Open8gmcFirmware firmware;
    Open8gmcHal hal = {.context = &outputs, .disable_actuators = disable_outputs};

    bool disabled = open8gmc_init(&firmware, hal);
    assert(disabled);
    assert(firmware.outputs_confirmed_disabled);
    assert(!outputs.outputs_enabled);
    assert(outputs.disable_requests == 1);
    assert(firmware.faults == OPEN8GMC_FAULT_NONE);

    disabled = open8gmc_enter_safe_state(&firmware);
    assert(disabled);
    assert(!outputs.outputs_enabled);
    assert(outputs.disable_requests == 2);
}

static void test_fault_with_successful_disable(void)
{
    MockOutputs outputs = {.disable_succeeds = true};
    Open8gmcFirmware firmware;
    Open8gmcHal hal = {.context = &outputs, .disable_actuators = disable_outputs};
    bool disabled = open8gmc_init(&firmware, hal);
    assert(disabled);

    outputs.outputs_enabled = true;
    open8gmc_report_fault(&firmware);
    assert(firmware.outputs_confirmed_disabled);
    assert(!outputs.outputs_enabled);
    assert(outputs.disable_requests == 2);
    assert(firmware.faults == OPEN8GMC_FAULT_REPORTED);
}

static void test_fault_and_disable_retry(void)
{
    MockOutputs outputs = {.disable_succeeds = true};
    Open8gmcFirmware firmware;
    Open8gmcHal hal = {.context = &outputs, .disable_actuators = disable_outputs};
    bool disabled = open8gmc_init(&firmware, hal);
    assert(disabled);

    outputs.outputs_enabled = true;
    outputs.disable_succeeds = false;
    open8gmc_report_fault(&firmware);
    assert(!firmware.outputs_confirmed_disabled);
    assert(outputs.outputs_enabled);
    assert(outputs.disable_requests == 2);
    assert(firmware.faults ==
           (OPEN8GMC_FAULT_REPORTED | OPEN8GMC_FAULT_DISABLE_UNCONFIRMED));

    outputs.disable_succeeds = true;
    disabled = open8gmc_enter_safe_state(&firmware);
    assert(disabled);
    assert(firmware.outputs_confirmed_disabled);
    assert(!outputs.outputs_enabled);
    assert(outputs.disable_requests == 3);
    assert(firmware.faults ==
           (OPEN8GMC_FAULT_REPORTED | OPEN8GMC_FAULT_DISABLE_UNCONFIRMED));

    disabled = open8gmc_init(&firmware, hal);
    assert(disabled);
    assert(firmware.outputs_confirmed_disabled);
    assert(!outputs.outputs_enabled);
    assert(outputs.disable_requests == 4);
    assert(firmware.faults == OPEN8GMC_FAULT_NONE);
}

static void test_failed_initialization(void)
{
    MockOutputs outputs = {.outputs_enabled = true};
    Open8gmcFirmware firmware;
    Open8gmcHal hal = {.context = &outputs, .disable_actuators = disable_outputs};
    bool disabled = open8gmc_init(&firmware, hal);
    assert(!disabled);
    assert(!firmware.outputs_confirmed_disabled);
    assert(outputs.outputs_enabled);
    assert(outputs.disable_requests == 1);
    assert(firmware.faults == OPEN8GMC_FAULT_DISABLE_UNCONFIRMED);

    disabled = open8gmc_init(&firmware, (Open8gmcHal){0});
    assert(!disabled);
    assert(!firmware.outputs_confirmed_disabled);
    assert(firmware.faults == OPEN8GMC_FAULT_DISABLE_UNCONFIRMED);
}

int main(void)
{
    test_initialization_and_safe_state();
    test_fault_with_successful_disable();
    test_fault_and_disable_retry();
    test_failed_initialization();
    return 0;
}
