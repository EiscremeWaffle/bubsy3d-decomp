#include "texture_font_slots.h"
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
    char text[64];
    uint32_t x, y, mask0, mask1, count, failmask, loaded, mutations;
} ProbeInput;
typedef struct ProbeOutput {
    uint32_t result, tag, count, diagnostics, slots[50], hash, draws;
} ProbeOutput;

uint8_t g_texture_font_loaded;
TextureFontSlot g_texture_font_slots[TEXTURE_FONT_SLOT_COUNT];
uint32_t g_texture_font_count;
TextureFontGlyph g_font_glyphs[39];
TextureFontColor g_font_default_color;
const char g_texture_font_state_condition[] = "loaded";
const char g_texture_font_source_path[] = "source";
const char g_texture_font_error_condition[] = "error";
const char g_font_character_condition[] = "character";
const char g_font_capacity_condition[] = "capacity";
const char g_font_invalid_message[] = "invalid";
static ProbeInput current;
static ProbeOutput output;

static void hash(uint32_t value) {
    output.hash = (output.hash ^ value) * 16777619u;
}

static int32_t setter(unsigned code, const void *payload, uint32_t x, uint32_t y) {
    uintptr_t offset = (uintptr_t)payload - (uintptr_t)&g_texture_font_slots[0].data;
    assert(offset % sizeof(TextureFontSlot) == 0);
    assert(offset / sizeof(TextureFontSlot) < TEXTURE_FONT_SLOT_COUNT);
    hash(code);
    hash((uint32_t)(offset / sizeof(TextureFontSlot)));
    hash(x);
    hash(y);
    if (code == 1) output.draws++;
    if (code == 1 && (current.mutations & 1)) g_texture_font_count ^= 0x80000000u;
    if (code == 2 && (current.mutations & 2)) g_texture_font_slots[offset / sizeof(TextureFontSlot)].tag = -1;
    if (code == 1 && (current.mutations & 4)) g_font_glyphs[0].width ^= 0x4004;
    return (current.failmask & (1u << (code - 1))) != 0;
}

int32_t func_80082E9C(const char *text) {
    if (current.mutations & 8) g_font_default_color.bytes[0] ^= 0x7F;
    return (int32_t)strlen(text);
}

void func_800556D0(int32_t failed, const char *condition, const char *source, uint32_t line) {
    assert(failed == 0 && source == g_texture_font_source_path);
    assert(condition == g_texture_font_state_condition || condition == g_texture_font_error_condition
        || condition == g_font_character_condition || condition == g_font_capacity_condition);
    output.diagnostics++;
    hash(100);
    hash(line);
}
void func_80055680(const char *message) {
    assert(message == g_font_invalid_message);
    hash(101);
}
int32_t func_80055D54(uint8_t *p, int32_t x, int32_t y) { return setter(1, p, (uint32_t)x, (uint32_t)y); }
int32_t func_80055D94(ControllerScreenPosition *p, uint32_t x, uint32_t y) { return setter(2, p, x, y); }
int32_t func_80055D34(uint8_t *p, int32_t x, int32_t y) { return setter(3, p, (uint32_t)x, (uint32_t)y); }
int32_t func_80055E38(TextureFontPositionPayload *p, int16_t x) { return setter(4, p, (uint32_t)x, 0); }
int32_t func_80055DF4(TextureFontPositionPayload *p, int16_t x) { return setter(5, p, (uint32_t)x, 0); }
int32_t func_80055EA8(uint8_t *p, const uint8_t color[3]) {
    return setter(6, p, color[0] | ((uint32_t)color[1] << 8) | ((uint32_t)color[2] << 16), 0);
}

static ProbeOutput run_probe(const ProbeInput *input) {
    int8_t tag = 42;
    unsigned i;
    memset(&output, 0, sizeof(output));
    output.hash = 2166136261u;
    current = *input;
    for (i = 0; i < 39; i++) {
        g_font_glyphs[i].width = 16 + (int32_t)(i % 13);
        g_font_glyphs[i].height = 20 + (int32_t)(i % 17);
        g_font_glyphs[i].texture_x = (int16_t)(i * 7);
        g_font_glyphs[i].texture_y = (int16_t)(i * 3);
    }
    g_font_default_color.bytes[0] = g_font_default_color.bytes[1] = g_font_default_color.bytes[2] = 128;
    g_font_default_color.bytes[3] = 0;
    g_texture_font_loaded = (uint8_t)input->loaded;
    g_texture_font_count = input->count;
    memset(g_texture_font_slots, 0, sizeof(g_texture_font_slots));
    for (i = 0; i < TEXTURE_FONT_SLOT_COUNT; i++) {
        uint32_t used = i < 32 ? ((input->mask0 >> i) & 1u) : ((input->mask1 >> (i - 32)) & 1u);
        g_texture_font_slots[i].tag = used ? 0 : -1;
    }
    output.result = (uint32_t)func_800486D0(input->text, (int16_t)input->x, (int16_t)input->y, &tag);
    output.tag = (uint8_t)tag;
    output.count = g_texture_font_count;
    for (i = 0; i < TEXTURE_FONT_SLOT_COUNT; i++) output.slots[i] = (uint8_t)g_texture_font_slots[i].tag;
    return output;
}

int main(int argc, char **argv) {
    ProbeInput input = {0};
    size_t bytes;
    if (argc == 1) {
        ProbeOutput result;
        memcpy(input.text, "A 0?", 5);
        input.loaded = 1;
        input.x = 80;
        result = run_probe(&input);
        assert(result.result == 1 && result.tag == 0 && result.count == 3 && result.draws == 3);
        assert(result.diagnostics == 0 && result.slots[0] == 0 && result.slots[2] == 0);
        input.text[1] = '@';
        result = run_probe(&input);
        assert(result.result == 0 && result.count == 1 && result.draws == 1 && result.diagnostics == 1);
        puts("texture font creation tests passed");
        return 0;
    }
    if (argc != 2 || strcmp(argv[1], "--binary") != 0) return 2;
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1 || _setmode(_fileno(stdout), _O_BINARY) == -1) {
        perror("set binary mode");
        return 2;
    }
#endif
    while ((bytes = fread(&input, 1, sizeof(input), stdin)) != 0) {
        ProbeOutput result;
        if (bytes != sizeof(input) || input.text[63] != 0) {
            fputs("incomplete or unterminated font probe input\n", stderr);
            return 2;
        }
        result = run_probe(&input);
        if (fwrite(&result, sizeof(result), 1, stdout) != 1) {
            perror("write font probe output");
            return 2;
        }
    }
    if (ferror(stdin)) { perror("read font probe input"); return 2; }
    return 0;
}
