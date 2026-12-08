#include "secondary_controller_approach.h"
#include "game_transition.h"
#include "heading_timed_records.h"
#include "input_events.h"
#include "result_display.h"
#include "secondary_controller_entry.h"
#include "secondary_controller_helpers.h"
#include "sequence_queries.h"
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

typedef struct ProbeInput {
    uint32_t overlap, eligible, selection, flags[2], toggles[2], iteration, position[4], mutations, low_event;
} ProbeInput;

typedef struct ProbeOutput {
    uint32_t overlap, selection, flags[2], toggles[2], iteration, position[4], context, handle, count, calls[9];
} ProbeOutput;

void *g_extra_model_handle;
volatile uint8_t g_secondary_controller_flag_505;
volatile uint8_t g_secondary_controller_flag_507;
const char g_secondary_controller_selection_zero_text[] = "zero";
const char g_secondary_controller_selection_nonzero_text[] = "nonzero";

static ControllerResultContext result_context;
static ControllerGameContext game_contexts[2], *game_context;
static uint8_t handles[2], overlap;
static uint32_t iteration, mutations;
static int32_t position[4];
static ProbeOutput output;
static unsigned deletions;

static void record(uint32_t call) {
    assert(output.count < 9);
    output.calls[output.count++] = call;
}

static void swap_context(void) {
    game_context = game_context == &game_contexts[0] ? &game_contexts[1] : &game_contexts[0];
}

int32_t func_80052BDC(void *component, int32_t mode) {
    assert(component == &handles[0] && mode == 1);
    record(1);
    if (mutations & 1) overlap = overlap == 0;
    return -1;
}

void func_8001BC28(void) {
    record(2);
    if (mutations & 2) overlap ^= 0x80;
    if (mutations & 512) g_extra_model_handle = &handles[1];
}

void func_8001B558(
    int32_t event_id, int32_t mode, uintptr_t flags, int32_t heading,
    void *argument_4, void *argument_5, void *argument_6, void *argument_7
) {
    assert(event_id == 26 && mode == 4 && flags == 0xFFFE && heading == 0xFFFE);
    assert(argument_4 == &iteration && iteration == 0);
    assert(argument_5 == &position[0] && argument_6 == &position[1] && argument_7 == &position[2]);
    record(3);
    if (mutations & 4) swap_context();
    if (mutations & 2048) overlap = overlap == 0;
    if (mutations & 256) {
        uint32_t bits;
        iteration = 0xAABBCCDDu;
        memcpy(&bits, &position[1], sizeof(bits));
        bits ^= 0x80000000u;
        memcpy(&position[1], &bits, sizeof(bits));
    }
}

int32_t func_8001C6BC(int32_t index, int32_t state, int32_t value) {
    assert(index == 6 && state == 0 && value == 1);
    record(4);
    if (mutations & 8) swap_context();
    if (mutations & 16) result_context.selection_14 = result_context.selection_14 == 0;
    if (mutations & 1024) overlap = 0;
    return -1;
}

void func_8002BAD4(int16_t index) {
    assert(index >= 8 && index <= 11);
    record(16 + (uint32_t)index);
    if (mutations & (32u << deletions)) {
        result_context.selection_14 = result_context.selection_14 == 0;
    }
    assert(deletions < 2);
    ++deletions;
}

void func_8002DF24(const char *text) {
    assert(text == g_secondary_controller_selection_zero_text || text == g_secondary_controller_selection_nonzero_text);
    record(text == g_secondary_controller_selection_nonzero_text ? 33 : 32);
    if (mutations & 128) {
        g_secondary_controller_flag_505 = 255;
        g_secondary_controller_flag_507 = 255;
    }
}

void func_800493F8(void *argument0, void *argument1) {
    (void)argument0;
    (void)argument1;
    record(5);
    g_secondary_controller_flag_505 = 0x12;
    g_secondary_controller_flag_507 = 0x34;
}

static ProbeOutput run_probe(const ProbeInput *input) {
    memset(&output, 0, sizeof(output));
    memset(&result_context, 0, sizeof(result_context));
    memset(game_contexts, 0, sizeof(game_contexts));
    result_context.selection_14 = (int16_t)(uint16_t)input->selection;
    g_secondary_controller_flag_505 = (uint8_t)input->flags[0];
    g_secondary_controller_flag_507 = (uint8_t)input->flags[1];
    game_contexts[0].toggle_13 = (uint8_t)input->toggles[0];
    game_contexts[1].toggle_13 = (uint8_t)input->toggles[1];
    game_context = &game_contexts[0];
    g_extra_model_handle = &handles[0];
    overlap = (uint8_t)input->overlap;
    iteration = input->iteration;
    memcpy(position, input->position, sizeof(position));
    mutations = input->mutations;
    deletions = 0;
    if (input->low_event) {
        secondary_controller_approach_queue_event(&iteration, position);
    }
    secondary_controller_approach_finish(
        &result_context, &game_context, &overlap, (int32_t)input->eligible, &iteration, position
    );
    output.overlap = overlap;
    output.selection = (uint16_t)result_context.selection_14;
    output.flags[0] = g_secondary_controller_flag_505;
    output.flags[1] = g_secondary_controller_flag_507;
    output.toggles[0] = game_contexts[0].toggle_13;
    output.toggles[1] = game_contexts[1].toggle_13;
    output.iteration = iteration;
    memcpy(output.position, position, sizeof(position));
    output.context = game_context == &game_contexts[1];
    output.handle = g_extra_model_handle == &handles[1];
    return output;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--binary") == 0) {
        ProbeInput input;
        size_t bytes_read;
#ifdef _WIN32
        if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) {
            perror("set binary mode");
            return 2;
        }
#endif
        while ((bytes_read = fread(&input, 1, sizeof(input), stdin)) != 0) {
            ProbeOutput result;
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
            perror("read probe input");
            return 2;
        }
        return 0;
    }
    if (argc != 1) return 2;
    {
        ProbeInput input = {1, 1, 0, {7, 8}, {9, 10}, 123, {11, 12, 13, 14}, 4 | 32 | 256, 0};
        ProbeOutput result = run_probe(&input);
        assert(result.count == 8 && result.calls[4] == 24 && result.calls[5] == 27 && result.calls[6] == 32);
        assert(result.selection == 0 && result.flags[0] == 0 && result.flags[1] == 0);
        assert(result.toggles[0] == 9 && result.toggles[1] == 1 && result.context == 1);
        assert(result.iteration == 0xAABBCCDDu && result.position[1] == 0x8000000Cu);
        input.eligible = 256;
        result = run_probe(&input);
        assert(result.count == 3 && result.calls[2] == 5 && result.iteration == 123);
        assert(result.flags[0] == 0x12 && result.flags[1] == 0x34);
        input.low_event = 1;
        input.eligible = 1;
        result = run_probe(&input);
        assert(result.count == 9 && result.calls[0] == 3 && result.calls[3] == 3);
        assert(result.position[1] == 12 && result.context == 0);
    }
    puts("secondary controller approach finish tests passed");
    return 0;
}
