#include "secondary_controller_approach.h"
#include "secondary_controller_confirm.h"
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

typedef struct FlowInput {
    int32_t height, delta;
    uint32_t decreases, overlap, eligible, selection, sequence, mutate_frame, mutations, saved_overlap;
} FlowInput;

typedef struct FlowOutput {
    int32_t base[4], position[4], step[3], offset[3];
    uint32_t iteration, overlap, sequence, selection, toggles[2], context, handle, actor_handle, sample;
    uint32_t count, calls[512];
} FlowOutput;

SecondaryControllerApproachActor g_secondary_controller_approach_actor;
MovePreparationInfo g_secondary_controller_approach_move_info;
ComponentRotationMatrix g_secondary_controller_basis;
void *g_extra_model_handle;
uint8_t g_secondary_controller_approach_sequence_started;
volatile uint8_t g_secondary_controller_flag_505, g_secondary_controller_flag_507;
const char g_secondary_controller_selection_zero_text[] = "zero";
const char g_secondary_controller_selection_nonzero_text[] = "nonzero";

static SecondaryControllerApproach approach;
static GroundedCase37ComponentView handles[2], object, owner;
static ComponentRotationMatrix component;
static ControllerResultContext result;
static ControllerGameContext contexts[2], *context;
static int32_t base[4], step[3], target[3], *sample_slot;
static FlowInput input;
static FlowOutput output;
static uint32_t samples, frames, multiplies, deletions, anchor_calls;

static void record(uint32_t call) {
    assert(output.count < sizeof(output.calls) / sizeof(output.calls[0]));
    output.calls[output.count++] = call;
}

int32_t func_8001007C(int32_t left, int32_t right, int32_t *value) {
    static const int32_t direction[3] = {1024, -2048, 4096};
    assert(multiplies < 3 && left == direction[multiplies] && right == 672);
    record(1);
    *value = (int32_t)((int64_t)left * right / 4096);
    ++multiplies;
    return -1;
}

int32_t func_80054C7C(
    ComponentRotationMatrix *destination, const ComponentRotationMatrix *basis, const int32_t position[3]
) {
    assert(basis == NULL);
    if (destination == &g_secondary_controller_basis) {
        assert(position == base);
        record(3);
        if (anchor_calls++ == 0 && (input.mutations & 1)) {
            uint32_t bits = (uint32_t)step[0] ^ 0x80000000u;
            memcpy(&step[0], &bits, sizeof(bits));
        }
    } else {
        assert(destination == &component && position == approach.position.words);
        record(2);
    }
    return -1;
}

int32_t func_8005536C(
    ComponentRotationMatrix *destination, const ComponentRotationMatrix *basis, const int32_t position[3]
) {
    assert(destination == &component && basis == NULL && position == approach.position.words);
    record(4);
    return -1;
}

typedef struct ComponentTransformView ComponentTransformView;
typedef struct ComponentBasisView ComponentBasisView;
int32_t func_80054B20(
    const ComponentTransformView *source, const ComponentBasisView *basis, int32_t position[3]
) {
    assert((const void *)source == &component && basis == NULL && position == approach.position.words);
    record(5);
    position[0] = INT32_MAX - 1;
    position[1] = input.height;
    position[2] = INT32_MIN + 1;
    return -1;
}

int32_t func_80052BDC(void *handle, int32_t mode) {
    assert(handle == g_extra_model_handle && (mode == 0 || mode == 1));
    record(mode ? 17 : 6);
    if (!mode && (input.mutations & 4)) g_extra_model_handle = &handles[1];
    if (mode) {
        if ((input.mutations & 16) && sample_slot != NULL) {
            *sample_slot = 1234;
            output.sample = (uint32_t)*sample_slot;
        }
        if (input.mutations & 128) approach.overlap = !approach.overlap;
    }
    return -1;
}

uint8_t func_800222EC(MovePreparationInfo **info, const MovePreparationVector *position) {
    assert(info == &g_secondary_controller_approach_actor.info_24);
    assert(*info == &g_secondary_controller_approach_move_info && position == &approach.position.vector);
    assert(g_secondary_controller_approach_actor.handle_18 == g_extra_model_handle);
    record(7);
    return 0;
}

int32_t func_8005C3A4(void *first, void *second, void *basis, uint8_t *overlap) {
    assert(first == g_extra_model_handle && second == &owner && basis == NULL);
    assert(overlap == &approach.overlap);
    record(8);
    *overlap = (uint8_t)input.overlap;
    return -1;
}

int32_t func_80062D4C(const int32_t *left, const int32_t *right, int32_t *distance) {
    assert(left == approach.position.words && right == target);
    record(9);
    ++samples;
    *distance = 1000 - (int32_t)(samples < input.decreases ? samples : input.decreases);
    sample_slot = distance;
    return -1;
}

int32_t func_80032C8C(int32_t mode) {
    assert(mode == 0);
    record(10);
    return -1;
}

