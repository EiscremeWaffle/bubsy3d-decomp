#include "secondary_controller_approach.h"
#include "game_transition.h"
#include "heading_timed_records.h"
#include "input_events.h"
#include "result_display.h"
#include "secondary_controller_entry.h"
#include "secondary_controller_helpers.h"
#include "sequence_queries.h"

extern int32_t func_80052BDC(void *component, int32_t mode);

void secondary_controller_approach_queue_event(uint32_t *iteration, int32_t position[4]) {
    *iteration = 0;
    func_8001B558(26, 4, 0xFFFE, 0xFFFE, iteration, &position[0], &position[1], &position[2]);
}

void secondary_controller_approach_finish(
    ControllerResultContext *result, ControllerGameContext **game_context,
    uint8_t *overlap, int32_t eligible, uint32_t *iteration, int32_t position[4]
) {
    func_80052BDC(g_extra_model_handle, 1);
    func_8001BC28();
    if (*overlap == 0 || (uint8_t)eligible == 0) {
        func_800493F8(NULL, NULL);
        return;
    }

    secondary_controller_approach_queue_event(iteration, position);
    func_8001C6BC(6, 0, 1);
    (*game_context)->toggle_13 = 1;
    result->selection_14 = result->selection_14 == 0;
    if (result->selection_14 != 0) {
        func_8002BAD4(8);
        func_8002BAD4(11);
    } else {
        func_8002BAD4(9);
        func_8002BAD4(10);
    }
    func_8002DF24(result->selection_14 != 0 ? g_secondary_controller_selection_nonzero_text
                                         : g_secondary_controller_selection_zero_text);
    /* The matched cleanup's context getter ignores both argument registers. */
    func_800493F8(NULL, NULL);
    g_secondary_controller_flag_505 = 0;
    g_secondary_controller_flag_507 = 0;
}
