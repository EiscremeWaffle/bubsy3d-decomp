#include "cycle_movement_oriented.h"
#include "queue_update.h"

#ifndef BUBSY3D_MATCH_ORIGINAL_L0
#include <stdlib.h>
#endif

typedef struct ComponentTransformView ComponentTransformView;
typedef struct ComponentBasisView ComponentBasisView;

extern int32_t func_800516F8(void **output);
extern int32_t func_80054B20(const ComponentTransformView *, const ComponentBasisView *, int32_t *);
extern int32_t func_80054C7C(ComponentTransformView *, const ComponentBasisView *, const int32_t *);
extern int32_t func_80010000(const int32_t left[3], const int32_t right[3], int32_t output[3]);
extern int32_t func_80010038(const int32_t left[3], const int32_t right[3], int32_t output[3]);

#define WORD(point, axis) ((point).xyz.values[axis])
#define SUB(left, right) ((uint32_t)(left) - (uint32_t)(right))
#define SCALED(frames, scale) ((int32_t)((uint32_t)(frames) * (scale)))

#ifdef BUBSY3D_MATCH_ORIGINAL_L0
#define STEP_ABS(value) __builtin_abs(value)
#define STEP_DIV(value, frames) ((value) / (frames))
#else
/* The R3000 magnitude wraps for INT32_MIN. A zero divisor traps if reached. */
#define STEP_ABS(value) ((value) < 0 ? (int32_t)(0u - (uint32_t)(value)) : (value))
static int32_t step_div(int32_t value, int32_t frames) {
    if (frames == 0) abort();
    return value / frames;
}
#define STEP_DIV(value, frames) step_div(value, frames)
#endif

#define SIGN(value) ((value) > 0 ? 1 : (value) < 0 ? -1 : 0)
#define STEP(value, frames) ((value) == 0 ? 0 : STEP_ABS(value) <= (frames) ? SIGN(value) : STEP_DIV(value, frames))
#define SET_STEP(out, difference, frames) (delta = (int32_t)(difference), (out) = STEP(delta, frames))

/*
 * Starts a timed move of the component from func_800516F8 toward the point
 * `distance` along `direction` at `height`, spread over `duration` frames.
 * An explicit target temporarily replaces the target component's position
 * while that destination is computed. Mode 1 first adjusts the direction,
 * moves the eye and focus away from terrain, and spreads the persistent eye
 * and target offsets over the move. The per-frame position and target steps
 * go to 0x80186118 and 0x80186148 before the movement state is armed.
 */
