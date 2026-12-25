#include "open8gmc/pressure.h"

#include <stddef.h>

static bool fresh(uint64_t timestamp_ms, uint64_t now_ms, uint64_t max_age_ms)
{
    return timestamp_ms <= now_ms && now_ms - timestamp_ms <= max_age_ms;
}

static bool valid_calibration(Open8gmcPressureCalibration c)
{
    return c.full_scale_count > 0 && c.reference_mv > 0 &&
           c.electrical_min_mv <= c.low_mv && c.low_mv < c.high_mv &&
           c.high_mv <= c.electrical_max_mv &&
           c.electrical_max_mv <= c.reference_mv && c.low_pa < c.high_pa;
}

Open8gmcPressureReading open8gmc_pressure_read(
    Open8gmcPressureHal hal, Open8gmcPressureSensor sensor,
    Open8gmcPressureCalibration c, uint64_t now_ms, uint64_t max_age_ms)
{
    if ((unsigned int)sensor >= OPEN8GMC_PRESSURE_SENSOR_COUNT ||
        !valid_calibration(c)) {
        return (Open8gmcPressureReading){.status = OPEN8GMC_PRESSURE_BAD_CONFIG};
    }

    Open8gmcPressureSample sample = {0};
    if (hal.read == NULL || !hal.read(hal.context, sensor, &sample) || !sample.valid) {
        return (Open8gmcPressureReading){.status = OPEN8GMC_PRESSURE_NO_SAMPLE};
    }
    if (!fresh(sample.timestamp_ms, now_ms, max_age_ms)) {
        return (Open8gmcPressureReading){.status = OPEN8GMC_PRESSURE_STALE};
    }
    if (sample.count > c.full_scale_count) {
        return (Open8gmcPressureReading){.status = OPEN8GMC_PRESSURE_ADC_RANGE};
    }

    /* Compare exact scaled integers before converting to engineering units. */
    uint64_t scaled = (uint64_t)sample.count * c.reference_mv;
    uint64_t full_scale = c.full_scale_count;
    if (scaled < c.electrical_min_mv * full_scale ||
        scaled > c.electrical_max_mv * full_scale) {
        return (Open8gmcPressureReading){.status = OPEN8GMC_PRESSURE_ELECTRICAL_RANGE};
    }

    Open8gmcPressureReading reading = {
        .status = OPEN8GMC_PRESSURE_OK,
        .timestamp_ms = sample.timestamp_ms,
        .millivolts = (double)scaled / c.full_scale_count
    };
    uint64_t low = c.low_mv * full_scale;
    uint64_t high = c.high_mv * full_scale;
    if (scaled < low) {
        reading.absolute_pa = c.low_pa;
        reading.status = OPEN8GMC_PRESSURE_SATURATED;
    } else if (scaled > high) {
        reading.absolute_pa = c.high_pa;
        reading.status = OPEN8GMC_PRESSURE_SATURATED;
    } else {
        double fraction = (double)(scaled - low) / (double)(high - low);
        reading.absolute_pa = c.low_pa + fraction * (c.high_pa - c.low_pa);
    }
    return reading;
}

bool open8gmc_pressure_difference(
    Open8gmcPressureReading lhs, Open8gmcPressureReading rhs,
    uint64_t now_ms, uint64_t max_age_ms, uint64_t max_skew_ms,
    double *difference_pa)
{
    if (difference_pa == NULL ||
        lhs.status != OPEN8GMC_PRESSURE_OK || rhs.status != OPEN8GMC_PRESSURE_OK ||
        !fresh(lhs.timestamp_ms, now_ms, max_age_ms) ||
        !fresh(rhs.timestamp_ms, now_ms, max_age_ms) ||
        !(lhs.absolute_pa >= 0 && lhs.absolute_pa <= UINT32_MAX) ||
        !(rhs.absolute_pa >= 0 && rhs.absolute_pa <= UINT32_MAX)) {
        return false;
    }

    uint64_t newer = lhs.timestamp_ms >= rhs.timestamp_ms
        ? lhs.timestamp_ms : rhs.timestamp_ms;
    uint64_t older = lhs.timestamp_ms >= rhs.timestamp_ms
        ? rhs.timestamp_ms : lhs.timestamp_ms;
    if (newer - older > max_skew_ms) {
        return false;
    }

    *difference_pa = lhs.absolute_pa - rhs.absolute_pa;
    return true;
}
