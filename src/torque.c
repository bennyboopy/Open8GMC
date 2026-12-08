#include "open8gmc/torque.h"

#include <math.h>

static bool fresh(uint64_t sample, uint64_t now, uint64_t max_age)
{
    return sample <= now && now - sample <= max_age;
}

bool open8gmc_torque(Open8gmcTorqueInput in, Open8gmcTorqueCalibration c,
                     Open8gmcTorqueEstimate *out)
{
    if (!out) {
        return false;
    }
    *out = (Open8gmcTorqueEstimate){0};
    if (!in.valid || !in.cylinders || !in.cylinder_count || in.cylinder_count > 16 ||
        !c.provenance || !c.provenance[0] || !in.valve_mode || in.valve_mode != c.valve_mode ||
        !isfinite(in.rpm) || in.rpm <= 0 || !isfinite(in.lhv_j_kg) || in.lhv_j_kg <= 0 ||
        !isfinite(in.displacement_m3) || in.displacement_m3 <= 0 ||
        !fresh(in.timestamp_us, in.now_us, in.max_age_us)) {
        return false;
    }

    uint64_t oldest = in.timestamp_us;
    uint64_t newest = in.timestamp_us;
    double estimated_burned_kg = 0;
    for (size_t i = 0; i < in.cylinder_count; ++i) {
        Open8gmcDeliveredFuel fuel = in.cylinders[i];
        if (!fuel.valid || !isfinite(fuel.kg_per_cycle) || fuel.kg_per_cycle < 0 ||
            !fresh(fuel.timestamp_us, in.now_us, in.max_age_us)) {
            return false;
        }
        if (fuel.timestamp_us < oldest) {
            oldest = fuel.timestamp_us;
        }
        if (fuel.timestamp_us > newest) {
            newest = fuel.timestamp_us;
        }
        if (fuel.kg_per_cycle > 0) {
            if (!fuel.combustion_estimate_valid || !isfinite(fuel.estimated_burn_fraction) ||
                fuel.estimated_burn_fraction < 0 || fuel.estimated_burn_fraction > 1) {
                return false;
            }
            estimated_burned_kg += fuel.kg_per_cycle * fuel.estimated_burn_fraction;
        }
    }
    if (newest - oldest > in.max_skew_us || !isfinite(estimated_burned_kg)) {
        return false;
    }

    double efficiency, spark, reference, pumping, friction;
    if (!open8gmc_interp2(c.rpm, c.load, c.gross_efficiency, c.surface_count,
                         in.rpm, in.load, &efficiency) || efficiency <= 0 || efficiency > 1 ||
        !open8gmc_interp1(c.spark_delta, c.spark_factor, c.spark_count, 0, &reference) ||
        reference != 1 ||
        !open8gmc_interp1(c.spark_delta, c.spark_factor, c.spark_count, in.spark_delta_deg, &spark) ||
        spark < 0 || spark > 1 ||
        !open8gmc_interp2(c.rpm, c.load, c.pumping_nm, c.surface_count, in.rpm, in.load, &pumping) ||
        !open8gmc_interp2(c.rpm, c.load, c.friction_accessory_nm, c.surface_count, in.rpm, in.load, &friction) ||
        friction < 0) {
        return false;
    }

    const double two_pi = 6.2831853071795864769;
    double gross = estimated_burned_kg * in.lhv_j_kg * efficiency * spark / (2 * two_pi);
    double brake = gross + pumping - friction;
    double bmep = brake * (2 * two_pi) / in.displacement_m3;
    double power = brake * (two_pi / 60) * in.rpm;
    if (!isfinite(gross) || !isfinite(brake) || !isfinite(bmep) || !isfinite(power)) {
        return false;
    }
    *out = (Open8gmcTorqueEstimate){
        .gross_indicated_nm = gross, .pumping_nm = pumping, .friction_accessory_nm = friction,
        .brake_nm = brake, .bmep_pa = bmep, .power_w = power,
        .provenance = c.provenance, .valid = true
    };
    return true;
}
