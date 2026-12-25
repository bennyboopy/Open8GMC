#ifndef OPEN8GMC_TORQUE_H
#define OPEN8GMC_TORQUE_H

#include "open8gmc/engine_math.h"
#include <stdint.h>

typedef struct {
    double kg_per_cycle;
    uint64_t timestamp_us;
    bool valid;
    /* For nonzero delivery, supply estimated burned fraction in [0, 1].
     * Zero represents an estimated complete misfire. */
    double estimated_burn_fraction;
    bool combustion_estimate_valid;
} Open8gmcDeliveredFuel;

typedef struct {
    const Open8gmcDeliveredFuel *cylinders;
    size_t cylinder_count;
    double rpm, load, spark_delta_deg, lhv_j_kg, displacement_m3;
    unsigned int valve_mode;
    uint64_t timestamp_us, now_us, max_age_us, max_skew_us;
    bool valid;
} Open8gmcTorqueInput;

typedef struct {
    Open8gmcAxis rpm, load, spark_delta; /* "rpm", "fraction", "crank degree" */
    const double *gross_efficiency, *pumping_nm, *friction_accessory_nm, *spark_factor;
    size_t surface_count, spark_count;
    unsigned int valve_mode;
    const char *provenance;
} Open8gmcTorqueCalibration;

typedef struct {
    double gross_indicated_nm, pumping_nm, friction_accessory_nm, brake_nm, bmep_pa, power_w;
    const char *provenance;
    bool valid;
} Open8gmcTorqueEstimate;

bool open8gmc_torque(Open8gmcTorqueInput input, Open8gmcTorqueCalibration calibration,
                     Open8gmcTorqueEstimate *estimate);

#endif
