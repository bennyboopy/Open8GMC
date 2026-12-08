#ifndef OPEN8GMC_FIRMWARE_H
#define OPEN8GMC_FIRMWARE_H

#include <stdbool.h>

typedef struct {
    void *context;
    /*
     * Request that every actuator output be disabled. A true return reports
     * backend confirmation under this software contract and does not establish
     * physical isolation of the actuator circuits.
     */
    bool (*disable_actuators)(void *context);
} Open8gmcHal;

typedef enum {
    OPEN8GMC_FAULT_NONE = 0,
    OPEN8GMC_FAULT_REPORTED = 1,
    OPEN8GMC_FAULT_DISABLE_UNCONFIRMED = 2
} Open8gmcFault;

typedef struct {
    Open8gmcHal hal;
    unsigned int faults;
    bool outputs_confirmed_disabled;
} Open8gmcFirmware;

/*
 * Pass a non-null pointer to writable firmware storage. Initialize it before
 * calling the other functions. The HAL context must outlive the instance.
 * Serialize all calls on that instance, including reinitialization. The HAL
 * callback must not reenter these functions on the same instance.
 * Initialization requests safe state and replaces prior fault history.
 */
bool open8gmc_init(Open8gmcFirmware *firmware, Open8gmcHal hal);
bool open8gmc_enter_safe_state(Open8gmcFirmware *firmware);
void open8gmc_report_fault(Open8gmcFirmware *firmware);

#endif
