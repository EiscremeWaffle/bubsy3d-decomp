#include "controller_context.h"
#include "cyclic_entries.h"
#include "game_transition.h"
#include "input_events.h"
#include "texture_font_slots.h"

typedef uint8_t EGSBool;

#define EGSBoolTrue 1
/* The bit-test helper returns an EGSBool and takes a byte-sized bit index. */
#define BUTTON_DOWN(buttons, bit) ((uint8_t)func_80056678((buttons), (uint8_t)(bit)))

#define GS_ASSERT(condition, text, line) \
    if (!(condition)) func_800556D0(0, text, g_game_source_path, line)

/* Event-4 level request; the same layout is sent by the actor message path. */
typedef struct ControllerLevelRequest {
    char name[0x80];
    int32_t width;
    int32_t height;
    int32_t value_88;
    int32_t value_8c;
    int32_t value_90;
    uint8_t value_94;
    uint8_t value_95;
    uint8_t value_96;
    uint8_t unknown_97;
    uint8_t value_98;
    uint8_t unknown_99[0x0C];
    uint8_t value_a5;
    uint8_t value_a6;
    uint8_t unknown_a7[9];
} ControllerLevelRequest;

extern char *strcpy(char *destination, const char *source);
extern uint32_t func_80056678(uint32_t value, uint32_t selector);
extern int32_t func_8005668C(uint32_t *buttons, uint8_t bit);
extern int32_t func_800566E8(uint32_t *buttons, uint8_t bit);
extern int32_t func_8003AA1C(void **output);
extern void func_8001AE88(int32_t *ticks);
extern void func_80049454(uint32_t buttons);
extern int32_t func_80062890(void);
extern void func_80047050(int32_t value);
extern void func_8002C9D4(int32_t value);
extern void func_80027114(int32_t first, int32_t second);
extern void func_8002C370();
extern void func_80027F40(void);
extern int32_t func_80061A64(int32_t value);
extern uint32_t func_8006BB84(int32_t value);
extern uint8_t func_8004F688(void);
extern void func_800556D0(int32_t failed, const char *condition, const char *source, uint32_t line);
extern EGSBool func_800222E0(void);
extern void func_80038430(GameCyclicEntry *entry);
extern void func_80023C98(void);
extern void func_80023A84(void);

extern const char g_game_source_path[];
extern uint8_t g_controller_timeout_ticks;
extern uint8_t g_controller_pulse_enabled;
extern uint8_t g_controller_action_latched;
extern uint8_t g_controller_pulse_selection;
extern uint8_t g_controller_button_hold;
extern uint8_t g_controller_port_1_latched;
extern uint8_t g_controller_port_2_latched;
extern volatile int32_t g_controller_cycle_cursor;
extern uint8_t g_controller_pulse_value;
extern uint8_t g_controller_pulse_direction;
extern uint32_t g_controller_button_bitmap;
extern int8_t g_controller_prompt_tag;
extern int8_t g_controller_pulse_tag_a;
extern int8_t g_controller_pulse_tag_b;
extern int8_t g_controller_button_tag;
extern uint8_t g_unknown_800BE680;
extern ControllerRuntimeFlags *g_level_config;
extern ControllerPortSession g_controller_port_session;
extern int32_t g_controller_lifecycle_state;
extern uint32_t g_controller_pressed_events[][16];
extern uint32_t g_controller_released_events[][16];

