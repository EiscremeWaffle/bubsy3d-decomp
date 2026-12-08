#include "cycle_terrain.h"

/* Rotation in 1.3.12 fixed point followed by an unused translation. */
typedef struct CameraProbeBasis {
    int16_t matrix[3][3];
    int16_t padding;
    int32_t translation[3];
} CameraProbeBasis;

extern int32_t g_unknown_800BDEE4, g_unknown_800BDEE8;
extern uint8_t g_unknown_800BE021;
/* Normal Y of the previous accepted far-wall sample from probe 0. */
extern int32_t g_unknown_800BE524;

extern int32_t func_80010000(const int32_t *left, const int32_t *right, int32_t *output);
extern int32_t func_80010038(const int32_t *left, const int32_t *right, int32_t *output);
extern int32_t func_80055280(CameraProbeBasis *basis, const void *reference, const int32_t *direction);
extern int32_t func_80054DE4(const void *transform, int32_t mode, int32_t *column);
extern int32_t func_80054E34(const void *transform, int32_t mode, int32_t *column);
extern int32_t func_80054E84(const void *transform, int32_t mode, int32_t *column);
extern int32_t func_800546F4(const CameraProbeBasis *input, CameraProbeBasis *output);
extern int32_t func_80062D4C(const int32_t *left, const int32_t *right, int32_t *distance);
extern int32_t func_80064568(const int32_t *input, const CameraProbeBasis *basis, int32_t *output);
extern int32_t func_8005395C(const int32_t *input, int32_t *output);
extern int32_t func_80053A08(const int32_t *input, int32_t scale, int32_t *output);
extern uint8_t func_800449E8(const int32_t *point, int32_t *ground_height, int32_t *ground_normal);
extern int32_t func_800516F8(void **output);
extern int32_t func_80054B20(const void *transform, int32_t mode, int32_t *output);
extern int32_t func_8002E9DC(int32_t *output);
extern int32_t func_8007573C(int32_t angle); /* rsin */
extern int32_t func_80075818(int32_t angle); /* rcos */
extern void func_800691AC(uint16_t value);

#define V(point) ((point).xyz.values)
#define Y(point) ((point).xyz.values[1])

/* Arithmetic shift that rounds toward zero. */
#define SR(value, shift) ((value) >= 0 ? (value) >> (shift) : -(-(value) >> (shift)))
#define SIGN(value) ((value) > 0 ? 1 : (value) < 0 ? -1 : 0)
#define MIN(left, right) ((left) < (right) ? (left) : (right))
#define MAX(left, right) ((left) > (right) ? (left) : (right))
#define ABS(value) ((value) >= 0 ? (value) : -(value))

#define WALL_CLEARANCE (-0x20)
#define DEEP_CLEARANCE (-0x280)
#define FLAT_NORMAL_Y 0xFAE
#define STEEP_NORMAL_Y 0x666

#ifdef BUBSY3D_MATCH_ORIGINAL_L0
#define TERRAIN_HEIGHT(height) ((height) << 5)
#else
/* Terrain heights can be negative; the R3000 shift wraps. */
#define TERRAIN_HEIGHT(height) ((int32_t)((uint32_t)(height) << 5))
#endif

/*
 * Moves the camera eye and target away from terrain between them. Probe 0
 * looks behind the eye. Probes 1-2 and 3-4 look at the target-side and eye-side
 * corners. Each probe steps along its direction until it finds a wall.
 */
