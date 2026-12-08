#include "secondary_controller_approach.h"
#include "queue_update.h"
#include "secondary_controller_helpers.h"

extern int32_t func_80051678(void);

SecondaryApproachOutcome secondary_controller_approach_settle(
    SecondaryControllerApproach *approach, int32_t base[4], const int32_t step[3],
    ComponentRotationMatrix *anchor, int32_t eligible
) {
    ComponentRotationMatrix *component = approach->component;
    int32_t frames = 0;

    do {
        if (approach->position.vector.y < 0) {
            return SECONDARY_APPROACH_LOW_EVENT;
        }
        if (approach->overlap == 0 || (uint8_t)eligible == 0) {
            secondary_controller_approach_settle_step(
                base, approach->position.words, step, anchor, component
            );
        }
        func_80032C8C(0);
        ++frames;
        func_80051678();
        func_80049158(NULL);
        func_80032D7C();
    } while (frames < 30);
    return SECONDARY_APPROACH_END;
}
