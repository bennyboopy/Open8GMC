#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t tag;
    uint32_t flags;
} WireWords;

_Static_assert(sizeof(void *) == 4, "requires a 32-bit target ABI");
_Static_assert(sizeof(float) == 4 && sizeof(double) == 8, "requires full-width double");
_Static_assert(sizeof(WireWords) == 8 && offsetof(WireWords, flags) == 4,
               "unexpected fixed-width layout");

static volatile uint32_t seed = 3;
volatile WireWords observed;

uint32_t probe_branch(uint32_t value, uint32_t (*next)(uint32_t))
{
    observed.tag = value;
    if (value < seed) {
        observed.flags = next(value);
    } else {
        observed.flags = value ^ seed;
    }
    return observed.flags;
}

uint64_t probe_divide(uint64_t numerator, uint64_t divisor)
{
    return numerator / divisor;
}

double probe_float(float a, double b)
{
    return (double)a / b + __builtin_sqrt(b);
}
