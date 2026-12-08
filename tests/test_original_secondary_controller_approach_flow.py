import itertools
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
        UC_MIPS_REG_S5, UC_MIPS_REG_S6, UC_MIPS_REG_SP, UC_MIPS_REG_V0,
    )

SOURCES = [
    "src/game/secondary_controller_approach.c",
    "src/game/secondary_controller_approach_check.c",
    "src/game/secondary_controller_approach_settle.c",
    "src/game/secondary_controller_approach_finish.c",
    "src/game/secondary_controller_approach_run.c",
    "tests/test_secondary_controller_approach_flow.c",
]
HANDLES = (0x801E4000, 0x801E4100)
COMPONENT, OBJECT, OWNER = 0x801E4200, 0x801E4300, 0x801E4400
RESULT, CONTEXTS = 0x801E4500, (0x801E4600, 0x801E4700)
ACTOR, INFO, SEQUENCE, ANCHOR = 0x801D5F30, 0x801D4E28, 0x800BE278, 0x8018B978


@unittest.skipUnless(HAS_UNICORN, "optional Unicorn package is not installed")
@unittest.skipUnless(ORIGINAL.is_file(), "verified original L0 executable is not present")
class OriginalSecondaryControllerApproachFlowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        controller_route.OriginalControllerRouteTests.setUpClass()
        cls.load_address = controller_route.OriginalControllerRouteTests.load_address
        cls.payload = controller_route.OriginalControllerRouteTests.payload

    def fresh_cpu(self):
        return controller_route.OriginalControllerRouteTests.fresh_cpu(self)

    def test_setup_to_exit(self):
        cases = [
            (height, delta, decreases, overlap, eligible, 0, gate, 1, 0, saved)
            for (height, delta), decreases, (overlap, eligible), gate, saved in itertools.product(
                ((0xFFFFFFFF, 0), (0, 0xFFFFFFFF), (160, 0), (1, 0x7FFFFFFF)),
                (0, 1, 19, 20, 21), ((0, 1), (1, 0), (2, 256), (255, 257)), (0, 255), (0, 2),
            )
        ]
        cases.extend(
            (160, 0, decreases, 1, 1, selection, 0, frame, mutation, 1)
            for decreases, frame, selection, mutation in itertools.product(
                (0, 1, 20), (1, 29, 30, 31), (0, 0xFFFF),
                (1, 2, 4, 8, 16, 32, 64, 128, 256, 511),
            )
        )
        results = run_native_probe(self, SOURCES, cases, struct.Struct("<10I"), struct.Struct("<537I"))
        cpu = self.fresh_cpu()
        stack = STACK - 0x128
        current = {}
        arg_regs = (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3)

        def byte(address):
            return cpu.mem_read(physical(address), 1)[0]

        def put_byte(address, value):
            cpu.mem_write(physical(address), bytes([value & 255]))

        def selection():
            return struct.unpack("<H", cpu.mem_read(physical(RESULT + 0x14), 2))[0]

        def set_selection(value):
            cpu.mem_write(physical(RESULT + 0x14), struct.pack("<H", value))

        def words(address, count):
            return struct.unpack(f"<{count}I", cpu.mem_read(physical(address), 4 * count))

        def intercept(uc, address, size, data):
            if address == 0x8004A0F4:
                uc.emu_stop()
                return
            callbacks = (
                0x8001007C, 0x80054C7C, 0x8005536C, 0x80054B20, 0x80052BDC,
                0x800222EC, 0x8005C3A4, 0x80062D4C, 0x80032C8C, 0x80051678,
                0x80049158, 0x80032D7C, 0x8001C6BC, 0x8001B558, 0x8001BC28,
                0x8002BAD4, 0x8002DF24, 0x800493F8,
            )
            if address not in callbacks:
                return
            a0, a1, a2, a3 = (uc.reg_read(reg) for reg in arg_regs)
            if address == 0x8001007C:
                index = current["multiplies"]
                self.assertLess(index, 3)
                self.assertEqual((a0, a1, a2), ((1024, 0xFFFFF800, 4096)[index], 672, stack + 0xE0 + index * 4))
                write_word(cpu, a2, (168, 0xFFFFFEB0, 672)[index])
                current["multiplies"] += 1
                call = 1
            elif address == 0x80054C7C:
                self.assertEqual(a1, 0)
                if a0 == ANCHOR:
                    self.assertEqual(a2, stack + 0x40)
                    call = 3
                    if current["anchors"] == 0 and mutations & 1:
                        write_word(cpu, stack + 0xB0, read_word(cpu, stack + 0xB0) ^ 0x80000000)
                    current["anchors"] += 1
                else:
                    self.assertEqual((a0, a2), (COMPONENT, stack + 0xC0))
                    call = 2
            elif address == 0x8005536C:
                self.assertEqual((a0, a1, a2), (COMPONENT, 0, stack + 0xC0))
                call = 4
            elif address == 0x80054B20:
                self.assertEqual((a0, a1, a2), (COMPONENT, 0, stack + 0xC0))
                cpu.mem_write(physical(a2), struct.pack("<3I", 0x7FFFFFFE, height, 0x80000001))
                call = 5
            elif address == 0x80052BDC:
                self.assertEqual(a0, read_word(cpu, 0x800BE0C4))
                self.assertIn(a1, (0, 1))
                call = 17 if a1 else 6
                if not a1 and mutations & 4:
                    write_word(cpu, 0x800BE0C4, HANDLES[1])
                if a1:
                    if mutations & 16 and current["samples"]:
                        write_word(cpu, stack + 0xD4, 1234)
                        current["sample"] = read_word(cpu, stack + 0xD4)
                    if mutations & 128:
                        put_byte(stack + 0xF0, not byte(stack + 0xF0))
            elif address == 0x800222EC:
                self.assertEqual((a0, a1), (ACTOR + 0x24, stack + 0xC0))
                self.assertEqual(read_word(cpu, a0), INFO)
                self.assertEqual(read_word(cpu, ACTOR + 0x18), read_word(cpu, 0x800BE0C4))
                call = 7
            elif address == 0x8005C3A4:
                self.assertEqual((a0, a1, a2, a3), (read_word(cpu, 0x800BE0C4), OWNER, 0, stack + 0xF0))
                put_byte(a3, overlap)
                call = 8
            elif address == 0x80062D4C:
                self.assertEqual((a0, a1, a2), (stack + 0xC0, stack + 0xA0, stack + 0xD4))
                current["samples"] += 1
                write_word(cpu, a2, 1000 - min(current["samples"], decreases))
                call = 9
            elif address == 0x80032C8C:
                self.assertEqual(a0, 0)
                call = 10
            elif address == 0x80051678:
                current["frames"] += 1
                call = 11
            elif address == 0x80049158:
                self.assertEqual(a0, 0)
                call = 12
            elif address == 0x80032D7C:
                call = 13
                if current["frames"] == mutate_frame:
                    if mutations & 2:
                        write_word(cpu, stack + 0xC4, 0xFFFFFFFF)
                    if mutations & 8:
                        put_byte(stack + 0xF0, not byte(stack + 0xF0))
                    if mutations & 256:
                        write_word(cpu, stack + 0xF4, 0xFFFFFFFF)
            elif address == 0x8001C6BC:
                self.assertEqual((a0, a2), (6, 1))
                self.assertIn(a1, (0, 1))
                call = 14 if a1 else 20
            elif address == 0x8001B558:
                self.assertEqual((a0, a1, a2, a3), (26, 4, 0xFFFE, 0xFFFE))
                self.assertEqual(words(stack + 0x10, 4), tuple(stack + x for x in (0xF4, 0xC0, 0xC4, 0xC8)))
                self.assertEqual(read_word(cpu, stack + 0xF4), 0)
                call = 16
                if mutations & 32:
                    write_word(cpu, stack + 0xD0, CONTEXTS[read_word(cpu, stack + 0xD0) == CONTEXTS[0]])
            elif address == 0x8001BC28:
                call = 18
            elif address == 0x8002BAD4:
                self.assertIn(a0, (8, 9, 10, 11))
                call = 32 + a0
                if current["deletions"] == 0 and mutations & 64:
                    set_selection(int(not selection()))
                current["deletions"] += 1
            elif address == 0x8002DF24:
                self.assertIn(a0, (0x800137A0, 0x80013794))
                call = 21 if a0 == 0x800137A0 else 22
            else:
                call = 19
            current["calls"].append(call)
            for reg in (*arg_regs, UC_MIPS_REG_V0):
                uc.reg_write(reg, 0xFFFFFFFF)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, intercept)
        for case, native in zip(cases, results):
            height, delta, decreases, overlap, eligible, selected, gate, mutate_frame, mutations, saved = case
            current.update(calls=[], samples=0, frames=0, multiplies=0, anchors=0, deletions=0, sample=0)
            cpu.mem_write(physical(stack), bytes(0x128))
            cpu.mem_write(physical(stack + 0x40), struct.pack("<4I", 0x7FFFFFFE, height, 0x80000001, 77))
            cpu.mem_write(physical(stack + 0x30), struct.pack("<3I", 1024, 0xFFFFF800, 4096))
            cpu.mem_write(physical(stack + 0xB0), struct.pack("<3I", 2, delta, 0xFFFFFFFD))
            for reg, value in ((UC_MIPS_REG_SP, stack), (UC_MIPS_REG_A2, stack + 0xE0),
                               (UC_MIPS_REG_S4, RESULT), (UC_MIPS_REG_S5, 1000),
                               (UC_MIPS_REG_S6, OBJECT), (UC_MIPS_REG_FP, eligible)):
                cpu.reg_write(reg, value)
            write_word(cpu, 0x800BE0C4, HANDLES[0])
            write_word(cpu, HANDLES[0] + 0x14, COMPONENT)
            write_word(cpu, HANDLES[1] + 0x14, 0)
            write_word(cpu, OBJECT + 0x1C, OWNER)
            write_word(cpu, stack + 0xD0, CONTEXTS[0])
            put_byte(stack + 0xF0, saved)
            set_selection(selected)
            put_byte(SEQUENCE, gate)
            for context in CONTEXTS:
                put_byte(context + 0x13, 0)
            cpu.emu_start(0x80049CB8, 0, count=15000)
            self.assertEqual(cpu.reg_read(UC_MIPS_REG_PC), 0x8004A0F4, case)
            calls = current["calls"]
            self.assertLessEqual(len(calls), 512)
            original = (
                *words(stack + 0x40, 4), *words(stack + 0xC0, 4),
                *words(stack + 0xB0, 3), *words(stack + 0xE0, 3),
                read_word(cpu, stack + 0xF4), byte(stack + 0xF0), byte(SEQUENCE), selection(),
                *(byte(context + 0x13) for context in CONTEXTS),
                int(read_word(cpu, stack + 0xD0) == CONTEXTS[1]),
                int(read_word(cpu, 0x800BE0C4) == HANDLES[1]),
                int(read_word(cpu, ACTOR + 0x18) == HANDLES[1]),
                current["sample"], len(calls), *calls, *([0] * (512 - len(calls))),
            )
            self.assertEqual(native, original, case)


if __name__ == "__main__":
    unittest.main()
