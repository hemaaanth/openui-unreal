# openui-unreal

OpenUI Lang 1.3.0 in C++20, with no engine dependency, and three renderers built on it:

1. **An Unreal Engine 5.9 world renderer (built, tested and captured on Linux).** One streamed OpenUI Lang answer drives real 3D actors. `BarChart` values grow as lit bars on the piers of a harbour model. A `LineChart` draws a wind ribbon above the quay. A `Callout` turns the light at one berth red. A `Button` press dispatches a drone. The game writes the drone distance back into the answer, and the drone carries the streamed text with it. The same session also feeds a small Slate panel.
2. **An Unreal Engine 5.9 Slate/UMG screen (built, tested and captured on Linux).** The same plugin streams an answer onto a wall screen in a small 3D room, or onto a flat screen, and builds native widgets piece by piece.
3. **A terminal app (verified in CI).** It builds and replays recorded OpenUI Lang streams in about a minute on Linux, macOS and Windows.

All three read the same streamed OpenUI Lang text and use the same engine-free C++20 core. No webview and no JavaScript runtime is involved.

[![A harbour model in Unreal. Bars, a wind ribbon, an alarm light and a drone are driven by one streamed OpenUI Lang answer](docs/media/world-preview.gif)](docs/media/world.mp4)

This preview is a small GIF (9 fps, 640 px wide, 2.2 times faster, without about the first 7 s) made from [docs/media/world.mp4](docs/media/world.mp4), the full capture (39 s, 30 fps, 1920 × 1080). The stream is a recorded file, the input is scripted, and the drone distance is a simulated value. The wall screen and flat screen captures are [docs/media/room.mp4](docs/media/room.mp4) and [docs/media/flat.mp4](docs/media/flat.mp4).

## Status

