# Claims ledger

Each row is one claim made in the README or the submission. "Checked by" says who ran the command. "Coordinator" means the check was re-run independently of the author.

## Core and terminal

| # | Claim | Evidence | Checked by | State |
| --- | --- | --- | --- | --- |
| 1 | 71 of 71 fixtures pass (59 Level 1, 12 Level 2) | `ctest --preset ci --verbose` prints `conformance: level1 59/59 level2 12/12 total 71/71` | Author, coordinator (local rebuild at `1149fd5`), CI on 5 compilers | Verified |
| 2 | Fixtures are unmodified upstream files | `diff -qr` of `spec/fixtures/1.0` against `thesysdev/openui@fa0fc41` shows no difference | Author, coordinator | Verified |
| 3 | The fixture runner fails on wrong output | Coordinator corrupted all expected files in a scratch copy; result fell to `1/59` and `0/12`. No fixture names appear in `core/src` | Coordinator | Verified |
| 4 | Oracle: 90 inputs, 10,830 cuts, 32,490 comparisons, 0 mismatches | `tools/oracle/run.sh`; CI job "JS checks and differential oracle", which also fails if the committed `report.json` is stale | Author, CI, coordinator (re-ran at `df14129`: same line, report unchanged), independent reviewer (reproduced the earlier 84-input corpus: 31,560 comparisons, 0 mismatches) | Verified |
| 5 | 21,660 of those comparisons are C++ against JS; 10,830 are JS streaming against JS batch | `tools/oracle/compare.mjs`, three `compare` calls per cut | Coordinator (code reading) | Verified |
| 6 | The oracle fails on wrong output | Coordinator replaced one component name in the C++ dump; result was 5,528 mismatches | Coordinator | Verified |
| 7 | The oracle uses the published `@openuidev/lang-core@1.3.0` | `tools/oracle/package-lock.json` pins the npm registry tarball with its integrity hash | Coordinator | Verified |
| 8 | Core has no Unreal dependency. It builds and passes the 71 fixtures without exceptions or RTTI. CI treats core warnings as errors | CI job "Core tests without exceptions or RTTI"; `-Werror` and `/WX` in the `ci` preset; no Unreal include in `core/` | CI, independent reviewer (local GCC 12.2 and Clang 14 with `-Werror -fno-exceptions -fno-rtti`) | Verified |
| 9 | Terminal example builds and runs in about a minute on Linux, macOS, Windows | CI run 50698525546 on `main` `6869882`: Ubuntu 13.73 s, macOS 14.70 s, Windows latest 57.97 s, Windows 2022 33.74 s. Earlier runs ranged from 16 s to 40 s | CI | Verified |
| 10 | Compilers: GCC 15.2, Clang 21.1, AppleClang 21, MSVC 19.44 (VS 2022), MSVC 19.52 | CI run 50687365416 compiler identification lines | CI | Verified |

## Known limits of the core claims

- The oracle result covers the listed corpus only. It does not prove full compatibility with the JS implementation.
- An independent review ran 17 hostile inputs against the oracle. It found three real differences: number literals outside the double range, a BOM-only prefix, and nesting deeper than the stack guard. The first two are fixed and are now in the corpus. The third is a kept limit: the parser stops at depth 96 and evaluation at depth 128, with a diagnostic. The JS package accepts deeper input. See [conformance.md](conformance.md).
- The oracle compares error `code` and `statementId` only. Full error objects are checked by the fixtures, not by the oracle.
- The oracle does not compare the C++ `merge` function or interactions. Interactions are covered by the 12 Level 2 fixtures only.
- Each oracle cut splits the input into two pieces. It does not test three or more pieces per input.
- Oracle normalisation drops renderer keys, sorts errors, and compares unresolved names and orphans as sets.
- Tool responses are synchronous. Regular expression support in field validation is partial. Sort order approximates locale order. `Upper` is ASCII only.
- macOS and Windows terminal behaviour is verified by CI replay tests. Interactive keyboard use was exercised on Linux only.

## Unreal

