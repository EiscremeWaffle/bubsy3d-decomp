#include "secondary_controller_approach.h"
#include "queue_update.h"
#include "secondary_controller_entry.h"
#include "secondary_controller_helpers.h"

extern int32_t func_8005C3A4(void *first, void *second, void *basis, uint8_t *overlap);
extern int32_t func_80062D4C(const int32_t *left, const int32_t *right, int32_t *distance);
extern int32_t func_80051678(void);

SecondaryApproachOutcome secondary_controller_approach_check(
    SecondaryControllerApproach *approach, const GroundedCase37ComponentView *object,
    const int32_t target[3], int32_t eligible, int32_t *last_distance
) {
    int32_t previous = *last_distance;
    int32_t distance;

    func_8005C3A4(g_extra_model_handle, object->owner_1C, NULL, &approach->overlap);
    func_80062D4C(approach->position.words, target, &approach->sample_distance);
    distance = approach->sample_distance;
    *last_distance = distance;
    if (distance < previous) {
        func_80032C8C(0);
        func_80051678();
        func_80049158(NULL);
        func_80032D7C();
        ++approach->iteration;
        return approach->position.vector.y < 0 ? SECONDARY_APPROACH_END : SECONDARY_APPROACH_REPEAT;
    }

    if (approach->position.vector.y < 0) return SECONDARY_APPROACH_LOW_EVENT;
    return (uint8_t)eligible && approach->overlap ? SECONDARY_APPROACH_CONTACT : SECONDARY_APPROACH_NO_ELIGIBLE_CONTACT;
}
