#include "cycle_movement_setup.h"
#include "cycle_movement_oriented.h"
#include "queue_update.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

typedef struct Input {
    uint32_t enabled, permit, active, mode, duration;
    uint32_t current[3], destination[3];
    uint32_t mutations;
    uint32_t use_target, target_position[3], override_position[3];
#ifdef CYCLE_ORIENTED_SETUP
    uint32_t setup_mode, fast, eye_offset[3], focus_offset[3];
#endif
} Input;

typedef struct Output {
    uint32_t step[3], adjustment[3], duration, elapsed;
    uint32_t active, mode, permit, mode_copy, has_callback, calls, target_position[3];
#ifdef CYCLE_ORIENTED_SETUP
    uint32_t eye_offset[3], focus_offset[3], direction_x;
#endif
#ifdef CYCLE_REAL_DIRECTION
    uint32_t direction_y, direction_z, sampled_distance;
#endif
} Output;

typedef struct ComponentTransformView ComponentTransformView;
typedef struct ComponentBasisView ComponentBasisView;

uint8_t g_unknown_800BE024, g_unknown_800BE020, g_unknown_800BE022;
uint8_t g_unknown_80186108, g_unknown_80186109;
uint32_t g_unknown_80186110, g_unknown_80186114;
uint32_t g_unknown_80186118[3], g_unknown_80186148[3];
void (*g_unknown_80186144)(void);
static Input current_input;
static uint32_t calls;
static int32_t *saved_current;
static int32_t *first_target_sample;
static unsigned target_writes;
static CycleMovementPoint override_position;
#ifdef CYCLE_REAL_DIRECTION
static uint32_t sampled_distance;
#endif
static int target_component;
void *g_unknown_800BE528 = &target_component;

static void callback(void) {}

int32_t func_800516F8(void **output) {
    calls = calls * 10 + 1;
    *output = &current_input;
    return 0;
}

int32_t func_80054B20(
    const ComponentTransformView *component, const ComponentBasisView *basis, int32_t *output
) {
    if (basis != 0) abort();
    if ((const void *)component == &target_component) {
        calls = calls * 10 + 3;
        memcpy(output, current_input.target_position, sizeof(current_input.target_position));
        if (current_input.mutations & 4) {
            if (target_writes == 0) first_target_sample = output;
            if (target_writes == 2) first_target_sample[0] = 17;
        }
        return 0;
    }
    if ((const void *)component != &current_input) abort();
    calls = calls * 10 + 2;
    saved_current = output;
    memcpy(output, current_input.current, sizeof(current_input.current));
    return 0;
}

static void mutate_current(void) {
    uint32_t word;
    if (current_input.mutations & 1) {
        memcpy(&word, saved_current, sizeof(word));
        word ^= 0x80000000u;
        memcpy(saved_current, &word, sizeof(word));
    }
    if (current_input.mutations & 2) {
        memcpy(&word, &override_position.xyz.values[1], sizeof(word));
        word ^= 0x40000000u;
        memcpy(&override_position.xyz.values[1], &word, sizeof(word));
    }
}

#ifndef CYCLE_REAL_TARGET
void func_8002E858(
    const GroundedTransformVector *direction, int32_t distance,
    uint32_t height, GroundedTransformVector *output
) {
#ifdef CYCLE_REAL_DIRECTION
    (void)direction;
    if (height != 654) abort();
    sampled_distance = (uint32_t)distance;
#else
    uint32_t x = 0x1234;
    int32_t d = 321;
#ifdef CYCLE_ORIENTED_SETUP
    if ((uint8_t)current_input.setup_mode == 1) {
        x ^= 0x1111;
        d = 333;
    }
#endif
    if (direction->coordinates.x != x || distance != d || height != 654) abort();
#endif
    calls = calls * 10 + 3;
    mutate_current();
    memcpy(output->values, current_input.destination, sizeof(current_input.destination));
}
#else
int32_t func_80053D00(const int32_t *direction, int32_t distance, int32_t *output) {
    if ((uint32_t)direction[0] != 0x1234 || distance != 321) abort();
    calls = calls * 10 + 4;
    mutate_current();
    memcpy(output, current_input.destination, sizeof(current_input.destination));
    return 0;
}

int32_t func_800550A4(ComponentRotationMatrix *component, const ComponentRotationMatrix *basis) {
    (void)component;
    (void)basis;
    abort();
}
#endif

