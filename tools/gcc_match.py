from collections import Counter
import hashlib
import io
import json
import os
from pathlib import Path
import re
import struct
import sys

from tools.command import run_command
from tools.fetch_tools import GCC_COMPILERS, MASPSX_HASH, fetch_matching_tools
from tools.verify_original import ROOT

MASPSX_OPTIONAL_FLAGS = {"--expand-div"}
MASPSX_ASPSX_VERSIONS = {"2.21", "2.30", "2.50"}


def aspsx_version(source_spec):
    version = source_spec.get("aspsx_version", "2.30")
    if not isinstance(version, str) or version not in MASPSX_ASPSX_VERSIONS:
        raise ValueError("Unsupported ASPSX version in matching source")
    return version


DATA_SECTIONS = {
    "rodata": (".rodata", "read-only data", "*(.rodata) *(.rdata)"),
    "sdata": (".sdata", "small initialized data", "*(.sdata)"),
}


def data_layout(source_spec, key):
    """Validate an optional original address and size for compiler-generated data in one section."""
    _, description, _ = DATA_SECTIONS[key]
    layout = source_spec.get(key)
    if layout is None:
        return None
    if (
        not isinstance(layout, dict) or set(layout) != {"start", "size"}
        or not isinstance(layout["start"], str)
        or re.fullmatch(r"0x[0-9A-Fa-f]{8}", layout["start"]) is None
        or type(layout["size"]) is not int or layout["size"] <= 0
    ):
        raise ValueError(f"Invalid {description} layout in matching source")
    address = int(layout["start"], 16)
    if address < 0x80000000 or address % 4 or address + layout["size"] > 0x100000000:
        raise ValueError(f"Invalid {description} bounds in matching source")
    return address, layout["size"]


def compiled_data_bytes(elf, source_spec, key):
    layout = data_layout(source_spec, key)
    if layout is None:
        return b""
    name, description, _ = DATA_SECTIONS[key]
    section = elf.get_section_by_name(name)
    if section is None or (section["sh_addr"], section["sh_size"]) != layout:
        raise ValueError(f"Compiled {description} differs from its mapped bounds")
    return section.data()


def matching_linker_script(text_address, source_spec):
    sections = [(text_address, f".text 0x{text_address:X} : SUBALIGN(4) {{ *(.text) }}")]
    placed = False
    for key, (name, _, inputs) in DATA_SECTIONS.items():
        layout = data_layout(source_spec, key)
        if layout is not None:
            sections.append((layout[0], f"{name} 0x{layout[0]:X} : SUBALIGN(4) {{ {inputs} }}"))
            placed = True
    script = " ".join(section for _, section in sorted(sections))
    if placed:
        # Orphan read-only metadata at address zero would create a multi-GB segment gap.
        script += " .MIPS.abiflags : { *(.MIPS.abiflags) } .reginfo : { *(.reginfo) }"
    return "SECTIONS { " + script + " }\n"


def small_data_layout(source_spec):
    """Validate optional gp-relative small-data externs defined outside the matched TU."""
    small_data = source_spec.get("small_data")
    if small_data is None:
        return None
    globals = source_spec.get("globals", {})
    symbols = small_data.get("symbols") if isinstance(small_data, dict) else None
    if (
        not isinstance(symbols, list) or not symbols
        or not all(isinstance(name, str) and name in globals for name in symbols)
        or len(set(symbols)) != len(symbols)
        or set(small_data) != {"gp", "symbols"}
    ):
        raise ValueError("Invalid small-data symbols in matching source")
    gp = int(small_data["gp"], 16)
    for name in symbols:
        if not -0x8000 <= int(globals[name], 16) - gp <= 0x7FFF:
            raise ValueError(f"Small-data symbol is outside the gp window: {name}")
    return gp, symbols


def small_data_declarations(symbols):
    # Maspsx only gp-relativizes symbols it saw in .sdata; these lines are stripped after conversion.
    return ["\t.sdata", *(f"\t.size\t{name},1" for name in symbols)]


