#include "secondary_controller_approach.h"
#include "queue_update.h"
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
    int32_t height;
    uint32_t iteration, overlap, eligible, stop_frame, stage, mutations, sequence;
} ProbeInput;

typedef struct ProbeOutput {
    uint32_t outcome, iteration, overlap, sequence, frames, moves, trace;
    int32_t base[4], position[4], step[3];
} ProbeOutput;

uint8_t g_secondary_controller_approach_sequence_started;
static SecondaryControllerApproach approach;
static ComponentRotationMatrix anchor, component;
static int32_t base[4], step[3];
static ProbeInput input;
static ProbeOutput output;

static void record(uint32_t call) {
    output.trace = output.trace * 17u + call;
}

static void mutate(uint32_t stage) {
    uint32_t frame = output.frames + (stage < 2);
    if (frame != input.stop_frame || stage != input.stage) return;
    if (input.mutations & 1) approach.position.vector.y = -1;
    if (input.mutations & 2) approach.overlap = approach.overlap == 0;
    if (input.mutations & 4) ++approach.iteration;
    if (input.mutations & 8) {
        uint32_t bits;
        memcpy(&bits, &step[0], sizeof(bits));
        bits ^= 0x80000000u;
        memcpy(&step[0], &bits, sizeof(bits));
    }
    if (input.mutations & 16) g_secondary_controller_approach_sequence_started = 0;
}

#ifndef SECONDARY_SETTLE_REAL_STEP
void secondary_controller_approach_settle_step(
    int32_t base_words[4], int32_t position[4], const int32_t step_words[3],
    ComponentRotationMatrix *anchor_component, ComponentRotationMatrix *moving_component
) {
    assert(base_words == base && position == approach.position.words && step_words == step);
    assert(anchor_component == &anchor && moving_component == &component);
    record(1);
    ++output.moves;
    mutate(0);
}
#else
SecondaryControllerApproachActor g_secondary_controller_approach_actor;
MovePreparationInfo g_secondary_controller_approach_move_info;
void *g_extra_model_handle;

int32_t func_80054C7C(
    ComponentRotationMatrix *target, const ComponentRotationMatrix *basis, const int32_t position[3]
) {
    assert(basis == NULL);
    if (target == &anchor) {
        assert(position == base);
        record(6);
    } else {
        assert(target == &component && position == approach.position.words);
        record(7);
        ++output.moves;
        mutate(0);
    }
    return -1;
}

int32_t func_8001C6BC(int32_t index, int32_t state, int32_t value) {
    assert(index == 6 && state == 1 && value == 1);
    record(8);
    return -1;
}

int32_t func_8001007C(int32_t left, int32_t right, int32_t *result) {
    (void)left; (void)right; (void)result;
    assert(0 && "unexpected setup multiply");
    return -1;
}

int32_t func_8005536C(
    ComponentRotationMatrix *target, const ComponentRotationMatrix *basis, const int32_t position[3]
) {
    (void)target; (void)basis; (void)position;
    assert(0 && "unexpected setup transform");
    return -1;
}

typedef struct ComponentTransformView ComponentTransformView;
typedef struct ComponentBasisView ComponentBasisView;
int32_t func_80054B20(
    const ComponentTransformView *target, const ComponentBasisView *basis, int32_t position[3]
) {
    (void)target; (void)basis; (void)position;
    assert(0 && "unexpected setup sample");
    return -1;
}

int32_t func_80052BDC(void *target, int32_t mode) {
    (void)target; (void)mode;
    assert(0 && "unexpected setup mode");
    return -1;
}

uint8_t func_800222EC(MovePreparationInfo **info, const MovePreparationVector *position) {
    (void)info; (void)position;
    assert(0 && "unexpected setup movement");
    return 0;
}
#endif

int32_t func_80032C8C(int32_t mode) {
    assert(mode == 0);
    record(2);
    mutate(1);
    return -1;
}

int32_t func_80051678(void) {
    ++output.frames;
    record(3);
    mutate(2);
    return -1;
}

void func_80049158(void *argument) {
    assert(argument == NULL);
    record(4);
    mutate(3);
}

int32_t func_80032D7C(void) {
    record(5);
    mutate(4);
    return -1;
}

static ProbeOutput run_probe(const ProbeInput *entry) {
    input = *entry;
    memset(&output, 0, sizeof(output));
    memset(&approach, 0, sizeof(approach));
    memset(base, 0, sizeof(base));
    base[3] = 77;
    approach.position.vector.y = input.height;
    approach.position.words[3] = 88;
    approach.iteration = input.iteration;
    approach.overlap = (uint8_t)input.overlap;
    approach.component = &component;
    step[0] = 2;
    step[1] = 0;
    step[2] = 3;
    g_secondary_controller_approach_sequence_started = (uint8_t)input.sequence;
    output.outcome = secondary_controller_approach_settle(&approach, base, step, &anchor, (int32_t)input.eligible);
    output.iteration = approach.iteration;
    output.overlap = approach.overlap;
    output.sequence = g_secondary_controller_approach_sequence_started;
    memcpy(output.base, base, sizeof(base));
    memcpy(output.position, approach.position.words, sizeof(output.position));
    memcpy(output.step, step, sizeof(step));
    return output;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--binary") == 0) {
        ProbeInput entry;
        size_t bytes_read;
#ifdef _WIN32
        if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) {
            perror("set binary mode");
            return 2;
        }
#endif
        while ((bytes_read = fread(&entry, 1, sizeof(entry), stdin)) != 0) {
            ProbeOutput result;
            if (bytes_read != sizeof(entry)) { fputs("incomplete settle case\n", stderr); return 2; }
            result = run_probe(&entry);
            if (fwrite(&result, sizeof(result), 1, stdout) != 1) { perror("write settle result"); return 2; }
        }
        if (ferror(stdin)) { perror("read settle case"); return 2; }
        return 0;
    }
    if (argc != 1) return 2;
    {
        ProbeInput entry = {0, UINT32_MAX, 1, 256, 30, 4, 1, 0};
        ProbeOutput result = run_probe(&entry);
        assert(result.outcome == SECONDARY_APPROACH_END && result.frames == 30 && result.moves == 30);
        assert(result.iteration == UINT32_MAX && result.position[1] == -1);
        entry.stop_frame = 29;
        result = run_probe(&entry);
        assert(result.outcome == SECONDARY_APPROACH_LOW_EVENT && result.frames == 29);
        entry.eligible = 257;
        result = run_probe(&entry);
        assert(result.frames == 29 && result.moves == 0);
    }
    puts("secondary controller settle-loop tests passed");
    return 0;
}