void func_8002EB70(
    CycleMovementPoint *direction, int32_t distance, uint32_t height, int32_t duration,
    uint8_t mode, void (*callback)(void), const CycleMovementPoint *target, uint8_t fast_horizontal
) {
    void *component;
    CycleMovementPoint current, destination, eye;
    int32_t delta;
    CycleMovementPoint focus, adjusted_focus, eye_step, focus_step;
    CycleMovementPoint eye_shift, focus_shift, eye_error, focus_error;

    if (g_unknown_800BE024 == 0) return;
    if (g_unknown_800BE020 == 0) return;
    if (duration <= 0) return;
    if (g_unknown_80186108 == 1 && g_unknown_80186109 == 0) return;

    func_800516F8(&component);
    func_80054B20(component, 0, current.xyz.values);
    if (mode == 1) {
        func_80030500(direction, distance, duration, direction, &distance, &duration);
    }
    if (target != 0) {
        func_80054B20(g_unknown_800BE528, 0, focus.xyz.values);
        func_80054C7C(g_unknown_800BE528, 0, target->xyz.values);
    }
    func_8002E858(&direction->xyz, distance, height, &destination.xyz);
    if (target != 0) {
        func_80054C7C(g_unknown_800BE528, 0, focus.xyz.values);
    }
    eye = destination;

    if (mode == 1) {
        if (target != 0) {
            focus = *target;
            /*
             * Disabled code that -O0 still emits: it would move only the
             * target component's X and Z to the target, keeping its height.
             */
            if (0) {
                func_80054B20(g_unknown_800BE528, 0, focus.xyz.values);
                WORD(focus, 0) = WORD(*target, 0);
                WORD(focus, 2) = WORD(*target, 2);
                func_80054C7C(g_unknown_800BE528, 0, focus.xyz.values);
                if (0) fast_horizontal = 0;
                focus = *target;
            }
        } else func_80054B20(g_unknown_800BE528, 0, focus.xyz.values);
        func_800308B0(&destination, &focus, &eye, &adjusted_focus);
        func_80010000(eye.xyz.values, destination.xyz.values, eye_shift.xyz.values);
        func_80010000(adjusted_focus.xyz.values, focus.xyz.values, focus_shift.xyz.values);
        func_80010000(eye_shift.xyz.values, g_cycle_eye_offset.xyz.values, eye_error.xyz.values);
        func_80010000(focus_shift.xyz.values, g_cycle_target_offset.xyz.values, focus_error.xyz.values);
        eye = destination;

#define OFFSET_STEP(result, error, axis, scale) SET_STEP(WORD(result, axis), WORD(error, axis), SCALED(duration, scale))
        OFFSET_STEP(eye_step, eye_error, 0, 3);
        OFFSET_STEP(eye_step, eye_error, 1, 3);
        OFFSET_STEP(eye_step, eye_error, 2, 3);
        OFFSET_STEP(focus_step, focus_error, 0, 4);
        OFFSET_STEP(focus_step, focus_error, 1, 3);
        OFFSET_STEP(focus_step, focus_error, 2, 4);
#undef OFFSET_STEP
        func_80010038(g_cycle_eye_offset.xyz.values, eye_step.xyz.values, g_cycle_eye_offset.xyz.values);
        func_80010038(g_cycle_target_offset.xyz.values, focus_step.xyz.values, g_cycle_target_offset.xyz.values);
    }

#define DIRECT_STEP(out, to, from, axis) SET_STEP((out)[axis], SUB(WORD(to, axis), WORD(from, axis)), duration)
#define PREVIOUS_OFFSET(offset, increment, axis) SUB(WORD(offset, axis), WORD(increment, axis))
#define ORIGIN(from, offset, increment, axis) SUB(WORD(from, axis), PREVIOUS_OFFSET(offset, increment, axis))
#define TRACK_STEP(out, to, from, offset, increment, axis, frames) SET_STEP((out)[axis], SUB(WORD(to, axis), ORIGIN(from, offset, increment, axis)), frames)

    if (mode == 1) {
        TRACK_STEP(g_unknown_80186118, eye, current, g_cycle_eye_offset, eye_step, 0, duration);
        TRACK_STEP(g_unknown_80186118, eye, current, g_cycle_eye_offset, eye_step, 1, SCALED(duration, 2));
        TRACK_STEP(g_unknown_80186118, eye, current, g_cycle_eye_offset, eye_step, 2, duration);
        g_unknown_80186118[0] += WORD(eye_step, 0);
        g_unknown_80186118[1] += WORD(eye_step, 1);
        g_unknown_80186118[2] += WORD(eye_step, 2);
    } else {
        DIRECT_STEP(g_unknown_80186118, eye, current, 0);
        DIRECT_STEP(g_unknown_80186118, eye, current, 1);
        DIRECT_STEP(g_unknown_80186118, eye, current, 2);
    }
    if (target != 0) {
        /* This fresh sample reuses the eye-error slot, not the saved focus. */
        func_80054B20(g_unknown_800BE528, 0, eye_error.xyz.values);
        if (mode == 1) {
            if (!fast_horizontal) {
                TRACK_STEP(g_unknown_80186148, *target, eye_error, g_cycle_target_offset, focus_step, 0, duration);
                TRACK_STEP(g_unknown_80186148, *target, eye_error, g_cycle_target_offset, focus_step, 1, duration);
                TRACK_STEP(g_unknown_80186148, *target, eye_error, g_cycle_target_offset, focus_step, 2, duration);
                g_unknown_80186148[0] += WORD(focus_step, 0);
                g_unknown_80186148[1] += WORD(focus_step, 1);
                g_unknown_80186148[2] += WORD(focus_step, 2);
            } else {
                TRACK_STEP(g_unknown_80186148, *target, eye_error, g_cycle_target_offset, focus_step, 0, 3);
                TRACK_STEP(g_unknown_80186148, *target, eye_error, g_cycle_target_offset, focus_step, 1, duration);
                TRACK_STEP(g_unknown_80186148, *target, eye_error, g_cycle_target_offset, focus_step, 2, 3);
                g_unknown_80186148[0] += WORD(focus_step, 0);
                g_unknown_80186148[1] += WORD(focus_step, 1);
                g_unknown_80186148[2] += WORD(focus_step, 2);
            }
        } else {
            DIRECT_STEP(g_unknown_80186148, *target, eye_error, 0);
            DIRECT_STEP(g_unknown_80186148, *target, eye_error, 1);
            DIRECT_STEP(g_unknown_80186148, *target, eye_error, 2);
        }
    } else if (mode == 1) {
        g_unknown_80186148[0] += WORD(focus_step, 0);
        g_unknown_80186148[1] += WORD(focus_step, 1);
        g_unknown_80186148[2] += WORD(focus_step, 2);
    } else {
        g_unknown_80186148[0] = 0;
        g_unknown_80186148[1] = 0;
        g_unknown_80186148[2] = 0;
    }

    g_unknown_80186110 = (uint32_t)duration;
    g_unknown_80186114 = 0;
    g_unknown_80186108 = 1;
    g_unknown_80186109 = mode;
    g_unknown_80186144 = callback;
    g_unknown_800BE020 = 1;
    g_unknown_800BE022 = mode;
    return;
}