def local_small_data_labels(assembly):
    """Return compiler-local constants that GCC placed in .sdata, such as short string literals."""
    labels = []
    in_sdata = False
    for line in assembly.splitlines():
        stripped = line.strip()
        if stripped.startswith("."):
            directive = stripped.split()[0]
            if directive in {".sdata", ".rdata", ".data", ".text", ".bss", ".sbss", ".section"}:
                in_sdata = directive == ".sdata"
            continue
        label = re.fullmatch(r"(\$LC\d+):", stripped)
        if in_sdata and label is not None:
            labels.append(label.group(1))
    return labels


def allocate_small_data_sections(assembly):
    """Give MASPSX's bare .sdata directives the allocatable flags GNU as implies for MIPS."""
    return re.sub(r"(?m)^(\s*)\.section\s+\.sdata\s*$", r'\1.section .sdata,"aw",@progbits', assembly)


def run_tool(command, input_text=""):
    result = run_command(command, cwd=ROOT, input=input_text, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(f"Tool failed: {command[0]}\n{result.stdout}\n{result.stderr}")
    return result.stdout


def linux_command(command):
    if os.name == "nt":
        wsl = Path(os.environ.get("SystemRoot", "C:/Windows")) / "System32" / "wsl.exe"
        return [str(wsl), "--exec", *command]
    return command


def linux_path(path):
    path = path.resolve()
    if os.name == "nt":
        return run_tool(linux_command(["wslpath", "-a", "-u", str(path)])).strip()
    return path.as_posix()


def helper_definitions(names, globals=None):
    globals = globals or {}
    definitions = []
    for name in sorted(set(names)):
        match = re.fullmatch(r"func_([0-9A-Fa-f]{8})", name)
        if match is not None:
            address = int(match.group(1), 16)
        elif name in globals and re.fullmatch(r"[A-Za-z_]\w*", name):
            address = int(globals[name], 16)
            if not 0x80000000 <= address <= 0xFFFFFFFF:
                raise ValueError(f"Invalid mapped global address: {name}")
        else:
            raise ValueError(f"Unmapped GCC external symbol: {name}")
        definitions.append(f"--defsym={name}=0x{address:08X}")
    return definitions


def normalize_delay_slots(assembly, compiler_assembly=None):
    lines = assembly.splitlines()
    result = []
    noreorder = False
    branch_pattern = re.compile(r"^(?:b|beq|bne|beqz|bnez|bgtz|blez|bgez|bltz|j|jr|jal|jalr)\s")
    source_modes = []
    if compiler_assembly is not None:
        source_noreorder = False
        for source_line in compiler_assembly.splitlines():
            source_line = source_line.split("#", 1)[0].strip()
            if re.fullmatch(r"\.set\s+noreorder", source_line):
                source_noreorder = True
            elif re.fullmatch(r"\.set\s+reorder", source_line):
                source_noreorder = False
            elif branch_pattern.match(source_line):
                source_modes.append(source_noreorder)
    branch_index = 0
    explicit_slot = False
    expanded_division = False
    for index, line in enumerate(lines):
        stripped = line.strip()
        if re.fullmatch(r"# EXPAND_DIVU? START", stripped):
            expanded_division = True
        elif re.fullmatch(r"# EXPAND_DIVU? END", stripped):
            expanded_division = False
        if re.fullmatch(r"\.set\s+noreorder", stripped):
            noreorder = True
        elif re.fullmatch(r"\.set\s+reorder", stripped):
            noreorder = False
            if compiler_assembly is not None:
                line = ".set noreorder"
        # MASPSX division trap expansions carry their own explicit delay slots.
        if compiler_assembly is not None and branch_pattern.match(stripped) and not expanded_division:
            if branch_index >= len(source_modes):
                raise ValueError("Unsupported branch expansion in assembler conversion")
            explicit_slot = source_modes[branch_index]
            branch_index += 1
        if stripped.startswith("nop") and "# DEBUG: branch/jump" in line:
            following = next((item.strip() for item in lines[index + 1:] if item.strip() and not item.lstrip().startswith("#")), "")
            if compiler_assembly is not None:
                if explicit_slot and not following.startswith(".end"):
                    continue
            elif not (noreorder and following.startswith(".end")):
                continue
        result.append(line)
    if compiler_assembly is not None and branch_index != len(source_modes):
        raise ValueError("Compiler branches differ from assembler conversion")
    return "\n".join(result) + "\n"


def normalize_double_immediates(assembly, compiler_assembly):
    """Expand MASPSX's residual zero halves of li.d as ASPSX 2.30 does."""
    compiler_load = re.compile(r"^\s*li\.d\s+\$(\d+),\s*([^#\s]+)")
    expected = Counter()
    for line in compiler_assembly.splitlines():
        match = compiler_load.match(line)
        if match is None:
            continue
        register = int(match.group(1))
        bits = struct.unpack(">Q", struct.pack(">d", float(match.group(2))))[0]
        if bits & 0xFFFFFFFF == 0:
            expected[(register, bits >> 48)] += 1
    if not expected:
        return assembly

    lines = assembly.splitlines()
    zero_load = re.compile(r"^\s*li\s+\$(\d+),\s*(?:0x0|0)\s*$")
    high_load = re.compile(r"^\s*lui\s+\$(\d+),\s*(0x[0-9A-Fa-f]+|\d+)\s*$")
    found = Counter()
    replacements = []
    for index, line in enumerate(lines[:-1]):
        low_match = zero_load.match(line)
        high_match = high_load.match(lines[index + 1])
        if low_match is None or high_match is None:
            continue
        register = int(low_match.group(1))
        key = (register, int(high_match.group(2), 0))
        if int(high_match.group(1)) == register + 1 and key in expected:
            found[key] += 1
            replacements.append((index, register))
    if found != expected:
        raise ValueError("MASPSX double-immediate zero halves do not match compiler output")
    for index, register in replacements:
        lines[index] = f"\tori\t${register},$zero,0"
    return "\n".join(lines) + "\n"


def build_gcc_symbol(source_spec, symbol_spec, directory, zig):
    from elftools.elf.elffile import ELFFile
    from tools.progress import compiled_symbol_bytes

    if source_spec["compiler"] not in GCC_COMPILERS:
        raise ValueError("Unsupported matching compiler profile")
    version = aspsx_version(source_spec)
    maspsx_flags = source_spec.get("maspsx_flags", [])
    if not isinstance(maspsx_flags, list) or not set(maspsx_flags) <= MASPSX_OPTIONAL_FLAGS:
        raise ValueError("Unsupported MASPSX flags in matching source")
    for key in DATA_SECTIONS:
        data_layout(source_spec, key)
    directory.mkdir(parents=True, exist_ok=True)
    gcc_directory, maspsx_directory = fetch_matching_tools(source_spec["compiler"])
    name = symbol_spec["name"]
    source = ROOT / source_spec["source"]
    assembly = directory / f"{name}.gcc.s"
    workspace = run_tool(linux_command(["mktemp", "-d", "/tmp/bubsy-gcc.XXXXXXXXXX"])).strip()
    if re.fullmatch(r"/tmp/bubsy-gcc\.[A-Za-z0-9]+", workspace) is None:
        raise ValueError("Unexpected temporary GCC workspace path")
    try:
        inputs = [source, *(ROOT / header for header in source_spec["headers"])]
        if len({path.name for path in inputs}) != len(inputs):
            raise ValueError("GCC input files have conflicting basenames")
        for path in inputs:
            run_tool(linux_command(["cp", linux_path(path), f"{workspace}/{path.name}"]))
        run_tool(linux_command([
            "/usr/bin/env", f"GCC_EXEC_PREFIX={linux_path(gcc_directory)}/",
            linux_path(gcc_directory / "gcc"), *source_spec["flags"],
            f"-I{workspace}", f"{workspace}/{source.name}", "-o", f"{workspace}/output.s",
        ]))
        run_tool(linux_command(["cp", f"{workspace}/output.s", linux_path(assembly)]))
    finally:
        run_tool(linux_command(["rm", "-r", "--", workspace]))
    compiler_assembly = assembly.read_text(encoding="ascii")
    small_data = small_data_layout(source_spec)
    maspsx_input = compiler_assembly
    gp_flags = []
    if small_data is not None:
        # Short literals live in this TU's .sdata; ASPSX addresses them gp-relative like extern small data.
        gp_symbols = [*small_data[1], *local_small_data_labels(compiler_assembly)]
        declarations = small_data_declarations(gp_symbols)
        maspsx_input = "\n".join(declarations) + "\n" + compiler_assembly
        gp_flags = ["-G8"]
    converted = run_tool([
        sys.executable, str(maspsx_directory / "maspsx.py"),
        "--aspsx-version", version, "--force-stdin", *gp_flags, *maspsx_flags,
    ], maspsx_input)
    if small_data is not None:
        lines = converted.split("\n")
        file_index = next((index for index, line in enumerate(lines) if line.startswith(".file")), None)
        prefix = [line.strip() for line in lines[:file_index or 0] if line.strip()]
        expected = [".section .sdata", *(f".size\t{name},1" for name in gp_symbols)]
        if file_index is None or prefix != expected:
            raise ValueError("MASPSX did not preserve the small-data declarations")
        converted = "\n".join(lines[file_index:])
    converted = normalize_double_immediates(converted, compiler_assembly)
    converted = allocate_small_data_sections(converted)
    converted_assembly = directory / f"{name}.maspsx.s"
    converted_assembly.write_text(normalize_delay_slots(converted, compiler_assembly), encoding="ascii")
    object_path = directory / f"{name}.o"
    run_tool([
        str(zig), "cc", "-target", "mipsel-linux-musl", "-march=mips1", "-mabi=32",
        "-c", str(converted_assembly), "-o", str(object_path),
    ])
    elf = ELFFile(io.BytesIO(object_path.read_bytes()))
    if elf.header["e_machine"] != "EM_MIPS" or elf.header["e_type"] != "ET_REL" or not elf.little_endian or elf.elfclass != 32:
        raise ValueError("Expected a little-endian MIPS ELF32 GCC object")
    compiled_symbol_bytes(elf, name, "STT_FUNC")
    table = elf.get_section_by_name(".symtab")
    symbol = table.get_symbol_by_name(name)[0]
    address = int(symbol_spec["start"], 16)
    text_address = address - symbol["st_value"]
    undefined = [item.name for item in table.iter_symbols() if item["st_shndx"] == "SHN_UNDEF" and item.name]
    linker_script = directory / f"{name}.ld"
    linker_script.write_text(
        matching_linker_script(text_address, source_spec),
        encoding="ascii",
    )
    linked_path = directory / f"{name}.elf"
    linker_version = run_tool(linux_command(["ld.lld", "--version"])).strip()
    run_tool(linux_command([
        "ld.lld", "-m", "elf32ltsmip", "-T", linux_path(linker_script),
        f"--entry={name}", linux_path(object_path), "-o", linux_path(linked_path),
        *helper_definitions(undefined, source_spec.get("globals")),
        *([f"--defsym=_gp=0x{small_data[0]:08X}"] if small_data is not None else []),
    ]))
    linked = ELFFile(io.BytesIO(linked_path.read_bytes()))
    linked_symbol = linked.get_section_by_name(".symtab").get_symbol_by_name(name)[0]
    if linked_symbol["st_value"] != address:
        raise ValueError(f"GCC handler {name} linked at the wrong address")
    code = compiled_symbol_bytes(linked, name, "STT_FUNC")
    data = {key: compiled_data_bytes(linked, source_spec, key) for key in DATA_SECTIONS}
    expected_size = int(symbol_spec["end"], 16) - address
    if len(code) != expected_size or len(code) != symbol_spec["size"]:
        raise ValueError(f"GCC handler {name} has the wrong byte size")
    proof = {
        "symbol": name, "address": symbol_spec["start"], "size": len(code),
        "source": source_spec["source"], "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
        "compiler": source_spec["compiler"], "flags": source_spec["flags"],
        **({"maspsx_flags": maspsx_flags} if maspsx_flags else {}),
        **({"small_data": source_spec["small_data"]} if small_data is not None else {}),
        **{
            key: {**source_spec[key], "compiled_sha256": hashlib.sha256(value).hexdigest()}
            for key, value in data.items() if value
        },
        "globals": source_spec.get("globals", {}),
        "gcc_archive_sha256": GCC_COMPILERS[source_spec["compiler"]][1], "maspsx_archive_sha256": MASPSX_HASH,
        "linker": linker_version, "compiled_sha256": hashlib.sha256(code).hexdigest(),
        "headers": {
            header: hashlib.sha256((ROOT / header).read_bytes()).hexdigest()
            for header in source_spec["headers"]
        },
    }
    (directory / f"{name}.proof.json").write_text(json.dumps(proof, indent=2) + "\n", encoding="utf-8")
    return code