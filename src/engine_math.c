#include "open8gmc/engine_math.h"

#include <math.h>

enum { MAX_AXIS_POINTS = 256 };

static bool bracket(Open8gmcAxis axis, double q, size_t *lo, double *f)
{
    if (!axis.points || !axis.unit || !axis.unit[0] || axis.size < 2 ||
        axis.size > MAX_AXIS_POINTS || !isfinite(q)) {
        return false;
    }
    for (size_t i = 0; i < axis.size; ++i) {
        if (!isfinite(axis.points[i]) || (i && !(axis.points[i] > axis.points[i-1]))) {
            return false;
        }
    }
    if (q < axis.points[0] || q > axis.points[axis.size-1]) {
        return false;
    }
    size_t i = 0;
    while (i + 2 < axis.size && q > axis.points[i+1]) {
        ++i;
    }
    double span = axis.points[i+1] - axis.points[i];
    if (!isfinite(span)) {
        return false;
    }
    *lo = i;
    *f = (q - axis.points[i]) / span;
    return true;
}

static double blend(double a, double b, double f)
{
    return a * (1 - f) + b * f;
}

bool open8gmc_interp1(Open8gmcAxis x, const double *v, size_t count, double q, double *out)
{
    size_t i;
    double f;
    if (!v || !out || count != x.size || !bracket(x, q, &i, &f)) {
        return false;
    }
    double r = blend(v[i], v[i+1], f);
    if (!isfinite(r)) {
        return false;
    }
    *out = r;
    return true;
}

bool open8gmc_interp2(Open8gmcAxis x, Open8gmcAxis y, const double *v, size_t count,
                      double xq, double yq, double *out)
{
    size_t i, j;
    double f, g;
    if (!v || !out || !bracket(x, xq, &i, &f) || !bracket(y, yq, &j, &g) ||
        count != x.size * y.size) {
        return false;
    }
    size_t a = j * x.size + i;
    size_t b = a + x.size;
    double r = blend(blend(v[a], v[a+1], f), blend(v[b], v[b+1], f), g);
    if (!isfinite(r)) {
        return false;
    }
    *out = r;
    return true;
}

static bool positive(double value)
{
    return isfinite(value) && value > 0;
}

bool open8gmc_fuel(Open8gmcFuelInput in, Open8gmcAxis voltage,
                   const double *dead, size_t count, Open8gmcFuelResult *out)
{
    if (!out || !in.valid || !in.fresh || !positive(in.map_pa) ||
        !positive(in.volume_m3) || !positive(in.charge_kelvin) ||
        !positive(in.filling) || !positive(in.rpm)) {
        return false;
    }
    double air = in.map_pa * in.volume_m3 * in.filling / (287.05 * in.charge_kelvin);
    if (!positive(air) || !isfinite(287.05 * in.charge_kelvin)) {
        return false;
    }
    Open8gmcFuelResult result = {.air_kg = air, .feasible = true};
    if (!in.fuel_cut) {
        double dwell;
        if (!positive(in.lambda) || !positive(in.stoich_afr) ||
            !positive(in.rail_pa) || in.rail_pa <= in.map_pa ||
            !positive(in.ref_flow_kg_s) || !positive(in.ref_delta_pa) ||
            !positive(in.pulse_window_s) ||
            !open8gmc_interp1(voltage, dead, count, in.supply_v, &dwell) || dwell < 0) {
            return false;
        }
        double afr = in.lambda * in.stoich_afr;
        double flow = in.ref_flow_kg_s * sqrt((in.rail_pa - in.map_pa) / in.ref_delta_pa);
        if (!positive(afr) || !positive(flow)) {
            return false;
        }
        result.fuel_kg = air / afr;
        result.pulse_s = result.fuel_kg / flow + dwell;
        result.duty = result.pulse_s * (in.rpm / 120.0);
        if (!positive(result.fuel_kg) || !positive(result.pulse_s) || !positive(result.duty)) {
            return false;
        }
        result.feasible = result.duty <= 1 && result.pulse_s <= in.pulse_window_s;
    }
    *out = result;
    return true;
}

bool open8gmc_spark(Open8gmcAxis rpm, Open8gmcAxis load, const double *table,
                    size_t count, double speed, double demand, bool valid_and_fresh,
                    double minimum, double maximum, double *out)
{
    double base;
    if (!out || !valid_and_fresh || !isfinite(minimum) || !isfinite(maximum) ||
        minimum > maximum || !open8gmc_interp2(rpm, load, table, count, speed, demand, &base) ||
        base < minimum || base > maximum) {
        return false;
    }
    *out = base;
    return true;
}
