#include "controller_context.h"
#include "cyclic_entries.h"
#include "game_transition.h"
#include "input_events.h"
#include "texture_font_slots.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#define EMPTY_VALUE UINT32_MAX

typedef struct ProbeInput {
    uint32_t buttons, status_1, status_2, latch_1, latch_2, mirror, port_mode, selector;
    uint32_t mode, sample, timeout_gate, reference, timeout, blocked_12, blocked_2b;
    uint32_t hold, bitmap, mutations, replacement;
    uint32_t mode_state, pulse_value, pulse_direction, pulse_selection, tag_a, tag_b, prompt;
    uint32_t interval_30, flash_enabled, interval_60, ready;
} ProbeInput;

typedef struct ProbeOutput {
    uint32_t buttons, latch_1, latch_2, port_mode, selector;
    uint32_t timeout, hold, bitmap, row_1, pressed_2_4, released_2_5, secondary, event_count, lifecycle;
    uint32_t events[16], snapshots[16];
    uint32_t mode_state, pulse_enabled, pulse_value, pulse_direction, pulse_selection, prompt;
    uint32_t prompt_call_tag, color_call_tag, color_value, tail_call_count, tail_calls[3];
    uint32_t flash_enabled, interval_callback_count;
    uint32_t flags_flash_value, ui_call_count, ui_calls[16];
    uint32_t display_tags[3];
    uint32_t gate_interval_calls, ready_calls, action_calls;
} ProbeOutput;

_Static_assert(sizeof(ProbeInput) == 30 * sizeof(uint32_t), "probe input layout");
_Static_assert(sizeof(ProbeOutput) == 85 * sizeof(uint32_t), "probe output layout");

void func_80023E94(GameTransitionEventRecord *record);

const char g_game_source_path[] = "source";
uint8_t g_controller_timeout_ticks;
uint8_t g_controller_pulse_enabled;
uint8_t g_controller_action_latched;
uint8_t g_controller_pulse_selection;
uint8_t g_controller_button_hold;
uint8_t g_controller_port_1_latched;
uint8_t g_controller_port_2_latched;
volatile int32_t g_controller_cycle_cursor;
uint8_t g_controller_pulse_value;
uint8_t g_controller_pulse_direction;
uint32_t g_controller_button_bitmap;
int8_t g_controller_prompt_tag;
int8_t g_controller_pulse_tag_a;
int8_t g_controller_pulse_tag_b;
int8_t g_controller_button_tag;
uint8_t g_unknown_800BE680;
ControllerRuntimeFlags *g_level_config;
ControllerPortSession g_controller_port_session;
int32_t g_controller_lifecycle_state;
uint32_t g_controller_pressed_events[4][16];
uint32_t g_controller_released_events[4][16];

static ControllerRuntimeFlags runtime_flags;
static ControllerGameContext game_context;
static GameTransitionEventRecord event;
static ProbeInput current;
static ProbeOutput output;
static int ui_setup_callback;
static uint32_t ui_tag_index, ui_prompt_index, ui_color_index;

static void record_tail_call(uint32_t call) {
    assert(output.tail_call_count < 3);
    output.tail_calls[output.tail_call_count++] = call;
}

static void record_ui_call(uint32_t call) {
    assert(output.ui_call_count < 16);
    output.ui_calls[output.ui_call_count++] = call;
}

static int32_t expected_ui_tag(void) {
    uint32_t tag = current.prompt;
    uint32_t tag_index = ui_tag_index / 2;

    if (!ui_setup_callback && current.mode == 1 && current.mirror != 0
        && (current.buttons & ((1U << 6) | (1U << 11))) != 0
        && (current.buttons & ((1U << 14) | (1U << 12))) == 0
        && current.pulse_selection == 0 && current.mode_state != 1
        && current.mode_state != 3
        && current.interval_30 != 0) {
        if (tag_index == 1) {
            tag = current.tag_a;
        } else if (tag_index >= 2) {
            tag = current.tag_b;
        }
    }

    ui_tag_index++;
    return (int8_t)(uint8_t)tag;
}

