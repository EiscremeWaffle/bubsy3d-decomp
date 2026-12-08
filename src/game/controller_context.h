#ifndef BUBSY3D_CONTROLLER_CONTEXT_H
#define BUBSY3D_CONTROLLER_CONTEXT_H

#include <stddef.h>
#include <stdint.h>

typedef struct ControllerGameContext {
    uint8_t unknown_00[0x12];
    uint8_t blocked_12;
    uint8_t toggle_13;
    uint8_t unknown_14[0x15];
    uint8_t blocked_29;
    uint8_t unknown_2a;
    uint8_t blocked_2b;
    uint8_t unknown_2c[0x41];
    uint8_t mode_6d;
} ControllerGameContext;

typedef struct ControllerRuntimeFlags {
    uint8_t unknown_0000[0x52];
    uint8_t flash_byte_0052;
    uint8_t unknown_0053[0x2A2A - 0x53];
    uint8_t buttons_2a2a;
} ControllerRuntimeFlags;

/* Port routing for the main controller; event_rows[port_selection] picks the event-table row. */
typedef struct ControllerPortSession {
    uint8_t unknown_00[4];
    int32_t event_rows[2];
    uint8_t second_port_mode;
    uint8_t unknown_0d[7];
    int16_t port_selection;
} ControllerPortSession;

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(offsetof(ControllerGameContext, toggle_13) == 0x13, "controller toggle offset");
_Static_assert(offsetof(ControllerGameContext, blocked_29) == 0x29, "controller gate offset");
_Static_assert(offsetof(ControllerGameContext, blocked_2b) == 0x2B, "controller gate offset");
_Static_assert(offsetof(ControllerGameContext, mode_6d) == 0x6D, "controller mode offset");
_Static_assert(offsetof(ControllerRuntimeFlags, flash_byte_0052) == 0x52, "controller flash offset");
_Static_assert(offsetof(ControllerRuntimeFlags, buttons_2a2a) == 0x2A2A, "controller flags offset");
_Static_assert(offsetof(ControllerPortSession, event_rows) == 0x04, "controller rows offset");
_Static_assert(offsetof(ControllerPortSession, second_port_mode) == 0x0C, "controller port mode offset");
_Static_assert(offsetof(ControllerPortSession, port_selection) == 0x14, "controller port selection offset");
#endif

#endif
