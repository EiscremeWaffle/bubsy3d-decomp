import itertools
import random
import struct
import unittest

from heading_native_probe import run_native_probe
import test_original_controller_route as controller_route
from test_original_controller_route import HAS_UNICORN, ORIGINAL, STACK, physical, read_word, write_word

if HAS_UNICORN:
    from unicorn import UC_HOOK_CODE
    from unicorn.mips_const import (
        UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_FP, UC_MIPS_REG_PC,
        UC_MIPS_REG_RA, UC_MIPS_REG_S0, UC_MIPS_REG_S2, UC_MIPS_REG_S5, UC_MIPS_REG_S6,
        UC_MIPS_REG_SP, UC_MIPS_REG_V0,
    )

INPUT = struct.Struct("<14I")
OUTPUT = struct.Struct("<16I")
ANCHOR = 0x8018B978
COMPONENT = 0x801E4200
SEQUENCE_STARTED = 0x800BE278


@unittest.skipUnless(HAS_UNICORN, "optional Unicorn package is not installed")
@unittest.skipUnless(ORIGINAL.is_file(), "verified original L0 executable is not present")
class OriginalSecondaryControllerApproachStepTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        controller_route.OriginalControllerRouteTests.setUpClass()
        cls.load_address = controller_route.OriginalControllerRouteTests.load_address
        cls.payload = controller_route.OriginalControllerRouteTests.payload

    def fresh_cpu(self):
        return controller_route.OriginalControllerRouteTests.fresh_cpu(self)

    def test_step_against_original(self):
        rng = random.Random(0x49DD0)
        cases = []
        for iteration, height, delta, mutations in itertools.product(
            (0, 18, 19, 20, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF),
            (0, 159, 160, 161, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF),
            (0, 1, 0x80000000, 0xFFFFFFFF),
            range(16),
        ):
            words = [rng.getrandbits(32) for _ in range(11)]
            words[1] = height
            words[9] = delta
            cases.append((*words, iteration, mutations, 0))
        cases.extend((*(rng.getrandbits(32) for _ in range(12)), rng.randrange(16), 0)
                     for _ in range(1500))
        self.compare_steps(cases, settle=False)

    def test_settle_step_against_original(self):
        rng = random.Random(0x49F08)
        cases = []
        for started, height, delta, mutations in itertools.product(
            (0, 1, 2, 255, 256, 257),
            (159, 160, 161, 0x80000000, 0xFFFFFFFF),
            (0, 0xFFFFFFFF),
            (0, 1, 2, 4, 8, 16, 32, 63),
        ):
            words = [rng.getrandbits(32) for _ in range(11)]
            words[1] = height
            words[9] = delta
            cases.append((*words, 0, mutations, started))
        cases.extend((*(rng.getrandbits(32) for _ in range(12)), rng.randrange(64),
                      rng.choice((0, 1, 255))) for _ in range(600))
        self.compare_steps(cases, settle=True)

    def compare_steps(self, cases, *, settle):
        flags = ["-DSECONDARY_APPROACH_STEP_PROBE"]
        if settle:
            flags.append("-DSECONDARY_APPROACH_SETTLE_PROBE")
        native_results = run_native_probe(
            self, ["src/game/secondary_controller_approach.c", "tests/test_secondary_controller_approach.c"],
            cases, INPUT, OUTPUT, compiler_flags=flags,
        )
        cpu = self.fresh_cpu()
        stack = STACK - 0x128
        current = {}

        def write32(address, value):
            cpu.mem_write(physical(address), struct.pack("<I", value & 0xFFFFFFFF))

        def read32(address):
            return struct.unpack("<I", cpu.mem_read(physical(address), 4))[0]

        def words(address, count):
            return struct.unpack("<%dI" % count, cpu.mem_read(physical(address), 4 * count))

        def xor_word(address, mask):
            write32(address, read32(address) ^ mask)

        def intercept(uc, address, size, data):
            if address == (0x80049FB0 if settle else 0x80049E78):
                current["reached"] = True
                uc.emu_stop()
                return
            if address not in (0x80054C7C, 0x8001C6BC):
                return
            a0, a1, a2 = (uc.reg_read(reg) & 0xFFFFFFFF
                          for reg in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
            if address == 0x8001C6BC:
                self.assertTrue(settle)
                self.assertEqual((a0, a1, a2), (6, 1, 1))
                current["calls"].append(3)
                if current["mutations"] & 16:
                    xor_word(stack + 0x44, 0x80000000)
                if current["mutations"] & 32:
                    uc.mem_write(physical(SEQUENCE_STARTED), b"\xFF")
            elif a0 == ANCHOR:
                self.assertEqual(a1, 0)
                self.assertEqual(a2, stack + 0x40)
                current["calls"].append(1)
                if current["mutations"] & 1:
                    xor_word(stack + 0xB4, 0x80000000)
                if current["mutations"] & 2:
                    xor_word(stack + 0xC0, 0x10101010)
                if current["mutations"] & 4:
                    xor_word(stack + 0x44, 0x04040404)
            else:
                self.assertEqual(a1, 0)
                self.assertEqual((a0, a2), (COMPONENT, stack + 0xC0))
                current["calls"].append(2)
                if current["mutations"] & 8:
                    xor_word(stack + 0xC8, 0x80808080)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, intercept)
        for index, (entry, native) in enumerate(zip(cases, native_results)):
            current.update(mutations=entry[12], calls=[], reached=False)
            cpu.mem_write(physical(stack), bytes(0x128))
            cpu.mem_write(physical(stack + 0x40), struct.pack("<4I", *entry[:4]))
            cpu.mem_write(physical(stack + 0xC0), struct.pack("<4I", *entry[4:8]))
            cpu.mem_write(physical(stack + 0xB0), struct.pack("<3I", *entry[8:11]))
            write32(stack + 0xF4, entry[11])
            cpu.mem_write(physical(SEQUENCE_STARTED), bytes([entry[13] & 255]))
            cpu.reg_write(UC_MIPS_REG_SP, stack)
            cpu.reg_write(UC_MIPS_REG_S0, stack + 0xC0)
            cpu.reg_write(UC_MIPS_REG_S2, COMPONENT)
            cpu.emu_start(0x80049F08 if settle else 0x80049DD0, 0, count=200)
            self.assertTrue(current["reached"], f"case {index} did not reach the boundary")
            original = (*words(stack + 0x40, 4), *words(stack + 0xC0, 4), *words(stack + 0xB0, 3),
                        len(current["calls"]), *current["calls"], *([0] * (3 - len(current["calls"]))),
                        cpu.mem_read(physical(SEQUENCE_STARTED), 1)[0])
            self.assertEqual(native, original, f"case {index}: {entry}")

    def test_post_step_decision(self):
        # Keep equality separate: a level distance with contact does not run a wait frame.
        cases = [
            (prev, sample, height, 0xFFFFFFFF, overlap, eligible, mutations)
            for (prev, sample), height, (overlap, eligible), mutations in itertools.product(
                ((7, 6), (7, 7), (7, 8), (0x80000000, 0x7FFFFFFF), (0x7FFFFFFF, 0x80000000)),
                (0xFFFFFFFF, 0, 1),
                ((0, 1), (1, 0), (2, 1), (255, 2), (1, 256), (1, 257), (1, 0xFFFF0000)),
                (0, 1, 2, 4, 12)
            )
        ]
        cases.append((5, 4, 0, 18, 1, 1, 0))
        results = run_native_probe(
            self, ["src/game/secondary_controller_approach_check.c", "tests/test_secondary_controller_approach_check.c"],
            cases, struct.Struct("<7I"), struct.Struct("<6I"),
        )
        cpu = self.fresh_cpu()
        stack = STACK - 0x128
        handle, obj, owner = 0x801E4000, 0x801E4100, 0x801E4200
        routes = {0x80049DD0: 0, 0x80049FF8: 1, 0x80049A70: 2, 0x80049F08: 3, 0x80049FB0: 4}
        calls = {0x8005C3A4: 1, 0x80062D4C: 2, 0x80032C8C: 3, 0x80051678: 4, 0x80049158: 5, 0x80032D7C: 6}
        args = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)

        def intercept(uc, address, size, data):
            nonlocal trace
            if address in routes:
                uc.emu_stop()
                return
            if address not in calls:
                return
            trace = trace * 16 + calls[address]
            a0, a1, a2, a3 = (uc.reg_read(r) for r in args)
            if address == 0x8005C3A4:
                self.assertEqual((a0, a1, a2, a3), (handle, owner, 0, stack + 0xF0))
                uc.mem_write(physical(a3), bytes([overlap]))
            elif address == 0x80062D4C:
                self.assertEqual((a0, a1, a2), (stack + 0xC0, stack + 0xA0, stack + 0xD4))
                write_word(uc, a2, sample)
                if mutations & 1:
                    uc.mem_write(physical(stack + 0xF0), bytes([not overlap]))
                if mutations & 2:
                    write_word(uc, stack + 0xC4, 0xFFFFFFFF)
            elif address == 0x80032C8C:
                self.assertEqual(a0, 0)
                if mutations & 8:
                    write_word(uc, stack + 0xD4, 0x7FFFFFFF)
            elif address == 0x80049158:
                self.assertEqual(a0, 0)
            elif address == 0x80032D7C and mutations & 4:
                write_word(uc, stack + 0xC4, 0)
                write_word(uc, stack + 0xF4, 0xFFFFFFFF)
            for reg in (*args, UC_MIPS_REG_V0):
                uc.reg_write(reg, 0xFFFFFFFF)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, intercept)
        write_word(cpu, 0x800BE0C4, handle)
        write_word(cpu, obj + 0x1C, owner)
        for case, native in zip(cases, results):
            previous, sample, height, iteration, overlap, eligible, mutations = case
            trace = 0
            cpu.reg_write(UC_MIPS_REG_SP, stack)
            cpu.reg_write(UC_MIPS_REG_S0, stack + 0xC0)
            cpu.reg_write(UC_MIPS_REG_S5, previous)
            cpu.reg_write(UC_MIPS_REG_S6, obj)
            cpu.reg_write(UC_MIPS_REG_FP, eligible)
            write_word(cpu, stack + 0xC4, height)
            write_word(cpu, stack + 0xF4, iteration)
            cpu.emu_start(0x80049E78, 0, count=128)
            pc = cpu.reg_read(UC_MIPS_REG_PC)
            self.assertIn(pc, routes, f"no frame boundary reached for {case}")
            original = (routes[pc], cpu.reg_read(UC_MIPS_REG_S5), read_word(cpu, stack + 0xC4),
                        read_word(cpu, stack + 0xF4), trace, cpu.mem_read(physical(stack + 0xF0), 1)[0])
            self.assertEqual(native, original, case)


if __name__ == "__main__":
    unittest.main()
