#include "secondary_controller_approach.h"
#include "secondary_controller_confirm.h"
#include "secondary_controller_entry.h"
#include "level_records.h"
#include "game_transition.h"
#include "input_events.h"
#include "sequence_queries.h"
#include "component_records.h"
#include "heading_timed_records.h"
#include "queue_update.h"

typedef struct ComponentTransformView ComponentTransformView;
typedef struct ComponentBasisView ComponentBasisView;
typedef union SecondaryControllerPosition {
    int32_t words[4];
    MovePreparationVector vector;
} SecondaryControllerPosition;

extern int32_t abs(int32_t value);
/* The shipped calls omit ignored arguments; host builds use typed helper calls. */
#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
extern void *func_80026648(void);
extern void func_800493F8(void);
#else
extern void *func_80026648(void *actor, void *context);
extern void func_800493F8(void *argument0, void *argument1);
#endif
extern int32_t func_8003AA1C(void **output);
extern void func_8002DF24(const char *text);
extern uint32_t func_80056678(uint32_t value, uint32_t selector);
extern int32_t func_80054AF0(const int16_t *component, int32_t *output);
extern int32_t func_80054B20(const ComponentTransformView *component,
    const ComponentBasisView *basis, int32_t output[3]);
extern int32_t func_80054C7C(ComponentRotationMatrix *component,
    const ComponentRotationMatrix *basis, const int32_t translation[3]);
extern void func_8002E348(int32_t delta);
extern int32_t func_800516F8(void **output);
extern void func_800493CC(void);
extern int32_t func_80062D4C(const int32_t *first, const int32_t *second, int32_t *distance);
extern int32_t func_8001007C(int32_t first, int32_t second, int32_t *output);
extern int32_t func_80052BDC(void *component, int32_t mode);
extern int32_t func_8005C3A4(void *first, void *second, void *basis, uint8_t *overlap);
extern int32_t func_80051678(void);
extern void func_80049158(void *argument);

extern uint8_t g_secondary_controller_flag_505;
extern uint8_t g_secondary_controller_flag_507;
extern int32_t g_unknown_8009F58C;
extern ComponentRotationMatrix g_secondary_controller_basis_output;

#define BUTTON_DOWN(buttons, bit) ((uint8_t)func_80056678((buttons), (uint8_t)(bit)))
#define TRANSLATION(component, output) func_80054B20((const ComponentTransformView *)(component), 0, (output))

#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
/* Preserve compiler temporaries without replacing the C operations with assembly. */
#define KEEP_VALUE(value) __asm__("" : "=r"(value) : "0"(value))
#else
#define KEEP_VALUE(value) ((void)0)
#endif

