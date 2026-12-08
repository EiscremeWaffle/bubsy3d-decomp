#ifndef BUBSY3D_TEXTURE_FONT_SLOTS_H
#define BUBSY3D_TEXTURE_FONT_SLOTS_H

#include "controller_support.h"

enum { TEXTURE_FONT_SLOT_COUNT = 50 };

typedef struct TextureFontPositionPayload {
    uint8_t before[28];
    int16_t x;
    int16_t y;
    uint8_t after[8];
} TextureFontPositionPayload;

typedef union TextureFontPayload {
    uint8_t payload[40];
    TextureFontPositionPayload position_payload;
    ControllerScreenPosition screen_payload;
} TextureFontPayload;

typedef struct TextureFontSlot {
    int8_t tag;
    uint8_t reserved[3];
    TextureFontPayload data;
} TextureFontSlot;

typedef struct TextureFontGlyph {
    int32_t width, height;
    int16_t texture_x, texture_y;
} TextureFontGlyph;

typedef struct TextureFontColor {
    uint8_t bytes[4];
} TextureFontColor;

extern uint8_t g_texture_font_loaded;
extern TextureFontSlot g_texture_font_slots[TEXTURE_FONT_SLOT_COUNT];
extern uint32_t g_texture_font_count;
extern const char g_texture_font_error_condition[];
extern const char g_texture_font_state_condition[];
extern const char g_texture_font_source_path[];
extern TextureFontGlyph g_font_glyphs[];
extern TextureFontColor g_font_default_color;
extern const char g_font_character_condition[], g_font_capacity_condition[], g_font_invalid_message[];

int32_t func_800486D0(const char *text, int16_t x, int16_t y, int8_t *tag);
int32_t func_800482D0(int32_t tag, const uint8_t color[3]);
int32_t func_800481D4(int32_t tag, int32_t first, int32_t second);
int32_t func_80055DF4(TextureFontPositionPayload *payload, int16_t position);
int32_t func_80055E38(TextureFontPositionPayload *payload, int16_t position);
int32_t func_800483C0(int32_t tag);
void func_80048488(void);
int32_t func_80048504(int32_t tag);
int32_t func_80048C48(int32_t tag);
int32_t func_80055EA8(uint8_t *payload, const uint8_t color[3]);

#endif
