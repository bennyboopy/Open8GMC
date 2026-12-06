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

/* Initialize in safe state. The HAL context must outlive the firmware instance. */
bool open8gmc_init(Open8gmcFirmware *firmware, Open8gmcHal hal);
bool open8gmc_enter_safe_state(Open8gmcFirmware *firmware);
void open8gmc_report_fault(Open8gmcFirmware *firmware);

#endif
