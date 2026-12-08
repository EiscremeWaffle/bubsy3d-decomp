#include "cycle_terrain.h"

void func_80045284(const CycleMovementPoint *position, int16_t radius,
                   int32_t *minimum, int32_t *maximum) {
    int32_t low = 99999, high = -99999;
    int32_t first_z, last_z, first_x, last_x, z, x;

    first_z = (position->xyz.values[2] >> 8) - radius;
    if (first_z < 0) first_z = 0;
    last_z = (position->xyz.values[2] >> 8) + radius;
    if (last_z > g_unknown_800BE1C1 * 8 - 1) last_z = g_unknown_800BE1C1 * 8 - 1;
    first_x = (position->xyz.values[0] >> 8) - radius;
    if (first_x < 0) first_x = 0;
    last_x = (position->xyz.values[0] >> 8) + radius;
    if (last_x > g_unknown_800BE1C2 * 8 - 1) last_x = g_unknown_800BE1C2 * 8 - 1;

    for (z = first_z; z <= last_z; ++z) {
        for (x = first_x; x <= last_x; ++x) {
            uint32_t index = (uint32_t)z * ((uint32_t)g_unknown_800BE63C + 1u) + (uint32_t)x;
            int32_t height = g_unknown_800BE670[index];
            /* A new low is never considered for the high on the same visit. */
            if (height < low) low = height;
            else if (height > high) high = height;
        }
    }
    *minimum = low;
    *maximum = high;
}
