#include "open8gmc/engine_math.h"

#include <assert.h>
#include <math.h>

int main(void)
{
    const double x[] = {1000, 2000, 4000};
    const double y[] = {1, 3};
    const double table[] = {-12, -6, 6, -8, -2, 10};
    double output;
    Open8gmcAxis rpm = {x, 3, "rpm"};
    Open8gmcAxis load = {y, 2, "fraction"};
    assert(open8gmc_interp1(rpm, table, 3, 2000, &output) && output == -6);
    assert(open8gmc_interp1(rpm, table, 3, 3000, &output) && output == 0);
    assert(open8gmc_spark(rpm, load, table, 6, 1500, 2, true, -20, 20, &output));
    assert(output == -7);
    assert(!open8gmc_spark(rpm, load, table, 6, 900, 2, true, -20, 20, &output));
    assert(!open8gmc_interp2(rpm, load, table, 5, 1500, 2, &output));
    assert(isnan(output));
    const double bad_cell[] = {-12, -6, NAN, -8, -2, 10};
    assert(!open8gmc_interp2(rpm, load, bad_cell, 6, 1500, 2, &output) && isnan(output));
    const double bad_spark[] = {-12, -6, 60, -8, -2, 10};
    assert(!open8gmc_spark(rpm, load, bad_spark, 6, 1500, 2, true, -20, 20, &output));
    assert(!open8gmc_spark(load, rpm, table, 6, 2, 1500, true, -20, 20, &output));
    const double repeated[] = {1, 1};
    assert(!open8gmc_interp1((Open8gmcAxis){repeated, 2, "V"}, y, 2, 1, &output));

    const double volt[] = {10, 14};
    const double dead[] = {0.003, 0.001};
    Open8gmcAxis voltage = {volt, 2, "V"};
    Open8gmcFuelInput input = {
        .map_pa = 86115, .rail_pa = 386115, .volume_m3 = 0.0005, .filling = 1,
        .charge_kelvin = 300, .lambda = 1, .stoich_afr = 10, .rpm = 3000,
        .supply_v = 12, .ref_flow_kg_s = 0.01, .ref_delta_pa = 300000,
        .pulse_window_s = 0.02, .min_pulse_s = 0.001, .max_duty = 0.8,
        .valid = true, .fresh = true, .filling_valid = true
    };
    Open8gmcFuelResult result;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result));
    assert(fabs(result.air_kg - 0.0005) < 1e-12);
    assert(fabs(result.fuel_kg - 0.00005) < 1e-12);
    assert(fabs(result.pulse_s - 0.007) < 1e-12 && result.feasible);
    input.min_pulse_s = result.pulse_s;
    input.max_duty = result.duty;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result) && result.feasible);
    input.min_pulse_s = result.pulse_s + 0.001;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result) && !result.feasible);
    assert(fabs(result.pulse_s - 0.007) < 1e-12);
    input.min_pulse_s = 0.001;
    input.max_duty = 0.1;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result) && !result.feasible);
    assert(result.duty < 1);
    input.max_duty = 0.8;
    const double bad_dead[] = {0.003, -0.001};
    assert(!open8gmc_fuel(input, voltage, bad_dead, 2, &result));
    assert(!result.feasible && result.pulse_s == 0);
    input.filling_valid = false;
    assert(!open8gmc_fuel(input, voltage, dead, 2, &result));
    input.filling_valid = true;
    input.rail_pa = input.map_pa + 75000;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result));
    assert(fabs(result.pulse_s - 0.012) < 1e-12);
    input.lambda = 2;
    input.stoich_afr = 20;
    input.pulse_window_s = 0.003;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result));
    assert(fabs(result.fuel_kg - 0.0000125) < 1e-12 && !result.feasible);
    input.rpm = 100000;
    input.pulse_window_s = 1;
    assert(open8gmc_fuel(input, voltage, dead, 2, &result) && result.duty > 1 && !result.feasible);
    input.fuel_cut = true;
    assert(open8gmc_fuel(input, voltage, NULL, 0, &result) && result.pulse_s == 0);
    input.fresh = false;
    assert(!open8gmc_fuel(input, voltage, dead, 2, &result));
    input.fresh = true;
    input.charge_kelvin = NAN;
    assert(!open8gmc_fuel(input, voltage, dead, 2, &result));
    return 0;
}
