#include "open8gmc/pressure.h"

#include <assert.h>
#include <math.h>

static const Open8gmcPressureCalibration calibration = {
    .full_scale_count = 5000, .reference_mv = 5000,
    .electrical_min_mv = 100, .electrical_max_mv = 4900,
    .low_mv = 250, .high_mv = 4750, .low_pa = 20000, .high_pa = 300000
};

static bool read_mock(void *context, Open8gmcPressureSensor sensor,
                      Open8gmcPressureSample *sample)
{
    Open8gmcPressureSample *samples = context;
    *sample = samples[sensor];
    return true;
}

static bool reject_sample(void *context, Open8gmcPressureSensor sensor,
                          Open8gmcPressureSample *sample)
{
    read_mock(context, sensor, sample);
    return false;
}

int main(void)
{
    Open8gmcPressureSample samples[OPEN8GMC_PRESSURE_SENSOR_COUNT] = {
        [OPEN8GMC_MAP] = {250, 100, true},
        [OPEN8GMC_TIP] = {2500, 100, true},
        [OPEN8GMC_BARO] = {4750, 101, true},
    };
    Open8gmcPressureHal hal = {.context = samples, .read = read_mock};
    Open8gmcPressureReading map = open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10);
    Open8gmcPressureReading tip = open8gmc_pressure_read(hal, OPEN8GMC_TIP, calibration, 110, 10);
    Open8gmcPressureReading baro = open8gmc_pressure_read(hal, OPEN8GMC_BARO, calibration, 110, 10);
    assert(map.status == OPEN8GMC_PRESSURE_OK && map.absolute_pa == 20000);
    assert(tip.status == OPEN8GMC_PRESSURE_OK && tip.absolute_pa == 160000);
    assert(baro.status == OPEN8GMC_PRESSURE_OK && baro.absolute_pa == 300000);
    assert(map.millivolts == 250 && tip.millivolts == 2500 && baro.millivolts == 4750);

    double gauge;
    assert(open8gmc_pressure_difference(map, baro, 110, 10, 1, &gauge));
    assert(gauge == -280000);
    assert(!open8gmc_pressure_difference(map, baro, 110, 10, 0, &gauge));
    assert(!open8gmc_pressure_difference(map, baro, 111, 10, 1, &gauge));
    assert(gauge == -280000);
    map.absolute_pa = NAN;
    assert(!open8gmc_pressure_difference(map, baro, 110, 10, 1, &gauge));

    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 99, 10).status ==
           OPEN8GMC_PRESSURE_STALE);
    samples[OPEN8GMC_MAP].timestamp_ms = UINT64_MAX;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 0, 10).status ==
           OPEN8GMC_PRESSURE_STALE);
    samples[OPEN8GMC_MAP].timestamp_ms = 100;

    samples[OPEN8GMC_MAP].count = 5001;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10).status ==
           OPEN8GMC_PRESSURE_ADC_RANGE);
    samples[OPEN8GMC_MAP].count = 99;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10).status ==
           OPEN8GMC_PRESSURE_ELECTRICAL_RANGE);
    samples[OPEN8GMC_MAP].count = 100;
    map = open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10);
    assert(map.status == OPEN8GMC_PRESSURE_SATURATED && map.absolute_pa == 20000);
    assert(!open8gmc_pressure_difference(map, baro, 110, 10, 1, &gauge));

    samples[OPEN8GMC_MAP].count = 4900;
    map = open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10);
    assert(map.status == OPEN8GMC_PRESSURE_SATURATED && map.absolute_pa == 300000);
    samples[OPEN8GMC_MAP].count = 4901;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10).status ==
           OPEN8GMC_PRESSURE_ELECTRICAL_RANGE);
    hal.read = reject_sample;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_TIP, calibration, 110, 10).status ==
           OPEN8GMC_PRESSURE_NO_SAMPLE);
    hal.read = read_mock;
    samples[OPEN8GMC_MAP].valid = false;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, calibration, 110, 10).status ==
           OPEN8GMC_PRESSURE_NO_SAMPLE);
    assert(open8gmc_pressure_read((Open8gmcPressureHal){0}, OPEN8GMC_MAP,
                                 calibration, 110, 10).status == OPEN8GMC_PRESSURE_NO_SAMPLE);
    Open8gmcPressureCalibration bad = calibration;
    bad.high_mv = bad.low_mv;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, bad, 110, 10).status ==
           OPEN8GMC_PRESSURE_BAD_CONFIG);
    bad = calibration;
    bad.high_pa = bad.low_pa - 1;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, bad, 110, 10).status ==
           OPEN8GMC_PRESSURE_BAD_CONFIG);
    bad = calibration;
    bad.full_scale_count = 0;
    assert(open8gmc_pressure_read(hal, OPEN8GMC_MAP, bad, 110, 10).status ==
           OPEN8GMC_PRESSURE_BAD_CONFIG);
    return 0;
}
