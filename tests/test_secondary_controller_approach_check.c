#include "secondary_controller_approach.h"
#include "queue_update.h"
#include "secondary_controller_helpers.h"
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

typedef struct CheckCase {
    int32_t previous, sample, height;
    uint32_t iteration, overlap, eligible, mutations;
} CheckCase;

typedef struct CheckResult {
    uint32_t outcome;
    int32_t last_distance, height;
    uint32_t iteration, calls, overlap;
} CheckResult;

static GroundedCase37ComponentView handle, object, owner;
void *g_extra_model_handle;
static SecondaryControllerApproach approach;
static int32_t target[3], *sample_slot;
static uint8_t *contact_slot;
static CheckCase input;
static uint32_t calls;

int32_t func_8005C3A4(void *first, void *second, void *basis, uint8_t *overlap) {
    assert(first == g_extra_model_handle && second == &owner && basis == NULL);
    calls = calls * 16 + 1;
    contact_slot = overlap;
    *overlap = (uint8_t)input.overlap;
    return -1;
}

int32_t func_80062D4C(const int32_t *left, const int32_t *right, int32_t *distance) {
    assert(left == approach.position.words && right == target);
    calls = calls * 16 + 2;
    sample_slot = distance;
    *distance = input.sample;
    if (input.mutations & 1) *contact_slot = !*contact_slot;
    if (input.mutations & 2) approach.position.vector.y = -1;
    return -1;
}

int32_t func_80032C8C(int32_t mode) {
    assert(mode == 0);
    calls = calls * 16 + 3;
    if (input.mutations & 8) *sample_slot = INT32_MAX;
    return -1;
}

int32_t func_80051678(void) {
    calls = calls * 16 + 4;
    return -1;
}

void func_80049158(void *argument) {
    assert(argument == NULL);
    calls = calls * 16 + 5;
}

int32_t func_80032D7C(void) {
    calls = calls * 16 + 6;
    if (input.mutations & 4) {
        approach.position.vector.y = 0;
        approach.iteration = UINT32_MAX;
    }
    return -1;
}

static CheckResult run_check(CheckCase entry) {
    CheckResult result;
    calls = 0;
    input = entry;
    approach.iteration = entry.iteration;
    approach.position.vector.y = entry.height;
    object.owner_1C = &owner;
    g_extra_model_handle = &handle;
    result.last_distance = entry.previous;
    result.outcome = secondary_controller_approach_check(
        &approach, &object, target, (int32_t)entry.eligible, &result.last_distance
    );
    result.height = approach.position.vector.y;
    result.iteration = approach.iteration;
    result.calls = calls;
    result.overlap = approach.overlap;
    return result;
}

int main(int argc, char **argv) {
    CheckCase entry;
    if (argc == 2 && strcmp(argv[1], "--binary") == 0) {
        size_t n;
#ifdef _WIN32
        if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) return 2;
#endif
        while ((n = fread(&entry, 1, sizeof(entry), stdin)) != 0) {
            CheckResult result;
            if (n != sizeof(entry)) { fputs("incomplete check case\n", stderr); return 2; }
            result = run_check(entry);
            if (fwrite(&result, sizeof(result), 1, stdout) != 1) { perror("write check result"); return 2; }
        }
        return ferror(stdin) ? 2 : 0;
    }
    if (argc != 1) return 2;
    entry = (CheckCase){5, 4, -1, 17, 1, 1, 12};
    CheckResult result = run_check(entry);
    assert(result.outcome == SECONDARY_APPROACH_REPEAT && result.calls == 0x123456);
    assert(result.last_distance == 4 && result.iteration == 0 && result.height == 0);
    entry = (CheckCase){result.last_distance, 4, result.height, result.iteration, 1, 1, 0};
    result = run_check(entry);
    assert(result.outcome == SECONDARY_APPROACH_CONTACT && result.calls == 0x12 && result.iteration == 0);
    puts("secondary approach check passed");
    return 0;
}