int32_t func_800486D0(const char *text, int16_t x, int16_t y, int8_t *tag) {
    if (ui_setup_callback) {
        static const char *const texts[3] = {"QUIT LEVEL?", "YES", "NO"};
        static const int16_t positions[3][2] = {{160, 180}, {240, 230}, {240, 275}};
        int8_t *const tags[3] = {&g_controller_prompt_tag, &g_controller_pulse_tag_a, &g_controller_pulse_tag_b};

        assert(ui_prompt_index < 3);
        assert(strcmp(text, texts[ui_prompt_index]) == 0);
        assert(x == positions[ui_prompt_index][0] && y == positions[ui_prompt_index][1]);
        assert(tag == tags[ui_prompt_index]);
        ui_prompt_index++;
        record_ui_call(5);
        *tag = (int8_t)(uint8_t)(current.prompt ^ 0x55U);
        return 1;
    }
    record_tail_call(1);
    assert(strcmp(text, "GAME OVER!") == 0 && x == 180 && y == 100);
    assert(tag == &g_controller_prompt_tag);
    *tag = (int8_t)(uint8_t)(current.prompt ^ 0x55U);
    if (current.mutations & 512U) {
        game_context.mode_6d = 9;
        g_controller_pulse_enabled ^= 1U;
        g_controller_pulse_value ^= 0x80U;
    }
    return 1;
}

int32_t func_80048504(int32_t tag) {
    record_ui_call(1);
    assert(tag == expected_ui_tag());
    return 0;
}

int32_t func_80048C48(int32_t tag) {
    record_ui_call(2);
    assert(tag == expected_ui_tag());
    return 0;
}

void func_8001BC08(void) {
    record_ui_call(3);
}

void func_8002C9D4(int32_t value) {
    record_ui_call(4);
    assert(value == 0 || value == 1);
}

void func_8001BC28(void) {
    record_ui_call(8);
}

void func_8002C370(void) {
    record_ui_call(10);
}

int32_t func_800481D4(int32_t tag, int32_t first, int32_t second) {
    int8_t *const tags[3] = {&g_controller_prompt_tag, &g_controller_pulse_tag_a, &g_controller_pulse_tag_b};

    record_ui_call(6);
    assert(first == 0x1000 && second == 0x1000);
    assert(ui_color_index < 3 && tag == *tags[ui_color_index]);
    ui_color_index++;
    return tag;
}

void func_80027F40(void) {
    assert(!"state-three setup is outside this integrated fixture");
}

int32_t func_80061A64(int32_t value) {
    (void)value;
    assert(!"state-three setup is outside this integrated fixture");
    return 0;
}

uint32_t func_8006BB84(int32_t value) {
    (void)value;
    assert(!"state-three setup is outside this integrated fixture");
    return 0;
}

uint8_t func_8004F688(void) {
    assert(!"state-three setup is outside this integrated fixture");
    return 0;
}

void func_80027114(int32_t first, int32_t second) {
    record_ui_call(5);
    assert(first == 0 && second == 1);
}

int32_t func_800483C0(int32_t tag) {
    if (ui_setup_callback) {
        record_ui_call(7);
        output.prompt_call_tag = (uint32_t)tag;
        return 0;
    }
    record_tail_call(2);
    output.prompt_call_tag = (uint32_t)tag;
    if (current.mutations & 1024U) {
        g_controller_pulse_enabled ^= 1U;
        g_controller_pulse_direction ^= 1U;
        g_controller_pulse_selection ^= 1U;
    }
    return 0;
}

int32_t func_800482D0(int32_t tag, const uint8_t color[3]) {
    record_tail_call(3);
    assert(color[0] == color[1] && color[1] == color[2]);
    output.color_call_tag = (uint32_t)tag;
    output.color_value = color[0];
    if (current.mutations & 2048U) {
        g_controller_pulse_value ^= 0xAAU;
        g_controller_pulse_selection ^= 1U;
    }
    return 0;
}

int32_t func_8003AA1C(void **context) {
    *context = &game_context;
    if (current.mutations & 1U) {
        event.payload.input.buttons ^= 0x11111111U;
        g_controller_port_session.second_port_mode ^= 1U;
    }
    return 1;
}

uint8_t func_8001BCE4(void) {
    if (current.mutations & 2U) {
        g_controller_port_session.port_selection ^= 1;
    }
    return (uint8_t)current.mode;
}

void func_8001AE88(int32_t *sample) {
    *sample = (int32_t)current.sample;
    if (current.mutations & 4U) {
        event.payload.input.buttons = current.replacement;
    }
}

uint8_t func_8001BCF0(void) {
    return (uint8_t)current.timeout_gate;
}

uint32_t func_8001BD00(void) {
    if (current.mutations & 8U) {
        event.payload.input.buttons ^= 0x80000000U;
    }
    return current.reference;
}

int32_t func_8001C04C(void) {
    assert(g_controller_timeout_ticks == 40);
    if (current.mutations & 32U) {
        g_controller_timeout_ticks ^= 0x7FU;
        event.payload.input.buttons ^= 0x33333333U;
    }
    return 0;
}

