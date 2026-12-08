#include "cycle_terrain.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

typedef struct CameraProbeBasis {
    int16_t matrix[3][3];
    int16_t padding;
    int32_t translation[3];
} CameraProbeBasis;

typedef struct Input {
    uint32_t kind, radius, flag, rows, columns, stride, eye_base, target_base;
    uint32_t seed, previous_normal, miss_probe, sine, cosine;
    uint32_t eye[4], target[4];
    uint8_t terrain[1024];
} Input;

typedef struct Output {
    uint32_t minimum, maximum, result, sound, calls, log, previous_normal, sine_angle, cosine_angle;
    uint32_t eye[4], target[4];
} Output;

uint8_t g_unknown_800BE1C1, g_unknown_800BE1C2, g_unknown_800BE021;
int32_t g_unknown_800BE63C, g_unknown_800BDEE4, g_unknown_800BDEE8, g_unknown_800BE524;
const int8_t *g_unknown_800BE670;
static uint8_t terrain[1024];
static int32_t component[4];

/*
 * Helpers are scripted from one xorshift stream and log their inputs into an
 * FNV-1a hash. The Python test replays the same script on the original code.
 */
static uint32_t random_state, log_hash, call_count, sound, probe_count, miss_probe;
static uint32_t sine_angle, cosine_angle;
static int32_t sine, cosine;

static const int32_t clearances[] = {-0x400, -0x281, -0x280, -0x27F, -0x100, -0x21, -0x20, -0x1F, 0, 0x80};
static const int32_t open_clearances[] = {-0x20, -0x1F, 0, 0x80};
static const int32_t normals[] = {-0x1000, 0, 0x665, 0x666, 0x667, 0xFAD, 0xFAE, 0xFAF, 0x1000};
static const int32_t forward_heights[] = {-0x1000, -0xB51, -0xB50, 0};
static const int32_t distances[] = {0, 1, 0x100, 0x10F, 0x110, 0x111, 0x13F, 0x140, 0x141, 0x200, 0x400, 0x800, 0x1000};

#define COUNT(values) ((uint32_t)(sizeof(values) / sizeof((values)[0])))

