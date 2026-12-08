# GitHub and decomp.dev

## GitHub Publication

The intended public remote is https://github.com/EiscremeWaffle/bubsy3d-decomp.
Only publish the repository subfolder, not the parent disc extraction.

After reviewing the files, make the first commit and push from this directory:

```powershell
git status --short
git add .gitignore README.md requirements.txt config tools tests docs .github
git diff --cached --stat
git commit -m "Set up USA Bubsy 3D research scaffold"
git push -u origin main
```

Authenticate through your browser or Git credential manager when prompted. Do not
paste credentials into chat or put them in source files. No commit or push is
performed automatically by the setup tools.

## Current Discovered-Code Integration

The report contains 44 object groups across all 22 executable images:
`functions` and `fragments` for each module. The current map includes 3,090,116
instruction bytes, with 10,569 bounded function candidates and 1,167 explicitly
labeled fragments.
It is no longer startup-only, but it is still an incomplete static code-discovery
baseline, not a whole-game code/data or original translation-unit map.

See the [current code map](code-map.md) for module coverage, discovery criteria,
and remaining limitations. The [disc inventory](disc-map.md) is separate and
does not supply a code-progress denominator.

The validated report maps 3,090,116 instruction bytes and credits 114,120 exact
code bytes across 429 functions (3.693065%), plus 196 exact data bytes.
This includes the readable-C 532-byte `func_80023A84` resource setup and
508-byte `func_80023C98` transform reset and queued-object scans, and the
328-byte `func_8006BB84` timing helper and its 156-byte `func_8006BCCC` backend,
448-byte `func_80047050` controller teardown, and eight of its backends.
This includes the readable-C 3,228-byte grounded-state handler,
the 2,404-byte heading callback and its separately verified 196-byte switch
table, the heading mode-one and effect implementations, their timed-record
and camera-channel helpers,
the five readable-C grounded-path helpers `func_800556D0`, `func_8001B558`,
`func_80034EF8`, `func_8003539C`, and `func_80039158` (4,720 bytes),
1,380-byte movement preparer `func_80025A98`, and newly recovered 1,304-byte
grounded stride producer `func_80035ACC`, plus the 968-byte plain-C
deceleration producer `func_80038844` and the plain-C grounded rotation helpers
`func_800547C8`/`func_80054978`/`func_800549E8` and basis reconstruction
`func_800542A4` (828 bytes together), plus the 600-byte plain-C column-scaling
helper `func_8005541C`, 636-byte shared movement initializer `func_8002611C`,
its 288-byte setup caller `func_80025FFC`, the 408-byte move-info allocator
`func_800222EC`, and the 140-byte component-basis allocator `func_80054624`.
The conditional input-to-turn path includes the matched physical-pad initializer
`func_8004FCBC`, reader `func_8004FCF8`, poller `func_8001A6E0`, event-table
publisher `func_8002278C`, payload initializer `func_80023A0C`, heading-table
activation `func_80027F08`, parameter copy `func_80044C34`, and rotation
consumer `func_800548A0`. The five input-event gate/counter helpers are now
readable C too. Original-MIPS tests exercise the queue, turn, rotation
generator, composition routine, and conversion through the final orientation
using synthetic state, engine stubs, and a narrow modeled GTE subset; they do
not prove hardware behavior. The 272-byte queue snapshot `func_8001B8B8` is now
readable C in all 20 level executables, as are all 22 identical copies of its
36-byte forward word-copy helper `func_80010220`; the latter requires aligned
arrays and a nonzero count. The 120-byte queue-update gate `func_80032D7C`
also matches plain C in L0. Shared record and sequence lookups and three runtime
helpers are matched too; see
[the grounded path](player-bubsy.md#shared-lookups-and-conditional-input-to-turn-trace).
The 364-byte stream dispatcher `func_80067DEC` matches plain C; its two
stream-processing callees are tested behavioral candidates, not byte matches.
The 1,804-byte `func_800347EC`
helper now matches from readable C; the `game_apply_queued_move_request`
movement consumer and `func_80054B20`/`func_80054C7C` component-transform helpers
are C-built exact matches. Three other bounded move-request callers remain exact
through assembly-backed transcriptions. It also includes the C-built
`vector_length_q12` (`func_8005385C` linker label), `vector_range_scale_q12`
(`func_8005395C`), and `vector_range_condition_q12` (`func_80053D68`). The assembly transcriptions
are not recovered high-level C and do not establish grounded position/velocity
integration.

Control flow is traced from known entry points and direct calls. Supported static
callback slots, candidate jump tables, and corroborated address-taken prologues
expand the roots. spimdisasm identifies bounded candidates; other traced code is
represented as named fragments rather than invented complete functions.
Original fingerprints, mapped ranges, pointer evidence, and unresolved sites are
recorded in `config/code-map.json`; report groups/symbols are in `config/code-units.json`.

Targets are little-endian MIPS-I ELF32 relocatable objects. Every selected symbol's
bytes and size are checked against the original executable. The objects pack
selected ranges for reporting; they do not preserve the original loaded layout,
reconstruct relocations, or establish the original compiler. Those are prerequisites
for future source-matching work, not achievements of this baseline.

The player-model and grounded-state reconstructions are in `src/player_model/`
and have a passing native harness. Fuzzy similarity remains diagnostic only
and is not byte-exact progress. The L0 state-target table
contributes 196 exact matched data bytes separately from code. This metric
covers executable constants only; disc textures, models, audio, and movies are
tracked by the disc inventory, not this objdiff C-data count. Whole-game
completeness remains unknown.
Counts include
duplicate routines across module images, and report function counts include
fragment placeholders. Objdiff emits 100% for empty data denominators, which
does not represent reconstructed data.

Generate and validate the snapshot on Windows x86_64 from the repository root:

```powershell
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m tools.fetch_tools
.\.venv\Scripts\python.exe -m tools.code_analysis --functions --write-map
.\.venv\Scripts\python.exe -m tools.progress build
.\.venv\Scripts\python.exe -m tools.progress validate
python -m unittest discover -s tests -v
```

`config/code-report.json` is generated by the pinned objdiff CLI, not by writing
invented counts. In `config/base-matches.json`, `symbols` is the byte-verified
exact-match allowlist and alone contributes to `matched_code` and
`matched_functions`. The separately listed `fuzzy_sources` contribute only to
objdiff's heuristic `fuzzy_match_percent`; they do not increase exact counters.
In `l0/functions` these include the two [square-root backends](../src/game/gte_sqrt_backends.c)
and the [rotation generator](../src/game/func_80077C50.c). Their per-function
scores compare code emitted by the L0 Zig/Clang profile with the original
instructions. A lower score can reflect register allocation or scheduling; it
is not a percentage of inputs that produce the correct result. Behavioral
checks and their limits are documented [separately](player-bubsy.md).
The `data_sources` entries are checked against the original executable and
contribute only to `total_data`/`matched_data`, not to code bytes or matched
functions.
This denominator is currently limited to identified executable data symbols.
PS-X EXE headers provide a load address and payload size but no section map; all
22 recorded headers also have zero memory-fill/BSS fields. The remaining
12,728,636 loaded bytes are unclassified code-or-data, not a measured data total.
The separate disc inventory records 621,466,361 bytes across 424 non-EXE files;
those resource files are not part of objdiff's C-data metric.
The validator rejects an unlisted fuzzy match and rejects a fuzzy candidate at
100% until its bytes are independently checked and it is promoted to `symbols`.
Only metadata is committed. Original code, generated assembly, object files,
and downloaded tools remain ignored.

The exact-build experiment uses Zig 0.14.1's bundled Clang with a MIPS-II
scheduling profile because that compiler otherwise inserts a MIPS-I load-delay
`nop`; the resulting matched instructions are still MIPS-I. This is a local
two-getter matching profile, not evidence for the original Bubsy compiler, linker,
flags, or a complete matching build.

## Original Toolchain Investigation

The added CUE/BIN was parsed as an ISO9660 MODE2/2352 disc. Its
`SLUS_001.10;1` file is 495,616 bytes and SHA-256-identical to
`original/usa/SLUS_001.10`, so it is the same executable revision already
analyzed. No definitive compiler banner or version stamp has been identified in
the executable/disc files. The PS-X EXE headers report GP=0 and zero memory-fill
fields; startup code instead initializes `$gp` itself (for example,
`0x80087FE0` in `SLUS_001.10` and `0x800BDD5C` in `L0/L0.EXE`) and clears a
large RAM range. These are runtime/link-layout fingerprints, not compiler
identifiers. `spimdisasm`'s PSY-Q compiler setting is an analysis configuration,
not proof that PSY-Q built the game. PSY-Q/SN Systems remains a possible
historical hypothesis, not a finding.

The standard report builder uses Zig 0.14.1's bundled Clang 19. Hash-verified
PSX GCC bundles from [old-gcc release 0.17](https://github.com/decompals/old-gcc/releases/tag/0.17)
are staged only under ignored `build/toolchains`; no `ccpsx` or SN Systems
compiler is available. Compiling the actual `player_actor_flags.c` source with
`-O2 -G8 -msoft-float`, maspsx ASPSX 2.30 processing, and MIPS-I assembly gives
the same four exact L0 helper matches with GCC 2.6.3, 2.7.2, and 2.8.1: flag
set (24 bytes), flag clear (24), cursor delta (28), and previous cursor minus
two (24). These functions therefore do not distinguish those GCC versions.
GCC 2.91.66 matches none of the four, including when tested with its PSX
backend's `-mgpopt -msplit-addresses` options. The sequence-boundary,
sequence-remainder, and sequence-state helpers do not match under any tested
version. This validates isolated code-generation candidates, not the game's
complete build or original compiler.

Plain C89 probes that embed the full addresses for the two known getters emit
20-byte functions rather than their 16-byte targets, showing that source and
addressing form materially affect these comparisons. The probe bundles are not
tracked or used by the report builder, so report progress remains based on its
existing Zig/Clang build.

Other PS1 decompilation guides support function-by-function byte comparison,
not guessing a compiler from platform alone. The SOTN guide uses a GCC
2.6.3-PSX plus maspsx decomp.me preset, with assembly diffs and permuter-based
iteration; the Rayman PS1 project documents GCC 2.5.7 and a rebuilt-image hash
check. Brave Fencer Musashi documents its own byte-fingerprinted GCC 2.7.2-PSX
profile, maspsx 2.56, GNU `as`, and per-file overrides, with whole-binary checks.
Those profiles differ across games and are evidence for the workflow, not for
Bubsy's compiler.

Standard ABI/ISA signatures and limited compiler-profile sweeps have not
uniquely identified the original compiler. The exact getter profile and this
GCC helper probe are local matching results, not general-purpose matching
profiles. A legally obtained original SDK/toolchain, build scripts, map files,
or symbols would materially improve identification.

After committing and pushing these integration files to `main`, the
`Executable code progress (scoped snapshot)` workflow validates the snapshot, stages it as
`build/progress/report.json`, and publishes it inside the artifact
`SLUS_001.10_code_report`. The internal filename must be `report.json`;
uploading `code-report.json` directly is not discovered by decomp.dev.
Only completed default-branch push runs are used for registration, so push the
workflow fix rather than relying on a manual workflow-dispatch run.
It deliberately uses a reviewed local
snapshot rather than accessing copyrighted inputs on a public runner. It does
not automatically measure new C code. Regenerate the snapshot when units change;
replace the target-only validator when real source matching is introduced.

The workflow also publishes `SLUS_001.10_disc_map` containing the complete file
inventory, executable fingerprints, address coverage, code discovery metadata,
and human-readable maps.
This is a separate metadata artifact, not a code-progress report. decomp.dev does
not render arbitrary asset-directory trees. The code report renders the discovered
function/fragment groups; unclassified payload is deliberately excluded from code
percentages rather than labeled as guessed executable code.

The old `SLUS_001.10_startup` version and startup JSON files remain historical.
After the new push run succeeds, open https://decomp.dev/manage/EiscremeWaffle/bubsy3d-decomp
and select `SLUS_001.10_code` as the default version, then save. Otherwise the page
may continue displaying only the old 22 startup tiles.

## Whole-Game Progress Integration

decomp.dev requires actual reports from your default branch before registration.
The scaffold-check workflow is not sufficient and intentionally emits no report.
The code workflow provides a scoped baseline, not the whole-game integration
described below. Expand coverage before using a whole-game progress label.

1. Create relocatable target objects representing the full original code layout.
   With splat, `make_full_disasm_for_code: True` produces full assembly for C/C++
   segments that can be assembled into target objects.
2. Build base objects from reconstructed source using the established toolchain.
   Exclude assembly fallback functions from decompiled-function counts. Unwritten
   units may have no base object, but must still contribute to the total.
3. Generate `objdiff.json` with every unit, its target path and optional base path.
   Include all 22 recognized executables and relevant overlays or state a narrower scope clearly.
4. Run `objdiff-cli report generate -o build/report.json` using a pinned CLI version.
5. Add these steps after the real build/report steps in GitHub Actions:

```yaml
- name: Upload USA progress report
  uses: actions/upload-artifact@v4
  with:
    name: SLUS_001.10_report
    path: build/report.json
    if-no-files-found: error
```

Only upload report metadata, never the original game files or proprietary tools.
Decide how CI will legally obtain required inputs before enabling a build job.
Do not fabricate a percentage from the executable's total byte size, and do not
report an assembly-only rebuild as decompiled C.

## Register the Project

After a real report artifact exists on the default branch:

1. Log in with GitHub at https://decomp.dev and visit https://decomp.dev/manage/new.
2. As a repository admin, select `EiscremeWaffle/bubsy3d-decomp`, choose the
   PlayStation platform, and name the initial page
   `Bubsy 3D: Furbitten Planet (USA) - Code Discovery Baseline`.
   The site discovers the workflow and version automatically from the artifact.
   After registration, the management page allows changing the workflow and
   default version (`SLUS_001.10_code`). Do not present it as whole-game progress.
3. Optionally install https://github.com/apps/decomp-dev on this repository for
   faster report updates and configurable pull-request progress comments.

Registration and GitHub app authorization require your account and are not done
by local setup. Avoid adding a badge claiming progress before the project exists.
Projects below 0.5% matched code are hidden from the public listing, even after
successful registration. Do not inflate the target-only baseline to bypass this.

Official guide: https://decomp.wiki/tools/decomp-dev