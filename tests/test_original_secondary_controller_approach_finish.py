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
        UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3,
        UC_MIPS_REG_FP, UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_S4,
        UC_MIPS_REG_SP, UC_MIPS_REG_V0,
    )

INPUT = struct.Struct("<14I")
OUTPUT = struct.Struct("<23I")
HANDLE = 0x801E4000
RESULT = 0x801E4100
CONTEXTS = (0x801E4200, 0x801E4300)
EXTRA_HANDLE = 0x800BE0C4
FLAGS = (0x800BE261, 0x800BE263)


@unittest.skipUnless(HAS_UNICORN, "optional Unicorn package is not installed")
@unittest.skipUnless(ORIGINAL.is_file(), "verified original L0 executable is not present")
class OriginalSecondaryControllerApproachFinishTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        controller_route.OriginalControllerRouteTests.setUpClass()
        cls.load_address = controller_route.OriginalControllerRouteTests.load_address
        cls.payload = controller_route.OriginalControllerRouteTests.payload

    def fresh_cpu(self):
        return controller_route.OriginalControllerRouteTests.fresh_cpu(self)

    def test_finish_against_original(self):
        self.compare_finish(low_event=False)

    def test_low_event_and_finish_against_original(self):
        self.compare_finish(low_event=True)

    def compare_finish(self, *, low_event):
        rng = random.Random(0x49FF8)
        cases = [
            (overlap, eligible, selection, *(rng.getrandbits(32) for _ in range(9)), mutations, int(low_event))
            for overlap, eligible, selection, mutations in itertools.product(
                (0, 1, 2, 255),
                (0, 1, 255, 256, 257, 0xFFFFFFFF),
                (0, 1, 0x7FFF, 0x8000, 0xFFFF),
                (0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 32 | 64, 2047, 2048, 4095),
            )
        ]
        native_results = run_native_probe(
            self,
            ["src/game/secondary_controller_approach_finish.c", "tests/test_secondary_controller_approach_finish.c"],
            cases, INPUT, OUTPUT,
        )
        cpu = self.fresh_cpu()
        stack = STACK - 0x128
        calls = []
        deletions = 0
        mutations = 0
        args = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)

        def read_byte(address):
            return cpu.mem_read(physical(address), 1)[0]

        def write_byte(address, value):
            cpu.mem_write(physical(address), bytes([value & 255]))

        def read_selection():
            return struct.unpack("<H", cpu.mem_read(physical(RESULT + 0x14), 2))[0]

        def write_selection(value):
            cpu.mem_write(physical(RESULT + 0x14), struct.pack("<H", value & 0xFFFF))

        def swap_context():
            current = read_word(cpu, stack + 0xD0)
            write_word(cpu, stack + 0xD0, CONTEXTS[current == CONTEXTS[0]])

        def intercept(uc, address, size, data):
            nonlocal deletions
            if address == 0x8004A0F4:
                uc.emu_stop()
                return
            if address not in (0x80052BDC, 0x8001BC28, 0x8001B558, 0x8001C6BC,
                               0x8002BAD4, 0x8002DF24, 0x800493F8):
                return
            a0, a1, a2, a3 = (uc.reg_read(reg) & 0xFFFFFFFF for reg in args)
            if address == 0x80052BDC:
                self.assertEqual((a0, a1), (HANDLE, 1))
                calls.append(1)
                if mutations & 1:
                    write_byte(stack + 0xF0, read_byte(stack + 0xF0) == 0)
            elif address == 0x8001BC28:
                calls.append(2)
                if mutations & 2:
                    write_byte(stack + 0xF0, read_byte(stack + 0xF0) ^ 0x80)
                if mutations & 512:
                    write_word(uc, EXTRA_HANDLE, HANDLE + 1)
            elif address == 0x8001B558:
                self.assertEqual((a0, a1, a2, a3), (26, 4, 0xFFFE, 0xFFFE))
                self.assertEqual(
                    tuple(read_word(uc, stack + offset) for offset in (0x10, 0x14, 0x18, 0x1C)),
                    tuple(stack + offset for offset in (0xF4, 0xC0, 0xC4, 0xC8)),
                )
                self.assertEqual(read_word(uc, stack + 0xF4), 0)
                calls.append(3)
                if mutations & 4:
                    swap_context()
                if mutations & 2048:
                    write_byte(stack + 0xF0, read_byte(stack + 0xF0) == 0)
                if mutations & 256:
                    write_word(uc, stack + 0xF4, 0xAABBCCDD)
                    write_word(uc, stack + 0xC4, read_word(uc, stack + 0xC4) ^ 0x80000000)
            elif address == 0x8001C6BC:
                self.assertEqual((a0, a1, a2), (6, 0, 1))
                calls.append(4)
                if mutations & 8:
                    swap_context()
                if mutations & 16:
                    write_selection(read_selection() == 0)
                if mutations & 1024:
                    write_byte(stack + 0xF0, 0)
            elif address == 0x8002BAD4:
                self.assertIn(a0, (8, 9, 10, 11))
                calls.append(16 + a0)
                self.assertLess(deletions, 2)
                if mutations & (32 << deletions):
                    write_selection(read_selection() == 0)
                deletions += 1
            elif address == 0x8002DF24:
                self.assertIn(a0, (0x800137A0, 0x80013794))
                calls.append(33 if a0 == 0x80013794 else 32)
                if mutations & 128:
                    for flag in FLAGS:
                        write_byte(flag, 255)
            else:
                calls.append(5)
                write_byte(FLAGS[0], 0x12)
                write_byte(FLAGS[1], 0x34)
            for reg in (*args, UC_MIPS_REG_V0):
                uc.reg_write(reg, 0xFFFFFFFF)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, intercept)
        for case, native in zip(cases, native_results):
            overlap, eligible, selection, flag0, flag1, toggle0, toggle1, iteration, *tail = case
            position, mutations = tail[:4], tail[4]
            calls.clear()
            deletions = 0
            cpu.mem_write(physical(stack), bytes(0x128))
            cpu.reg_write(UC_MIPS_REG_SP, stack)
            cpu.reg_write(UC_MIPS_REG_S4, RESULT)
            cpu.reg_write(UC_MIPS_REG_FP, eligible)
            cpu.reg_write(UC_MIPS_REG_A0, 26)
            write_word(cpu, EXTRA_HANDLE, HANDLE)
            write_word(cpu, stack + 0xD0, CONTEXTS[0])
            write_word(cpu, stack + 0xF4, iteration)
            write_byte(stack + 0xF0, overlap)
            write_selection(selection)
            for address, value in zip(FLAGS, (flag0, flag1)):
                write_byte(address, value)
            for address, value in zip(CONTEXTS, (toggle0, toggle1)):
                write_byte(address + 0x13, value)
            cpu.mem_write(physical(stack + 0xC0), struct.pack("<4I", *position))
            cpu.emu_start(0x80049A70 if low_event else 0x80049FF8, 0, count=200)
            self.assertEqual(cpu.reg_read(UC_MIPS_REG_PC), 0x8004A0F4, case)
            original = (
                read_byte(stack + 0xF0), read_selection(),
                *(read_byte(address) for address in FLAGS),
                *(read_byte(address + 0x13) for address in CONTEXTS),
                read_word(cpu, stack + 0xF4),
                *struct.unpack("<4I", cpu.mem_read(physical(stack + 0xC0), 16)),
                int(read_word(cpu, stack + 0xD0) == CONTEXTS[1]),
                int(read_word(cpu, EXTRA_HANDLE) == HANDLE + 1),
                len(calls), *calls, *([0] * (9 - len(calls))),
            )
            self.assertEqual(native, original, case)


if __name__ == "__main__":
    unittest.main()