void func_80049454(uint32_t buttons) {
    int32_t rotation[3];
    int32_t direction[4];
    SecondaryControllerPosition base;
    uint8_t overlap;
    uint32_t iteration;
    ResultCounterContext *result;
    GroundedCase37ComponentView *object;
    ComponentRotationMatrix *object_component;
    ComponentRotationMatrix *component;
    int32_t last_distance;
    int32_t eligible;
    int32_t frames;

#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
    result = func_80026648();
#else
    result = func_80026648(0, 0);
#endif
    if (!g_secondary_controller_initialized) {
        uint32_t record[8];

        func_8002CA4C(17, 240);
        g_secondary_controller_initialized = 1;
        func_80052094(g_extra_model_handle, 0, record);
        record[0] = -40;
        record[1] = -40;
        record[4] = 40;
        record[5] = 40;
        func_800528A4(g_extra_model_handle, 0, record);
    }
    if (g_secondary_controller_timer >= 0) {
        g_secondary_controller_timer++;
        if (g_secondary_controller_timer == 90) {
            SecondaryControllerActor *actor = func_80028764(0);
            uint32_t selection;

            actor->owner_1c->status_20 = 0;
            selection = func_8004753C();
            func_8001B558(23, 5, 0, selection, 0, 0, 0, 0);
            func_8001BC28();
        }
        return;
    }
    if (!func_8002BD0C(17)) {
        ControllerGameContext *timeout_context;

        func_8003AA1C((void **)&timeout_context);
        timeout_context->blocked_2b = 1;
        timeout_context->mode_6d = 2;
        g_secondary_controller_timer = 0;
        func_8002DF24(g_secondary_controller_timeout_text);
        func_8001BC08();
        return;
    }
    if (func_8001BCE4()) {
        return;
    }
    if (g_secondary_controller_flag_506 == 1) {
        if (BUTTON_DOWN(buttons, 7)) {
            return;
        }
        g_secondary_controller_flag_506 = 0;
    }
    if (g_secondary_controller_flag_505) {
        ComponentRotationMatrix saved_basis;

        func_80054AF0((const int16_t *)&g_secondary_controller_basis, direction);
        rotation[0] = 0;
        rotation[1] = 0;
        rotation[2] = 0;
        saved_basis = g_secondary_controller_basis;
        if (BUTTON_DOWN(buttons, 13)) {
            int32_t angle = (int32_t)((uint32_t)abs(direction[1]) << 12) / 360;

            if (angle >= 0) angle >>= 12;
            else angle = -((-angle) >> 12);
            rotation[1] = 11 + angle;
            func_80048FA8(&saved_basis, rotation);
        }
        if (BUTTON_DOWN(buttons, 15)) {
            int32_t angle = (int32_t)((uint32_t)abs(direction[1]) << 12) / 360;

            if (angle >= 0) rotation[1] = -11 - (angle >> 12);
            else rotation[1] = ((-angle) >> 12) - 11;
            func_80048FA8(&saved_basis, rotation);
        }
        if (BUTTON_DOWN(buttons, 12)) {
            rotation[0] = -11;
            func_80049080(&saved_basis, rotation);
        }
        if (BUTTON_DOWN(buttons, 14)) {
            rotation[0] = 11;
            func_80049080(&saved_basis, rotation);
        }
        g_secondary_controller_basis = saved_basis;
        TRANSLATION(&g_secondary_controller_basis, base.words);
        func_80054AF0((const int16_t *)&g_secondary_controller_basis, direction);
        base.words[0] += direction[0];
        base.words[1] += direction[1];
        base.words[2] += direction[2];
        if (direction[1] >= 950) {
            base.words[1] += 950;
            base.words[1] -= direction[1];
        }
        if (base.words[1] - direction[1] < 320 && direction[1] < -924) {
            base.words[1] -= 925;
            base.words[1] -= direction[1];
            func_80054C7C(&g_secondary_controller_basis_output, 0, base.words);
            func_800550A4(&g_secondary_controller_basis, &g_secondary_controller_basis_output);
        }
    }
    if (BUTTON_DOWN(buttons, 7)) {
        if (!g_secondary_controller_flag_505) {
            ResultCounterSlot *slot = &result->slots[result->selection == 0];
            ControllerGameContext *confirm_context;
            void *reference;

            func_8003AA1C((void **)&confirm_context);
            if (!slot->value || confirm_context->unknown_00[0x11] == 5) {
                func_8001C6BC(4, 5, 1);
                return;
            }
            func_8002E348(-1);
            g_secondary_controller_flag_505 = 1;
            func_800516F8(&reference);
            g_secondary_controller_basis = *(const ComponentRotationMatrix *)reference;
            func_80055D94(&g_secondary_controller_confirm_position, 256, 240);
            func_8004FF50((void *)func_800493CC, (void *)60, &g_secondary_controller_confirm_event);
            result->unknown[0x0D] = 1;
            func_8002C708(6);
            func_8002C708(7);
            if (result->selection) {
                func_8002BAD4(9);
                func_8002BAD4(10);
            } else {
                func_8002BAD4(8);
                func_8002BAD4(11);
            }
            func_8002CA88(5, 10);
            func_8001C6BC(6, 2, 1);
        }
    }
    if (!g_secondary_controller_flag_505) {
        return;
    }
    if (BUTTON_DOWN(buttons, 7) && g_unknown_8009F58C) {
        return;
    }
    {
        int32_t target[4];
        int32_t step[3];
        SecondaryControllerPosition position;
        ControllerGameContext *game_context;
        int32_t distance;
        int32_t adjusted_distance;
#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
        register int32_t scale __asm__("$16");
#else
        int32_t scale;
#endif

        if (g_level_record_count <= 0) {
            object = func_80040FC0(0);
        } else {
            object = g_level_records->object_1C;
        }
        last_distance = 999999;
        overlap = 0;
        object_component = object->owner_1C->transform_14;
        eligible = 0;
        if (!g_unknown_8009F58C) {
            func_8001C6BC(4, 5, 1);
            g_secondary_controller_flag_506 = 1;
        }
        if (g_secondary_controller_flag_507 != 1) {
            return;
        }
        func_8002CB2C(5);
        func_8003AA1C((void **)&game_context);
        TRANSLATION(object_component, target);
        target[1] += 80;
        TRANSLATION(&g_secondary_controller_basis, base.words);
        func_80054AF0((const int16_t *)&g_secondary_controller_basis, direction);
        func_80062D4C(base.words, target, &distance);
        func_8001007C(direction[0], distance, &step[0]);
        func_8001007C(direction[1], distance, &step[1]);
        func_8001007C(direction[2], distance, &step[2]);
        base.words[0] += step[0];
        base.words[1] += step[1];
        base.words[2] += step[2];
        func_80062D4C(base.words, target, &adjusted_distance);
        if (g_secondary_controller_flag_506 != 1 && !game_context->toggle_13
            && game_context->unknown_00[0x11] != 2) {
            eligible = 1;
        }
        TRANSLATION(&g_secondary_controller_basis, base.words);
        TRANSLATION(object_component, target);
        func_80062D4C(base.words, target, &distance);
        scale = 48;
        KEEP_VALUE(scale);
        func_8001007C(direction[0], scale, &step[0]);
        func_8001007C(direction[1], scale, &step[1]);
        func_8001007C(direction[2], scale, &step[2]);
        func_8001BC08();
        func_8001C6BC(5, 2, 1);
        if (adjusted_distance < (distance >> 2)) {
            int32_t offset[3];
#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
            register int32_t *offset_output __asm__("$6") = offset;
            register int32_t first_scale __asm__("$5");
#else
            int32_t *offset_output = offset;
            int32_t first_scale;
#endif

            KEEP_VALUE(offset_output);
            scale = 672;
            KEEP_VALUE(scale);
            first_scale = scale;
            KEEP_VALUE(first_scale);
            component = ((MovePreparationComponent *)g_extra_model_handle)->transform_14;
            position = base;
            g_secondary_controller_approach_actor.reset = 0;
            func_8001007C(direction[0], first_scale, offset_output);
            func_8001007C(direction[1], scale, &offset[1]);
            func_8001007C(direction[2], scale, &offset[2]);
            func_80054C7C(component, 0, position.words);
            position.words[0] += offset[0];
            position.words[1] += offset[1];
            position.words[2] += offset[2];
            func_8005536C(component, 0, position.words);
            TRANSLATION(component, position.words);
            func_80052BDC(g_extra_model_handle, 0);
            g_secondary_controller_approach_actor.info_24 = &g_secondary_controller_approach_move_info;
            g_secondary_controller_approach_actor.handle_18 = g_extra_model_handle;
            func_800222EC(&g_secondary_controller_approach_actor.info_24, &position.vector);
            iteration = 0;
            if (position.words[1] >= 0) {
                do {
                    if ((int32_t)iteration >= 19) {
                        base.words[0] += step[0];
                        base.words[1] += step[1];
                        base.words[2] += step[2];
                        if (base.words[1] <= 160) base.words[1] = 160;
                        func_80054C7C(&g_secondary_controller_basis, 0, base.words);
                    }
                    position.words[0] += step[0];
                    position.words[1] += step[1];
                    position.words[2] += step[2];
                    func_80054C7C(component, 0, position.words);
                    func_8005C3A4(g_extra_model_handle, object->owner_1C, 0, &overlap);
                    func_80062D4C(position.words, target, &distance);
                    if (distance < last_distance) {
                        last_distance = distance;
                        func_80032C8C(0);
                        func_80051678();
                        func_80049158(0);
                        func_80032D7C();
                    } else {
                        last_distance = distance;
                        frames = 0;
                        do {
                            if (position.words[1] < 0) {
                                iteration = 0;
                                func_8001B558(26, 4, 0xFFFE, 0xFFFE, &iteration,
                                    &position.words[0], &position.words[1], &position.words[2]);
                                goto restore_component;
                            }
                            if (!overlap || !(uint8_t)eligible) {
                                if (!g_secondary_controller_approach_sequence_started) {
                                    func_8001C6BC(6, 1, 1);
                                    g_secondary_controller_approach_sequence_started = 1;
                                }
                                base.words[0] += step[0];
                                base.words[1] += step[1];
                                base.words[2] += step[2];
                                func_80054C7C(&g_secondary_controller_basis, 0, base.words);
                                position.words[0] += step[0];
                                position.words[1] += step[1];
                                position.words[2] += step[2];
                                func_80054C7C(component, 0, position.words);
                            }
                            func_80032C8C(0);
                            frames++;
                            func_80051678();
                            func_80049158(0);
                            func_80032D7C();
                        } while (frames < 30);
                        goto restore_component;
                    }
                    iteration++;
                } while (position.words[1] >= 0);
            }
    restore_component:
            func_80052BDC(g_extra_model_handle, 1);
        }
        func_8001BC28();
        if (!overlap || !(eligible & 0xFF)) {
#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
            func_800493F8();
#else
            func_800493F8(0, 0);
#endif
            return;
        }
        iteration = 0;
        func_8001B558(26, 4, 0xFFFE, 0xFFFE, &iteration,
            &position.words[0], &position.words[1], &position.words[2]);
        func_8001C6BC(6, 0, 1);
        game_context->toggle_13 = 1;
        result->selection = result->selection == 0;
        if (result->selection) {
            func_8002BAD4(8);
            func_8002BAD4(11);
        } else {
            func_8002BAD4(9);
            func_8002BAD4(10);
        }
        func_8002DF24(result->selection ? g_secondary_controller_selection_nonzero_text
                                      : g_secondary_controller_selection_zero_text);
#if defined(BUBSY3D_MATCH_ORIGINAL_L0)
        func_800493F8();
#else
        func_800493F8(0, 0);
#endif
        g_secondary_controller_flag_505 = 0;
        g_secondary_controller_flag_507 = 0;
    }
}
