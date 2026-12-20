# Claims ledger

Each row is one claim made in the README or the submission. "Checked by" says who ran the command. "Coordinator" means the check was re-run independently of the author.

## Core and terminal

| # | Claim | Evidence | Checked by | State |
| --- | --- | --- | --- | --- |
| 1 | 71 of 71 fixtures pass (59 Level 1, 12 Level 2) | `ctest --preset ci --verbose` prints `conformance: level1 59/59 level2 12/12 total 71/71` | Author, coordinator (local rebuild at `1149fd5`), CI on 5 compilers | Verified |
| 2 | Fixtures are unmodified upstream files | `diff -qr` of `spec/fixtures/1.0` against `thesysdev/openui@fa0fc41` shows no difference | Author, coordinator | Verified |
| 3 | The fixture runner fails on wrong output | Coordinator corrupted all expected files in a scratch copy; result fell to `1/59` and `0/12`. No fixture names appear in `core/src` | Coordinator | Verified |
| 4 | Oracle: 84 inputs, 10,520 cuts, 31,560 comparisons, 0 mismatches | `tools/oracle/run.sh`; CI job "JS checks and differential oracle" in run 50687680780 | Author, CI. Coordinator re-ran an earlier corpus (77 inputs, 29,994 comparisons, 0 mismatches) | Verified |
| 5 | 21,040 of those comparisons are C++ against JS; 10,520 are JS streaming against JS batch | `tools/oracle/compare.mjs`, three `compare` calls per cut | Coordinator (code reading) | Verified |
| 6 | The oracle fails on wrong output | Coordinator replaced one component name in the C++ dump; result was 5,528 mismatches | Coordinator | Verified |
| 7 | The oracle uses the published `@openuidev/lang-core@1.3.0` | `tools/oracle/package-lock.json` pins the npm registry tarball with its integrity hash | Coordinator | Verified |
| 8 | Core has no Unreal dependency and builds without exceptions or RTTI | CI job "Core without exceptions or RTTI"; no Unreal include in `core/` | CI | Verified |
| 9 | Terminal example builds and runs in about a minute on Linux, macOS, Windows | CI run 50687680780 on `main` `62985ff`: 16.30 s, 22.89 s, 40.22 s, 31.55 s | CI | Verified |
| 10 | Compilers: GCC 15.2, Clang 21.1, AppleClang 21, MSVC 19.44 (VS 2022), MSVC 19.52 | CI run 50687365416 compiler identification lines | CI | Verified |

## Known limits of the core claims

- The oracle result covers the listed corpus only. It does not prove full compatibility with the JS implementation.
- Oracle normalisation drops renderer keys, sorts errors, and compares unresolved names and orphans as sets.
- Tool responses are synchronous. Regular expression support in field validation is partial. Sort order approximates locale order. `Upper` is ASCII only.
- macOS and Windows terminal behaviour is verified by CI replay tests. Interactive keyboard use was exercised on Linux only.

## Unreal

| # | Claim | Evidence | Checked by | State |
| --- | --- | --- | --- | --- |
| U1 | Plugin compiles against UE 5.9 on Linux | `scripts/colab/build.sh` prints `OPENUI_BUILD_OK` | — | Pending |
| U2 | Automation tests pass | `OPENUI_TESTS passed=N failed=0` | — | Pending |
| U3 | 3D room wall screen video | `OPENUI_CAPTURE_OK room.mp4`, GPU path stated | — | Pending |
| U4 | Flat screen video | `OPENUI_CAPTURE_OK flat.mp4` | — | Pending |
| U5 | Scripted input keeps focus, typed text and scroll position while streaming | Automation test names and video time codes | — | Pending |
| U6 | No Epic source or assets in the repository | File audit of `unreal/` | — | Pending |

Not claimed: Unreal on macOS or Windows, a physical gamepad test, live model calls, browser or WebGPU export, VR.
