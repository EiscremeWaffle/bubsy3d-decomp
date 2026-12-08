#include <stdint.h>

extern uint32_t g_unknown_80186110;
extern uint32_t g_unknown_80186114;

int32_t func_8002EAE0(void) {
    if (g_unknown_80186114 == g_unknown_80186110 - 1) {
        return 1;
    }
    return 0;
}
