#include "open8gmc/etpu.h"

Open8gmcEtpuAllocation open8gmc_etpu_allocate(
    Open8gmcEtpuResources *resources, Open8gmcEtpuMapping mapping)
{
    if (!mapping.native_channel_resolved) {
        return OPEN8GMC_ETPU_UNRESOLVED;
    }
    if (mapping.native_channel >= OPEN8GMC_ETPU_CHANNEL_COUNT) {
        return OPEN8GMC_ETPU_OUT_OF_RANGE;
    }

    Open8gmcEtpuOwner *owner = &resources->channels[mapping.native_channel];
    if (owner->allocated) {
        return OPEN8GMC_ETPU_CONFLICT;
    }
    *owner = (Open8gmcEtpuOwner){
        .allocated = true, .logical_event_id = mapping.logical_event_id
    };
    return OPEN8GMC_ETPU_ALLOCATED;
}
