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
        UC_MIPS_REG_PC, UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0,
    )

INPUT = struct.Struct("<64s8I")
OUTPUT = struct.Struct("<56I")
TEXT, TAG = 0x801E4000, 0x801E4100
LOADED, SLOTS, COUNT = 0x80189C71, 0x80189C90, 0x800BE24C
GLYPHS, COLOR = 0x800A1D54, 0x800BE258


@unittest.skipUnless(HAS_UNICORN and ORIGINAL.is_file(), "original executable and Unicorn are required")
class OriginalTextureFontCreateTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        controller_route.OriginalControllerRouteTests.setUpClass()
        cls.load_address = controller_route.OriginalControllerRouteTests.load_address
        cls.payload = controller_route.OriginalControllerRouteTests.payload

    def fresh_cpu(self):
        return controller_route.OriginalControllerRouteTests.fresh_cpu(self)

    def test_creation_against_original(self):
        rng = random.Random(0x486D0)
        cases = []
        samples = (b"", b"A", b" A 9?", b"AB\nCD", b"A@B", b"...", b"\x80\xff", b"Z" * 15)
        for text, x, loaded, failmask, occupied in itertools.product(
            samples, (0, 0xFFFFFFFF, 0xFFFF, 320, 0x80000000), (0, 1, 2), (0, 1, 63), (0, 5, 48, 50)
        ):
            mask = sum(1 << i for i in rng.sample(range(50), occupied))
            cases.append((text.ljust(64, b"\0"), x, rng.getrandbits(32), mask & 0xFFFFFFFF,
                          mask >> 32, occupied, failmask, loaded, rng.randrange(16)))
        for _ in range(1500):
            text = bytes(rng.choice(b"AZ09?!.\n @\x80\xff") for _ in range(rng.randrange(16)))
            occupied = rng.randrange(50)
            mask = sum(1 << i for i in rng.sample(range(50), occupied))
            cases.append((text.ljust(64, b"\0"), rng.choice((0xFFFFFFFF, rng.getrandbits(32))),
                          rng.getrandbits(32), mask & 0xFFFFFFFF, mask >> 32,
                          occupied, rng.randrange(64), rng.randrange(3), rng.randrange(16)))
        for text, count in itertools.product((b"", b"A", b"A?9"), (0x7FFFFFF0, 0x80000000, 0xFFFFFFFE, 0xFFFFFFFF)):
            cases.append((text.ljust(64, b"\0"), 0xFFFFFFFF, 0, 0, 0, count, 0, 1, 0))
        for length, count, centered in itertools.product((49, 50, 51), (0, 1), (0, 0xFFFFFFFF)):
            cases.append(((b"A" * length).ljust(64, b"\0"), centered, 0x7FFF, 0, 0, count, 0, 1, 0))
        native_results = run_native_probe(
            self, ["src/game/func_800486D0.c", "tests/test_texture_font_create.c"], cases, INPUT, OUTPUT,
        )
        cpu = self.fresh_cpu()
        glyphs = b"".join(struct.pack("<iihh", 16 + i % 13, 20 + i % 17, i * 7, i * 3) for i in range(39))
        current = {}

        def write32(addr, value):
            cpu.mem_write(physical(addr), struct.pack("<I", value & 0xFFFFFFFF))

        def read32(addr):
            return struct.unpack("<I", cpu.mem_read(physical(addr), 4))[0]

        def write8(addr, value):
            cpu.mem_write(physical(addr), bytes((value & 0xFF,)))

        def read8(addr):
            return cpu.mem_read(physical(addr), 1)[0]

        def update_hash(value):
            current["hash"] = ((current["hash"] ^ (value & 0xFFFFFFFF)) * 16777619) & 0xFFFFFFFF

        def intercept(uc, address, size, data):
            a0, a1, a2, a3 = (uc.reg_read(reg) & 0xFFFFFFFF
                              for reg in (UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3))
            result = 0
            if address == 0x80082E9C:
                self.assertEqual(a0, TEXT)
                if current["mutations"] & 8:
                    write8(COLOR, read8(COLOR) ^ 0x7F)
                result = len(current["text"])
            elif address == 0x800556D0:
                self.assertEqual((a0, a2), (0, 0x80013724))
                self.assertIn(a1, (0x80013730, 0x8001370C, 0x8001376C, 0x80013778))
                current["diagnostics"] += 1
                update_hash(100)
                update_hash(a3)
            elif address == 0x80055680:
                self.assertEqual(a0, 0x800BE25C)
                update_hash(101)
            elif address in (0x80055D54, 0x80055D94, 0x80055D34, 0x80055E38, 0x80055DF4, 0x80055EA8):
                codes = {0x80055D54: 1, 0x80055D94: 2, 0x80055D34: 3,
                         0x80055E38: 4, 0x80055DF4: 5, 0x80055EA8: 6}
                code = codes[address]
                offset = a0 - SLOTS - 4
                self.assertGreaterEqual(offset, 0)
                self.assertLess(offset, 50 * 44)
                self.assertEqual(offset % 44, 0)
                update_hash(code)
                update_hash(offset // 44)
                if code == 6:
                    color = uc.mem_read(physical(a1), 3)
                    update_hash(color[0] | (color[1] << 8) | (color[2] << 16))
                    update_hash(0)
                else:
                    update_hash(a1)
                    update_hash(a2 if code <= 3 else 0)
                if code == 1:
                    current["draws"] += 1
                    if current["mutations"] & 1:
                        write32(COUNT, read32(COUNT) ^ 0x80000000)
                    if current["mutations"] & 4:
                        write32(GLYPHS, read32(GLYPHS) ^ 0x4004)
                if code == 2 and current["mutations"] & 2:
                    write8(SLOTS + (offset // 44) * 44, 255)
                result = int(bool(current["failmask"] & (1 << (code - 1))))
            else:
                return
            uc.reg_write(UC_MIPS_REG_V0, result)
            uc.reg_write(UC_MIPS_REG_PC, uc.reg_read(UC_MIPS_REG_RA))

        cpu.hook_add(UC_HOOK_CODE, intercept)
        for index, (entry, native) in enumerate(zip(cases, native_results)):
            text, x, y, mask0, mask1, count, failmask, loaded, mutations = entry
            current.update(text=text.split(b"\0", 1)[0], hash=2166136261, diagnostics=0,
                           draws=0, failmask=failmask, mutations=mutations)
            cpu.mem_write(physical(TEXT), text)
            cpu.mem_write(physical(GLYPHS), glyphs)
            cpu.mem_write(physical(COLOR), bytes((128, 128, 128, 0)))
            cpu.mem_write(physical(SLOTS), bytes(50 * 44))
            for slot in range(50):
                bit = ((mask0 >> slot) & 1) if slot < 32 else ((mask1 >> (slot - 32)) & 1)
                write8(SLOTS + slot * 44, 0 if bit else 255)
            write8(LOADED, loaded)
            write32(COUNT, count)
            write8(TAG, 42)
            cpu.reg_write(UC_MIPS_REG_SP, STACK)
            cpu.reg_write(UC_MIPS_REG_RA, RETURN)
            for reg, value in ((UC_MIPS_REG_A0, TEXT), (UC_MIPS_REG_A1, x),
                               (UC_MIPS_REG_A2, y), (UC_MIPS_REG_A3, TAG)):
                cpu.reg_write(reg, value)
            cpu.emu_start(0x800486D0, RETURN, count=10000)
            self.assertEqual(cpu.reg_read(UC_MIPS_REG_PC), RETURN, f"case {index} did not return")
            original = (cpu.reg_read(UC_MIPS_REG_V0) & 0xFFFFFFFF, read8(TAG), read32(COUNT),
                        current["diagnostics"], *(read8(SLOTS + slot * 44) for slot in range(50)),
                        current["hash"], current["draws"])
            self.assertEqual(native, original, f"case {index}: {entry}")


if __name__ == "__main__":
    unittest.main()
