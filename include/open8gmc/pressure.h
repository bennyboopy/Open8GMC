#ifndef OPEN8GMC_PRESSURE_H
#define OPEN8GMC_PRESSURE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OPEN8GMC_MAP,
    OPEN8GMC_TIP,
    OPEN8GMC_BARO,
    OPEN8GMC_PRESSURE_SENSOR_COUNT
} Open8gmcPressureSensor;

/* Mapping metadata is separate from logical mock acquisition. */
typedef struct {
    bool adc_known;
    unsigned int adc_channel;
    bool connector_known;
    unsigned int connector_pin;
} Open8gmcPressureMapping;

typedef struct {
    uint32_t count;
    uint64_t timestamp_ms;
    bool valid;
} Open8gmcPressureSample;

typedef struct {
    void *context;
    bool (*read)(void *context, Open8gmcPressureSensor sensor,
                 Open8gmcPressureSample *sample);
} Open8gmcPressureHal;

typedef struct {
    uint32_t full_scale_count;
    uint32_t reference_mv;
    uint32_t electrical_min_mv;
    uint32_t electrical_max_mv;
    uint32_t low_mv;
    uint32_t high_mv;
    uint32_t low_pa;
    uint32_t high_pa;
} Open8gmcPressureCalibration;

typedef enum {
    OPEN8GMC_PRESSURE_NO_SAMPLE,
    OPEN8GMC_PRESSURE_OK,
    OPEN8GMC_PRESSURE_SATURATED,
    OPEN8GMC_PRESSURE_BAD_CONFIG,
    OPEN8GMC_PRESSURE_STALE,
    OPEN8GMC_PRESSURE_ADC_RANGE,
    OPEN8GMC_PRESSURE_ELECTRICAL_RANGE
} Open8gmcPressureStatus;

typedef struct {
    Open8gmcPressureStatus status;
    uint64_t timestamp_ms;
    double millivolts;
    double absolute_pa; /* Fractional Pa in the host model. */
} Open8gmcPressureReading;

/* Use one monotonic millisecond clock without wrap. Future timestamps are stale. */
Open8gmcPressureReading open8gmc_pressure_read(
    Open8gmcPressureHal hal, Open8gmcPressureSensor sensor,
    Open8gmcPressureCalibration calibration, uint64_t now_ms, uint64_t max_age_ms);

/* Require fresh, unsaturated readings within max_skew_ms before computing lhs - rhs.
 * Only consume *difference_pa on true. Failure leaves it unchanged. */
bool open8gmc_pressure_difference(
    Open8gmcPressureReading lhs, Open8gmcPressureReading rhs,
    uint64_t now_ms, uint64_t max_age_ms, uint64_t max_skew_ms,
    double *difference_pa);

#endif
