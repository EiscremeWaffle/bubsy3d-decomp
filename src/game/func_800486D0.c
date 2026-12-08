#include "texture_font_slots.h"

extern int32_t func_80082E9C(const char *text);
extern void func_800556D0(int32_t failed, const char *condition, const char *source, uint32_t line);
extern void func_80055680(const char *message);
extern int32_t func_80055D54(uint8_t *payload, int32_t x, int32_t y);
extern int32_t func_80055D34(uint8_t *payload, int32_t width, int32_t height);

int32_t func_800486D0(const char *text, int16_t x, int16_t y, int8_t *tag) {
    int16_t position[2];
    int16_t initial_x = x, base_x = x;
    int32_t max_height = 0, slot = 0;
    TextureFontColor color = g_font_default_color;
    uint32_t width = 0;
    int8_t *tag_pointer = tag;
    int32_t length, glyph, index;
    uint8_t drawable;
#ifdef BUBSY3D_MATCH_ORIGINAL_L0
    /* Keep the word load separate from the compiler's byte comparisons. */
    register int32_t loaded __asm__("$5");
#else
    int32_t loaded;
#endif

    if (g_texture_font_loaded != 1) {
        func_800556D0(0, g_texture_font_state_condition, g_texture_font_source_path, 0x243);
    }
    length = func_80082E9C(text);
    if (initial_x == -1) {
        for (index = 0; index < length; index++) {
            loaded = (uint8_t)text[index];
            glyph = -2;
            if ((uint8_t)loaded >= 'A' && (uint8_t)loaded <= 'Z') {
                glyph = (uint8_t)loaded - 'A';
            } else {
#ifdef BUBSY3D_MATCH_ORIGINAL_L0
                register uint32_t punctuation __asm__("$3") = (uint32_t)loaded & 255;
#else
                uint32_t punctuation = (uint32_t)loaded & 255;
#endif
                if (loaded >= '0' && loaded <= '9') glyph = loaded - 0x13;
                else if (punctuation == '!') glyph = 26;
                else if (punctuation == '?') glyph = 27;
                else if (punctuation == '.') glyph = 28;
                else if (punctuation == ' ') glyph = -1;
            }
            if (glyph == -1) width += 15;
            else if (glyph >= 0) width += g_font_glyphs[glyph].width;
            else if (glyph == -2) {
                func_800556D0(0, g_font_character_condition, g_texture_font_source_path, 0x26b);
            }
        }
        base_x = (uint32_t)(512 - width) >> 1;
    }
    if (length >= 51 || (int32_t)(length + g_texture_font_count) >= 51) {
        func_800556D0(0, g_font_capacity_condition, g_texture_font_source_path, 0x275);
        return 0;
    }
    position[0] = base_x;
    position[1] = y;
    *tag_pointer = -1;
    for (index = 0; index < length; index++) {
#ifdef BUBSY3D_MATCH_ORIGINAL_L0
        register int32_t draw_loaded __asm__("$5");
#else
        int32_t draw_loaded;
#endif
        draw_loaded = (uint8_t)text[index];
        if ((uint8_t)draw_loaded >= 'A' && (uint8_t)draw_loaded <= 'Z') {
            drawable = 1;
            glyph = (uint8_t)draw_loaded - 'A';
        } else if (draw_loaded >= '0' && draw_loaded <= '9') {
            drawable = 1;
            glyph = draw_loaded - 0x13;
        } else if ((uint8_t)draw_loaded == '!') {
            glyph = 26;
            drawable = 1;
        } else if ((uint8_t)draw_loaded == '?') {
            glyph = 27;
            drawable = 1;
        } else if ((uint8_t)draw_loaded == '.') {
            glyph = 28;
            drawable = 1;
        } else if ((uint8_t)draw_loaded == '\n') {
            position[0] = base_x;
            position[1] += (uint32_t)max_height;
            max_height = 0;
            drawable = 0;
        } else if ((uint8_t)draw_loaded == ' ') {
            position[0] += 15;
            drawable = 0;
        } else {
            position[0] += 15;
            func_80055680(g_font_invalid_message);
            func_800556D0(0, g_font_capacity_condition, g_texture_font_source_path, 0x2bc);
            return 0;
        }
        if (drawable != 0) {
            int32_t search;
            TextureFontPayload *payload;
            g_texture_font_count++;
            for (search = slot; search < TEXTURE_FONT_SLOT_COUNT; search++) {
                if (g_texture_font_slots[search].tag == -1) {
                    if (*tag_pointer == -1) *tag_pointer = (int8_t)search;
                    slot = search;
                    g_texture_font_slots[slot].tag = *tag_pointer;
                    break;
                }
            }
            payload = &g_texture_font_slots[slot].data;
            if (func_80055D54(payload->payload, g_font_glyphs[glyph].texture_x, g_font_glyphs[glyph].texture_y) != 0)
                func_800556D0(0, g_texture_font_error_condition, g_texture_font_source_path, 0x2d7);
            if (func_80055D94(&payload->screen_payload, position[0], position[1]) != 0)
                func_800556D0(0, g_texture_font_error_condition, g_texture_font_source_path, 0x2da);
            if (func_80055D34(payload->payload, (int16_t)g_font_glyphs[glyph].width, (int16_t)g_font_glyphs[glyph].height) != 0)
                func_800556D0(0, g_texture_font_error_condition, g_texture_font_source_path, 0x2df);
            if (func_80055E38(&payload->position_payload, 0x800) != 0)
                func_800556D0(0, g_texture_font_error_condition, g_texture_font_source_path, 0x2e3);
            if (func_80055DF4(&payload->position_payload, 0x1000) != 0)
                func_800556D0(0, g_texture_font_error_condition, g_texture_font_source_path, 0x2e7);
            if (func_80055EA8(payload->payload, color.bytes) != 0)
                func_800556D0(0, g_texture_font_error_condition, g_texture_font_source_path, 0x2ea);
            position[0] += (uint32_t)g_font_glyphs[glyph].width;
            if (max_height < g_font_glyphs[glyph].height) max_height = g_font_glyphs[glyph].height;
        }
    }
    return 1;
}