void func_80049454(uint32_t buttons) {
    output.secondary = buttons;
    if (current.mutations & 16U) {
        event.payload.input.buttons ^= 0x22222222U;
    }
}

void func_80047050(int32_t value) {
    assert((value == 1 && (g_controller_lifecycle_state == 1
                           || g_controller_lifecycle_state == 2
                           || g_controller_lifecycle_state == 3))
        || (value == 0 && (g_controller_lifecycle_state == 2
                           || g_controller_lifecycle_state == 3)));
    if (current.mutations & 128U) {
        g_controller_button_hold = 255;
    }
}

void func_8001B558(
    int32_t event_id, int32_t mode, uintptr_t event_flags, int32_t heading,
    void *argument_4, void *argument_5, void *argument_6, void *argument_7
) {
    assert(output.event_count < 16);
    assert(argument_6 == 0 && argument_7 == 0);
    output.events[output.event_count] = (uint32_t)event_id;
    output.snapshots[output.event_count++] = g_controller_button_bitmap;
    if (mode == 5) {
        assert(event_flags == 0xFFFF && heading == 0xFFFF);
        if (event_id == 5) {
            assert(*(int32_t *)argument_4 == 0x200 && *(int32_t *)argument_5 == 0x1E0);
            if (current.mutations & 32768U) g_controller_pulse_selection ^= 1U;
        } else {
            assert(event_id == 1 && argument_4 == 0 && argument_5 == 0);
        }
        if (current.mutations & 256U) {
            g_controller_button_hold ^= 0x55U;
        }
    } else {
        assert(mode == 4 && event_flags == 0xFFFE && heading == 0);
        assert(argument_4 == 0 && argument_5 == 0);
        if ((current.mutations & 64U) && output.event_count == 1) {
            g_controller_button_bitmap |= 1U << 5;
            g_controller_port_session.port_selection = 1;
            g_controller_port_session.event_rows[1] = 2;
            g_controller_pressed_events[2][4] = 0x1F1;
            g_controller_released_events[2][5] = 0x222;
        }
    }
}

int32_t func_80062890(void) {
    if (current.mutations & 16384U) g_controller_pulse_selection ^= 1U;
    return 0;
}

uint8_t func_80023A30(int32_t interval) {
    if (interval == 30) {
        return (uint8_t)current.interval_30;
    }
    assert(interval == 60);
    output.gate_interval_calls++;
    return (uint8_t)current.interval_60;
}

void func_80023C98(void) {
    output.interval_callback_count++;
}

int32_t func_8001A280(volatile int32_t *index, GameCyclicEntry *entry) {
    (void)index;
    (void)entry;
    assert(!"cyclic entries are outside this fixture's bounded path");
    return 0;
}

void func_800556D0(int32_t failed, const char *condition, const char *source, uint32_t line) {
    (void)failed;
    (void)condition;
    (void)source;
    (void)line;
    assert(!"assertion dispatch is outside this fixture's bounded path");
}

void func_80038430(GameCyclicEntry *entry) {
    (void)entry;
    assert(!"display update is outside this fixture's bounded path");
}

uint8_t func_800222E0(void) {
    output.ready_calls++;
    if (current.mutations & 4096U) {
        g_controller_action_latched ^= 0x55U;
    }
    return (uint8_t)current.ready;
}

void func_80023A84(void) {
    assert(g_controller_action_latched == 1);
    output.action_calls++;
    if (current.mutations & 8192U) {
        g_controller_action_latched ^= 0x80U;
    }
}

