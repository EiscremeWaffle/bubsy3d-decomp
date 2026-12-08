import itertools
import random
import struct
import unittest

from heading_native_probe import run_native_probe
import test_original_controller_route as controller_route
from test_original_controller_route import HAS_UNICORN, ORIGINAL, RETURN, STACK, physical

if HAS_UNICORN:
    from unicorn import UC_HOOK_CODE
    from unicorn.mips_const import (
        UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3,
        UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_T1, UC_MIPS_REG_V0,
    )

INPUT = struct.Struct("<21I1024s")
OUTPUT = struct.Struct("<17I")
EYE, TARGET, ADJUSTED_EYE, ADJUSTED_TARGET = 0x801E4000, 0x801E4100, 0x801E4200, 0x801E4300
MINIMUM, MAXIMUM, COMPONENT, TERRAIN = 0x801E4400, 0x801E4404, 0x801E4800, 0x801E5000
ROWS, COLUMNS, STRIDE, TERRAIN_POINTER = 0x800BE1C1, 0x800BE1C2, 0x800BE63C, 0x800BE670
EYE_BASE, TARGET_BASE, SEARCH_FLAG, PREVIOUS_NORMAL = 0x800BDEE4, 0x800BDEE8, 0x800BE021, 0x800BE524
MASK = 0xFFFFFFFF
FNV_OFFSET = 2166136261
# The struct initializers call memcpy through the BIOS A0 table (li t2,0xA0; jr t2; li t1,0x2A).
BIOS_A0, BIOS_MEMCPY = 0xA0, 0x2A

# Mirrors the scripted helpers in tests/test_camera_probe_search.c.
CLEARANCES = (-0x400, -0x281, -0x280, -0x27F, -0x100, -0x21, -0x20, -0x1F, 0, 0x80)
OPEN_CLEARANCES = (-0x20, -0x1F, 0, 0x80)
NORMALS = (-0x1000, 0, 0x665, 0x666, 0x667, 0xFAD, 0xFAE, 0xFAF, 0x1000)
FORWARD_HEIGHTS = (-0x1000, -0xB51, -0xB50, 0)
DISTANCES = (0, 1, 0x100, 0x10F, 0x110, 0x111, 0x13F, 0x140, 0x141, 0x200, 0x400, 0x800, 0x1000)
SUBTRACT, ADD, LOOK, SIDE, UP, FORWARD = 0x80010000, 0x80010038, 0x80055280, 0x80054DE4, 0x80054E34, 0x80054E84
INVERT, DISTANCE, ROTATE, NORMALIZE, SCALE = 0x800546F4, 0x80062D4C, 0x80064568, 0x8005395C, 0x80053A08
GROUND, COMPONENT_LOOKUP, POSITION, CAMERA = 0x800449E8, 0x800516F8, 0x80054B20, 0x8002E9DC
SINE, COSINE, SOUND = 0x8007573C, 0x80075818, 0x800691AC
HELPERS = (SUBTRACT, ADD, LOOK, SIDE, UP, FORWARD, INVERT, DISTANCE, ROTATE, NORMALIZE, SCALE,
           GROUND, COMPONENT_LOOKUP, POSITION, CAMERA, SINE, COSINE, SOUND)


def terrain_high(rows, columns, stride, target, terrain, radius=2):
    def signed(value):
        return value - 0x100000000 if value & 0x80000000 else value

    z, x = signed(target[2]) >> 8, signed(target[0]) >> 8
    low, high = 99999, -99999
    for row in range(max(z - radius, 0), min(z + radius, rows * 8 - 1) + 1):
        for column in range(max(x - radius, 0), min(x + radius, columns * 8 - 1) + 1):
            height = struct.unpack_from("<b", terrain, row * (stride + 1) + column)[0]
            if height < low:
                low = height
            elif height > high:
                high = height
    return low, high


class Script:
    def __init__(self, seed, miss_probe):
        self.state, self.miss_probe = seed, miss_probe
        self.log, self.calls, self.probes = FNV_OFFSET, 0, 0

    def next(self):
        value = self.state
        value ^= (value << 13) & MASK
        value ^= value >> 17
        value ^= (value << 5) & MASK
        self.state = value
        return value

    def note(self, value):
        self.log = ((self.log ^ (value & MASK)) * 16777619) & MASK

    def enter(self, helper):
        self.calls += 1
        self.note(helper)

    def pick(self, values):
        return values[self.next() % len(values)]

    def small(self):
        return self.next() % 0x2001 - 0x1000