void func_80023E94(GameTransitionEventRecord *record) {
    uint8_t color[3];
    ControllerGameContext *context;
    int32_t sample;
    GameTransitionInputPayload *input;
    uint32_t high_buttons;
    uint32_t low_buttons;
    uint32_t buttons;
    uint8_t mode;
    int32_t bit;
    uint32_t pressed_event;
    uint32_t released_event;
    /* Never changed in the shipped build, but the repeat sends still test it. */
    int32_t repeat_heading = 0;

    input = &record->payload.input;
    if (input->digital_pad_1 == 0) {
        if (g_controller_port_1_latched) {
            g_controller_port_1_latched = 0;
            input->buttons = 0;
            func_8005668C(&input->buttons, 11);
        }
    } else if (!g_controller_port_1_latched) {
        g_controller_port_1_latched = 1;
    }

    if (g_controller_port_session.second_port_mode) {
        if (input->digital_pad_2 == 0) {
            if (g_controller_port_2_latched) {
                g_controller_port_2_latched = 0;
                input->buttons = 0;
                func_8005668C(&input->buttons, 11);
            }
        } else if (!g_controller_port_2_latched) {
            g_controller_port_2_latched = 1;
        }
    }

    high_buttons = input->buttons >> 16;
    low_buttons = input->buttons & 0xFFFF;
    if (BUTTON_DOWN(high_buttons, 8)) {
        func_8005668C(&input->buttons, 8);
    }
    if (BUTTON_DOWN(high_buttons, 11)) {
        func_8005668C(&input->buttons, 11);
    }
    if (BUTTON_DOWN(low_buttons, 8)) {
        func_8005668C(&input->buttons, 24);
    }
    if (BUTTON_DOWN(low_buttons, 11)) {
        func_8005668C(&input->buttons, 27);
    }
    if (g_controller_pulse_enabled) {
        if (BUTTON_DOWN(high_buttons, 12)) {
            func_8005668C(&input->buttons, 12);
        }
        if (BUTTON_DOWN(high_buttons, 14)) {
            func_8005668C(&input->buttons, 14);
        }
        if (BUTTON_DOWN(high_buttons, 6)) {
            func_8005668C(&input->buttons, 6);
        }
    }

    func_8003AA1C((void **)&context);
    mode = func_8001BCE4();
    func_8001AE88(&sample);
    if (func_8001BCF0() && (int32_t)func_8001BD00() + 100 < sample && input->buttons != 0) {
        g_controller_timeout_ticks = 40;
        func_8001C04C();
        return;
    }

    if (g_controller_port_session.second_port_mode == 1) {
        if (g_controller_port_session.port_selection == 0) {
            buttons = input->buttons & 0xFFFF;
            func_80049454(input->buttons >> 16);
        } else {
            buttons = input->buttons >> 16;
            func_80049454(input->buttons & 0xFFFF);
        }
    } else {
        buttons = input->buttons;
    }

    if (mode == 1 && input->buttons != 0 && context->mode_6d != 1 && context->mode_6d != 3) {
        if (g_controller_pulse_enabled) {
            if (BUTTON_DOWN(input->buttons, 14) || BUTTON_DOWN(input->buttons, 12)) {
                g_controller_pulse_value = color[0] = color[1] = color[2] = 0x80;
                if (BUTTON_DOWN(input->buttons, 12)) {
                    func_800482D0(g_controller_pulse_tag_a, color);
                    g_controller_pulse_selection = 1;
                } else {
                    func_800482D0(g_controller_pulse_tag_b, color);
                    g_controller_pulse_selection = 0;
                }
            } else if ((BUTTON_DOWN(input->buttons, 6) || BUTTON_DOWN(input->buttons, 11))
                       && func_80023A30(30)) {
                if (g_controller_pulse_selection) {
                    if (context->mode_6d) {
                        int32_t screen_width = 0x200;
                        int32_t screen_height = 0x1E0;

                        func_80062890();
                        func_8001B558(5, 5, 0xFFFF, 0xFFFF, &screen_width, &screen_height, 0, 0);
                        g_controller_lifecycle_state = 3;
                        func_80047050(0);
                    } else {
                        g_controller_lifecycle_state = 1;
                        func_80047050(1);
                    }
                    func_8001B558(1, 5, 0xFFFF, 0xFFFF, 0, 0, 0, 0);
                } else {
                    if (context->mode_6d) {
                        int32_t screen_width = 0x200;
                        int32_t screen_height = 0x1E0;

                        func_80062890();
                        func_8001B558(5, 5, 0xFFFF, 0xFFFF, &screen_width, &screen_height, 0, 0);
                        context->mode_6d = 0;
                        g_controller_lifecycle_state = 2;
                        func_80047050(0);
                        func_8001B558(1, 5, 0xFFFF, 0xFFFF, 0, 0, 0, 0);
                    }
                    g_controller_timeout_ticks = 20;
                    func_80023C98();
                    g_controller_action_latched = 0;
                    g_controller_pulse_enabled = 0;
                    func_8001BC28();
                    func_8002C9D4(0);
                    func_80027114(0, 1);
                    func_80048504(g_controller_prompt_tag);
                    func_80048C48(g_controller_prompt_tag);
                    func_80048504(g_controller_pulse_tag_a);
                    func_80048C48(g_controller_pulse_tag_a);
                    func_80048504(g_controller_pulse_tag_b);
                    func_80048C48(g_controller_pulse_tag_b);
                    func_8002C370();
                }
            }
        } else if (BUTTON_DOWN(input->buttons, 11)) {
            if (func_80023A30(30)) {
                g_controller_action_latched = 0;
                func_80023C98();
            }
        } else if (BUTTON_DOWN(input->buttons, 8) && g_controller_action_latched
                   && func_80023A30(30)) {
            g_level_config->flash_byte_0052 = 0xFF;
            func_80048504(g_controller_button_tag);
            func_80048C48(g_controller_button_tag);
            func_8001BC08();
            func_8002C9D4(1);
            g_controller_pulse_enabled = 1;
            g_controller_pulse_selection = 0;
            g_controller_pulse_value = 0x80;
            g_controller_pulse_direction = 1;
            func_800486D0("QUIT LEVEL?", 160, 180, &g_controller_prompt_tag);
            func_800481D4(g_controller_prompt_tag, 0x1000, 0x1000);
            func_800483C0(g_controller_prompt_tag);
            func_800486D0("YES", 240, 230, &g_controller_pulse_tag_a);
            func_800486D0("NO", 240, 275, &g_controller_pulse_tag_b);
            func_800481D4(g_controller_pulse_tag_a, 0x1000, 0x1000);
            func_800481D4(g_controller_pulse_tag_b, 0x1000, 0x1000);
            func_800483C0(g_controller_pulse_tag_a);
            func_800483C0(g_controller_pulse_tag_b);
        }
        return;
    }

    if (mode == 1 && context->mode_6d != 2) {
        if (context->mode_6d == 1) {
            func_800486D0("GAME OVER!", 180, 100, &g_controller_prompt_tag);
            func_800483C0(g_controller_prompt_tag);
            context->mode_6d = 2;
        } else if (context->mode_6d == 3) {
            ControllerLevelRequest request;

            func_80048504(g_controller_prompt_tag);
            func_80048C48(g_controller_prompt_tag);
            func_80027F40();
            context->blocked_2b = 1;
            strcpy(request.name, "BUBQUIT");
            func_80061A64(30);
            request.width = 0x200;
            request.height = 0xF0;
            request.value_98 = 0xFE;
            request.value_90 = -1;
            g_unknown_800BE680 = 0;
            request.value_8c = 0;
            request.value_88 = 0;
            request.value_96 = 0;
            request.value_95 = 0;
            request.value_94 = 0;
            request.value_a5 = 1;
            request.value_a6 = 1;
            func_8001B558(4, 5, 0xFFFF, 0xFFFF, &request, 0, 0, 0);
            func_8006BB84(0);
            func_8004F688();
            func_8006BB84(0);
            func_8004F688();
            func_8006BB84(0);
            func_8004F688();
            func_8006BB84(0);
            func_8004F688();
            g_level_config->flash_byte_0052 = 0xFF;
            func_80027114(1, 1);
            g_controller_pulse_value = 0x80;
            g_controller_pulse_enabled = 1;
            g_controller_pulse_selection = 1;
            g_controller_pulse_direction = 1;
            context->mode_6d = 4;
            func_800486D0("CONTINUE?", 305, 35, &g_controller_pulse_tag_a);
            func_800486D0("QUIT?", 345, 60, &g_controller_pulse_tag_b);
            func_800483C0(g_controller_pulse_tag_a);
            func_800483C0(g_controller_pulse_tag_b);
        }
        if (g_controller_pulse_enabled) {
            if (g_controller_pulse_value < 33) {
                g_controller_pulse_value = 32;
                g_controller_pulse_direction = 1;
            } else if (g_controller_pulse_value >= 128) {
                g_controller_pulse_value = 128;
                g_controller_pulse_direction = 0;
            }
            if (!g_controller_pulse_direction) {
                g_controller_pulse_value -= 8;
            } else {
                g_controller_pulse_value += 8;
            }
            color[0] = color[1] = color[2] = g_controller_pulse_value;
            func_800482D0(
                g_controller_pulse_selection ? g_controller_pulse_tag_a : g_controller_pulse_tag_b, color
            );
        }
        return;
    }

    if (context->blocked_12 || context->blocked_2b) {
        return;
    }
    if (BUTTON_DOWN(buttons, 11)) {
        if (g_controller_button_hold) {
            if (g_controller_button_hold > 60) {
                g_controller_lifecycle_state = 2;
                func_80047050(1);
                func_8001B558(1, 5, 0xFFFF, 0xFFFF, 0, 0, 0, 0);
            }
            g_controller_button_hold++;
            return;
        }
        if ((g_level_config->buttons_2a2a & 4) && BUTTON_DOWN(buttons, 15)) {
            GameCyclicEntry entry;
            EGSBool boolError;

            if (!func_80023A30(60)) {
                return;
            }
            boolError = func_8001A280(&g_controller_cycle_cursor, &entry);
            GS_ASSERT(boolError == EGSBoolTrue, "boolError == EGSBoolTrue", 0xA19);
            func_80038430(&entry);
        }
        if (func_80023A30(60) && mode != 1 && !context->blocked_29 && func_800222E0()) {
            g_controller_action_latched = 1;
            func_80023A84();
        }
        return;
    }
    if (BUTTON_DOWN(buttons, 8)) {
        g_controller_button_hold = 1;
        if ((g_level_config->buttons_2a2a & 8) && BUTTON_DOWN(buttons, 4) && func_80023A30(60)) {
            ControllerGameContext *toggle_context;

            func_8003AA1C((void **)&toggle_context);
            if (toggle_context->toggle_13 != 4) {
                toggle_context->toggle_13 = 4;
            } else {
                toggle_context->toggle_13 = 0;
            }
        }
        return;
    }
    g_controller_button_hold = 0;
    if (g_controller_timeout_ticks) {
        g_controller_timeout_ticks--;
        return;
    }

    for (bit = 0; bit < 16; bit++) {
        if (BUTTON_DOWN(buttons, bit)) {
            func_8005668C(&g_controller_button_bitmap, bit);
            pressed_event = g_controller_pressed_events[
                g_controller_port_session.event_rows[g_controller_port_session.port_selection]][bit];
            if (pressed_event) {
                func_8001B558((uint8_t)pressed_event, 4, 0xFFFE, 0, 0, 0, 0, 0);
                if (repeat_heading) {
                    func_8001B558((uint8_t)pressed_event, 4, 0xFFFE, repeat_heading, 0, 0, 0, 0);
                }
            }
        } else if (BUTTON_DOWN(g_controller_button_bitmap, bit)) {
            func_800566E8(&g_controller_button_bitmap, bit);
            released_event = g_controller_released_events[
                g_controller_port_session.event_rows[g_controller_port_session.port_selection]][bit];
            if (released_event) {
                func_8001B558((uint8_t)released_event, 4, 0xFFFE, 0, 0, 0, 0, 0);
                if (repeat_heading) {
                    /* The original repeat path reuses the last pressed event. */
                    func_8001B558((uint8_t)pressed_event, 4, 0xFFFE, repeat_heading, 0, 0, 0, 0);
                }
            }
        }
    }
}
