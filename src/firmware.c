#include "open8gmc/firmware.h"

#include <stddef.h>

bool open8gmc_init(Open8gmcFirmware *firmware, Open8gmcHal hal)
{
    *firmware = (Open8gmcFirmware){.hal = hal};
    return open8gmc_enter_safe_state(firmware);
}

bool open8gmc_enter_safe_state(Open8gmcFirmware *firmware)
{
    firmware->outputs_confirmed_disabled =
        firmware->hal.disable_actuators != NULL &&
        firmware->hal.disable_actuators(firmware->hal.context);

    if (!firmware->outputs_confirmed_disabled) {
        firmware->faults |= OPEN8GMC_FAULT_DISABLE_UNCONFIRMED;
    }

    return firmware->outputs_confirmed_disabled;
}

void open8gmc_report_fault(Open8gmcFirmware *firmware)
{
    firmware->faults |= OPEN8GMC_FAULT_REPORTED;
    open8gmc_enter_safe_state(firmware);
}