@unittest.skipUnless(HAS_UNICORN and ORIGINAL.is_file(), "original executable and Unicorn are required")
class OriginalCameraProbeSearchTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        controller_route.OriginalControllerRouteTests.setUpClass()
        cls.load_address = controller_route.OriginalControllerRouteTests.load_address
        cls.payload = controller_route.OriginalControllerRouteTests.payload

    def fresh_cpu(self):
        return controller_route.OriginalControllerRouteTests.fresh_cpu(self)

    def test_terrain_range_and_camera_probe_search(self):
        rng = random.Random(0x308B0)
        cases = []

        def point(rows, columns, extreme=False):
            if extreme:
                return [rng.getrandbits(32) for _ in range(4)]
            return [((rng.randint(-4, columns * 8 + 3) << 8) + rng.randrange(256)) & MASK,
                    rng.getrandbits(32),
                    ((rng.randint(-4, rows * 8 + 3) << 8) + rng.randrange(256)) & MASK,
                    rng.getrandbits(32)]

        def terrain(kind):
            if kind == 0:
                return rng.randbytes(1024)
            if kind == 1:
                return bytes((rng.randrange(256),)) * 1024
            # Long descending runs exercise the low/high else-if.
            return bytes((127 - (index % 256)) & 0xFF for index in range(1024))

        def scripted(kind, radius, flag, rows, columns, stride, eye_base, target_base, eye, target, ground):
            cosine = rng.choice((-1, 1)) * rng.randint(1, 4096)
            return (kind, radius, flag, rows, columns, stride, eye_base & MASK, target_base & MASK,
                    rng.getrandbits(32) | 1, rng.choice((0, 0xFAE, 0x7FFFFFFF, rng.getrandbits(32))),
                    rng.choice((0, 0, 1, 2, 3)), rng.randint(-4096, 4096) & MASK, cosine & MASK,
                    *eye, *target, ground)

        for radius, rows, columns, stride, extreme, shape in itertools.product(
            (0, 1, 2, 3, 0xFFFF, 0x8000, 0x7FFF, 0x12340002),
            (0, 1, 3), (0, 1, 3), (0, 7, 23, 40), (False, True), (0, 1, 2),
        ):
            cases.append(scripted(0, radius, 0, rows, columns, stride, 0, 0,
                                  point(rows, columns), point(rows, columns, extreme), terrain(shape)))
        for _ in range(3000):
            rows, columns, stride = rng.randrange(1, 4), rng.randrange(1, 4), rng.randrange(23, 41)
            eye, target = point(rows, columns), point(rows, columns)
            ground = terrain(rng.choice((0, 0, 0, 0, 0, 0, 0, 0, 1, 2)))
            eye_base, target_base = rng.randint(-0x10000, 0x10000), rng.randint(-0x10000, 0x10000)
            # The gate settles when both heights clear the highest terrain; keep both sides reachable.
            threshold = terrain_high(rows, columns, stride, target, ground)[1] << 5
            eye[1] = (eye_base + threshold + rng.choice((-0x800, -6, -1, 0, 1, 0x800))) & MASK
            target[1] = (target_base + threshold + rng.choice((-0x800, -1, 0, 1, 0x800))) & MASK
            cases.append(scripted(1, 0, rng.choice((0, 1, 1, 1, 2, 255)), rows, columns, stride,
                                  eye_base, target_base, eye, target, ground))

        native_results = run_native_probe(
            self, ["src/game/func_80045284.c", "src/game/func_800308B0.c", "tests/test_camera_probe_search.c"],
            cases, INPUT, OUTPUT,
        )
        cpu = self.fresh_cpu()
        state = {}

        def write32(address, value):
            cpu.mem_write(physical(address), struct.pack("<I", value & MASK))

        def read32(address):
            return struct.unpack("<I", cpu.mem_read(physical(address), 4))[0]

        def words(address, count=3):
            return struct.unpack(f"<{count}I", cpu.mem_read(physical(address), 4 * count))

        def store(address, values):
            cpu.mem_write(physical(address), struct.pack(f"<{len(values)}I", *(value & MASK for value in values)))

        def note_words(script, address):
            for value in words(address):
                script.note(value)

        def note_matrix(script, address):
            if address == COMPONENT:
                script.note(0xC0C0C0C0)
            else:
                for value in struct.unpack("<9H", cpu.mem_read(physical(address), 18)):
                    script.note(value)

        def helper(uc, address, size, data):
            a0, a1, a2 = (uc.reg_read(reg) & MASK for reg in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
            script = state["script"]
            result = 0
            if address in (SUBTRACT, ADD):
                script.enter(address)
                left, right = words(a0), words(a1)
                for value in left + right:
                    script.note(value)
                sign = -1 if address == SUBTRACT else 1
                store(a2, [left[axis] + sign * right[axis] for axis in range(3)])
            elif address in (LOOK, INVERT):
                script.enter(address)
                if address == LOOK:
                    script.note(int(a1 != 0))
                    note_words(script, a2)
                    output = a0
                else:
                    note_matrix(script, a0)
                    output = a1
                store(output, [script.next() for _ in range(8)])
            elif address in (SIDE, UP, FORWARD):
                script.enter(address)
                note_matrix(script, a0)
                script.note(a1)
                x = script.small()
                y = script.pick(FORWARD_HEIGHTS) if address == FORWARD and a0 == COMPONENT else script.small()
                store(a2, [x, y, script.small()])
                if address == SIDE:
                    state["side_axis"] = words(a2)
            elif address == DISTANCE:
                script.enter(address)
                note_words(script, a0)
                note_words(script, a1)
                write32(a2, script.pick(DISTANCES))
            elif address == ROTATE:
                script.enter(address)
                note_words(script, a0)
                note_matrix(script, a1)
                script.probes += 1
                store(a2, [script.small() for _ in range(3)])
            elif address in (NORMALIZE, CAMERA):
                script.enter(address)
                if address == NORMALIZE:
                    note_words(script, a0)
                    output = a1
                else:
                    output = a0
                store(output, [script.small() for _ in range(3)])
                if address == CAMERA:
                    state["features"].add("tilted")
            elif address == SCALE:
                script.enter(address)
                note_words(script, a0)
                script.note(a1)
                if words(a0) == state["side_axis"]:
                    scale = a1 - 0x100000000 if a1 & 0x80000000 else a1
                    state["features"].add("left" if scale > 0 else "right" if scale < 0 else "level")
                store(a2, [script.small() for _ in range(3)])
            elif address == GROUND:
                probe = script.probes - 1
                side_open = script.miss_probe == 3 and probe != 0
                may_miss = probe >= 0 and not side_open and (probe == 0 or probe >= 3 or probe == script.miss_probe)
                stays_open = side_open or (script.miss_probe, probe) in ((1, 2), (2, 1))
                script.enter(address)
                note_words(script, a0)
                roll = script.next()
                clearance = script.pick(OPEN_CLEARANCES if stays_open else CLEARANCES)
                write32(a1, words(a0)[1] - clearance)
                store(a2, [script.small(), script.pick(NORMALS), script.small()])
                result = 0 if may_miss and roll % 6 == 0 else 1
                if not result:
                    state["features"].add(f"miss{probe}")
            elif address == COMPONENT_LOOKUP:
                script.enter(address)
                write32(a0, COMPONENT)
                state["features"].add("pushed")
            elif address == POSITION:
                script.enter(address)
                note_matrix(script, a0)
                script.note(a1)
                store(a2, [script.small() for _ in range(3)])
            elif address in (SINE, COSINE):
                state["angles"][address] = a0
                result = state["sine"] if address == SINE else state["cosine"]
            elif address == SOUND:
                script.enter(address)
                script.note(a0 & 0xFFFF)
                state["sounds"].append(a0 & 0xFFFF)
            uc.reg_write(UC_MIPS_REG_V0, result & MASK)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        def bios(uc, address, size, data):
            function = uc.reg_read(UC_MIPS_REG_T1) & MASK
            if function != BIOS_MEMCPY:
                state["bios"].append(function)
                uc.emu_stop()
                return
            a0, a1, a2 = (uc.reg_read(reg) & MASK for reg in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
            uc.mem_write(physical(a0), bytes(uc.mem_read(physical(a1), a2)))
            state["bios"].append(function)
            uc.reg_write(UC_MIPS_REG_V0, a0)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, bios, begin=BIOS_A0, end=BIOS_A0)
        for address in HELPERS:
            cpu.hook_add(UC_HOOK_CODE, helper, begin=address, end=address)
        coverage = dict.fromkeys(("settled", "disabled", "searched", "clear", "blocked", "lifted", "pushed",
                                  "tilted", "left", "right", "miss0", "miss1", "miss2", "miss3", "miss4"), 0)
        for index, (case, native) in enumerate(zip(cases, native_results)):
            kind, radius, flag, rows, columns, stride, eye_base, target_base = case[:8]
            seed, previous_normal, miss_probe, sine, cosine = case[8:13]
            eye, target, ground = case[13:17], case[17:21], case[21]
            script = Script(seed, miss_probe)
            state.update(script=script, sounds=[], features=set(), side_axis=None, bios=[],
                         angles={SINE: MASK, COSINE: MASK}, sine=sine, cosine=cosine)
            # Fresh stack garbage exposes any result that depends on uninitialized locals.
            cpu.mem_write(physical(STACK - 0x1000), rng.randbytes(0x1000))
            cpu.mem_write(physical(EYE), struct.pack("<4I", *eye))
            cpu.mem_write(physical(TARGET), struct.pack("<4I", *target))
            cpu.mem_write(physical(ADJUSTED_EYE), b"\xA5" * 16)
            cpu.mem_write(physical(ADJUSTED_TARGET), b"\x5A" * 16)
            cpu.mem_write(physical(TERRAIN), ground)
            write32(MINIMUM, 0xA5A5A5A5)
            write32(MAXIMUM, 0x5A5A5A5A)
            cpu.mem_write(physical(ROWS), bytes((rows, columns)))
            cpu.mem_write(physical(SEARCH_FLAG), bytes((flag,)))
            for address, value in ((STRIDE, stride), (TERRAIN_POINTER, TERRAIN), (EYE_BASE, eye_base),
                                   (TARGET_BASE, target_base), (PREVIOUS_NORMAL, previous_normal)):
                write32(address, value)
            cpu.reg_write(UC_MIPS_REG_SP, STACK)
            cpu.reg_write(UC_MIPS_REG_RA, RETURN)
            if kind == 0:
                arguments, entry = (TARGET, radius, MINIMUM, MAXIMUM), 0x80045284
            else:
                arguments, entry = (EYE, TARGET, ADJUSTED_EYE, ADJUSTED_TARGET), 0x800308B0
            for register, value in zip((UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3), arguments):
                cpu.reg_write(register, value)
            cpu.reg_write(UC_MIPS_REG_V0, 0xDEADBEEF)
            cpu.emu_start(entry, RETURN, count=400000)
            self.assertEqual(cpu.reg_read(UC_MIPS_REG_PC), RETURN, f"case {index} did not return")
            self.assertEqual(state["bios"], [BIOS_MEMCPY] * kind, f"case {index}")
            result = 0
            if kind == 1:
                result = cpu.reg_read(UC_MIPS_REG_V0) & MASK
                self.assertEqual(result, 1, f"case {index}")
                sounds = state["sounds"]
                if script.calls == 1:
                    coverage["disabled"] += 1
                elif sounds == [400, 600] and script.calls == 2:
                    coverage["settled"] += 1
                else:
                    coverage["searched"] += 1
                    coverage["clear" if sounds[-1] == 600 else "blocked"] += 1
                    coverage["lifted"] += 500 in sounds
                    for feature in state["features"]:
                        if feature in coverage:
                            coverage[feature] += 1
            original = (read32(MINIMUM), read32(MAXIMUM), result,
                        state["sounds"][-1] if state["sounds"] else 0x1234, script.calls, script.log,
                        read32(PREVIOUS_NORMAL), state["angles"][SINE], state["angles"][COSINE],
                        *words(ADJUSTED_EYE, 4), *words(ADJUSTED_TARGET, 4))
            self.assertEqual(native, original, f"case {index}: {case[:21]}")
        self.assertGreaterEqual(min(coverage.values()), 20, coverage)


if __name__ == "__main__":
    unittest.main()
