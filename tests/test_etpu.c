#include "open8gmc/etpu.h"

#include <assert.h>

int main(void)
{
    Open8gmcEtpuResources resources = {0};
    Open8gmcEtpuMapping first = {
        .logical_event_id = 1000, .native_channel_resolved = true, .native_channel = 31
    };
    Open8gmcEtpuMapping second = {
        .logical_event_id = 0, .native_channel_resolved = true, .native_channel = 31
    };
    assert(open8gmc_etpu_allocate(&resources, first) == OPEN8GMC_ETPU_ALLOCATED);
    assert(open8gmc_etpu_allocate(&resources, first) == OPEN8GMC_ETPU_CONFLICT);
    assert(open8gmc_etpu_allocate(&resources, second) == OPEN8GMC_ETPU_CONFLICT);
    assert(resources.channels[31].allocated);
    assert(resources.channels[31].logical_event_id == 1000);

    second.native_channel = 32;
    assert(open8gmc_etpu_allocate(&resources, second) == OPEN8GMC_ETPU_OUT_OF_RANGE);
    second.native_channel = 0;
    second.native_channel_resolved = false;
    assert(open8gmc_etpu_allocate(&resources, second) == OPEN8GMC_ETPU_UNRESOLVED);
    assert(!resources.channels[0].allocated);
    second.native_channel_resolved = true;
    assert(open8gmc_etpu_allocate(&resources, second) == OPEN8GMC_ETPU_ALLOCATED);
    assert(resources.channels[0].allocated);
    assert(resources.channels[0].logical_event_id == 0);
    return 0;
}
