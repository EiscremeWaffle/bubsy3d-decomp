import copy
import hashlib
import io
from pathlib import Path
import subprocess
import sys
import struct
import tarfile
import tempfile
import time
import unittest
from unittest.mock import Mock, patch

from tools.command import CommandDeadline, run_command
from tools.fetch_tools import download_checked, extract_tar_checked, fetch_matching_tools
from tools.gcc_match import aspsx_version, compiled_data_bytes, data_layout, helper_definitions, local_small_data_labels, matching_linker_script, normalize_delay_slots, normalize_double_immediates, small_data_declarations, small_data_layout
from tools.progress import BASE_MATCHES_PATH, SCOPE_PATH, SNAPSHOT_PATH, compiled_symbol_bytes, expand_base_matches, extract_startup, load_json, matching_source_declarations, stage_report, unit_symbols, validate_report
from tools.verify_original import HEADER_SIZE, ROOT


class ProgressTests(unittest.TestCase):
    def test_aspsx_version_defaults_and_accepts_supported_override(self):
        self.assertEqual(aspsx_version({}), "2.30")
        self.assertEqual(aspsx_version({"aspsx_version": "2.21"}), "2.21")
        self.assertEqual(aspsx_version({"aspsx_version": "2.50"}), "2.50")
        for invalid in ("2.20", None, ["2.21"]):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(
                ValueError, "Unsupported ASPSX version"
            ):
                aspsx_version({"aspsx_version": invalid})

    def test_build_command_deadline_terminates_slow_process(self):
        started = time.monotonic()
        with CommandDeadline(1):
            with self.assertRaises(subprocess.TimeoutExpired):
                run_command(
                    [sys.executable, "-c", "import time; time.sleep(30)"],
                    capture_output=True,
                    text=True,
                    timeout=60,
                )
        self.assertLess(time.monotonic() - started, 10)

    def test_build_command_deadline_is_capped_at_45_minutes(self):
        with CommandDeadline(2700):
            pass
        for seconds in (0, 2701):
            with self.subTest(seconds=seconds), self.assertRaisesRegex(ValueError, "2700 seconds"):
                CommandDeadline(seconds)

    def test_delay_slot_normalization_uses_compiler_reorder_modes(self):
        source = ".set reorder\nbne $2,$0,label\nsb $0,0($5)\n.set noreorder\njal func_8001A670\nmove $4,$16\n"
        converted = ".set noreorder\nbne $2,$0,label\nnop # DEBUG: branch/jump\nsb $0,0($5)\njal func_8001A670\nnop # DEBUG: branch/jump\nmove $4,$16\n"
        expected = converted.replace("jal func_8001A670\nnop # DEBUG: branch/jump\n", "jal func_8001A670\n")
        self.assertEqual(normalize_delay_slots(converted, source), expected)
        with self.assertRaisesRegex(ValueError, "branches differ"):
            normalize_delay_slots(".set noreorder\n", source)

    def test_double_immediate_zero_halves_use_aspsx_230_encoding(self):
        source = "\tli.d\t$6,1.00000000000000000000e+00\n\tli.d\t$6,4.09600000000000000000e+03\n\tli.d\t$4,2.00000000000000011102e-01\n"
        converted = "\tli\t$2,0x0\nli\t$6,0x0\nlui\t$7,0x3FF0\nli\t$6,0x0\nlui\t$7,0x40B0\n"
        expected = "\tli\t$2,0x0\n\tori\t$6,$zero,0\nlui\t$7,0x3FF0\n\tori\t$6,$zero,0\nlui\t$7,0x40B0\n"
        self.assertEqual(normalize_double_immediates(converted, source), expected)
        self.assertEqual(normalize_double_immediates(converted, ""), converted)
        with self.assertRaisesRegex(ValueError, "double-immediate zero halves"):
            normalize_double_immediates(converted.replace("lui\t$7,0x40B0", "lui\t$7,0x40B1"), source)
        with self.assertRaisesRegex(ValueError, "double-immediate zero halves"):
            normalize_double_immediates(converted + "li\t$6,0x0\nlui\t$7,0x3FF0\n", source)

    def test_double_immediate_preserves_nonzero_high_word_low_half(self):
        source = "\tli.d\t$8,1.00000095367431640625e+00\n"
        converted = "li\t$8,0x0\nlui\t$9,0x3FF0\nori\t$9,0x1\n"
        expected = "\tori\t$8,$zero,0\nlui\t$9,0x3FF0\nori\t$9,0x1\n"
        self.assertEqual(normalize_double_immediates(converted, source), expected)

    def test_small_data_layout_validates_gp_window(self):
        globals = {"near": "0x800BE548", "far": "0x80186450"}
        self.assertIsNone(small_data_layout({"globals": globals}))
        spec = {"globals": globals, "small_data": {"gp": "0x800BDD5C", "symbols": ["near"]}}
        self.assertEqual(small_data_layout(spec), (0x800BDD5C, ["near"]))
        self.assertEqual(small_data_declarations(["near"]), ["\t.sdata", "\t.size\tnear,1"])
        with self.assertRaisesRegex(ValueError, "outside the gp window"):
            small_data_layout({"globals": globals, "small_data": {"gp": "0x800BDD5C", "symbols": ["far"]}})
        for invalid in (
            [],
            False,
            {"gp": "0x800BDD5C", "symbols": ["missing"]},
            {"gp": "0x800BDD5C", "symbols": ["near", "near"]},
            {"gp": "0x800BDD5C", "symbols": []},
            {"gp": "0x800BDD5C", "symbols": [{}]},
            {"gp": "0x800BDD5C", "symbols": [["near"]]},
            {"gp": "0x800BDD5C", "symbols": ["near"], "extra": 1},
        ):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "Invalid small-data"):
                small_data_layout({"globals": globals, "small_data": invalid})

    def test_local_small_data_labels_only_collects_sdata_literals(self):
        assembly = "\n".join([
            "\t.rdata", "\t.align\t2", "$LC0:", "\t.ascii\t\"QUIT LEVEL?\\000\"",
            "\t.sdata", "\t.align\t2", "$LC1:", "\t.ascii\t\"YES\\000\"",
            "\t.section\t.rodata", "$LC2:", "\t.ascii\t\"GAME OVER!\\000\"",
            "\t.sdata", "$LC3:", "\t.ascii\t\"BUBQUIT\\000\"",
            "\t.text", "$L4:", "\tlw\t$2,$LC3",
        ])
        self.assertEqual(local_small_data_labels(assembly), ["$LC1", "$LC3"])

    def test_rodata_layout_and_linker_order(self):
        source = {"rodata": {"start": "0x800139A8", "size": 132}}
        self.assertIsNone(data_layout({}, "rodata"))
        self.assertEqual(data_layout(source, "rodata"), (0x800139A8, 132))
        default = "SECTIONS { .text 0x8004B35C : SUBALIGN(4) { *(.text) } }\n"
        self.assertEqual(matching_linker_script(0x8004B35C, {}), default)
        script = matching_linker_script(0x8004B35C, source)
        self.assertLess(script.index(".rodata"), script.index(".text"))
        self.assertIn(".MIPS.abiflags : { *(.MIPS.abiflags) } .reginfo : { *(.reginfo) }", script)
        self.assertLess(script.index(".text"), script.index(".MIPS.abiflags"))
        script = matching_linker_script(0x80010000, source)
        self.assertLess(script.index(".text"), script.index(".rodata"))
        for invalid in (
            False, [], {}, {"start": "0x800139A8"}, {"start": 0x800139A8, "size": 132},
            {"start": "0x000139A8", "size": 132}, {"start": "0x800139A9", "size": 132},
            {"start": "0xFFFFFFFC", "size": 8}, {"start": "0x800139A8", "size": 0},
            {"start": "0x800139A8", "size": True}, {"start": "0x800139A8", "size": "132"},
            {"start": "0x800139A8", "size": 132, "extra": 1},
        ):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "read-only data"):
                data_layout({"rodata": invalid}, "rodata")

    def test_small_initialized_data_is_placed_at_its_original_address(self):
        source = {"sdata": {"start": "0x800BE028", "size": 5}}
        self.assertEqual(data_layout(source, "sdata"), (0x800BE028, 5))
        script = matching_linker_script(0x800308B0, {**source, "rodata": {"start": "0x800127F0", "size": 120}})
        self.assertIn(".sdata 0x800BE028 : SUBALIGN(4) { *(.sdata) }", script)
        self.assertLess(script.index(".rodata"), script.index(".text"))
        self.assertLess(script.index(".text"), script.index(".sdata"))
        self.assertLess(script.index(".sdata"), script.index(".MIPS.abiflags"))
        self.assertIn(".MIPS.abiflags", matching_linker_script(0x800308B0, source))
        with self.assertRaisesRegex(ValueError, "small initialized data"):
            data_layout({"sdata": {"start": "0x800BE029", "size": 5}}, "sdata")

    def test_compiled_rodata_requires_mapped_bounds(self):
        source = {"rodata": {"start": "0x800139A8", "size": 4}}
        elf = Mock()
        section = Mock()
        section.__getitem__ = Mock(side_effect={"sh_addr": 0x800139A8, "sh_size": 4}.__getitem__)
        section.data.return_value = b"DATA"
        elf.get_section_by_name.return_value = section
        self.assertEqual(compiled_data_bytes(elf, {}, "rodata"), b"")
        self.assertEqual(compiled_data_bytes(elf, source, "rodata"), b"DATA")
        elf.get_section_by_name.assert_called_with(".rodata")
        self.assertEqual(compiled_data_bytes(elf, {"sdata": source["rodata"]}, "sdata"), b"DATA")
        elf.get_section_by_name.assert_called_with(".sdata")
        elf.get_section_by_name.return_value = None
        with self.assertRaisesRegex(ValueError, "mapped bounds"):
            compiled_data_bytes(elf, source, "rodata")
        elf.get_section_by_name.return_value = section
        for address, size in ((0x800139A4, 4), (0x800139A8, 8)):
            section.__getitem__.side_effect = {"sh_addr": address, "sh_size": size}.__getitem__
            with self.subTest(address=address, size=size), self.assertRaisesRegex(ValueError, "mapped bounds"):
                compiled_data_bytes(elf, source, "rodata")

    def test_small_data_layout_accepts_signed_16_bit_boundaries(self):
        gp = 0x800BDD5C
        for offset in (-0x8001, -0x8000, 0x7FFF, 0x8000):
            spec = {
                "globals": {"value": f"0x{gp + offset:08X}"},
                "small_data": {"gp": f"0x{gp:08X}", "symbols": ["value"]},
            }
            with self.subTest(offset=offset):
                if -0x8000 <= offset <= 0x7FFF:
                    self.assertEqual(small_data_layout(spec), (gp, ["value"]))
                else:
                    with self.assertRaisesRegex(ValueError, "outside the gp window"):
                        small_data_layout(spec)

    def test_delay_slot_normalization_preserves_expanded_divisions(self):
        call = "jal func_8001A670\nmove $4,$16\n"
        converted_call = call.replace("\nmove", "\nnop # DEBUG: branch/jump\nmove")
        return_sequence = "j $31\nnop # DEBUG: branch/jump\n.end helper\n"
        for instruction in ("div", "divu"):
            expansion = (
                f"# EXPAND_{instruction.upper()} START\n"
                ".set noat\n"
                f"{instruction} $zero,$2,$16\n"
                "bnez $16,.L_nonzero\nnop\nbreak 0x7\n.L_nonzero:\n"
            )
            if instruction == "div":
                expansion += (
                    "addiu $at,$zero,-1\n"
                    "bne $16,$at,.L_positive\nlui $at,0x8000\n"
                    "bne $2,$at,.L_positive\nnop\nbreak 0x6\n.L_positive:\n"
                )
            expansion += f"mflo $5\n.set at\n# EXPAND_{instruction.upper()} END\n"
            source = f".set noreorder\n{call}{instruction} $5,$2,$16\n{call}j $31\n.end helper\n"
            converted = f".set noreorder\n{converted_call}{expansion}{converted_call}{return_sequence}"
            expected = f".set noreorder\n{call}{expansion}{call}{return_sequence}"
            with self.subTest(instruction=instruction):
                self.assertEqual(normalize_delay_slots(converted, source), expected)

    def test_matching_tools_reject_unknown_compiler(self):
        with self.assertRaisesRegex(ValueError, "Unsupported matching compiler"):
            fetch_matching_tools("unregistered-compiler")

    def test_delay_slot_normalization_preserves_required_return_nop(self):
        required = ".set noreorder\nj $31\nnop # DEBUG: branch/jump\n.end helper\n"
        self.assertEqual(normalize_delay_slots(required), required)
        duplicate = ".set noreorder\njal func_8001A670\nnop # DEBUG: branch/jump\nmove $4,$16\n"
        self.assertEqual(normalize_delay_slots(duplicate), duplicate.replace("nop # DEBUG: branch/jump\n", ""))
        reordered = ".set noreorder\n.set reorder\nj $31\nnop # DEBUG: branch/jump\n.end helper\n"
        self.assertEqual(normalize_delay_slots(reordered), reordered.replace("nop # DEBUG: branch/jump\n", ""))

    def test_matching_source_requires_compiled_byte_equality(self):
        symbol = {"name": "handler", "start": "0x80010000", "end": "0x80010004", "size": 4}
        spec = {"symbols": [symbol], "matching_sources": [{"symbols": ["handler"]}]}
        mapped = [{"symbol": "handler", "start": symbol["start"], "end": symbol["end"]}]
        reference = bytes(HEADER_SIZE) + b"CODE"
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with patch("tools.gcc_match.build_gcc_symbol", return_value=b"CODE"):
                declarations = matching_source_declarations(spec, reference, 0x80010000, mapped, root)
            self.assertEqual(len(declarations), 1)
            self.assertEqual((root / "matching/handler/handler.bin").read_bytes(), b"CODE")
            mapped[0]["symbol"] = "readable_handler_name"
            with patch("tools.gcc_match.build_gcc_symbol", return_value=b"CODE"):
                declarations = matching_source_declarations(spec, reference, 0x80010000, mapped, root)
            self.assertIn("readable_handler_name", declarations[0])
            with patch("tools.gcc_match.build_gcc_symbol", return_value=b"FAIL"):
                with self.assertRaisesRegex(ValueError, "does not byte-match"):
                    matching_source_declarations(spec, reference, 0x80010000, mapped, root)
            self.assertEqual((root / "matching/handler/handler.bin").read_bytes(), b"CODE")
            spec["symbols"] = []
            with self.assertRaisesRegex(ValueError, "exact allowlist"):
                matching_source_declarations(spec, reference, 0x80010000, mapped, root)

    def test_matching_linker_requires_explicit_helper_addresses(self):
        self.assertEqual(helper_definitions(["func_8001A670", "func_8001A670"]),
                         ["--defsym=func_8001A670=0x8001A670"])
        for name in ("unknown_global", "func_8001A67X"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "Unmapped"):
                helper_definitions([name])
        self.assertEqual(helper_definitions(["g_value"], {"g_value": "0x801D8A0C"}),
                         ["--defsym=g_value=0x801D8A0C"])
        with self.assertRaisesRegex(ValueError, "Invalid mapped global"):
            helper_definitions(["g_value"], {"g_value": "0x100"})

    def test_matching_source_requires_original_rodata_equality(self):
        symbol = {"name": "handler", "start": "0x80010000", "end": "0x80010004", "size": 4}
        mapped = [{"symbol": "handler", "start": symbol["start"], "end": symbol["end"]}]
        reference = bytes(HEADER_SIZE) + b"CODEDATA"
        for key, description in (("rodata", "read-only data"), ("sdata", "small initialized data")):
            source = {"symbols": ["handler"], key: {"start": "0x80010004", "size": 4}}
            spec = {"symbols": [symbol], "matching_sources": [source]}
            with self.subTest(section=key), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                output = root / "matching" / "handler"
                output.mkdir(parents=True)
                (output / "handler.elf").write_bytes(b"mocked ELF")
                with (
                    patch("tools.gcc_match.build_gcc_symbol", return_value=b"CODE"),
                    patch("elftools.elf.elffile.ELFFile"),
                    patch("tools.gcc_match.compiled_data_bytes", return_value=b"DATA"),
                ):
                    self.assertEqual(len(matching_source_declarations(spec, reference, 0x80010000, mapped, root)), 1)
                    for invalid in (bytes(HEADER_SIZE) + b"CODEFAIL", bytes(HEADER_SIZE) + b"CODEDA"):
                        with self.subTest(reference=invalid[-8:]), self.assertRaisesRegex(ValueError, f"{description} does not byte-match"):
                            matching_source_declarations(spec, invalid, 0x80010000, mapped, root)
                    source[key]["start"] = "0x8000FFFC"
                    with self.assertRaisesRegex(ValueError, f"{description} does not byte-match"):
                        matching_source_declarations(spec, reference, 0x80010000, mapped, root)

    def test_shared_match_specs_expand_into_each_unit(self):
        configuration = {
            "units": {
                "l0/functions": {
                    "source": "base.c",
                    "symbols": [{"name": "existing"}],
                }
            },
            "shared_matches": [{
                "units": ["l0/functions", "l1/functions"],
                "unit_overrides": {
                    "l2/functions": {
                        "symbols": [{"name": "variant", "start": "0x80020000", "end": "0x80020004", "size": 4}],
                        "matching_sources": [{"symbols": ["variant"]}],
                    }
                },
                "source": "shared.c",
                "flags": ["-O2"],
                "symbols": [{"name": "shared"}],
                "matching_sources": [{"symbols": ["shared"]}],
                "function_profile": {
                    "source": "matrix.c",
                    "compiler": "gcc-2.6.3-psx",
                    "flags": ["-O2"],
                    "headers": [],
                    "symbol_macro": "MATRIX_FUNCTION",
                },
                "function_variants": [
                    {"unit": "l0/functions", "name": "func_l0", "start": "0x80010000", "end": "0x80010004"},
                    {"unit": "l1/functions", "name": "func_l1", "start": "0x80020000", "end": "0x80020008"},
                ],
            }],
        }
        expanded = expand_base_matches(configuration)
        self.assertEqual([item["name"] for item in expanded["l0/functions"]["symbols"]], ["existing", "shared", "func_l0"])
        self.assertEqual(expanded["l0/functions"]["source"], "base.c")
        self.assertEqual(expanded["l1/functions"]["source"], "shared.c")
        self.assertEqual(expanded["l1/functions"]["flags"], ["-O2"])
        self.assertEqual([item["name"] for item in expanded["l1/functions"]["symbols"]], ["shared", "func_l1"])
        self.assertEqual(expanded["l1/functions"]["matching_sources"][0], {"symbols": ["shared"]})
        self.assertEqual(expanded["l1/functions"]["matching_sources"][1]["symbols"], ["func_l1"])
        self.assertEqual(expanded["l1/functions"]["matching_sources"][1]["flags"], ["-O2", "-DMATRIX_FUNCTION=func_l1"])
        self.assertEqual(expanded["l1/functions"]["symbols"][1]["size"], 8)
        self.assertEqual(expanded["l2/functions"]["symbols"], [{"name": "variant", "start": "0x80020000", "end": "0x80020004", "size": 4}])
        self.assertEqual(expanded["l2/functions"]["matching_sources"], [{"symbols": ["variant"]}])

    def test_compiled_symbol_bytes_uses_symbol_bounds(self):
        elf = Mock()
        section = Mock()
        section.__getitem__ = Mock(return_value=0x80037000)
        section.data.return_value = b"prefix" + b"code" + b"suffix"
        elf.get_section.return_value = section
        symbol = {"st_info": {"type": "STT_FUNC"}, "st_shndx": 1,
                  "st_value": 0x80037006, "st_size": 4}
        elf.get_section_by_name.return_value.get_symbol_by_name.return_value = [symbol]
        self.assertEqual(compiled_symbol_bytes(elf, "handler", "STT_FUNC"), b"code")
        for field, value in (("st_value", 0x80036FFF), ("st_size", 100), ("st_shndx", "SHN_ABS")):
            with self.subTest(field=field), self.assertRaises(ValueError):
                elf.get_section_by_name.return_value.get_symbol_by_name.return_value = [{**symbol, field: value}]
                compiled_symbol_bytes(elf, "handler", "STT_FUNC")

    def setUp(self):
        self.scope = load_json(SCOPE_PATH)
        self.report = load_json(SNAPSHOT_PATH)
        self.expected_code_bytes = sum(int(symbol["end"], 16) - int(symbol["start"], 16) for unit in self.scope["units"] for symbol in unit_symbols(unit))

    def test_real_snapshot_has_verified_getter_match(self):
        self.assertEqual(validate_report(self.report, self.scope), self.expected_code_bytes)
        base_matches = expand_base_matches(load_json(ROOT / "config" / "base-matches.json"))
        spec = base_matches["l0/functions"]
        expected_symbols = spec["symbols"]
        report_unit = next(unit for unit in self.report["units"] if unit["name"] == "l0/functions")
        target_unit = next(unit for unit in self.scope["units"] if unit["name"] == "l0/functions")
        for expected in expected_symbols:
            mapped = next(
                symbol for symbol in unit_symbols(target_unit)
                if symbol["start"] == expected["start"] and symbol["end"] == expected["end"]
            )
            function = next(function for function in report_unit["functions"] if function["name"] == mapped["symbol"])
            with self.subTest(symbol=expected["name"]):
                self.assertEqual(int(function["size"]), expected["size"])
                self.assertEqual(function["fuzzy_match_percent"], 100)
        self.assertEqual(int(report_unit["measures"]["matched_code"]), sum(symbol["size"] for symbol in expected_symbols))
        expected_all_symbols = [symbol for unit_spec in base_matches.values() for symbol in unit_spec["symbols"]]
        self.assertEqual(int(self.report["measures"]["matched_code"]), sum(symbol["size"] for symbol in expected_all_symbols))
        data_symbols = [symbol for source in spec["data_sources"] for symbol in source["symbols"]]
        expected_data = sum(symbol["size"] for symbol in data_symbols)
        self.assertEqual(int(self.report["measures"]["total_data"]), expected_data)
        self.assertEqual(int(self.report["measures"]["matched_data"]), expected_data)
        self.assertEqual(float(self.report["measures"]["matched_data_percent"]), 100.0)
        exact_names = {symbol["name"] for symbol in expected_symbols}
        fuzzy_names = {symbol for source in spec["fuzzy_sources"] for symbol in source["symbols"]}
        for name in fuzzy_names:
            function = next(function for function in report_unit["functions"] if function["name"] == name)
            fuzzy_percent = float(function.get("fuzzy_match_percent", 0))
            with self.subTest(fuzzy_candidate=name):
                self.assertGreaterEqual(fuzzy_percent, 0)
                self.assertLess(fuzzy_percent, 100)
                self.assertNotIn(name, exact_names)
        self.assertEqual(int(self.report["measures"]["matched_functions"]), len(expected_all_symbols))
        if fuzzy_names:
            self.assertGreater(float(self.report["measures"]["fuzzy_match_percent"]), float(self.report["measures"]["matched_code_percent"]))
        else:
            self.assertAlmostEqual(float(self.report["measures"]["fuzzy_match_percent"]), float(self.report["measures"]["matched_code_percent"]), places=6)

    def test_stages_exact_snapshot_with_discoverable_filename(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "publish" / "report.json"
            self.assertEqual(stage_report(output), output)
            self.assertEqual(output.read_bytes(), SNAPSHOT_PATH.read_bytes())
            self.assertEqual(validate_report(load_json(output), self.scope), self.expected_code_bytes)

    def test_rejects_undiscoverable_staged_filename(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "startup-report.json"
            with self.assertRaisesRegex(ValueError, "filename report.json"):
                stage_report(output)
            self.assertFalse(output.exists())

    def test_rejects_missing_or_duplicate_units(self):
        for units in (self.report["units"][:1], [self.report["units"][0]] * 2):
            report = copy.deepcopy(self.report)
            report["units"] = units
            with self.subTest(units=len(units)), self.assertRaises(ValueError):
                validate_report(report, self.scope)

    def test_rejects_wrong_code_denominator(self):
        for location in ("total", "unit"):
            report = copy.deepcopy(self.report)
            measures = report["measures"] if location == "total" else report["units"][0]["measures"]
            measures["total_code"] = "495616"
            with self.subTest(location=location), self.assertRaises(ValueError):
                validate_report(report, self.scope)

    def test_rejects_wrong_or_missing_exact_data_match(self):
        for field, value in (("total_data", "195"), ("matched_data", "195")):
            report = copy.deepcopy(self.report)
            report["measures"][field] = value
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "data measures differ"):
                validate_report(report, self.scope)

    def test_rejects_invented_progress_in_target_only_unit(self):
        report = copy.deepcopy(self.report)
        unit = next(unit for unit in report["units"] if unit["name"] == "l1/fragments")
        unit["measures"]["matched_code"] = 1
        with self.assertRaisesRegex(ValueError, "without a compiled base"):
            validate_report(report, self.scope)

    def test_rejects_fuzzy_score_for_unlisted_function(self):
        report = copy.deepcopy(self.report)
        unit = next(unit for unit in report["units"] if unit["name"] == "l1/fragments")
        unit["functions"][0]["fuzzy_match_percent"] = 1
        with self.assertRaisesRegex(ValueError, "without an exact or explicitly fuzzy source candidate"):
            validate_report(report, self.scope)

    def test_rejects_unverified_candidate_at_full_match(self):
        report = copy.deepcopy(self.report)
        unit = next(unit for unit in report["units"] if unit["name"] == "l0/functions")
        base_matches = load_json(BASE_MATCHES_PATH)
        expanded = expand_base_matches(copy.deepcopy(base_matches))
        spec = base_matches["units"]["l0/functions"]
        exact_names = {symbol["name"] for symbol in expanded["l0/functions"]["symbols"]}
        candidate = next(function for function in unit["functions"] if function["name"] not in exact_names)
        spec["fuzzy_sources"].append({"source": "src/player_model/player_actor_flags.c", "symbols": [candidate["name"]]})
        candidate["fuzzy_match_percent"] = 100
        with patch("tools.progress.load_json", return_value=base_matches), self.assertRaisesRegex(ValueError, "verify its bytes"):
            validate_report(report, self.scope)

    def test_rejects_missing_expected_exact_match(self):
        report = copy.deepcopy(self.report)
        unit = next(unit for unit in report["units"] if unit["name"] == "l0/functions")
        function = next(function for function in unit["functions"] if function["name"] == "level_get_player_model_global")
        function["fuzzy_match_percent"] = 0
        with self.assertRaisesRegex(ValueError, "byte-exact source match"):
            validate_report(report, self.scope)

    def test_rejects_match_totals_below_expected_base(self):
        report = copy.deepcopy(self.report)
        report["measures"]["matched_code"] = 15
        with self.assertRaisesRegex(ValueError, "byte-verified exact-match allowlist"):
            validate_report(report, self.scope)

    def test_rejects_completed_code_even_with_partial_base(self):
        report = copy.deepcopy(self.report)
        report["measures"]["complete_code"] = 1
        with self.assertRaisesRegex(ValueError, "unsupported complete code"):
            validate_report(report, self.scope)

    def test_rejects_completed_target_unit(self):
        report = copy.deepcopy(self.report)
        report["units"][0]["metadata"]["complete"] = True
        with self.assertRaises(ValueError):
            validate_report(report, self.scope)

    def test_rejects_wrong_function_symbol_or_size(self):
        for field, value in (("name", "unrelated_function"), ("size", "4"), ("fuzzy_match_percent", 100)):
            report = copy.deepcopy(self.report)
            report["units"][0]["functions"][0][field] = value
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate_report(report, self.scope)

    def test_extracts_aligned_entry_range_ending_in_break(self):
        expected = {"entry_point": "0x80010000", "load_address": "0x80010000", "payload_size": "0x10"}
        unit = {"start": "0x80010000", "end": "0x80010010"}
        code = struct.pack("<4I", 0, 0, 0, 0x4D)
        data = bytes(HEADER_SIZE) + code
        self.assertEqual(extract_startup(data, expected, unit), code)
        for end in ("0x8001000F", "0x80010014", "0x8001000C"):
            with self.subTest(end=end), self.assertRaises(ValueError):
                extract_startup(data, expected, {**unit, "end": end})

    def test_rejects_start_other_than_header_entry(self):
        expected = {"entry_point": "0x80010000", "load_address": "0x80010000", "payload_size": "0x10"}
        with self.assertRaises(ValueError):
            extract_startup(bytes(HEADER_SIZE + 16), expected, {"start": "0x80010004", "end": "0x80010010"})

    def test_rejects_wrong_cached_tool_checksum(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cached-tool"
            path.write_bytes(b"synthetic tool")
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            self.assertEqual(download_checked("https://example.invalid/tool", digest, path), path)
            with self.assertRaisesRegex(ValueError, "SHA256"):
                download_checked("https://example.invalid/tool", "0" * 64, path)

    def test_rejects_tool_archive_path_traversal(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            archive = root / "unsafe.tar.gz"
            with tarfile.open(archive, "w:gz") as package:
                member = tarfile.TarInfo("../escape")
                member.size = 4
                package.addfile(member, io.BytesIO(b"evil"))
            with self.assertRaises(tarfile.FilterError):
                extract_tar_checked(archive, root / "tools")
            self.assertFalse((root / "escape").exists())


if __name__ == "__main__":
    unittest.main()