int32_t func_80051678(void) {
    record(11);
    ++frames;
    return -1;
}

void func_80049158(void *argument) {
    assert(argument == NULL);
    record(12);
}

int32_t func_80032D7C(void) {
    record(13);
    if (frames == input.mutate_frame) {
        if (input.mutations & 2) approach.position.vector.y = -1;
        if (input.mutations & 8) approach.overlap = !approach.overlap;
        if (input.mutations & 256) approach.iteration = UINT32_MAX;
    }
    return -1;
}

int32_t func_8001C6BC(int32_t index, int32_t state, int32_t value) {
    assert(index == 6 && value == 1 && (state == 0 || state == 1));
    record(state ? 14 : 20);
    return -1;
}

void func_8001B558(
    int32_t event, int32_t mode, uintptr_t flags, int32_t heading,
    void *iteration, void *x, void *y, void *z
) {
    assert(event == 26 && mode == 4 && flags == 0xFFFE && heading == 0xFFFE);
    assert(iteration == &approach.iteration && approach.iteration == 0);
    assert(x == &approach.position.words[0] && y == &approach.position.words[1] && z == &approach.position.words[2]);
    record(16);
    if (input.mutations & 32) context = context == &contexts[0] ? &contexts[1] : &contexts[0];
}

void func_8001BC28(void) { record(18); }

void func_8002BAD4(int16_t index) {
    assert(index >= 8 && index <= 11);
    record(32 + (uint32_t)index);
    if (deletions++ == 0 && (input.mutations & 64)) result.selection_14 = !result.selection_14;
}

void func_8002DF24(const char *text) {
    assert(text == g_secondary_controller_selection_zero_text || text == g_secondary_controller_selection_nonzero_text);
    record(text == g_secondary_controller_selection_zero_text ? 21 : 22);
}

void func_800493F8(void *argument0, void *argument1) {
    (void)argument0; (void)argument1;
    record(19);
}

static FlowOutput run_flow(FlowInput entry) {
    const int32_t direction[3] = {1024, -2048, 4096};
    input = entry;
    memset(&output, 0, sizeof(output));
    memset(&approach, 0, sizeof(approach));
    memset(contexts, 0, sizeof(contexts));
    samples = frames = multiplies = deletions = anchor_calls = 0;
    sample_slot = NULL;
    base[0] = INT32_MAX - 1; base[1] = entry.height; base[2] = INT32_MIN + 1; base[3] = 77;
    step[0] = 2; step[1] = entry.delta; step[2] = -3;
    handles[0].transform_14 = &component;
    handles[1].transform_14 = NULL;
    object.owner_1C = &owner;
    g_extra_model_handle = &handles[0];
    context = &contexts[0];
    result.selection_14 = (int16_t)entry.selection;
    approach.overlap = (uint8_t)entry.saved_overlap;
    g_secondary_controller_approach_sequence_started = (uint8_t)entry.sequence;
    secondary_controller_approach_run(
        &approach, &object, &result, &context, base, direction, step, target, 1000, (int32_t)entry.eligible
    );
    memcpy(output.base, base, sizeof(base));
    memcpy(output.position, approach.position.words, sizeof(output.position));
    memcpy(output.step, step, sizeof(step));
    memcpy(output.offset, approach.offset, sizeof(output.offset));
    output.iteration = approach.iteration;
    output.overlap = approach.overlap;
    output.sequence = g_secondary_controller_approach_sequence_started;
    output.selection = (uint16_t)result.selection_14;
    output.toggles[0] = contexts[0].toggle_13;
    output.toggles[1] = contexts[1].toggle_13;
    output.context = context == &contexts[1];
    output.handle = g_extra_model_handle == &handles[1];
    output.actor_handle = g_secondary_controller_approach_actor.handle_18 == &handles[1];
    return output;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--binary") == 0) {
        FlowInput entry;
        size_t bytes;
#ifdef _WIN32
        if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) {
            perror("set binary mode"); return 2;
        }
#endif
        while ((bytes = fread(&entry, 1, sizeof(entry), stdin)) != 0) {
            FlowOutput result;
            if (bytes != sizeof(entry)) { fputs("incomplete approach flow input\n", stderr); return 2; }
            result = run_flow(entry);
            if (fwrite(&result, sizeof(result), 1, stdout) != 1) { perror("write approach flow"); return 2; }
        }
        if (ferror(stdin)) { perror("read approach flow"); return 2; }
        return 0;
    }
    if (argc != 1) return 2;
    {
        FlowInput entry = {160, 0, 20, 1, 257, 0, 0, 1, 16 | 32 | 64, 0};
        FlowOutput result = run_flow(entry);
        assert(result.selection == 0 && result.context == 1 && result.toggles[1] == 1);
        assert(result.iteration == 0 && result.sample == 1234);
    }
    puts("secondary controller approach flow tests passed");
    return 0;
}