| Part | State | Proof |
| --- | --- | --- |
| C++20 core | 71 of 71 spec fixtures pass (59 Level 1, 12 Level 2) | [docs/conformance.md](docs/conformance.md), CI |
| Differential oracle | 32,490 comparisons, 0 mismatches against `@openuidev/lang-core@1.3.0` | [tools/oracle/report.json](tools/oracle/report.json), CI |
| Core push latency | 200-statement answer, one-byte pushes, Linux GCC 15.2: median 0.25 ms, 95th percentile 0.48 ms per push with a full snapshot read. Core only, no drawing. One CI run on a shared runner | [stream-latency.txt](docs/evidence/stream-latency.txt), [run 50724356925](https://github.com/hemaaanth/openui-unreal/actions/runs/50724356925) |
| Terminal example | Green on Linux, macOS, Windows (MSVC 19.44 and 19.52) | [run 50698525546](https://github.com/hemaaanth/openui-unreal/actions/runs/50698525546) at `6869882` (timings below), [run 50704228396](https://github.com/hemaaanth/openui-unreal/actions/runs/50704228396) at `efe84fa` (8 of 8 jobs). CI does not build Unreal |
| Unreal 5.9 world renderer | Linux, UE 5.9.0, at `52cefc9`: build and link pass (28 of 28 actions, four modules). 8 of 8 automation tests pass. World video captured on an NVIDIA L4. Not tested on macOS or Windows | [build log](docs/evidence/unreal-world-build.log), [tests and capture log](docs/evidence/unreal-world.txt), [world.mp4](docs/media/world.mp4), [docs/world.md](docs/world.md) |
| Unreal 5.9 Slate/UMG screen and 3D room | First built, tested (5 of 5) and captured at `a2e18e0` and `3196f33`. Captured again at `52cefc9` with the same five script markers | [build log](docs/evidence/unreal-build.log), [test summary](docs/evidence/unreal-tests.txt), [capture log](docs/evidence/unreal-capture.txt), [room.mp4](docs/media/room.mp4), [flat.mp4](docs/media/flat.mp4), [docs/unreal.md](docs/unreal.md) |

Each build, test, conformance, timing and video result in this file has a row in the [claims ledger](docs/claims-ledger.md) with the command that produced it.

## Why `openui-unreal` for the Renderer (Firestarter) track

The track asks for OpenUI in a new place. Here that place is Unreal Engine 5.9. The answer is drawn as native Slate widgets and also as actors in the level. The table maps the three rubric lines to rows of the [claims ledger](docs/claims-ledger.md).

| Rubric line | What this repository shows | Ledger rows |
| --- | --- | --- |
| Spec coverage | The C++20 core implements OpenUI Lang 1.3.0. It passes 71 of 71 unmodified upstream fixtures: 59 Level 1 checks and 12 Level 2 checks, in eight areas (grammar, streaming, entry, evaluation, editing, errors, state, actions). The fixture runner fails when the expected output is wrong | 1, 2, 3 |
| Streaming quality | The differential oracle cuts 90 inputs at every byte offset. 32,490 comparisons against the official `@openuidev/lang-core@1.3.0`, 0 mismatches. In Unreal, widgets and world actors appear while the bytes arrive. Focus, typed text and scroll position survive later bytes. Both button presses in the world demo happen before the stream ends. The core takes a median of 0.25 ms for one push plus a full snapshot read on a 200-statement answer (95th percentile 0.48 ms, Linux CI runner, no drawing) | 4, 5, 6, 7, 11, U5, W4, W5 |
| The code | One engine-free core with no Unreal dependency. It builds without exceptions or RTTI, with warnings as errors, on GCC, Clang, AppleClang and two MSVC versions. The Unreal plugin adds `UOpenUIWorldRenderer`, Blueprint-extensible `UOpenUIWorldBinding` objects and `UOpenUIAnchorComponent`. One session drives the Slate panel and the level at the same time. No webview and no JavaScript runtime. MIT license, no Epic source or assets | 8, 9, 10, U6, W1, W2, W3, W7, W8 |

What the world renderer adds to a screen in the level:

- A `BarChart` becomes lit meshes on four piers. A `LineChart` becomes a ribbon in the air. A `Callout` changes real lights in the level. A shadow-casting key light illuminates all of it.
- A `Metric` is attached to a moving actor through an anchor and travels with it.
- A `Button` in the answer starts gameplay. Gameplay writes a tool result back into the same answer through `UOpenUIView::SetToolResult`.

Plain statement on components: the Unreal renderers draw the 18 components of the [demo library](examples/shared/demo-library.json), and the world demo adds 3 of its own. This is not the full default OpenUI component set.

On 20 December 2026 at 22:42 ET the public entry list of the buildathon showed no other Unreal Engine entry. This is a manual check of a list that changes. It has no ledger row.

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

### Push latency

```sh
./build/ci/core/openui-stream spec/fixtures/1.0/library.json --bench
```

The two `latency:` lines time one `push()` plus one full `snapshot()` on a generated answer with 200 statements (7,829 bytes). Each chunk size gets 20 measured passes. [CI run 50724356925](https://github.com/hemaaanth/openui-unreal/actions/runs/50724356925) measured:

| Runner and compiler | Chunk | p50 (ms) | p95 (ms) |
| --- | ---: | ---: | ---: |
| Linux, GCC 15.2 | 1 byte | 0.251 | 0.481 |
| Linux, GCC 15.2 | 16 bytes | 0.255 | 0.483 |
| macOS arm64, AppleClang 21 | 1 byte | 0.308 | 0.825 |
| Windows, MSVC 19.52 | 1 byte | 0.475 | 0.890 |
| Windows 2022, MSVC 19.44 | 1 byte | 0.388 | 0.721 |

These times cover parsing, evaluation and JSON encoding of the whole tree. They do not include drawing. They come from one CI run on shared runners, and CI sets no timing threshold. Do not compare them directly with figures from other projects that include rendering. The exact lines are in [docs/evidence/stream-latency.txt](docs/evidence/stream-latency.txt). The method is in [docs/conformance.md](docs/conformance.md).

## Unreal Engine 5.9: the world renderer

A screen in a 3D room is still a screen. The world renderer maps the nodes of a streamed answer to actors and components in the level. See [docs/world.md](docs/world.md) for the API, the run command and the steps to add a binding in Blueprint or C++.

- `UOpenUIWorldRenderer` is an actor component in the `OpenUIRuntime` module. `SOpenUIView` owns the core session, applies the Slate patches, and then gives the parsed tree to the world renderer.
- The renderer matches nodes by key and component type. Each match gets a `UOpenUIWorldBinding` object with `Bind`, `Update` and `Unbind` events. You can write a binding in Blueprint or in C++.
- A node names an anchor. An anchor is a `UOpenUIAnchorComponent` on any actor. An anchor on a moving actor carries its signs with it.
- `UOpenUIView::SetToolResult` lets gameplay write a tool result into the session. The answer then changes on screen and in the world.

The demo is a harbour table. The [recorded answer](unreal/OpenUIRoom/Content/World/world.oui) has 17 lines. These are 10 of them. The excerpt leaves out the title, the sector text, the `zone` string, the `docks` row and the first three `Beacon` lines. `...` shortens the two chart lines:

```
root = Stack([title, sector, docks, cargo, gust, alert, range, dispatch, log], "column", "s")
delta = Beacon("D4", "D4", "watch")
cargo = BarChart(["A1","B2","C3","D4"], [Series("Deck load   /   %", [32, 63, 44, 92])], ...)
gust = LineChart([...], [Series("Gusts   /   kn", [12, 16, 13, 22, 19, 29, 38])], ...)
flight = Query("telemetry", {}, {distance: 360, severity: "critical", title: "Crosswind at D4", body: "Inspect the outer mooring."})
alert = Callout(flight.severity, flight.title, flight.body, "D4")
range = Metric("Drone", "Drone 07", flight.distance, "m")
dispatch = Button(flight.distance == 0 ? "Send all clear" : "Dispatch drone", flight.distance == 0 ? @ToAssistant("D4 inspected. Mooring secure.") : Action([@Run(flight), @Dispatch("D4")]), "primary")
log = TextContent(radio, "small", "Drone")
radio = "Lifting off. South channel clear. Passing container cranes. Approaching D4. Checking mooring. Line secured."
```

What the capture log shows, with video time = script frame / 30:

| Time | Event in the log | What you see |
| ---: | --- | --- |
| 6.8 s to 9.0 s | Four `Beacon` bindings at anchors `A1` to `D4` | A lit marker and a name plate on each berth |
| 9.7 s | `BarChart` binding | Load bars grow on the four piers while the digits arrive |
| 14.6 s | `LineChart` binding | The wind ribbon draws itself above the quay |
| 21.8 s | `Callout` binding, then `alert=critical` | A red light at D4, a red bar and a world sign `Crosswind at D4` |
| 22.9 s | `Metric` binding at anchor `Drone` | The drone carries its distance: `Drone 07 360 m` |
| 26.3 s | `Dispatch target=D4` at byte 1,214 of 1,322, then `unit=moving` | The scripted press on `Dispatch drone` starts the flight |
| 27.6 s to 33.7 s | `tool_result` writes, distance 359 to 0 | The drone flies along the piers. The streamed sentences and the falling distance travel with it and also update the Slate panel |
| 33.7 s | `arrived`, `alert=resolved`, `ToAssistant` at byte 1,307 | A cyan pulse clears the alarm. The second scripted press sends `D4 inspected. Mooring secure.` to the host |

Both button presses happen before the stream ends.

| Check | Result | Evidence |
| --- | --- | --- |
| Build and link | `scripts/colab/build.sh` at `52cefc9`: 28 of 28 actions, `Result: Succeeded`, `OPENUI_BUILD_OK` | [unreal-world-build.log](docs/evidence/unreal-world-build.log) |
| Automation tests | `scripts/colab/test.sh` at `52cefc9`: `OPENUI_TESTS passed=8 failed=0`. Five `OpenUI.Stream` tests and three `OpenUI.World` tests (`Growth`, `Placement`, `Feedback`). Null RHI, no pixel check | [unreal-world.txt](docs/evidence/unreal-world.txt) |
| World video | `scripts/colab/capture.sh world` at `52cefc9`: `OPENUI_CAPTURE_OK world.mp4`, Vulkan on the NVIDIA L4. H.264, 1920 × 1080, 30 fps, 1,170 frames, 39.0 s | [world.mp4](docs/media/world.mp4), [unreal-world.txt](docs/evidence/unreal-world.txt) |
| Wall screen and flat screen still work | `scripts/colab/capture.sh both` at `52cefc9`: both modes print the same five script markers as the first captures | [unreal-world.txt](docs/evidence/unreal-world.txt) |

| Bars grow | Critical alert | Drone in flight | Alert cleared |
| --- | --- | --- | --- |
| [![Load bars growing on the piers](docs/media/world-bars.jpg)](docs/media/world-bars.jpg) | [![Red alarm light at berth D4](docs/media/world-critical.jpg)](docs/media/world-critical.jpg) | [![The drone carries the streamed text and the distance](docs/media/world-flight.jpg)](docs/media/world-flight.jpg) | [![Final wide view after the alert clears](docs/media/world-final.jpg)](docs/media/world-final.jpg) |

One frame per second: [contact sheet 1](docs/media/world-sheet-1.jpg), [contact sheet 2](docs/media/world-sheet-2.jpg).

Plain limits of the world demo:

- The answer is a recorded file and the two button presses are scripted. The drone route is local game code. The distance is a simulated reading.
- The recording is fed by a table of byte cues. The cues pace the drone's sentences. The drone position does not trigger them. The script aligns the last cue with the arrival.
- The bar binding colours a bar as a warning from 80 upward. This is renderer policy (`WarnAt`, editable), not part of the answer.
- `Beacon`, `Metric`, `Callout` and the `Dispatch` action are defined by the demo's [world library](unreal/OpenUIRoom/Content/World/world-library.json). They are not part of a standard OpenUI component set.
- The three world tests check bindings, anchors and the feedback loop. They do not check pixels. The video was reviewed by eye from frames.
- The geometry is made at run time from `/Engine/BasicShapes` meshes, the basic shape material, the engine widget material and engine lights. The repository has no art assets.

## Unreal Engine 5.9: Slate/UMG screen and 3D room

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
| `examples/terminal/` | Terminal renderer |
| `unreal/` | Unreal Engine 5.9 plugin (`OpenUIRuntime` with the world renderer, `OpenUIEditor`, `OpenUITests`) and the sample project with the harbour and the 3D room |
| `docs/` | Conformance report, Unreal notes, claims ledger, evidence logs (`docs/evidence/`), videos and stills (`docs/media/`) |

## License

MIT. See [LICENSE](LICENSE). OpenUI fixtures and ported language logic come from [thesysdev/openui](https://github.com/thesysdev/openui) under MIT; see [NOTICE](NOTICE). Unreal Engine is a trademark of Epic Games, Inc. This project is not affiliated with Epic Games or Thesys.
