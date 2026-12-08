#ifndef BUBSY3D_CYCLE_MOVEMENT_ORIENTED_H
#define BUBSY3D_CYCLE_MOVEMENT_ORIENTED_H

#include "cycle_movement_setup.h"

/* The helpers operate on XYZ, but setup also copies whole four-word records. */
typedef struct CycleMovementPoint {
    GroundedTransformVector xyz;
    uint32_t fourth;
} CycleMovementPoint;

extern CycleMovementPoint g_cycle_eye_offset, g_cycle_target_offset;

void func_8002EB70(
    CycleMovementPoint *direction, int32_t distance, uint32_t height, int32_t duration,
    uint8_t mode, void (*callback)(void), const CycleMovementPoint *target, uint8_t fast_horizontal
);

void func_80030500(const CycleMovementPoint *direction, int32_t distance, int32_t duration,
                   CycleMovementPoint *adjusted, int32_t *adjusted_distance, int32_t *adjusted_duration);
int32_t func_800308B0(const CycleMovementPoint *eye, const CycleMovementPoint *target,
                      CycleMovementPoint *adjusted_eye, CycleMovementPoint *adjusted_target);

#endif