static ProbeOutput run_probe(const ProbeInput *input) {
    unsigned int row, bit;

    assert(input->selector < 2);
    current = *input;
    memset(&event, 0, sizeof(event));
    memset(&game_context, 0, sizeof(game_context));
    memset(&g_controller_port_session, 0, sizeof(g_controller_port_session));
    memset(&output, 0, sizeof(output));
    memset(output.events, 0xFF, sizeof(output.events));
    memset(output.snapshots, 0xFF, sizeof(output.snapshots));
    memset(output.tail_calls, 0xFF, sizeof(output.tail_calls));
    memset(output.ui_calls, 0xFF, sizeof(output.ui_calls));
    event.payload.input.buttons = input->buttons;
    event.payload.input.digital_pad_1 = (uint8_t)input->status_1;
    event.payload.input.digital_pad_2 = (uint8_t)input->status_2;
    g_controller_port_1_latched = (uint8_t)input->latch_1;
    g_controller_port_2_latched = (uint8_t)input->latch_2;
    game_context.blocked_12 = (uint8_t)input->blocked_12;
    game_context.blocked_2b = (uint8_t)input->blocked_2b;
    game_context.mode_6d = (uint8_t)input->mode_state;
    runtime_flags.buttons_2a2a = 0;
    runtime_flags.flash_byte_0052 = 0;
    g_level_config = &runtime_flags;
    g_controller_port_session.event_rows[0] = 0;
    g_controller_port_session.event_rows[1] = 1;
    g_controller_port_session.second_port_mode = (uint8_t)input->port_mode;
    g_controller_port_session.port_selection = (int16_t)input->selector;
    g_controller_timeout_ticks = (uint8_t)input->timeout;
    g_controller_button_hold = (uint8_t)input->hold;
    g_controller_lifecycle_state = 9;
    g_controller_pulse_enabled = (uint8_t)input->mirror;
    g_controller_pulse_value = (uint8_t)input->pulse_value;
    g_controller_pulse_direction = (uint8_t)input->pulse_direction;
    g_controller_pulse_selection = (uint8_t)input->pulse_selection;
    g_controller_action_latched = (uint8_t)input->flash_enabled;
    g_controller_pulse_tag_a = (int8_t)(uint8_t)input->tag_a;
    g_controller_pulse_tag_b = (int8_t)(uint8_t)input->tag_b;
    g_controller_prompt_tag = (int8_t)(uint8_t)input->prompt;
    g_controller_button_tag = (int8_t)(uint8_t)input->prompt;
    ui_setup_callback = input->mode == 1 && (input->buttons & (1U << 8)) != 0
        && input->mirror == 0 && input->flash_enabled != 0 && input->interval_30 != 0
        && input->mode_state != 1 && input->mode_state != 3;
    g_controller_button_bitmap = input->bitmap;
    for (row = 0; row < 4; row++) {
        for (bit = 0; bit < 16; bit++) {
            g_controller_pressed_events[row][bit] = (row + bit) % 3 == 0 ? 0 : 0x100U + row * 32U + bit;
            g_controller_released_events[row][bit] =
                (row + 2U * bit) % 4 == 0 ? 0 : 0x200U + row * 32U + bit;
        }
    }
    output.secondary = EMPTY_VALUE;
    output.prompt_call_tag = EMPTY_VALUE;
    output.color_call_tag = EMPTY_VALUE;
    output.color_value = EMPTY_VALUE;
    ui_tag_index = 0;
    ui_prompt_index = 0;
    ui_color_index = 0;
    func_80023E94(&event);
    output.buttons = event.payload.input.buttons;
    output.latch_1 = g_controller_port_1_latched;
    output.latch_2 = g_controller_port_2_latched;
    output.port_mode = g_controller_port_session.second_port_mode;
    output.selector = (uint16_t)g_controller_port_session.port_selection;
    output.timeout = g_controller_timeout_ticks;
    output.hold = g_controller_button_hold;
    output.bitmap = g_controller_button_bitmap;
    output.row_1 = (uint32_t)g_controller_port_session.event_rows[1];
    output.pressed_2_4 = g_controller_pressed_events[2][4];
    output.released_2_5 = g_controller_released_events[2][5];
    output.lifecycle = (uint32_t)g_controller_lifecycle_state;
    output.mode_state = game_context.mode_6d;
    output.pulse_enabled = g_controller_pulse_enabled;
    output.pulse_value = g_controller_pulse_value;
    output.pulse_direction = g_controller_pulse_direction;
    output.pulse_selection = g_controller_pulse_selection;
    output.prompt = (uint8_t)g_controller_prompt_tag;
    output.flash_enabled = g_controller_action_latched;
    output.flags_flash_value = runtime_flags.flash_byte_0052;
    output.display_tags[0] = (uint8_t)g_controller_prompt_tag;
    output.display_tags[1] = (uint8_t)g_controller_pulse_tag_a;
    output.display_tags[2] = (uint8_t)g_controller_pulse_tag_b;
    return output;
}

