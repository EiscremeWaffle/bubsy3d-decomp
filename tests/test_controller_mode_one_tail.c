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
#define BITMAP_SEED 0xA5A5A5A5U

typedef struct ProbeInput {
    uint32_t mode, state, enabled, value, direction, selection;
    uint32_t tag_a, tag_b, prompt, mutations;
} ProbeInput;

typedef struct ProbeOutput {
    uint32_t bitmap, state, enabled, value, direction, selection, tag_a, tag_b, prompt;
    uint32_t prompt_call_tag, color_call_tag, color[3], call_count, calls[24];
    uint32_t flags_flash, auxiliary_value, cleared_state, blocked_2b;
} ProbeOutput;

_Static_assert(sizeof(ProbeInput) == 10 * sizeof(uint32_t), "probe input layout");
_Static_assert(sizeof(ProbeOutput) == 43 * sizeof(uint32_t), "probe output layout");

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
int32_t g_unknown_800BE400;
uint8_t g_unknown_800BE680;
ControllerRuntimeFlags *g_level_config;
ControllerPortSession g_controller_port_session;
int32_t g_controller_lifecycle_state;
uint32_t g_controller_pressed_events[1][16];
uint32_t g_controller_released_events[1][16];

static ControllerGameContext context;
static ControllerRuntimeFlags flags;
static GameTransitionEventRecord event;
static ProbeInput current;
static ProbeOutput output;
static uint32_t display_index;

static void record_call(uint32_t call) {
    assert(output.call_count < 24);
    output.calls[output.call_count++] = call;
}

