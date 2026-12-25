#ifndef OPEN8GMC_MULTIAIR_H
#define OPEN8GMC_MULTIAIR_H

#include "open8gmc/etpu.h"
#include "open8gmc/firmware.h"
#include "open8gmc/trigger.h"

/* Host-only synthetic fixtures. All angles are crank millidegrees.
 * Reserve mapping in the mock allocator before replay. */
typedef struct {
    bool valid;
    uint64_t generation;
    Open8gmcEtpuMapping mapping;
    unsigned int advance_mdeg, min_width_mdeg, max_width_mdeg;
} Open8gmcMultiAirCalibration;

/* Read-only simulated driver status. There is no command callback. */
typedef struct {
    bool valid, fault;
    uint64_t timestamp_us;
} Open8gmcMultiAirDriver;

typedef struct {
    bool valid;
    uint64_t generation;
    unsigned int start_mdeg, end_mdeg; /* Desired valve event in [0, 720000). */
    Open8gmcMultiAirDriver driver;
} Open8gmcMultiAirRequest;

typedef struct {
    bool valid;
    unsigned int start_mdeg, end_mdeg; /* Hypothetical electrical interval. */
    uint64_t duration_us;
} Open8gmcMultiAirWindow;

/* Independent lift sample. Never infer it from an electrical window. */
typedef struct {
    bool valid;
    uint64_t timestamp_us;
    unsigned int cycle_mdeg;
    double lift_m;
} Open8gmcMultiAirObservation;

bool open8gmc_multiair_observation_valid(Open8gmcMultiAirObservation sample,
                                        uint64_t now_us, uint64_t max_age_us);

/* Positive spans up to one cycle at constant RPM. Round to nearest unit,
 * ties up. Reject results below one unit or outside the output domain.
 * Failure clears any supplied result. */
bool open8gmc_multiair_time_us(unsigned int span_mdeg, double rpm, uint64_t *duration_us);
bool open8gmc_multiair_angle_mdeg(uint64_t duration_us, double rpm, unsigned int *span_mdeg);

/* Use initialized firmware and trigger state on one serialized replay clock.
 * The request is for this evaluation only. Failure clears any supplied window.
 * No physical channel, cylinder, polarity or output schedule is produced. */
bool open8gmc_multiair_window(const Open8gmcFirmware *firmware,
                             const Open8gmcTrigger *trigger,
                             const Open8gmcEtpuResources *resources,
                             Open8gmcMultiAirCalibration calibration,
                             Open8gmcMultiAirRequest request,
                             uint64_t now_us, uint64_t max_age_us,
                             Open8gmcMultiAirWindow *window);

#endif
