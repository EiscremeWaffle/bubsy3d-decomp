#include "cycle_movement_oriented.h"

extern int32_t func_800516F8(void **output);
extern int32_t func_80054AF0(const void *component, int32_t *output);
extern int32_t func_8005395C(const int32_t *input, int32_t *output);
extern int32_t func_800100A0(const int32_t *left, const int32_t *right, int32_t *output);
extern int32_t func_80054DE4(const void *component, int32_t mode, int32_t *column);
extern int32_t func_80053F20(const int32_t *input, int32_t *output);
extern int32_t func_80010000(const int32_t *left, const int32_t *right, int32_t *output);
extern int32_t func_8001007C(int32_t left, int32_t right, int32_t *output);
extern int32_t func_8005359C(int32_t input, int32_t *output);
extern int32_t func_80053D00(const int32_t *input, int32_t length, int32_t *output);

#ifdef BUBSY3D_MATCH_ORIGINAL_L0
#define NEG(value) (-(value))
#define ADD(left, right) ((left) + (right))
#define SUB(left, right) ((left) - (right))
#else
/* R3000 arithmetic wraps at INT32_MIN. */
#define NEG(value) ((int32_t)(0u - (uint32_t)(value)))
#define ADD(left, right) ((int32_t)((uint32_t)(left) + (uint32_t)(right)))
#define SUB(left, right) ((int32_t)((uint32_t)(left) - (uint32_t)(right)))
#endif

#define ABS(value) ((value) >= 0 ? (value) : NEG(value))
/* Arithmetic shift that rounds toward zero. */
#define SR(value, shift) ((value) >= 0 ? (value) >> (shift) : NEG(NEG(value) >> (shift)))

#define X(vector) ((vector)->xyz.values[0])
#define Y(vector) ((vector)->xyz.values[1])
#define Z(vector) ((vector)->xyz.values[2])

/*
 * Turns a requested camera direction toward the player's side. It applies
 * when the player's facing has a horizontal component above 408 and the
 * horizontal request is no more than about 135 degrees from it. The result is
 * the side axis on the requested side minus the horizontal facing. A steep
 * request also tilts it vertically. The distance then grows by one eighth.
 */
void func_80030500(const CycleMovementPoint *direction, int32_t distance, int32_t duration,
                   CycleMovementPoint *adjusted, int32_t *adjusted_distance, int32_t *adjusted_duration) {
    void *component;
    int32_t up[4] = {0, 0x1000, 0}; /* Initialized but never read. */
    int32_t facing[3];
    int32_t horizontal[3];
    int32_t requested[3];
    int32_t unused[3];
    int32_t side[3];
    int32_t turned[3];
    int32_t dot;
    int32_t vertical;
    int32_t square;
    int32_t length;

    (void)duration;
    (void)adjusted_duration;
    (void)up;
    (void)unused;

    *adjusted = *direction;
    *adjusted_distance = distance;
    func_800516F8(&component);
    func_80054AF0(component, facing);
    if (ABS(facing[0]) <= 408 && ABS(facing[2]) <= 408) return;

    horizontal[0] = facing[0];
    horizontal[1] = 0;
    horizontal[2] = facing[2];
    func_8005395C(horizontal, horizontal);
    requested[0] = X(direction);
    requested[1] = 0;
    requested[2] = Z(direction);
    func_8005395C(requested, requested);
    func_800100A0(horizontal, requested, &dot);
    if (dot >= -0xB50) {
        func_80054DE4(component, 0, side);
        func_800100A0(side, requested, &dot);
        if (dot <= 0) func_80053F20(side, side);
        func_80010000(side, horizontal, turned);
        if (ABS(Y(direction)) > 356) {
            /* The average of the requested and facing heights. */
            vertical = SR(SUB(Y(direction), NEG(facing[1])), 1);
            func_8001007C(vertical, vertical, &square);
            func_8005359C(SUB(0x1000, square), &length);
            func_80053D00(turned, length, turned);
            turned[1] = ADD(turned[1], vertical);
        }
        func_8005395C(turned, adjusted->xyz.values);
        *adjusted_distance = ADD(*adjusted_distance, *adjusted_distance >> 3);
    }
    return;
}
