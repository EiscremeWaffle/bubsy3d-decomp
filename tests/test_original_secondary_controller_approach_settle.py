import itertools
import struct
import unittest

from heading_native_probe import run_native_probe
import test_original_controller_route as controller_route
from test_original_controller_route import HAS_UNICORN, ORIGINAL, STACK, physical, read_word, write_word

if HAS_UNICORN:
    from unicorn import UC_HOOK_CODE
    from unicorn.mips_const import (
        UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_FP,
        UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_S0, UC_MIPS_REG_S2,
        UC_MIPS_REG_SP, UC_MIPS_REG_V0,
    )

SEQUENCE = 0x800BE278
ANCHOR = 0x8018B978
COMPONENT = 0x801E4200


@unittest.skipUnless(HAS_UNICORN, "optional Unicorn package is not installed")
@unittest.skipUnless(ORIGINAL.is_file(), "verified original L0 executable is not present")
class OriginalSecondaryControllerApproachSettleTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        controller_route.OriginalControllerRouteTests.setUpClass()
        cls.load_address = controller_route.OriginalControllerRouteTests.load_address
        cls.payload = controller_route.OriginalControllerRouteTests.payload

    def fresh_cpu(self):
        return controller_route.OriginalControllerRouteTests.fresh_cpu(self)

    def test_settle_loop(self):
        self.compare_loop(real_step=False)

    def test_settle_loop_with_real_step(self):
        self.compare_loop(real_step=True)

    def compare_loop(self, *, real_step):
        cases = [
            (0, 0xFFFFFFFF, overlap, eligible, frame, stage, mutations, 0)
            for (overlap, eligible), frame, stage, mutations in itertools.product(
                ((0, 1), (1, 0), (2, 1), (1, 256), (1, 257)),
                (1, 29, 30, 31), range(5), (1, 2, 4, 8, 16, 31),
            )
        ]
        cases.extend((height, 123, overlap, 1, 0, 0, 0, gate)
                     for height, overlap, gate in itertools.product((0xFFFFFFFF, 0, 1), (0, 1), (0, 255)))
        sources = ["src/game/secondary_controller_approach_settle.c", "tests/test_secondary_controller_approach_settle.c"]
        flags = []
        if real_step:
            sources.append("src/game/secondary_controller_approach.c")
            flags.append("-DSECONDARY_SETTLE_REAL_STEP")
        results = run_native_probe(self, sources, cases, struct.Struct("<8I"), struct.Struct("<18I"), compiler_flags=flags)
        cpu = self.fresh_cpu()
        stack = STACK - 0x128
        current = {}

        def byte(address):
            return cpu.mem_read(physical(address), 1)[0]

        def put_byte(address, value):
            cpu.mem_write(physical(address), bytes([value & 255]))

        def record(call):
            current["trace"] = (current["trace"] * 17 + call) & 0xFFFFFFFF

        def mutate(stage):
            frame = current["frames"] + (stage < 2)
            if frame != current["stop"] or stage != current["stage"]:
                return
            mask = current["mutations"]
            if mask & 1:
                write_word(cpu, stack + 0xC4, 0xFFFFFFFF)
            if mask & 2:
                put_byte(stack + 0xF0, byte(stack + 0xF0) == 0)
            if mask & 4:
                write_word(cpu, stack + 0xF4, (read_word(cpu, stack + 0xF4) + 1) & 0xFFFFFFFF)
            if mask & 8:
                write_word(cpu, stack + 0xB0, read_word(cpu, stack + 0xB0) ^ 0x80000000)
            if mask & 16:
                put_byte(SEQUENCE, 0)

        def intercept(uc, address, size, data):
            if address in (0x80049A70, 0x80049FF8):
                uc.emu_stop()
                return
            if address == 0x80049F08 and not real_step:
                record(1)
                current["moves"] += 1
                mutate(0)
                uc.reg_write(UC_MIPS_REG_PC, 0x80049FB0)
                return
            if address not in (0x8001C6BC, 0x80054C7C, 0x80032C8C, 0x80051678, 0x80049158, 0x80032D7C):
                return
            a0, a1, a2 = (uc.reg_read(reg) for reg in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2))
            if address == 0x8001C6BC:
                self.assertTrue(real_step)
                self.assertEqual((a0, a1, a2), (6, 1, 1))
                record(8)
            elif address == 0x80054C7C:
                self.assertTrue(real_step)
                self.assertEqual(a1, 0)
                if a0 == ANCHOR:
                    self.assertEqual(a2, stack + 0x40)
                    record(6)
                else:
                    self.assertEqual((a0, a2), (COMPONENT, stack + 0xC0))
                    record(7)
                    current["moves"] += 1
                    mutate(0)
            elif address == 0x80032C8C:
                self.assertEqual(a0, 0)
                record(2)
                self.assertEqual(uc.reg_read(UC_MIPS_REG_S0), current["frames"])
                mutate(1)
            elif address == 0x80051678:
                current["frames"] += 1
                self.assertEqual(uc.reg_read(UC_MIPS_REG_S0), current["frames"])
                record(3)
                mutate(2)
            elif address == 0x80049158:
                self.assertEqual(a0, 0)
                record(4)
                mutate(3)
            else:
                record(5)
                mutate(4)
            for reg in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_V0):
                uc.reg_write(reg, 0xFFFFFFFF)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, intercept)
        for case, native in zip(cases, results):
            height, iteration, overlap, eligible, frame, stage, mutations, gate = case
            current.update(trace=0, frames=0, moves=0, stop=frame, stage=stage, mutations=mutations)
            cpu.mem_write(physical(stack), bytes(0x128))
            cpu.reg_write(UC_MIPS_REG_SP, stack)
            cpu.reg_write(UC_MIPS_REG_FP, eligible)
            cpu.reg_write(UC_MIPS_REG_S2, COMPONENT)
            cpu.reg_write(UC_MIPS_REG_S0, 0xFFFFFFFF)
            cpu.mem_write(physical(stack + 0x40), struct.pack("<4I", 0, 0, 0, 77))
            cpu.mem_write(physical(stack + 0xC0), struct.pack("<4I", 0, height, 0, 88))
            cpu.mem_write(physical(stack + 0xB0), struct.pack("<3I", 2, 0, 3))
            write_word(cpu, stack + 0xF4, iteration)
            put_byte(stack + 0xF0, overlap)
            put_byte(SEQUENCE, gate)
            cpu.emu_start(0x80049EDC, 0, count=10000)
            pc = cpu.reg_read(UC_MIPS_REG_PC)
            self.assertIn(pc, (0x80049A70, 0x80049FF8), case)
            self.assertEqual(cpu.reg_read(UC_MIPS_REG_S0), current["frames"])
            original = (
                1 if pc == 0x80049FF8 else 2, read_word(cpu, stack + 0xF4), byte(stack + 0xF0), byte(SEQUENCE),
                current["frames"], current["moves"], current["trace"],
                *struct.unpack("<4I", cpu.mem_read(physical(stack + 0x40), 16)),
                *struct.unpack("<4I", cpu.mem_read(physical(stack + 0xC0), 16)),
                *struct.unpack("<3I", cpu.mem_read(physical(stack + 0xB0), 12)),
            )
            self.assertEqual(native, original, case)


if __name__ == "__main__":
    unittest.main()