int32_t func_80054C7C(
    ComponentTransformView *component, const ComponentBasisView *basis, const int32_t *input
) {
    if ((void *)component != &target_component || basis != 0) abort();
    calls = calls * 10 + 5;
    target_writes++;
    memcpy(current_input.target_position, input, sizeof(current_input.target_position));
    return 0;
}

#ifdef CYCLE_ORIENTED_SETUP
CycleMovementPoint g_cycle_eye_offset, g_cycle_target_offset;

#ifndef CYCLE_REAL_DIRECTION
void func_80030500(const CycleMovementPoint *direction, int32_t distance, int32_t duration,
                   CycleMovementPoint *adjusted, int32_t *adjusted_distance, int32_t *adjusted_duration) {
    if (direction != adjusted || distance != 321 || duration != (int32_t)current_input.duration) abort();
    calls = calls * 10 + 6;
    adjusted->xyz.coordinates.x ^= 0x1111;
    *adjusted_distance = 333;
    if (current_input.mutations & 8) *adjusted_duration = 5;
}
#else
int32_t func_80054AF0(const int16_t *component, int32_t *output) {
    if ((const void *)component != &current_input) abort();
    memcpy(output, current_input.current, sizeof(current_input.current));
    return 0;
}

int32_t func_80054DE4(void *component, int32_t mode, int32_t *output) {
    if (component != &current_input || mode != 0) abort();
    output[0] = 1024;
    output[1] = 0;
    output[2] = -768;
    return 0;
}

int32_t func_8005395C(const int32_t *input, int32_t *output) {
    memmove(output, input, 3 * sizeof(*output));
    return 0;
}

int32_t func_8005359C(int32_t input, int32_t *output) {
    *output = (uint32_t)input & 0xFFF;
    return 0;
}

int32_t func_80053D00(const int32_t *input, int32_t scale, int32_t *output) {
    for (unsigned i = 0; i < 3; i++) output[i] = (int32_t)(((int64_t)input[i] * scale) >> 12);
    return 0;
}
#endif

int32_t func_800308B0(const CycleMovementPoint *eye, const CycleMovementPoint *focus,
                      CycleMovementPoint *out_eye, CycleMovementPoint *out_focus) {
    unsigned i;
    calls = calls * 10 + 7;
    if (current_input.use_target && focus->fourth != override_position.fourth) abort();
    for (i = 0; i < 3; i++) {
        if (eye->xyz.values[i] != out_eye->xyz.values[i]) abort();
        out_eye->xyz.values[i] = (int32_t)((uint32_t)eye->xyz.values[i] + 45U - 51U * i);
        out_focus->xyz.values[i] = (int32_t)((uint32_t)focus->xyz.values[i] - 37U + 44U * i);
    }
    return 1;
}

int32_t func_80010000(const int32_t left[3], const int32_t right[3], int32_t output[3]) {
    unsigned i;
    for (i = 0; i < 3; i++) output[i] = (int32_t)((uint32_t)left[i] - (uint32_t)right[i]);
    return 0;
}
#endif

static Output run(const Input *input) {
    CycleMovementPoint direction = {.xyz.coordinates = {0x1234, 0x5678, 0x9abc}};
    Output result;
    int32_t duration;
    unsigned i;

    current_input = *input;
    calls = 0;
    first_target_sample = NULL;
    target_writes = 0;
    g_unknown_800BE024 = (uint8_t)input->enabled;
    g_unknown_800BE020 = (uint8_t)input->permit;
    g_unknown_800BE022 = 9;
    g_unknown_80186108 = (uint8_t)input->active;
    g_unknown_80186109 = (uint8_t)input->mode;
    g_unknown_80186110 = 0x11111111;
    g_unknown_80186114 = 0x22222222;
    g_unknown_80186144 = 0;
    for (i = 0; i < 3; i++) {
        g_unknown_80186118[i] = 0x33333333 + i;
        g_unknown_80186148[i] = 0x44444444 + i;
    }
    memcpy(&duration, &input->duration, sizeof(duration));
    memcpy(override_position.xyz.values, input->override_position, sizeof(input->override_position));
#ifdef CYCLE_ORIENTED_SETUP
#ifdef CYCLE_REAL_DIRECTION
    memcpy(direction.xyz.values, input->override_position, sizeof(input->override_position));
    sampled_distance = UINT32_MAX;
#endif
    override_position.fourth = 0xDEADC0DE;
    memcpy(g_cycle_eye_offset.xyz.values, input->eye_offset, sizeof(input->eye_offset));
    memcpy(g_cycle_target_offset.xyz.values, input->focus_offset, sizeof(input->focus_offset));
    func_8002EB70(&direction, 321, 654, duration, (uint8_t)input->setup_mode, callback,
                  input->use_target ? &override_position : NULL, (uint8_t)input->fast);
    memcpy(result.eye_offset, g_cycle_eye_offset.xyz.values, sizeof(result.eye_offset));
    memcpy(result.focus_offset, g_cycle_target_offset.xyz.values, sizeof(result.focus_offset));
    result.direction_x = direction.xyz.coordinates.x;
#ifdef CYCLE_REAL_DIRECTION
    result.direction_y = direction.xyz.coordinates.y;
    result.direction_z = direction.xyz.coordinates.z;
    result.sampled_distance = sampled_distance;
#endif
#else
    cycle_movement_setup_with_target(
        &direction.xyz, 321, 654, duration, callback, input->use_target ? &override_position.xyz : 0
    );
#endif
    memcpy(result.step, g_unknown_80186118, sizeof(result.step));
    memcpy(result.adjustment, g_unknown_80186148, sizeof(result.adjustment));
    result.duration = g_unknown_80186110;
    result.elapsed = g_unknown_80186114;
    result.active = g_unknown_80186108;
    result.mode = g_unknown_80186109;
    result.permit = g_unknown_800BE020;
    result.mode_copy = g_unknown_800BE022;
    result.has_callback = g_unknown_80186144 == callback;
    result.calls = calls;
    memcpy(result.target_position, current_input.target_position, sizeof(result.target_position));
    return result;
}

