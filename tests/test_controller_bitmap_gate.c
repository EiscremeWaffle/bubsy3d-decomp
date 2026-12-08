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
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#define BITMAP_SEED 0xA5A5A5A5U

typedef struct ProbeInput {
    uint32_t buttons, mode, blocked_12, blocked_2b, blocked_29;
    uint32_t toggle, refreshed_toggle, flags, hold, timeout;
    uint32_t action, lifecycle, first_interval, second_interval, cycle_result;
    uint32_t cursor, ready, mutations, replacement_hold, entry_seed;
} ProbeInput;

typedef struct ProbeOutput {
    uint32_t bitmap, blocked_29, toggle, refreshed_toggle, hold, timeout;
    uint32_t action, lifecycle, cursor, flags, interval_calls, entry_words[4], call_count;
    uint32_t calls[10];
} ProbeOutput;

_Static_assert(sizeof(ProbeInput) == 20 * sizeof(uint32_t), "probe input layout");
_Static_assert(sizeof(ProbeOutput) == 26 * sizeof(uint32_t), "probe output layout");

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
uint32_t g_controller_pressed_events[1][16];
uint32_t g_controller_released_events[1][16];

static ControllerGameContext context, refreshed;
static ControllerRuntimeFlags flags;
static GameTransitionEventRecord event;
static ProbeInput current;
static ProbeOutput output;
static int context_fetched;

static _Noreturn void outside_fixture(const char *name) {
    fprintf(stderr, "%s is outside the bitmap-gate fixture\n", name);
    abort();
}

static void record_call(uint32_t call) {
    assert(output.call_count < 10);
    output.calls[output.call_count++] = call;
}

int32_t func_8003AA1C(void **output_context) {
    if (!context_fetched) {
        context_fetched = 1;
        *output_context = &context;
        return 1;
    }
    record_call(9);
    *output_context = (current.mutations & 64U) ? (void *)&context : (void *)&refreshed;
    return 1;
}

uint8_t func_8001BCE4(void) {
    return (uint8_t)current.mode;
}

void func_8001AE88(int32_t *sample) {
    *sample = 0;
}

uint8_t func_8001BCF0(void) {
    return 0;
}

void func_80047050(int32_t value) {
    record_call(1);
    assert(value == 1 && g_controller_lifecycle_state == 2);
    if (current.mutations & 1U) {
        g_controller_button_hold = (uint8_t)current.replacement_hold;
    }
}

void func_8001B558(
    int32_t event_id, int32_t mode, uintptr_t event_flags, int32_t heading,
    void *argument_4, void *argument_5, void *argument_6, void *argument_7
) {
    record_call(2);
    assert(event_id == 1 && mode == 5 && event_flags == 0xFFFF && heading == 0xFFFF);
    assert(argument_4 == 0 && argument_5 == 0 && argument_6 == 0 && argument_7 == 0);
    if (current.mutations & 2U) {
        g_controller_button_hold ^= 0x55U;
    }
}

uint8_t func_80023A30(int32_t interval) {
    uint32_t result;
    record_call(3);
    assert(interval == 60 && output.interval_calls < 2);
    result = output.interval_calls == 0 ? current.first_interval : current.second_interval;
    output.interval_calls++;
    if (current.mutations & 4U) {
        context.blocked_29 ^= 1U;
    }
    return (uint8_t)result;
}

int32_t func_8001A280(volatile int32_t *index, GameCyclicEntry *entry) {
    unsigned int i;
    record_call(4);
    assert(index == &g_controller_cycle_cursor);
    for (i = 0; i < 4; i++) {
        entry->words[i] = current.entry_seed + i;
    }
    if (current.mutations & 8U) {
        *index ^= 0x23;
    }
    return (int32_t)current.cycle_result;
}

void func_800556D0(int32_t failed, const char *condition, const char *source, uint32_t line) {
    record_call(5);
    assert(failed == 0 && strcmp(condition, "boolError == EGSBoolTrue") == 0);
    assert(source == g_game_source_path && line == 0xA19);
}

void func_80038430(GameCyclicEntry *entry) {
    unsigned int i;
    record_call(6);
    for (i = 0; i < 4; i++) {
        output.entry_words[i] = entry->words[i];
    }
    if (current.mutations & 16U) {
        context.blocked_29 ^= 1U;
    }
}

uint8_t func_800222E0(void) {
    record_call(7);
    if (current.mutations & 256U) {
        g_controller_action_latched ^= 0x55U;
    }
    return (uint8_t)current.ready;
}

void func_80023A84(void) {
    record_call(8);
    assert(g_controller_action_latched == 1);
    if (current.mutations & 32U) {
        g_controller_action_latched ^= 0x80U;
    }
}

uint32_t func_8001BD00(void) {
    outside_fixture("timeout reference");
}

int32_t func_8001C04C(void) {
    outside_fixture("timeout reset");
}

void func_80049454(uint32_t buttons) {
    (void)buttons;
    outside_fixture("secondary controller");
}

int32_t func_800482D0(int32_t tag, const uint8_t color[3]) {
    (void)tag;
    (void)color;
    outside_fixture("pulse color");
}

int32_t func_80062890(void) {
    outside_fixture("resource clear");
}

void func_80023C98(void) {
    outside_fixture("interval callback");
}

void func_8001BC28(void) {
    outside_fixture("pause release");
}

void func_8001BC08(void) {
    outside_fixture("pause request");
}

