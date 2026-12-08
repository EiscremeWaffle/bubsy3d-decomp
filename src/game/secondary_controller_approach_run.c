#include "secondary_controller_approach.h"
#include "secondary_controller_confirm.h"

void secondary_controller_approach_run(
    SecondaryControllerApproach *approach, const GroundedCase37ComponentView *object,
    ControllerResultContext *result, ControllerGameContext **game_context,
    int32_t base[4], const int32_t direction[3], const int32_t step[3],
    const int32_t target[3], int32_t previous_distance, int32_t eligible
) {
    if (secondary_controller_approach(base, direction, approach)) {
        SecondaryApproachOutcome outcome;
        do {
            int32_t iteration = approach->iteration <= INT32_MAX
                ? (int32_t)approach->iteration
                : (int32_t)((int64_t)approach->iteration - 4294967296LL);
            secondary_controller_approach_step(
                iteration, base, approach->position.words, step,
                &g_secondary_controller_basis, approach->component
            );
            outcome = secondary_controller_approach_check(
                approach, object, target, eligible, &previous_distance
            );
        } while (outcome == SECONDARY_APPROACH_REPEAT);

        if (outcome == SECONDARY_APPROACH_CONTACT || outcome == SECONDARY_APPROACH_NO_ELIGIBLE_CONTACT) {
            outcome = secondary_controller_approach_settle(
                approach, base, step, &g_secondary_controller_basis, eligible
            );
        }
        if (outcome == SECONDARY_APPROACH_LOW_EVENT) {
            secondary_controller_approach_queue_event(&approach->iteration, approach->position.words);
        }
    }
    secondary_controller_approach_finish(
        result, game_context, &approach->overlap, eligible, &approach->iteration, approach->position.words
    );
}