static uint32_t next_random(void) {
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static void note(uint32_t value) {
    log_hash = (log_hash ^ value) * 16777619u;
}

static void enter(uint32_t helper) {
    call_count++;
    note(helper);
}

static void note_words(const int32_t *values) {
    int index;
    for (index = 0; index < 3; index++) note((uint32_t)values[index]);
}

static void note_matrix(const void *transform) {
    const CameraProbeBasis *basis = transform;
    int index;
    if (transform == component) {
        note(0xC0C0C0C0u);
        return;
    }
    for (index = 0; index < 9; index++) note((uint16_t)basis->matrix[index / 3][index % 3]);
}

static int32_t pick(const int32_t *values, uint32_t count) {
    return values[next_random() % count];
}

static int32_t small_value(void) {
    return (int32_t)(next_random() % 0x2001u) - 0x1000;
}

static void fill(int32_t *output) {
    int index;
    for (index = 0; index < 3; index++) output[index] = small_value();
}

static void fill_basis(CameraProbeBasis *basis) {
    uint32_t words[8];
    int index;
    for (index = 0; index < 8; index++) words[index] = next_random();
    memcpy(basis, words, sizeof(words));
}

static void combine(const int32_t *left, const int32_t *right, int32_t *output, int subtract) {
    uint32_t result[3];
    int index;
    note_words(left);
    note_words(right);
    for (index = 0; index < 3; index++) {
        result[index] = subtract ? (uint32_t)left[index] - (uint32_t)right[index]
                                 : (uint32_t)left[index] + (uint32_t)right[index];
    }
    for (index = 0; index < 3; index++) output[index] = (int32_t)result[index];
}

int32_t func_80010000(const int32_t *left, const int32_t *right, int32_t *output) {
    enter(0x80010000u);
    combine(left, right, output, 1);
    return 0;
}

int32_t func_80010038(const int32_t *left, const int32_t *right, int32_t *output) {
    enter(0x80010038u);
    combine(left, right, output, 0);
    return 0;
}

int32_t func_80055280(CameraProbeBasis *basis, const void *reference, const int32_t *direction) {
    enter(0x80055280u);
    note(reference != NULL);
    note_words(direction);
    fill_basis(basis);
    return 0;
}

static void column(uint32_t helper, const void *transform, int32_t mode, int32_t *output) {
    enter(helper);
    note_matrix(transform);
    note((uint32_t)mode);
    output[0] = small_value();
    output[1] = helper == 0x80054E84u && transform == component ? pick(forward_heights, COUNT(forward_heights))
                                                                 : small_value();
    output[2] = small_value();
}

int32_t func_80054DE4(const void *transform, int32_t mode, int32_t *output) {
    column(0x80054DE4u, transform, mode, output);
    return 0;
}

int32_t func_80054E34(const void *transform, int32_t mode, int32_t *output) {
    column(0x80054E34u, transform, mode, output);
    return 0;
}

int32_t func_80054E84(const void *transform, int32_t mode, int32_t *output) {
    column(0x80054E84u, transform, mode, output);
    return 0;
}

int32_t func_800546F4(const CameraProbeBasis *input, CameraProbeBasis *output) {
    enter(0x800546F4u);
    note_matrix(input);
    fill_basis(output);
    return 0;
}

int32_t func_80062D4C(const int32_t *left, const int32_t *right, int32_t *distance) {
    enter(0x80062D4Cu);
    note_words(left);
    note_words(right);
    *distance = pick(distances, COUNT(distances));
    return 0;
}

int32_t func_80064568(const int32_t *input, const CameraProbeBasis *basis, int32_t *output) {
    enter(0x80064568u);
    note_words(input);
    note_matrix(basis);
    probe_count++;
    fill(output);
    return 0;
}

int32_t func_8005395C(const int32_t *input, int32_t *output) {
    enter(0x8005395Cu);
    note_words(input);
    fill(output);
    return 0;
}

int32_t func_80053A08(const int32_t *input, int32_t scale, int32_t *output) {
    enter(0x80053A08u);
    note_words(input);
    note((uint32_t)scale);
    fill(output);
    return 0;
}

/*
 * Misses leave blocked distances uninitialized. Probe 1 or 2 may miss only
 * when the other side stays open, so the original never compares stack garbage.
 * Scenario 3 keeps every side probe open.
 */
uint8_t func_800449E8(const int32_t *point, int32_t *ground_height, int32_t *ground_normal) {
    uint32_t probe = probe_count - 1, roll;
    int side_open = miss_probe == 3 && probe != 0;
    int may_miss = probe_count != 0 && !side_open && (probe == 0 || probe >= 3 || probe == miss_probe);
    int stays_open = side_open || (miss_probe == 1 && probe == 2) || (miss_probe == 2 && probe == 1);
    int32_t clearance;

    enter(0x800449E8u);
    note_words(point);
    roll = next_random();
    clearance = stays_open ? pick(open_clearances, COUNT(open_clearances)) : pick(clearances, COUNT(clearances));
    *ground_height = (int32_t)((uint32_t)point[1] - (uint32_t)clearance);
    ground_normal[0] = small_value();
    ground_normal[1] = pick(normals, COUNT(normals));
    ground_normal[2] = small_value();
    return may_miss && roll % 6 == 0 ? 0 : 1;
}

int32_t func_800516F8(void **output) {
    enter(0x800516F8u);
    *output = component;
    return 0;
}

int32_t func_80054B20(const void *transform, int32_t mode, int32_t *output) {
    enter(0x80054B20u);
    note_matrix(transform);
    note((uint32_t)mode);
    fill(output);
    return 0;
}

int32_t func_8002E9DC(int32_t *output) {
    enter(0x8002E9DCu);
    fill(output);
    return 0;
}

/* Called twice through ABS; argument evaluation order is unspecified, so these do not touch the log. */
int32_t func_8007573C(int32_t angle) {
    sine_angle = (uint32_t)angle;
    return sine;
}

int32_t func_80075818(int32_t angle) {
    cosine_angle = (uint32_t)angle;
    return cosine;
}

void func_800691AC(uint16_t value) {
    enter(0x800691ACu);
    note(value);
    sound = value;
}

static Output run(const Input *input) {
    CycleMovementPoint eye, target, adjusted_eye, adjusted_target;
    int32_t minimum = (int32_t)0xA5A5A5A5u, maximum = (int32_t)0x5A5A5A5Au;
    Output output;

    memset(&output, 0, sizeof(output));
    memcpy(&eye, input->eye, sizeof(eye));
    memcpy(&target, input->target, sizeof(target));
    memset(&adjusted_eye, 0xA5, sizeof(adjusted_eye));
    memset(&adjusted_target, 0x5A, sizeof(adjusted_target));
    memcpy(terrain, input->terrain, sizeof(terrain));
    g_unknown_800BE1C1 = (uint8_t)input->rows;
    g_unknown_800BE1C2 = (uint8_t)input->columns;
    g_unknown_800BE021 = (uint8_t)input->flag;
    g_unknown_800BE63C = (int32_t)input->stride;
    g_unknown_800BDEE4 = (int32_t)input->eye_base;
    g_unknown_800BDEE8 = (int32_t)input->target_base;
    g_unknown_800BE524 = (int32_t)input->previous_normal;
    g_unknown_800BE670 = (const int8_t *)terrain;
    random_state = input->seed;
    log_hash = 2166136261u;
    call_count = probe_count = 0;
    sound = 0x1234;
    miss_probe = input->miss_probe;
    sine = (int32_t)input->sine;
    cosine = (int32_t)input->cosine;
    sine_angle = cosine_angle = 0xFFFFFFFFu;
    if (input->kind == 0) {
        func_80045284(&target, (int16_t)input->radius, &minimum, &maximum);
    } else {
        output.result = (uint32_t)func_800308B0(&eye, &target, &adjusted_eye, &adjusted_target);
    }
    output.minimum = (uint32_t)minimum;
    output.maximum = (uint32_t)maximum;
    output.sound = sound;
    output.calls = call_count;
    output.log = log_hash;
    output.previous_normal = (uint32_t)g_unknown_800BE524;
    output.sine_angle = sine_angle;
    output.cosine_angle = cosine_angle;
    memcpy(output.eye, &adjusted_eye, sizeof(output.eye));
    memcpy(output.target, &adjusted_target, sizeof(output.target));
    return output;
}

static int smoke(void) {
    Input input;
    Output output;

    memset(&input, 0, sizeof(input));
    input.rows = input.columns = 1;
    input.stride = 7;
    input.seed = 1;
    input.cosine = 1;
    input.target[0] = input.target[2] = 1u << 8;
    input.terrain[0] = 5;
    input.terrain[1] = 3;
    input.terrain[9] = 0xF0;
    input.terrain[10] = 9;
    output = run(&input);
    /* A new low skips the high comparison on the same visit. */
    if (output.minimum != (uint32_t)-16 || output.maximum != (uint32_t)-99999) return 1;
    input.radius = 1;
    output = run(&input);
    if (output.minimum != (uint32_t)-16 || output.maximum != 9) return 1;

    input.kind = 1;
    input.flag = 1;
    output = run(&input);
    if (output.result != 1 || output.calls <= 2 || (output.sound != 400 && output.sound != 600)) return 1;
    input.flag = 0;
    output = run(&input);
    if (output.result != 1 || output.calls != 1 || output.sound != 400 || output.target[0] != input.target[0]) {
        return 1;
    }
    memset(input.terrain, 4, sizeof(input.terrain));
    output = run(&input);
    if (output.result != 1 || output.calls != 2 || output.sound != 600) return 1;
    puts("camera probe search tests passed");
    return 0;
}

int main(int argc, char **argv) {
    Input input;
    size_t bytes;

    if (argc == 1) return smoke();
    if (argc != 2 || strcmp(argv[1], "--binary") != 0) return 2;
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) return 2;
#endif
    while ((bytes = fread(&input, 1, sizeof(input), stdin)) != 0) {
        Output output;
        if (bytes != sizeof(input) || input.kind > 1 || input.stride > 40 || input.rows > 3 ||
            input.columns > 3 || input.miss_probe > 3 || input.cosine == 0) {
            fputs("invalid probe input\n", stderr);
            return 2;
        }
        output = run(&input);
        if (fwrite(&output, sizeof(output), 1, stdout) != 1) {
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