void func_8002C9D4(int32_t value) {
    (void)value;
    outside_fixture("pause overlay");
}

void func_80027114(int32_t first, int32_t second) {
    (void)first;
    (void)second;
    outside_fixture("pause audio");
}

void func_8002C370(void) {
    outside_fixture("pause cleanup");
}

int32_t func_800486D0(const char *text, int16_t x, int16_t y, int8_t *tag) {
    (void)text;
    (void)x;
    (void)y;
    (void)tag;
    outside_fixture("text creation");
}

int32_t func_800481D4(int32_t tag, int32_t first, int32_t second) {
    (void)tag;
    (void)first;
    (void)second;
    outside_fixture("text scale");
}

int32_t func_800483C0(int32_t tag) {
    (void)tag;
    outside_fixture("text display");
}

int32_t func_80048504(int32_t tag) {
    (void)tag;
    outside_fixture("text hide");
}

int32_t func_80048C48(int32_t tag) {
    (void)tag;
    outside_fixture("text release");
}

void func_80027F40(void) {
    outside_fixture("state-three setup");
}

int32_t func_80061A64(int32_t value) {
    (void)value;
    outside_fixture("state-three setup");
}

uint32_t func_8006BB84(int32_t value) {
    (void)value;
    outside_fixture("state-three setup");
}

uint8_t func_8004F688(void) {
    outside_fixture("state-three setup");
}

static ProbeOutput run_probe(const ProbeInput *input) {
    current = *input;
    assert((uint8_t)input->mode != 1);
    memset(&event, 0, sizeof(event));
    memset(&context, 0, sizeof(context));
    memset(&refreshed, 0, sizeof(refreshed));
    memset(&g_controller_port_session, 0, sizeof(g_controller_port_session));
    memset(&output, 0, sizeof(output));
    memset(output.calls, 0xFF, sizeof(output.calls));
    memset(output.entry_words, 0xFF, sizeof(output.entry_words));
    event.payload.input.buttons = input->buttons;
    event.payload.input.digital_pad_1 = 1;
    g_controller_port_1_latched = 1;
    g_controller_port_2_latched = 0;
    g_controller_pulse_enabled = 0;
    context_fetched = 0;
    context.blocked_12 = (uint8_t)input->blocked_12;
    context.blocked_2b = (uint8_t)input->blocked_2b;
    context.blocked_29 = (uint8_t)input->blocked_29;
    context.toggle_13 = (uint8_t)input->toggle;
    refreshed.toggle_13 = (uint8_t)input->refreshed_toggle;
    flags.buttons_2a2a = (uint8_t)input->flags;
    g_level_config = &flags;
    g_controller_button_hold = (uint8_t)input->hold;
    g_controller_timeout_ticks = (uint8_t)input->timeout;
    g_controller_action_latched = (uint8_t)input->action;
    g_controller_lifecycle_state = (int32_t)input->lifecycle;
    g_controller_cycle_cursor = (int32_t)input->cursor;
    g_controller_button_bitmap = BITMAP_SEED;
    func_80023E94(&event);
    output.bitmap = g_controller_button_bitmap;
    output.blocked_29 = context.blocked_29;
    output.toggle = context.toggle_13;
    output.refreshed_toggle = refreshed.toggle_13;
    output.hold = g_controller_button_hold;
    output.timeout = g_controller_timeout_ticks;
    output.action = g_controller_action_latched;
    output.lifecycle = (uint32_t)g_controller_lifecycle_state;
    output.cursor = (uint32_t)g_controller_cycle_cursor;
    output.flags = flags.buttons_2a2a;
    return output;
}

static void self_test(void) {
    ProbeInput input = {0};
    ProbeOutput result;

    input.hold = 7;
    result = run_probe(&input);
    assert(result.bitmap == 0xA5A50000U && result.hold == 0 && result.call_count == 0);
    input.timeout = 1;
    result = run_probe(&input);
    assert(result.bitmap == BITMAP_SEED && result.hold == 0 && result.timeout == 0);
    input.timeout = 0;
    input.buttons = 1U << 11;
    input.hold = 61;
    input.mutations = 3;
    input.replacement_hold = 255;
    result = run_probe(&input);
    assert(result.bitmap == BITMAP_SEED && result.hold == ((255U ^ 0x55U) + 1U));
    assert(result.lifecycle == 2 && result.call_count == 2);
    input.buttons = (1U << 8) | (1U << 4);
    input.flags = 8;
    input.first_interval = 1;
    input.refreshed_toggle = 4;
    input.mutations = 0;
    result = run_probe(&input);
    assert(result.hold == 1 && result.refreshed_toggle == 0);
    assert(result.call_count == 2 && result.calls[0] == 3 && result.calls[1] == 9);

    input.buttons = (1U << 11) | (1U << 15);
    input.flags = 4;
    input.hold = 0;
    input.cycle_result = 0;
    input.entry_seed = 0x12345678;
    result = run_probe(&input);
    assert(result.calls[0] == 3 && result.calls[1] == 4 && result.calls[2] == 5);
    assert(result.calls[3] == 6 && result.calls[4] == 3 && result.call_count == 5);
    assert(result.entry_words[0] == 0x12345678U && result.entry_words[3] == 0x1234567BU);
}

int main(int argc, char **argv) {
    ProbeInput input;
    ProbeOutput result;
    size_t bytes_read;

    if (argc == 1) {
        self_test();
        puts("controller bitmap-gate tests passed");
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