int32_t func_8003AA1C(void **output_context) {
    *output_context = &context;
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

uint32_t func_8001BD00(void) {
    return 0;
}

int32_t func_8001C04C(void) {
    assert(!"unexpected timeout reset");
    return 0;
}

int32_t func_800486D0(const char *text, int16_t x, int16_t y, int8_t *tag) {
    if (current.state == 3) {
        const char *expected_text = display_index == 0 ? "CONTINUE?" : "QUIT?";
        assert(strcmp(text, expected_text) == 0);
        assert((display_index == 0 && x == 305 && y == 35 && tag == &g_controller_pulse_tag_a)
            || (display_index == 1 && x == 345 && y == 60 && tag == &g_controller_pulse_tag_b));
        record_call(12 + display_index++);
    } else {
        record_call(1);
        assert(strcmp(text, "GAME OVER!") == 0 && x == 180 && y == 100);
        assert(tag == &g_controller_prompt_tag);
    }
    *tag = (int8_t)(uint8_t)(current.prompt ^ 0x55U);
    if (current.state != 3 && (current.mutations & 1U)) {
        context.mode_6d = 9;
        g_controller_pulse_enabled ^= 1U;
        g_controller_pulse_value ^= 0x80U;
    }
    return 1;
}

int32_t func_800483C0(int32_t tag) {
    record_call(2);
    output.prompt_call_tag = (uint32_t)tag;
    if (current.mutations & 2U) {
        g_controller_pulse_enabled ^= 1U;
        g_controller_pulse_direction ^= 1U;
        g_controller_pulse_selection ^= 1U;
    }
    return 0;
}

int32_t func_800482D0(int32_t tag, const uint8_t color[3]) {
    record_call(3);
    output.color_call_tag = (uint32_t)tag;
    output.color[0] = color[0];
    output.color[1] = color[1];
    output.color[2] = color[2];
    if (current.mutations & 4U) {
        g_controller_pulse_value ^= 0xAAU;
        g_controller_pulse_selection ^= 1U;
    }
    return 0;
}

uint8_t func_80023A30(int32_t interval) {
    assert(interval == 30);
    return (uint8_t)current.mutations;
}

void func_80047050(int32_t value) {
    (void)value;
}

int32_t func_80062890(void) {
    return 0;
}

void func_8001BC28(void) {
}

void func_8002C370(void) {
}

void func_80023C98(void) {
}

int32_t func_80048504(int32_t tag) {
    record_call(4);
    assert(tag == (int8_t)(uint8_t)current.prompt);
    return 0;
}

int32_t func_80048C48(int32_t tag) {
    record_call(5);
    assert(tag == (int8_t)(uint8_t)current.prompt);
    return 0;
}

void func_80027F40(void) {
    record_call(6);
}

int32_t func_80061A64(int32_t value) {
    record_call(7);
    assert(value == 30);
    g_unknown_800BE400 = value;
    return 0;
}

void func_8001B558(
    int32_t event_id, int32_t mode, uintptr_t event_flags, int32_t heading,
    void *argument_4, void *argument_5, void *argument_6, void *argument_7
) {
    record_call(8);
    assert(mode == 5 && event_flags == 0xFFFF && heading == 0xFFFF);
    assert(argument_5 == 0 && argument_6 == 0 && argument_7 == 0);
    if (event_id == 4) {
        const uint8_t *request = (const uint8_t *)argument_4;
        assert(strcmp((const char *)request, "BUBQUIT") == 0);
        assert(*(const int32_t *)(request + 0x80) == 0x200);
        assert(*(const int32_t *)(request + 0x84) == 0xF0);
    } else {
        assert(event_id == 1 && argument_4 == 0);
    }
}

uint32_t func_8006BB84(int32_t value) {
    record_call(9);
    assert(value == 0);
    return 0;
}

uint8_t func_8004F688(void) {
    record_call(10);
    return 0;
}

void func_80027114(int32_t first, int32_t second) {
    record_call(11);
    assert(first == 1 && second == 1);
}

void func_8001BC08(void) {
}

void func_8002C9D4(int32_t value) {
    (void)value;
}

int32_t func_800481D4(int32_t tag, int32_t first, int32_t second) {
    (void)first;
    (void)second;
    return tag;
}

uint8_t func_800222E0(void) {
    return 0;
}

void func_80023A84(void) {
}

void func_80049454(uint32_t buttons) {
    (void)buttons;
    assert(!"unexpected secondary-controller call");
}

int32_t func_8001A280(volatile int32_t *cursor, GameCyclicEntry *entry) {
    (void)cursor;
    (void)entry;
    assert(!"unexpected cyclic-entry call");
    return 0;
}

void func_800556D0(int32_t failed, const char *condition, const char *source, uint32_t line) {
    (void)failed;
    (void)condition;
    (void)source;
    (void)line;
    assert(!"unexpected assertion callback");
}

void func_80038430(GameCyclicEntry *entry) {
    (void)entry;
    assert(!"unexpected cyclic-entry dispatch");
}

static ProbeOutput run_probe(const ProbeInput *input) {
    current = *input;
    memset(&context, 0, sizeof(context));
    memset(&event, 0, sizeof(event));
    memset(&g_controller_port_session, 0, sizeof(g_controller_port_session));
    memset(&output, 0, sizeof(output));
    memset(output.calls, 0xFF, sizeof(output.calls));
    memset(output.color, 0xFF, sizeof(output.color));
    output.prompt_call_tag = EMPTY_VALUE;
    output.color_call_tag = EMPTY_VALUE;
    context.mode_6d = (uint8_t)input->state;
    event.payload.input.digital_pad_1 = 1;
    g_controller_port_1_latched = 1;
    g_controller_button_bitmap = BITMAP_SEED;
    g_controller_timeout_ticks = 0;
    g_controller_button_hold = 0;
    g_controller_pulse_enabled = (uint8_t)input->enabled;
    g_controller_pulse_value = (uint8_t)input->value;
    g_controller_pulse_direction = (uint8_t)input->direction;
    g_controller_pulse_selection = (uint8_t)input->selection;
    g_controller_pulse_tag_a = (int8_t)(uint8_t)input->tag_a;
    g_controller_pulse_tag_b = (int8_t)(uint8_t)input->tag_b;
    g_controller_prompt_tag = (int8_t)(uint8_t)input->prompt;
    g_unknown_800BE400 = 42;
    g_unknown_800BE680 = 0x5A;
    flags.flash_byte_0052 = 0;
    g_level_config = &flags;
    display_index = 0;
    func_80023E94(&event);
    output.bitmap = g_controller_button_bitmap;
    output.state = context.mode_6d;
    output.enabled = g_controller_pulse_enabled;
    output.value = g_controller_pulse_value;
    output.direction = g_controller_pulse_direction;
    output.selection = g_controller_pulse_selection;
    output.tag_a = (uint8_t)g_controller_pulse_tag_a;
    output.tag_b = (uint8_t)g_controller_pulse_tag_b;
    output.prompt = (uint8_t)g_controller_prompt_tag;
    output.flags_flash = flags.flash_byte_0052;
    output.auxiliary_value = (uint32_t)g_unknown_800BE400;
    output.cleared_state = g_unknown_800BE680;
    output.blocked_2b = context.blocked_2b;
    return output;
}

static void self_test(void) {
    ProbeInput input = {1, 0, 1, 32, 0, 1, 255, 0, 128, 0};
    ProbeOutput result = run_probe(&input);

    assert(result.bitmap == BITMAP_SEED && result.value == 40 && result.direction == 1);
    assert(result.color_call_tag == EMPTY_VALUE && result.color[0] == 40);
    assert(result.call_count == 1 && result.calls[0] == 3);
    input.state = 1;
    result = run_probe(&input);
    assert(result.state == 2 && result.call_count == 3 && result.calls[0] == 1);
    input.state = 3;
    result = run_probe(&input);
    assert(result.bitmap == BITMAP_SEED && result.state == 4);
    assert(result.enabled == 1 && result.selection == 1 && result.direction == 0);
    assert(result.value == 120);
    assert(result.call_count == 19 && result.flags_flash == 255);
    input.state = 2;
    result = run_probe(&input);
    assert(result.bitmap == 0xA5A50000U && result.call_count == 0);
}

int main(int argc, char **argv) {
    ProbeInput input;
    ProbeOutput result;
    size_t bytes_read;

    if (argc == 1) {
        self_test();
        puts("controller mode-one tail tests passed");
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
