#ifndef BUBSY3D_SECONDARY_CONTROLLER_APPROACH_H
#define BUBSY3D_SECONDARY_CONTROLLER_APPROACH_H

#include "component_rotation.h"
#include "controller_context.h"
#include "controller_result.h"
#include "grounded_case37.h"
#include "move_preparation.h"
#include <stddef.h>

typedef union SecondaryApproachPosition {
    int32_t words[4];
    MovePreparationVector vector;
} SecondaryApproachPosition;

typedef struct SecondaryControllerApproachActor {
    uint32_t reset;
    uint8_t unknown_04[0x14];
    void *handle_18;
    uint8_t unknown_1c[8];
    MovePreparationInfo *info_24;
} SecondaryControllerApproachActor;

typedef struct SecondaryControllerApproach {
    SecondaryApproachPosition position;
    int32_t offset[3];
    ComponentRotationMatrix *component;
    uint32_t iteration;
    uint8_t overlap;
    int32_t sample_distance;
} SecondaryControllerApproach;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && UINTPTR_MAX == 0xFFFFFFFFu
_Static_assert(offsetof(SecondaryControllerApproachActor, handle_18) == 0x18, "approach handle offset");
_Static_assert(offsetof(SecondaryControllerApproachActor, info_24) == 0x24, "approach info offset");
_Static_assert(sizeof(SecondaryApproachPosition) == 16, "approach position size");
#endif

extern SecondaryControllerApproachActor g_secondary_controller_approach_actor;
extern MovePreparationInfo g_secondary_controller_approach_move_info;
extern uint8_t g_secondary_controller_approach_sequence_started;

/*
 * Bounded model of 0x80049CB8..0x80049DD0, not a byte match.
 * The input and output storage must not overlap each other or the component.
 */
int32_t secondary_controller_approach(
    const int32_t position[4], const int32_t direction[3],
    SecondaryControllerApproach *output
);

/*
 * Bounded model of 0x80049DD0..0x80049E78, not a byte match.
 * The base, position, and step arrays must not overlap.
 */
void secondary_controller_approach_step(
    int32_t iteration, int32_t base[4], int32_t position[4], const int32_t step[3],
    ComponentRotationMatrix *anchor, ComponentRotationMatrix *component
);

/*
 * Bounded model of 0x80049F08..0x80049FB0, not a byte match.
 * Unlike the approach step, neither translation clamps the height.
 * The base, position, and step arrays must not overlap.
 */
void secondary_controller_approach_settle_step(
    int32_t base[4], int32_t position[4], const int32_t step[3],
    ComponentRotationMatrix *anchor, ComponentRotationMatrix *component
);

typedef enum SecondaryApproachOutcome {
    SECONDARY_APPROACH_REPEAT,
    SECONDARY_APPROACH_END,
    SECONDARY_APPROACH_LOW_EVENT,
    SECONDARY_APPROACH_NO_ELIGIBLE_CONTACT,
    SECONDARY_APPROACH_CONTACT
} SecondaryApproachOutcome;

/* Post-step decision at 0x80049E78. Returns at the next loop or event path;
 * does not execute the handoff. last_distance is the preceding signed sample. */
SecondaryApproachOutcome secondary_controller_approach_check(
    SecondaryControllerApproach *approach, const GroundedCase37ComponentView *object,
    const int32_t target[3], int32_t eligible, int32_t *last_distance
);

/* Bounded 30-frame settle loop at 0x80049EDC, not a byte match.
 * Uses the overlap sample saved by approach_check; the wait count is separate
 * from approach->iteration. Returns before the low event or exit tail. */
SecondaryApproachOutcome secondary_controller_approach_settle(
    SecondaryControllerApproach *approach, int32_t base[4], const int32_t step[3],
    ComponentRotationMatrix *anchor, int32_t eligible
);

extern const char g_secondary_controller_selection_zero_text[];
extern const char g_secondary_controller_selection_nonzero_text[];

/* Shared event block: low-height path at 0x80049A70 (then finish),
 * or successful-contact path at 0x8004A038. Not a byte match. */
void secondary_controller_approach_queue_event(uint32_t *iteration, int32_t position[4]);

/* Bounded exit model at 0x80049FF8, not a byte match. All storage is separate;
 * game_context, overlap, iteration, and position represent mutable stack slots. */
void secondary_controller_approach_finish(
    ControllerResultContext *result, ControllerGameContext **game_context,
    uint8_t *overlap, int32_t eligible, uint32_t *iteration, int32_t position[4]
);

/* Integrated approach branch, 0x80049CB8..0x8004A0F4, not a byte match.
 * Storage must not overlap. The caller supplies the preceding distance and
 * saved overlap; negative setup height leaves that overlap untouched. */
void secondary_controller_approach_run(
    SecondaryControllerApproach *approach, const GroundedCase37ComponentView *object,
    ControllerResultContext *result, ControllerGameContext **game_context,
    int32_t base[4], const int32_t direction[3], const int32_t step[3],
    const int32_t target[3], int32_t previous_distance, int32_t eligible
);

#endif