| # | Claim | Evidence | Checked by | State |
| --- | --- | --- | --- | --- |
| U0 | All 16 C++ files of the plugin and room compile against UE 5.9.0 source headers (compile-only; no link, no run) | `scripts/colab/source-check.sh` prints `OPENUI_SRCCHECK_OK files=16` on Colab (Ubuntu 24.04) at repo `a33950e`, engine `5.9.0-release` `3eff677`, UnrealBuildTool + UnrealHeaderTool, bundled Clang 20.1.8, Unreal's default warning settings for `BuildSettingsVersion.V8`. Log: [evidence/unreal-source-check.log](evidence/unreal-source-check.log). Negative control: `static_assert(false)` in `OpenUIWidgets.cpp` gives `rc=6` for that file and `rc=0` for the other 15 | Coordinator, 2 runs (`0e19343` with manual setup, `a33950e` from clean scripts) | Verified |
| U1 | Plugin and room build and link against UE 5.9.0 on Linux | `scripts/colab/build.sh` at repo `a2e18e0` on Colab L4 (Ubuntu 24.04), Epic prebuilt Linux editor 5.9.0, changelist `61469031`, bundled Clang 20.1.8. UnrealBuildTool target `OpenUIRoomEditor Linux Development`: 29 of 29 actions, `Result: Succeeded`, `OPENUI_BUILD_OK`, exit 0. Linked: `libUnrealEditor-OpenUIRuntime.so`, `-OpenUIEditor.so`, `-OpenUITests.so`, `-OpenUIRoom.so`. Log: [evidence/unreal-build.log](evidence/unreal-build.log) | Coordinator | Verified |
| U2 | 5 of 5 Unreal automation tests pass (Null RHI; no pixel check) | `scripts/colab/test.sh` at repo `3196f33`, same VM and engine: `OPENUI_TESTS passed=5 failed=0`, exit 0, `pending=0 editor_exit=1 forced_exit_after_testexit=yes`. Five `Result={Success}` lines for `OpenUI.Stream.Button`, `Continuity`, `Hero`, `Recovery`, `Unknown`; report counts succeeded 5, failed 0. The binaries were built from `a2e18e0`; `3196f33` changes only `scripts/colab/test.sh` and `docs/unreal.md`. The first run at `a2e18e0` passed the same 5 tests but the script returned 1, because the old script rejected the editor's forced-exit status 1. Summary of both runs: [evidence/unreal-tests.txt](evidence/unreal-tests.txt) | Coordinator | Verified |
| U3 | 3D room wall screen video | `scripts/colab/capture.sh` at repo `a2e18e0`, same VM and engine: `OPENUI_GPU_PATH nvidia`, `OPENUI_ROOM recorded stream, scripted input, flat=0`, `OPENUI_CAPTURE_OK room.mp4`, exit 0. Unreal log: Vulkan device `NVIDIA L4`, driver 580.82. [media/room.mp4](media/room.mp4): H.264, 1920 × 1080, 30 fps, 960 frames, 32.0 s, sha256 `6be72681…05fa3c4` (full value in the log). Log: [evidence/unreal-capture.txt](evidence/unreal-capture.txt). Frames reviewed by eye: [media/room-sheet.jpg](media/room-sheet.jpg) | Coordinator | Verified. Visual review by eye only |
| U4 | Flat screen video with the same widgets | Same command and run: `OPENUI_ROOM recorded stream, scripted input, flat=1`, `OPENUI_CAPTURE_OK flat.mp4`. [media/flat.mp4](media/flat.mp4): H.264, 1920 × 1080, 30 fps, 960 frames, 32.0 s, sha256 `5dea57e5…be08814`. Log: [evidence/unreal-capture.txt](evidence/unreal-capture.txt). Frames reviewed by eye: [media/flat-sheet.jpg](media/flat-sheet.jpg) | Coordinator | Verified. Visual review by eye only |
| U5 | Scripted input moves focus, types, presses a button and scrolls while the stream is still arriving; focus, typed text and scroll position are kept | Test: `OpenUI.Stream.Continuity` passed in U2 (it checks widget pointers, focus, text, caret and scroll offset after every remaining byte). Videos: the same five `OPENUI_SCRIPT` markers in both modes. Time code = frame / 30. 22.2 s `focus=operator offset=608.0 bytes=1863`; 23.9 s `focus=watch offset=789.0 bytes=2016`; 24.9 s `focus=send offset=907.0 bytes=2106`; 25.9 s `OPENUI_ACTION ToAssistant Draft a shift handoff from this briefing.` at `bytes=2199`; 29.3 s `focus=send offset=1278.0 bytes=2470` (stream complete at 2,470 bytes). Stills: [media/room-typed-input.jpg](media/room-typed-input.jpg), [media/room-button-focus.jpg](media/room-button-focus.jpg). Log: [evidence/unreal-capture.txt](evidence/unreal-capture.txt) | Coordinator | Verified. Input is scripted; no physical gamepad |
| U6 | No Epic source or assets in the repository | File audit of `unreal/` and `scripts/`: no Epic copyright text, no `.uasset` or `.umap` files; the room loads only `/Engine/BasicShapes` meshes from the user's own engine at run time | Coordinator audit and independent review (R2) | Verified by audit |

Not claimed: Unreal on macOS or Windows, a physical gamepad test, live model calls, browser or WebGPU export, VR.
