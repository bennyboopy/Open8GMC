#ifndef OPEN8GMC_ETPU_H
#define OPEN8GMC_ETPU_H

#include <stdbool.h>

enum { OPEN8GMC_ETPU_CHANNEL_COUNT = 32 };

typedef struct {
    unsigned int logical_event_id;
    bool native_channel_resolved;
    unsigned int native_channel;
} Open8gmcEtpuMapping;

typedef enum {
    OPEN8GMC_ETPU_ALLOCATED,
    OPEN8GMC_ETPU_UNRESOLVED,
    OPEN8GMC_ETPU_OUT_OF_RANGE,
    OPEN8GMC_ETPU_CONFLICT
} Open8gmcEtpuAllocation;

typedef struct {
    bool allocated;
    unsigned int logical_event_id;
} Open8gmcEtpuOwner;

typedef struct {
    Open8gmcEtpuOwner channels[OPEN8GMC_ETPU_CHANNEL_COUNT];
} Open8gmcEtpuResources;

/* Zero-initialize resources before use. This host model never writes hardware. */
Open8gmcEtpuAllocation open8gmc_etpu_allocate(
    Open8gmcEtpuResources *resources, Open8gmcEtpuMapping mapping);

#endif