int32_t func_800308B0(const CycleMovementPoint *eye, const CycleMovementPoint *target,
                      CycleMovementPoint *adjusted_eye, CycleMovementPoint *adjusted_target) {
    int32_t probe_directions[5][4] = {
        {0, 0, -0x320, 0},
        {-0x100, 0, 0x320, 0},
        {0x100, 0, 0x320, 0},
        {-0x100, 0, 0x100, 0},
        {0x100, 0, 0x100, 0},
    };
    uint8_t probe_from_target[5] = {1, 0, 0, 1, 1};
    int32_t first_step[5] = {1, 7, 7, 3, 3};
    int32_t last_step[5] = {5, 6, 6, 1, 1};
    int32_t step_sign;
    CycleMovementPoint eye_to_target;
    CameraProbeBasis look_basis;
    CycleMovementPoint side_axis;
    CycleMovementPoint forward_axis;
    CameraProbeBasis probe_basis;
    int32_t eye_distance;
    CycleMovementPoint rotated_direction;
    CycleMovementPoint probe_direction;
    CycleMovementPoint probe_origin;
    CycleMovementPoint probe_offset;
    CycleMovementPoint probe_point;
    int32_t ground_height;
    CycleMovementPoint ground_normal;
    int32_t blocked_distance[5][2];
    int32_t clearance[5][2];
    uint8_t blocked[5][2];
    uint8_t stop;
    CycleMovementPoint eye_shift;
    CycleMovementPoint target_shift;
    uint8_t avoid_left;
    uint8_t avoid_right;
    int32_t amount;
    uint8_t eye_above_target;
    int32_t probe;
    int32_t step;
    uint8_t probe_hit[5];
    int32_t min_height;
    int32_t max_height;
    void *component;
    CycleMovementPoint component_position;
    int32_t camera_distance;
    CycleMovementPoint component_up;
    CycleMovementPoint component_forward;
    CycleMovementPoint camera_position;

    avoid_left = 0;
    avoid_right = 0;
    eye_above_target = 1;
    *adjusted_eye = *eye;
    *adjusted_target = *target;
    func_800691AC(400);
    func_80045284(target, 2, &min_height, &max_height);
    if ((TERRAIN_HEIGHT(max_height) <= Y(*target) - g_unknown_800BDEE8 &&
         TERRAIN_HEIGHT(max_height) <= Y(*eye) - g_unknown_800BDEE4) ||
        min_height == max_height) {
        func_800691AC(600);
        return 1;
    }
    if (!g_unknown_800BE021) {
        return 1;
    }

    eye_above_target = Y(*eye) > Y(*target) - (g_unknown_800BDEE8 - g_unknown_800BDEE4 + 6);
    func_80010000(V(*target), V(*eye), V(eye_to_target));
    func_80055280(&look_basis, 0, V(eye_to_target));
    func_80054DE4(&look_basis, 0, V(side_axis));
    func_80054E84(&look_basis, 0, V(forward_axis));
    func_800546F4(&look_basis, &probe_basis);
    func_80062D4C(V(*target), V(*eye), &eye_distance);

    for (probe = 0; probe < 5; probe++) {
        func_80064568(probe_directions[probe], &probe_basis, V(rotated_direction));
        func_8005395C(V(rotated_direction), V(probe_direction));
        if (probe_from_target[probe] == 1) {
            probe_origin = *target;
        } else {
            probe_origin = *eye;
        }
        Y(probe_origin) -= g_unknown_800BDEE8;
        blocked[probe][0] = 0;
        blocked[probe][1] = 0;
        probe_hit[probe] = 1;
        step = first_step[probe];
        step_sign = SIGN(last_step[probe] - first_step[probe]);

        do {
            func_80053A08(V(probe_direction), SR(step * 256, 1), V(probe_offset));
            func_80010038(V(probe_origin), V(probe_offset), V(probe_point));
            probe_hit[probe] = func_800449E8(V(probe_point), &ground_height, V(ground_normal));
            stop = 0;

            switch (probe) {
            case 0:
                if (!probe_hit[probe]) {
                    blocked[probe][0] = 1;
                    blocked[probe][1] = 0;
                    stop = 1;
                    break;
                }
                if (step < 3) {
                    if (step == first_step[probe]) {
                        g_unknown_800BE524 = 0x7FFFFFFF;
                    }
                    if (!blocked[probe][0]) {
                        clearance[probe][0] = Y(probe_point) - ground_height;
                        blocked[probe][0] = clearance[probe][0] < WALL_CLEARANCE &&
                                            (Y(ground_normal) < FLAT_NORMAL_Y || eye_above_target == 1) &&
                                            (Y(ground_normal) < STEEP_NORMAL_Y || clearance[probe][0] < DEEP_CLEARANCE);
                        if (blocked[probe][0] == 1) {
                            func_80062D4C(V(probe_origin), V(probe_point), &blocked_distance[probe][0]);
                        }
                    }
                    if (!blocked[probe][0] &&
                        (!blocked[probe][1] ||
                         (Y(ground_normal) <= g_unknown_800BE524 &&
                          Y(probe_point) - ground_height < clearance[probe][1]))) {
                        clearance[probe][1] = Y(probe_point) - ground_height;
                        blocked[probe][1] = clearance[probe][1] < WALL_CLEARANCE &&
                                            (Y(ground_normal) < FLAT_NORMAL_Y || eye_above_target == 1) &&
                                            Y(ground_normal) >= STEEP_NORMAL_Y && clearance[probe][1] >= DEEP_CLEARANCE;
                        if (blocked[probe][1] == 1) {
                            func_80062D4C(V(probe_origin), V(probe_point), &blocked_distance[probe][1]);
                        }
                        g_unknown_800BE524 = Y(ground_normal);
                    }
                    if (blocked[probe][0] == 1) {
                        blocked[probe][1] = 0;
                        stop = 1;
                    } else if (blocked[probe][1] == 1 && Y(ground_normal) >= FLAT_NORMAL_Y &&
                               Y(probe_point) - ground_height >= DEEP_CLEARANCE) {
                        blocked[probe][0] = 0;
                        stop = 1;
                    }
                } else if (step >= 3 && !blocked[probe][0] && blocked[probe][1] == 1) {
                    if (Y(ground_normal) >= FLAT_NORMAL_Y && Y(probe_point) - ground_height >= DEEP_CLEARANCE) {
                        stop = 1;
                    } else if (Y(probe_point) - ground_height < DEEP_CLEARANCE &&
                               Y(probe_point) - ground_height < WALL_CLEARANCE) {
                        blocked[probe][1] = 0;
                        blocked[probe][0] = 1;
                        clearance[probe][0] = clearance[probe][1];
                        blocked_distance[probe][0] = blocked_distance[probe][1];
                        stop = 1;
                    }
                }
                break;
            case 1:
            case 2:
            case 3:
            case 4:
                if (!probe_hit[probe]) {
                    blocked[probe][0] = 1;
                } else if (!blocked[probe][0]) {
                    clearance[probe][0] = Y(probe_point) - ground_height;
                    blocked[probe][0] = clearance[probe][0] < WALL_CLEARANCE &&
                                        (Y(ground_normal) < FLAT_NORMAL_Y || eye_above_target == 1);
                    if (blocked[probe][0] == 1) {
                        func_80062D4C(V(probe_origin), V(probe_point), &blocked_distance[probe][0]);
                    }
                }
                stop = blocked[probe][0] == 1;
                break;
            case 5:
                break;
            }

            if (blocked[probe][0]) {
                blocked_distance[probe][0] = MIN(blocked_distance[probe][0], eye_distance);
            }
            if (blocked[probe][1]) {
                blocked_distance[probe][1] = MIN(blocked_distance[probe][1], eye_distance);
            }
            if (stop == 1) {
                break;
            }
            step += step_sign;
        } while (step != last_step[probe] + step_sign);
    }

    if (blocked[0][0] == 1) {
        Y(forward_axis) = 0;
        if (!probe_hit[0]) {
            func_80053A08(V(forward_axis), MAX(eye_distance - 0x140, 0), V(eye_shift));
        } else {
            func_80053A08(V(forward_axis), MAX(eye_distance - blocked_distance[0][0] - 0x140, 0), V(eye_shift));
        }
        func_80010038(V(*adjusted_eye), V(eye_shift), V(*adjusted_eye));
        func_800516F8(&component);
        func_80054E84(component, 0, V(component_forward));
        if (Y(component_forward) < -0xB50) {
            func_8002E9DC(V(camera_position));
            func_80054B20(component, 0, V(component_position));
            func_80062D4C(V(camera_position), V(component_position), &camera_distance);
            func_80054E34(component, 0, V(component_up));
            func_80053A08(V(component_up),
                          ABS(func_8007573C(0x11C) * camera_distance / func_80075818(0x11C)),
                          V(target_shift));
            func_80010038(V(*adjusted_target), V(target_shift), V(*adjusted_target));
            Y(*adjusted_target) -= 0x100;
        }
    } else if (blocked[0][1] == 1 && blocked_distance[0][1] != 0 && eye_above_target) {
        Y(forward_axis) = 0;
        func_80053A08(V(forward_axis), SR(eye_distance - blocked_distance[0][1], 2), V(eye_shift));
        Y(eye_shift) = 0;
        func_80010038(V(*adjusted_eye), V(eye_shift), V(*adjusted_eye));
        clearance[0][1] += SR(clearance[0][1], 2);
        amount = -clearance[0][1] * eye_distance / blocked_distance[0][1];
        if (amount > 0x600) {
            amount = 0x600;
        }
        Y(*adjusted_eye) += amount;
        Y(*adjusted_target) += SR(amount, 3);
        func_800691AC(500);
    }

    if (blocked[1][0] == 1 || blocked[2][0] == 1) {
        avoid_right = 0;
        avoid_left = 0;
        if (blocked[1][0] == 1 && !blocked[2][0]) {
            avoid_left = 1;
        } else if (blocked[2][0] == 1 && !blocked[1][0]) {
            avoid_right = 1;
        } else if (blocked_distance[1][0] - blocked_distance[2][0] < -15) {
            avoid_right = 1;
        } else if (blocked_distance[1][0] - blocked_distance[2][0] > 15) {
            avoid_left = 1;
        }

        if (avoid_left == 1) {
            if (!probe_hit[1]) {
                amount = 0x180;
            } else {
                amount = -clearance[1][0] - 0x20;
                if (amount > 0x180) {
                    amount = 0x180;
                }
            }
            if (blocked[0][0] == 1) {
                amount -= SR(amount, 2) + SR(amount, 4);
            }
            if (!blocked[0][1]) {
                Y(*adjusted_eye) += amount;
                Y(*adjusted_target) += SR(amount, 2);
            }
            func_80053A08(V(side_axis), amount * 256 / 0x180, V(target_shift));
            func_80010038(V(*adjusted_target), V(target_shift), V(*adjusted_target));
        } else if (avoid_right == 1) {
            if (!probe_hit[2]) {
                amount = 0x180;
            } else {
                amount = -clearance[2][0] - 0x20;
                if (amount > 0x180) {
                    amount = 0x180;
                }
            }
            if (blocked[0][0] == 1) {
                amount -= SR(amount, 2) + SR(amount, 4);
            }
            if (!blocked[0][1]) {
                Y(*adjusted_eye) += amount;
                Y(*adjusted_target) += SR(amount, 2);
            }
            func_80053A08(V(side_axis), -(amount * 256) / 0x180, V(target_shift));
            func_80010038(V(*adjusted_target), V(target_shift), V(*adjusted_target));
        }
    }

    if ((blocked[3][0] == 1 || blocked[4][0] == 1) && blocked[0][0] && !blocked[0][1] &&
        !avoid_right && !avoid_left) {
        avoid_right = 0;
        avoid_left = 0;
        if (blocked[3][0] == 1 && !blocked[4][0]) {
            avoid_left = 1;
        } else if (blocked[4][0] == 1 && !blocked[3][0]) {
            avoid_right = 1;
        }

        if (avoid_left == 1) {
            if (!probe_hit[3]) {
                amount = 0x180;
            } else {
                amount = -clearance[3][0] - 0x20;
                if (amount > 0x180) {
                    amount = 0x180;
                }
            }
            if (blocked[0][0] == 1) {
                amount -= SR(amount, 2) + SR(amount, 4);
            }
            if (!blocked[0][0] && !blocked[0][1]) {
                Y(*adjusted_eye) += amount;
            }
            Y(*adjusted_target) += SR(amount, 2);
            func_80053A08(V(side_axis), amount * 256 / 0x180, V(target_shift));
            func_80010038(V(*adjusted_target), V(target_shift), V(*adjusted_target));
        } else if (avoid_right == 1) {
            if (!probe_hit[4]) {
                amount = 0x180;
            } else {
                amount = -clearance[4][0] - 0x20;
                if (amount > 0x180) {
                    amount = 0x180;
                }
            }
            if (blocked[0][0] == 1) {
                amount -= SR(amount, 2) + SR(amount, 4);
            }
            if (!blocked[0][0] && !blocked[0][1]) {
                Y(*adjusted_eye) += amount;
            }
            Y(*adjusted_target) += SR(amount, 2);
            func_80053A08(V(side_axis), -(amount * 256) / 0x180, V(target_shift));
            func_80010038(V(*adjusted_target), V(target_shift), V(*adjusted_target));
        }
    }

    if (!blocked[1][0] && !blocked[2][0] && !blocked[3][0] && !blocked[4][0]) {
        func_800691AC(600);
    } else if ((blocked[1][0] && !blocked[2][0]) || (!blocked[1][0] && blocked[2][0])) {
        func_800691AC(400);
    } else {
        func_800691AC(400);
    }
    return 1;
}
