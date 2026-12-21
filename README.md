# openui-unreal

OpenUI Lang 1.3.0 in C++20, with no engine dependency, and two renderers built on it:

1. **A terminal app (verified in CI).** It builds and replays recorded OpenUI Lang streams in about a minute on Linux, macOS and Windows.
2. **An Unreal Engine 5.9 plugin and a small 3D room (built, tested and captured on Linux).** It streams recorded OpenUI Lang onto a wall screen in the room, or onto a flat screen, and builds native Slate/UMG widgets piece by piece. On UE 5.9.0 for Linux the plugin builds and links, 5 of 5 automation tests pass, and both videos were captured on an NVIDIA L4.

Both renderers read the same streamed OpenUI Lang text and use the same engine-free C++20 core.

[![The wall screen in the 3D room while the answer streams in](docs/media/room-preview.gif)](docs/media/room.mp4)

This preview is a small GIF (5 fps, 560 px wide) made from [docs/media/room.mp4](docs/media/room.mp4), the full capture (32 s, 30 fps, 1920 × 1080). The stream is a recorded file and the input is scripted. The same run as a flat screen is in [docs/media/flat.mp4](docs/media/flat.mp4).

## Status

| Part | State | Proof |
| --- | --- | --- |
| C++20 core | 71 of 71 spec fixtures pass (59 Level 1, 12 Level 2) | [docs/conformance.md](docs/conformance.md), CI |
| Differential oracle | 32,490 comparisons, 0 mismatches against `@openuidev/lang-core@1.3.0` | [tools/oracle/report.json](tools/oracle/report.json), CI |
| Terminal example | Green on Linux, macOS, Windows (MSVC 19.44 and 19.52) | [run 50698525546](https://github.com/hemaaanth/openui-unreal/actions/runs/50698525546) at `6869882` (timings below), [run 50704228396](https://github.com/hemaaanth/openui-unreal/actions/runs/50704228396) at `efe84fa` (8 of 8 jobs). CI does not build Unreal |
| Unreal 5.9 plugin and 3D room | Linux, UE 5.9.0: build and link pass (29 of 29 actions, four modules). 5 of 5 automation tests pass. Wall screen video and flat screen video captured on an NVIDIA L4. Not tested on macOS or Windows | [build log](docs/evidence/unreal-build.log), [test summary](docs/evidence/unreal-tests.txt), [capture log](docs/evidence/unreal-capture.txt), [room.mp4](docs/media/room.mp4), [flat.mp4](docs/media/flat.mp4), [docs/unreal.md](docs/unreal.md) |

Every number in this file has a row in the [claims ledger](docs/claims-ledger.md) with the command that produced it.

## Quick start: terminal

You need CMake 3.21 or later and a C++20 compiler.

```sh
cmake --preset release && cmake --build --preset release && ./build/release/examples/terminal/openui-term --library examples/shared/demo-library.json --stream examples/shared/streams/hero.oui
```

With Visual Studio the executable is `build/release/examples/terminal/Release/openui-term.exe`.

Measured configure, build and replay time on GitHub-hosted runners, `main` at `6869882` ([run 50698525546](https://github.com/hemaaanth/openui-unreal/actions/runs/50698525546)): Ubuntu 13.73 s, macOS 14.70 s, Windows latest 57.97 s, Windows 2022 33.74 s. Runner times vary between runs.

To render live text, pipe it in:

```sh
some-llm-cli | ./build/release/examples/terminal/openui-term --library examples/shared/demo-library.json -
```

See [examples/terminal/README.md](examples/terminal/README.md).

## The core

`core/` is a static C++20 library with a C ABI in [`core/include/openui/openui.h`](core/include/openui/openui.h).

- Push bytes with `oui_session_push`. Cut the stream anywhere, including inside a UTF-8 character.
- Read the tree with `oui_session_snapshot_json`, or read keyed patches (`upsert`, `remove`, `root`) with `oui_session_patches_json`.
- Send input back with `oui_session_click` and `oui_session_type`. Read host events with `oui_session_drain_events_json`.
- It builds with GCC, Clang, AppleClang and MSVC. CI treats core warnings as errors. CI also runs the 71 fixtures with `-fno-exceptions -fno-rtti` on Linux. It includes no Unreal header.

### Conformance

```sh
cmake --preset ci && cmake --build --preset ci --parallel 2 && ctest --preset ci --no-tests=error --verbose
```

Expected line: `conformance: level1 59/59 level2 12/12 total 71/71`.

The fixtures in `spec/fixtures/1.0` are byte-identical to [`thesysdev/openui` at `fa0fc41`](https://github.com/thesysdev/openui/tree/fa0fc4132318cb869f4bca0d3193188f71f60fd4/spec/fixtures/1.0).

### Differential streaming oracle

```sh
tools/oracle/run.sh
```

Expected line: `oracle: inputs 90 comparisons 32490 mismatches 0`.

The oracle cuts each of 90 inputs at every byte offset (10,830 cuts). Each cut makes three comparisons:

1. The C++ result for the prefix against the official JS streaming parser for the same prefix.
2. The C++ result after the rest of the bytes against the JS batch parse.
3. The JS streaming result after the rest of the bytes against the JS batch parse.

So 21,660 comparisons are C++ against JS. The other 10,830 check the reference against itself. The result covers this corpus only. It does not prove a match on every possible input. The oracle compares error code and statement ID, not full error objects. It does not cover `merge` or interactions; the Level 2 fixtures cover interactions. Before comparing, the oracle drops renderer keys, sorts errors by code and statement ID, and treats unresolved names and orphans as sets. Details and limits are in [docs/conformance.md](docs/conformance.md).

## Unreal Engine 5.9

See [docs/unreal.md](docs/unreal.md) for the build, test and capture commands. The build, test and capture results below come from one Colab L4 VM (Ubuntu 24.04) with Epic's prebuilt UE 5.9.0 Linux editor (changelist `61469031`). The compile-only source check is a separate, earlier run against engine source headers.

| Check | Result | Evidence |
| --- | --- | --- |
| Build and link | `scripts/colab/build.sh` at `a2e18e0`: 29 of 29 actions, Clang 20.1.8, `Result: Succeeded`, `OPENUI_BUILD_OK`. Modules linked: `OpenUIRuntime`, `OpenUIEditor`, `OpenUITests`, `OpenUIRoom` | [unreal-build.log](docs/evidence/unreal-build.log) |
| Automation tests | `scripts/colab/test.sh` at `3196f33`: `OPENUI_TESTS passed=5 failed=0`. The tests run with Null RHI and do not check pixels | [unreal-tests.txt](docs/evidence/unreal-tests.txt) |
| 3D room wall screen | `scripts/colab/capture.sh` at `a2e18e0`: `OPENUI_CAPTURE_OK room.mp4`. Unreal rendered with Vulkan on the NVIDIA L4 | [room.mp4](docs/media/room.mp4), [unreal-capture.txt](docs/evidence/unreal-capture.txt) |
| Flat screen | Same command and script: `OPENUI_CAPTURE_OK flat.mp4` | [flat.mp4](docs/media/flat.mp4), [unreal-capture.txt](docs/evidence/unreal-capture.txt) |
| Compile-only source check | 16 of 16 C++ files compile against the UE 5.9.0 source headers (tag `5.9.0-release`, commit `3eff677`), with a negative control | [unreal-source-check.log](docs/evidence/unreal-source-check.log) |

Each video is H.264, 1920 × 1080, 30 fps, 960 frames, 32.0 s.

- The plugin is in `unreal/Plugins/OpenUI`. Modules: `OpenUIRuntime`, `OpenUIEditor`, `OpenUITests`. All ship as source.
- The sample project is in `unreal/OpenUIRoom`. The camera stands in a small room made from basic engine shapes and lights. The answer streams onto a wall screen. The same widgets also run as a flat screen.
- A scripted input track moves the highlight, types, presses a button and scrolls while the text is still streaming. The capture log has the same five script markers in both modes. At 22.2 s the focus is on the `operator` input at 1,863 of 2,470 stream bytes. At 25.9 s the script presses the button at 2,199 bytes, and the host receives `ToAssistant` with the text `Draft a shift handoff from this briefing.` The stream ends at 29.3 s with the focus still on the button.
- The `OpenUI.Stream.Continuity` test checks that the widget pointers, focus, typed text, caret and scroll offset are kept after every remaining byte of the stream.

| Mid-stream | Typed input | Button focus | End of stream |
| --- | --- | --- | --- |
| [![Room, mid-stream](docs/media/room-mid-stream.jpg)](docs/media/room-mid-stream.jpg) | [![Room, typed input](docs/media/room-typed-input.jpg)](docs/media/room-typed-input.jpg) | [![Room, button focus](docs/media/room-button-focus.jpg)](docs/media/room-button-focus.jpg) | [![Room, final](docs/media/room-final.jpg)](docs/media/room-final.jpg) |
| [![Flat, mid-stream](docs/media/flat-mid-stream.jpg)](docs/media/flat-mid-stream.jpg) | [![Flat, typed input](docs/media/flat-typed-input.jpg)](docs/media/flat-typed-input.jpg) | [![Flat, button focus](docs/media/flat-button-focus.jpg)](docs/media/flat-button-focus.jpg) | [![Flat, final](docs/media/flat-final.jpg)](docs/media/flat-final.jpg) |

One frame every 2 s: [room contact sheet](docs/media/room-sheet.jpg), [flat contact sheet](docs/media/flat-sheet.jpg).

How the results were checked:

- The build and the videos used commit `a2e18e0`. The passing test run used `3196f33`. Between the two commits only `scripts/colab/test.sh` and `docs/unreal.md` changed, so the tested binaries are the ones built from `a2e18e0`.
- The first test run at `a2e18e0` passed the same 5 tests but the script returned 1. On Linux the editor returns 1 when `-TestExit` forces the shutdown. `3196f33` accepts that exit code only with a passing report and the `TestExit` log line. Both runs are in the test summary.
- The videos were reviewed by eye from frames. No automated pixel check exists.

Plain limits:

- **The only Unreal target is Linux with UE 5.9.** Unreal on macOS and Windows is not tested. One engine build and one GPU (NVIDIA L4) were used. No cooked or packaged build was tested.
- **Input is scripted.** No physical gamepad was used.
- **Streams are recorded files.** The demos make no live model call and no network call.
- No browser or WebGPU export. No VR.
- This repository contains no Epic Games source code or assets. You need your own Unreal Engine 5.9 under the Unreal Engine EULA to build the plugin.

## Layout

| Path | Content |
| --- | --- |
| `core/` | Engine-free C++20 OpenUI Lang core and its tests |
| `spec/` | OpenUI conformance fixtures (MIT, from `thesysdev/openui`) |
| `tools/oracle/` | Differential streaming comparison against `@openuidev/lang-core@1.3.0` |
| `examples/shared/` | Component library and recorded streams used by both renderers |
| `examples/terminal/` | Example 1: terminal renderer |
| `unreal/` | Example 2: Unreal Engine 5.9 plugin and the 3D room project |
| `docs/` | Conformance report, Unreal notes, claims ledger, evidence logs (`docs/evidence/`), videos and stills (`docs/media/`) |

## License

MIT. See [LICENSE](LICENSE). OpenUI fixtures and ported language logic come from [thesysdev/openui](https://github.com/thesysdev/openui) under MIT; see [NOTICE](NOTICE). Unreal Engine is a trademark of Epic Games, Inc. This project is not affiliated with Epic Games or Thesys.