int main(int argc, char **argv) {
    Input input;
    size_t bytes;

    if (argc == 1) {
#ifdef CYCLE_ORIENTED_SETUP
        const Input oriented = {.enabled = 1, .permit = 1, .duration = 9, .setup_mode = 1,
                                .current = {90, 150, 210}, .destination = {100, 200, 300},
                                .use_target = 1, .target_position = {9, 10, 11}, .override_position = {39, 50, 61},
                                .fast = 1};
        Output result = run(&oriented);
        if (result.step[0] != 2 || result.step[1] != 1 || result.step[2] != 8 ||
            result.adjustment[0] != 9 || result.adjustment[1] != 5 || result.adjustment[2] != 17 ||
            result.mode != 1 || result.mode_copy != 1) return 1;
#ifdef CYCLE_REAL_DIRECTION
        if (result.direction_x != 39 || result.direction_y != 50 || result.direction_z != 61 ||
            result.sampled_distance != 321) return 1;
#else
        if (result.direction_x != (0x1234 ^ 0x1111)) return 1;
#endif
#else
        const Input sample = {1, 1, 0, 0, 3, {100, 200, 300}, {101, 190, 300}, 0,
                              0, {7, 8, 9}, {0, 0, 0}};
        const Input disabled = {0, 1, 0, 0, 3, {100, 200, 300}, {101, 190, 300}, 0,
                                0, {7, 8, 9}, {0, 0, 0}};
        const Input target = {1, 1, 0, 0, 3, {100, 200, 300}, {101, 190, 300}, 4,
                              1, {7, 8, 9}, {20, 9, 0}};
        Output result = run(&sample);
#ifdef CYCLE_REAL_TARGET
        if (result.step[0] != 2 || result.step[1] != 214 || result.step[2] != 3 ||
            result.calls != 1234) return 1;
#else
        if (result.step[0] != 1 || result.step[1] != (uint32_t)-3 || result.step[2] != 0 ||
            result.calls != 123) return 1;
#endif
        if (
            result.duration != 3 || result.elapsed != 0 || result.active != 1 || result.mode != 0 ||
            result.has_callback != 1) return 1;
        result = run(&disabled);
        if (result.step[0] != 0x33333333 || result.duration != 0x11111111 || result.calls != 0) return 1;
        result = run(&target);
        if (result.adjustment[0] != 4 || result.adjustment[1] != 1 ||
            result.adjustment[2] != (uint32_t)-3 || result.target_position[0] != 7 ||
            result.target_position[1] != 8 || result.target_position[2] != 9) return 1;
#endif
        puts("cycle movement setup tests passed");
        return 0;
    }
    if (argc != 2 || strcmp(argv[1], "--binary") != 0) return 2;
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) return 2;
#endif
    while ((bytes = fread(&input, 1, sizeof(input), stdin)) != 0) {
        if (bytes != sizeof(input)) {
            fputs("incomplete probe input\n", stderr);
            return 2;
        }
        Output result = run(&input);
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
