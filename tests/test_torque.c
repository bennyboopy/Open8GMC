#include "open8gmc/torque.h"

#include <assert.h>
#include <math.h>

int main(void)
{
    const double rpm[] = {1000, 2000}, load[] = {0, 1}, spark[] = {-10, 0};
    const double eff[] = {0.5, 0.5, 0.5, 0.5}, pump[] = {-2, -2, -2, -2};
    const double friction[] = {3, 3, 3, 3}, factor[] = {0.5, 1};
    Open8gmcTorqueCalibration c = {
        .rpm = {rpm, 2, "rpm"}, .load = {load, 2, "fraction"},
        .spark_delta = {spark, 2, "crank degree"},
        .gross_efficiency = eff, .pumping_nm = pump, .friction_accessory_nm = friction,
        .spark_factor = factor, .surface_count = 4, .spark_count = 2,
        .valve_mode = 1, .provenance = "synthetic test"
    };
    Open8gmcDeliveredFuel fuel[] = {
        {0.00001, 99, true, 1, true}, {0.00001, 100, true, 1, true}
    };
    Open8gmcTorqueInput in = {
        .cylinders = fuel, .cylinder_count = 1, .rpm = 1500, .load = 0.5,
        .lhv_j_kg = 40000000, .displacement_m3 = 0.001, .valve_mode = 1,
        .timestamp_us = 100, .now_us = 105, .max_age_us = 10, .max_skew_us = 1, .valid = true
    };
    const double pi = 3.14159265358979323846;
    Open8gmcTorqueEstimate result;
    assert(open8gmc_torque(in, c, &result) && result.valid);
    assert(fabs(result.gross_indicated_nm - 200 / (4 * pi)) < 1e-12);
    in.cylinder_count = 2;
    assert(open8gmc_torque(in, c, &result));
    assert(fabs(result.gross_indicated_nm - 400 / (4 * pi)) < 1e-12);
    assert(fabs(result.brake_nm - (result.gross_indicated_nm - 5)) < 1e-12);
    assert(fabs(result.power_w - result.brake_nm * 50 * pi) < 1e-10);
    assert(fabs(result.bmep_pa - result.brake_nm * 4000 * pi) < 1e-9);
    in.spark_delta_deg = -10;
    in.lhv_j_kg = 20000000;
    assert(open8gmc_torque(in, c, &result));
    assert(fabs(result.gross_indicated_nm - 100 / (4 * pi)) < 1e-12);
    assert(result.friction_accessory_nm == 3);
    fuel[1].combustion_estimate_valid = false;
    assert(!open8gmc_torque(in, c, &result) && !result.valid);
    fuel[1].combustion_estimate_valid = true;
    fuel[1].estimated_burn_fraction = 0;
    assert(open8gmc_torque(in, c, &result));
    assert(fabs(result.gross_indicated_nm - 50 / (4 * pi)) < 1e-12);
    fuel[0].estimated_burn_fraction = 0.5;
    assert(open8gmc_torque(in, c, &result));
    assert(fabs(result.gross_indicated_nm - 25 / (4 * pi)) < 1e-12);
    fuel[0].estimated_burn_fraction = 1.1;
    assert(!open8gmc_torque(in, c, &result) && !result.valid);
    fuel[0].combustion_estimate_valid = false;
    fuel[0].kg_per_cycle = fuel[1].kg_per_cycle = 0;
    assert(open8gmc_torque(in, c, &result) && result.brake_nm == -5);
    const double bad[] = {1.5, 1.5, 1.5, 1.5};
    Open8gmcTorqueCalibration invalid = c;
    invalid.gross_efficiency = bad;
    assert(!open8gmc_torque(in, invalid, &result) && !result.valid);
    /* A local average can hide a bad calibration cell. */
    const double masked_eff[] = {0.5, 0.5, 0.5, 1.1};
    const double masked_loss[] = {3, 3, -1, 3};
    const double masked_spark[] = {-0.5, 1};
    invalid.gross_efficiency = masked_eff;
    assert(!open8gmc_torque(in, invalid, &result) && !result.valid);
    invalid = c;
    invalid.friction_accessory_nm = masked_loss;
    assert(!open8gmc_torque(in, invalid, &result) && !result.valid);
    invalid = c;
    invalid.spark_factor = masked_spark;
    in.spark_delta_deg = 0;
    assert(!open8gmc_torque(in, invalid, &result) && !result.valid);
    invalid = c;
    invalid.rpm.unit = "rad/s";
    assert(!open8gmc_torque(in, invalid, &result));
    invalid = c;
    invalid.load.unit = "%";
    assert(!open8gmc_torque(in, invalid, &result));
    invalid = c;
    invalid.spark_delta.unit = NULL;
    assert(!open8gmc_torque(in, invalid, &result));
    in.rpm = 0;
    assert(!open8gmc_torque(in, c, &result) && !result.valid);
    in.rpm = 1500;
    in.max_skew_us = 0;
    assert(!open8gmc_torque(in, c, &result));
    in.max_skew_us = 1;
    in.now_us = 111;
    assert(!open8gmc_torque(in, c, &result));
    in.now_us = 105;
    fuel[1].valid = false;
    assert(!open8gmc_torque(in, c, &result));
    fuel[1].valid = true;
    in.rpm = 0;
    assert(!open8gmc_torque(in, c, &result));
    return 0;
}
