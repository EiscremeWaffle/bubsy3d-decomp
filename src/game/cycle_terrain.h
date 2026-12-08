#ifndef BUBSY3D_CYCLE_TERRAIN_H
#define BUBSY3D_CYCLE_TERRAIN_H

#include "cycle_movement_oriented.h"

extern uint8_t g_unknown_800BE1C1, g_unknown_800BE1C2;
extern int32_t g_unknown_800BE63C;
extern const int8_t *g_unknown_800BE670;

void func_80045284(const CycleMovementPoint *position, int16_t radius,
                   int32_t *minimum, int32_t *maximum);

#endif
