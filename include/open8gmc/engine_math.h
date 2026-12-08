#ifndef OPEN8GMC_ENGINE_MATH_H
#define OPEN8GMC_ENGINE_MATH_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const double *points;
    size_t size;
    const char *unit;
} Open8gmcAxis;

/* Tables have exactly count entries. 2D tables store x as the fast axis.
 * Scalar results are set to NaN on failure. Always check the return value. */
bool open8gmc_interp1(Open8gmcAxis x, const double *values, size_t count,
                      double query, double *result);
bool open8gmc_interp2(Open8gmcAxis x, Open8gmcAxis y, const double *values,
                      size_t count, double x_query, double y_query, double *result);

typedef struct {
    double map_pa, rail_pa, volume_m3, filling, charge_kelvin;
    double lambda, stoich_afr, rpm, supply_v;
    double ref_flow_kg_s, ref_delta_pa, pulse_window_s;
    double min_pulse_s, max_duty; /* Characterized nonzero pulse and duty fraction. */
    bool valid, fresh, fuel_cut, filling_valid;
} Open8gmcFuelInput;

typedef struct {
    double air_kg, fuel_kg, pulse_s, duty;
    bool feasible;
} Open8gmcFuelResult;

/* Voltage axis uses V. Spark axes use rpm and fraction. Fuel failure clears result.
 * filling_valid confirms that fresh-air filling applies to the supplied valve mode. */
bool open8gmc_fuel(Open8gmcFuelInput in, Open8gmcAxis voltage,
                   const double *dead_time_s, size_t count, Open8gmcFuelResult *result);
bool open8gmc_spark(Open8gmcAxis rpm, Open8gmcAxis load, const double *table,
                    size_t count, double speed, double demand, bool valid_and_fresh,
                    double min_btdc, double max_btdc, double *base_btdc);

#endif
