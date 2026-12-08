/* Readable GTE-assisted candidates; not yet byte-matched to the originals. */
#include "sqrt_backend.h"

static __inline__ uint32_t leading_sign_count(int32_t value) {
#ifdef BUBSY3D_MATCH_ORIGINAL_L0
    uint32_t count;
    __asm__ volatile(
        "mtc2 %1,$30\n\t"
        "nop\n\t"
        "nop\n\t"
        "mfc2 %0,$31"
        : "=r"(count) : "r"(value));
    return count;
#else
    uint32_t bits = (uint32_t)value;
    uint32_t count = 0;

    if (bits & 0x80000000u) {
        bits = ~bits;
    }
    while ((bits & 0x80000000u) == 0 && count < 32) {
        bits <<= 1;
        count++;
    }
    return count;
#endif
}

static __inline__ int32_t signed_word(uint32_t bits) {
    return bits & 0x80000000u ? -1 - (int32_t)~bits : (int32_t)bits;
}

static __inline__ int16_t lookup_sample(int32_t value, int32_t even_count) {
    int32_t left_shift = even_count - 24;
    int32_t normalized;

    if (left_shift >= 0) {
        normalized = signed_word((uint32_t)value << left_shift);
    } else {
        normalized = value >> -left_shift;
    }
    /* The domain includes negative indices relative to the positive sqrt table. */
    return g_sqrt_lookup_domain[normalized + 256];
}

int32_t func_800764D0(int32_t value) {
    uint32_t leading = leading_sign_count(value);
    int32_t even_count;
    uint32_t sample;

    if (leading == 32) {
        return 0;
    }
    even_count = (int32_t)(leading & ~1u);
    sample = (uint32_t)lookup_sample(value, even_count);
    return (int32_t)((sample << (15 - even_count / 2)) >> 12);
}

int32_t func_80076554(int32_t value) {
    uint32_t leading = leading_sign_count(value);
    int32_t even_count, shift;
    uint32_t sample;

    if (leading == 32) {
        return 0;
    }
    even_count = (int32_t)(leading & ~1u);
    sample = (uint32_t)lookup_sample(value, even_count);
    shift = 9 - even_count / 2;
    return signed_word(shift < 0 ? sample >> -shift : sample << shift);
}