static void self_test(void) {
    ProbeInput input = {0};
    ProbeOutput result;

    input.buttons = 1U << 13;
    input.status_1 = 1;
    input.mode = 2;
    result = run_probe(&input);
    assert(result.latch_1 == 1 && result.secondary == EMPTY_VALUE);
    assert(result.bitmap == (1U << 13) && result.event_count == 1 && result.events[0] == 13);
    assert(result.snapshots[0] == (1U << 13));
    input.timeout = 1;
    result = run_probe(&input);
    assert(result.timeout == 0 && result.bitmap == 0 && result.event_count == 0);
    input.timeout = 0;
    input.port_mode = 1;
    input.buttons = (1U << 16) | 1U;
    result = run_probe(&input);
    assert(result.secondary == 1 && result.bitmap == 1 && result.event_count == 0);
    input.selector = 1;
    result = run_probe(&input);
    assert(result.secondary == 1 && result.bitmap == 1 && result.event_count == 1);
    input.port_mode = 0;
    input.selector = 0;
    input.buttons = 1U << 13;
    input.mode = 1;
    result = run_probe(&input);
    assert(result.bitmap == 0 && result.event_count == 0 && result.tail_call_count == 0);
    input.buttons = 0;
    result = run_probe(&input);
    assert(result.event_count == 0 && result.tail_call_count == 0);
    input.mode_state = 2;
    input.bitmap = 1U << 1;
    result = run_probe(&input);
    assert(result.bitmap == 0 && result.event_count == 1 && result.events[0] == 0x01);
    input.mode_state = 1;
    input.bitmap = 0;
    input.prompt = 0x12;
    result = run_probe(&input);
    assert(result.mode_state == 2 && result.tail_call_count == 2);
    assert(result.prompt == (0x12U ^ 0x55U) && result.prompt_call_tag == (0x12U ^ 0x55U));
    input.prompt = 0;
    input.mode_state = 0;
    input.buttons = 1U << 8;
    input.interval_30 = 1;
    input.flash_enabled = 1;
    result = run_probe(&input);
    assert(result.pulse_enabled == 1 && result.pulse_value == 128);
    assert(result.ui_call_count == 13 && result.flags_flash_value == 255);

    input.buttons = 1U << 6;
    input.mirror = 1;
    input.flash_enabled = 0;
    input.pulse_selection = 1;
    input.mode_state = 0;
    result = run_probe(&input);
    assert(result.lifecycle == 1 && result.event_count == 1 && result.events[0] == 1);

    input.pulse_selection = 0;
    result = run_probe(&input);
    assert(result.pulse_enabled == 0 && result.timeout == 20);
    assert(result.event_count == 0 && result.ui_call_count == 10);

    input.mode_state = 2;
    input.pulse_selection = 1;
    result = run_probe(&input);
    assert(result.mode_state == 2 && result.lifecycle == 3);
    assert(result.event_count == 2 && result.events[0] == 5 && result.events[1] == 1);

    input.pulse_selection = 0;
    result = run_probe(&input);
    assert(result.mode_state == 0 && result.lifecycle == 2 && result.timeout == 20);
    assert(result.event_count == 2 && result.events[0] == 5 && result.events[1] == 1);
    assert(result.pulse_enabled == 0 && result.ui_call_count == 10);

    for (input.mutations = 16384U; input.mutations <= 32768U; input.mutations <<= 1) {
        for (input.pulse_selection = 0; input.pulse_selection < 2; ++input.pulse_selection) {
            result = run_probe(&input);
            assert(result.pulse_selection == !input.pulse_selection);
            assert(result.event_count == 2 && result.events[0] == 5 && result.events[1] == 1);
            if (input.pulse_selection) {
                assert(result.lifecycle == 3 && result.mode_state == 2 && result.ui_call_count == 0);
            } else {
                assert(result.lifecycle == 2 && result.mode_state == 0 && result.ui_call_count == 10);
            }
        }
    }

    memset(&input, 0, sizeof(input));
    input.buttons = 1U << 11;
    input.status_1 = 1;
    input.mode = 2;
    input.interval_60 = 1;
    input.ready = 1;
    input.mutations = 4096U | 8192U;
    result = run_probe(&input);
    assert(result.hold == 0 && result.event_count == 0);
    assert(result.gate_interval_calls == 1 && result.ready_calls == 1 && result.action_calls == 1);
    assert(result.flash_enabled == 0x81);
}

int main(int argc, char **argv) {
    ProbeInput input;
    ProbeOutput result;
    size_t bytes_read;

    if (argc == 1) {
        self_test();
        puts("integrated grounded-controller input tests passed");
        return 0;
    }
    if (argc != 2 || strcmp(argv[1], "--binary") != 0) {
        fputs("expected --binary or no arguments\n", stderr);
        return 2;
    }
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) {
        perror("set binary mode");
        return 2;
    }
#endif
    while ((bytes_read = fread(&input, 1, sizeof(input), stdin)) != 0) {
        if (bytes_read != sizeof(input)) {
            fputs("incomplete probe input\n", stderr);
            return 2;
        }
        result = run_probe(&input);
        if (fwrite(&result, sizeof(result), 1, stdout) != 1) {
            perror("write probe output");
            return 2;
        }
    }
    if (ferror(stdin)) {
        fputs("failed to read probe input\n", stderr);
        return 2;
    }
    return 0;
}
