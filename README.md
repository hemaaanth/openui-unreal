# openui-unreal

**One streamed OpenUI Lang answer builds a working 3D scene in Unreal Engine 5.9.** Native Slate widgets and world actors appear while the bytes arrive. No webview. No JavaScript runtime.

[![A harbour model in Unreal. Bars, a wind ribbon, an alarm light and a drone are driven by one streamed OpenUI Lang answer](docs/media/world-preview.gif)](docs/media/world.mp4)

[![A lit globe in Unreal with stations and route arcs. A Slate switch and slider in the streamed answer filter the routes and turn the globe](docs/media/globe-preview.gif)](docs/media/globe.mp4)

**What changes live, before the stream ends.** In the globe demo a native Slate `Switch` hides six relay arcs (9 of 9 routes become 3 of 9) and brings them back. A native Slate `Slider` then turns the globe from −24° to 84° and back to −9°. All 71 scripted edits arrive before the last byte of the answer. In the harbour demo a `Button` press dispatches a drone, and the game writes the drone distance back into the same answer.

- **One streamed answer builds a working 3D scene.** Chart values grow into lit bars, a metric travels with a moving drone and an alert turns a berth light red.
- **Interact while the answer is still arriving.** A native Slate switch filters route arcs and a slider turns the globe before the stream ends.
- **71 of 71 upstream language fixtures pass.** The engine-free C++20 core also matches the reference runtime `@openuidev/lang-core@1.3.0` in 32,490 differential comparisons, with 0 mismatches.
- **Native from parser to pixels.** The same C++ core drives terminal output, Slate/UMG screens and Unreal world actors, without a webview or a JavaScript runtime.
- **Evidence you can re-run.** The repository has the automation tests, the captured Unreal footage, the build logs and a repeatable differential oracle.

## Judge guide: three steps

1. **Watch, with sound.** [world-with-audio.mp4](docs/media/world-with-audio.mp4) (39 s, the harbour) and [globe-with-audio.mp4](docs/media/globe-with-audio.mp4) (26 s, the globe). In the globe video the switch goes off at 12.2 s and the slider moves from 15.7 s. The byte counter at the top of the Slate panel shows that the answer is still arriving.
2. **Check the language.** [tools/oracle/report.json](tools/oracle/report.json) has the 32,490 comparisons against the reference runtime, with 0 mismatches. [docs/conformance.md](docs/conformance.md) has the 71 fixtures.
3. **Check the engine run.** [docs/evidence/unreal-globe.txt](docs/evidence/unreal-globe.txt) has the 10 of 10 automation tests and every scripted edit with its frame and byte offset. Every other result has a row in the [claims ledger](docs/claims-ledger.md).

## Three renderers, one core

OpenUI Lang 1.3.0 in C++20, with no engine dependency, and three renderers built on it:

1. **An Unreal Engine 5.9 world renderer (built, tested and captured on Linux).** One streamed OpenUI Lang answer drives real 3D actors. `BarChart` values grow as lit bars on the piers of a harbour model. A `LineChart` draws a wind ribbon above the quay. A `Callout` turns the light at one berth red. A `Button` press dispatches a drone. The game writes the drone distance back into the answer, and the drone carries the streamed text with it. The same session also feeds a small Slate panel.
2. **An Unreal Engine 5.9 Slate/UMG screen (built, tested and captured on Linux).** The same plugin streams an answer onto a wall screen in a small 3D room, or onto a flat screen, and builds native widgets piece by piece.
3. **A terminal app (verified in CI).** It builds and replays recorded OpenUI Lang streams in about a minute on Linux, macOS and Windows.

All three read the same streamed OpenUI Lang text and use the same engine-free C++20 core. No webview and no JavaScript runtime is involved.

The harbour preview at the top is a small GIF (9 fps, 640 px wide, 2.2 times faster, without about the first 7 s) made from [docs/media/world.mp4](docs/media/world.mp4), the full capture (39 s, 30 fps, 1920 × 1080). The capture replays a recorded stream with scripted input, so every run gives the same result. The wall screen and flat screen captures are [docs/media/room.mp4](docs/media/room.mp4) and [docs/media/flat.mp4](docs/media/flat.mp4).

The globe preview is a GIF (9 fps, 640 px wide, 2 times faster, from second 3) made from [docs/media/globe.mp4](docs/media/globe.mp4), the full capture (26 s, 30 fps, 1920 × 1080).

[world-with-audio.mp4](docs/media/world-with-audio.mp4) and [globe-with-audio.mp4](docs/media/globe-with-audio.mp4) have the same video stream as the silent captures, plus a music and sound-effect track generated with [ElevenLabs](https://elevenlabs.io).

## Status

| Part | State | Proof |
| --- | --- | --- |
| C++20 core | 71 of 71 spec fixtures pass (59 Level 1, 12 Level 2) | [docs/conformance.md](docs/conformance.md), CI |
| Differential oracle | 32,490 comparisons, 0 mismatches against `@openuidev/lang-core@1.3.0` | [tools/oracle/report.json](tools/oracle/report.json), CI |
| Core push latency | 200-statement answer, one-byte pushes, Linux GCC 15.2: median 0.25 ms, 95th percentile 0.48 ms per push with a full snapshot read. Core only, no drawing | [stream-latency.txt](docs/evidence/stream-latency.txt), [run 50724356925](https://github.com/hemaaanth/openui-unreal/actions/runs/50724356925) |
| Terminal example | Green on Linux, macOS, Windows (MSVC 19.44 and 19.52) | [run 50698525546](https://github.com/hemaaanth/openui-unreal/actions/runs/50698525546) at `6869882` (timings below), [run 50704228396](https://github.com/hemaaanth/openui-unreal/actions/runs/50704228396) at `efe84fa` (8 of 8 jobs) |
| Unreal 5.9 world renderer | Linux, UE 5.9.0, at `52cefc9`: build and link pass (28 of 28 actions, four modules). 8 of 8 automation tests pass. World video captured on an NVIDIA L4 | [build log](docs/evidence/unreal-world-build.log), [tests and capture log](docs/evidence/unreal-world.txt), [world.mp4](docs/media/world.mp4), [docs/world.md](docs/world.md) |
| Unreal 5.9 globe demo and six Slate controls | Linux, UE 5.9.0, at `d183051`: build and link pass (36 of 36 actions). 10 of 10 automation tests pass. Globe video captured on an NVIDIA L4 | [build log](docs/evidence/unreal-globe-build.log), [tests and capture log](docs/evidence/unreal-globe.txt), [globe.mp4](docs/media/globe.mp4), [docs/world.md](docs/world.md) |
| Unreal 5.9 Slate/UMG screen and 3D room | First built, tested (5 of 5) and captured at `a2e18e0` and `3196f33`. Captured again at `52cefc9` with the same five script markers | [build log](docs/evidence/unreal-build.log), [test summary](docs/evidence/unreal-tests.txt), [capture log](docs/evidence/unreal-capture.txt), [room.mp4](docs/media/room.mp4), [flat.mp4](docs/media/flat.mp4), [docs/unreal.md](docs/unreal.md) |

Each build, test, conformance, timing and video result in this file has a row in the [claims ledger](docs/claims-ledger.md) with the command that produced it.

## Why `openui-unreal` for the Renderer (Firestarter) track

The track asks for OpenUI in a new place. Here that place is Unreal Engine 5.9. The answer is drawn as native Slate widgets and also as actors in the level. The table maps the three rubric lines to rows of the [claims ledger](docs/claims-ledger.md).

| Rubric line | What this repository shows | Ledger rows |
| --- | --- | --- |
| Spec coverage | The C++20 core implements OpenUI Lang 1.3.0. It passes 71 of 71 unmodified upstream fixtures: 59 Level 1 checks and 12 Level 2 checks, in eight areas (grammar, streaming, entry, evaluation, editing, errors, state, actions). The fixture runner fails when the expected output is wrong | 1, 2, 3 |
| Streaming quality | The differential oracle cuts 90 inputs at every byte offset. 32,490 comparisons against the official `@openuidev/lang-core@1.3.0`, 0 mismatches. In Unreal, widgets and world actors appear while the bytes arrive. Focus, typed text and scroll position survive later bytes. Both button presses in the world demo happen before the stream ends. The core takes a median of 0.25 ms for one push plus a full snapshot read on a 200-statement answer (95th percentile 0.48 ms, Linux CI runner, no drawing) | 4, 5, 6, 7, 11, U5, W4, W5 |
| The code | One engine-free core with no Unreal dependency. It builds with warnings as errors on GCC, Clang, AppleClang and two MSVC versions. CI also runs the 71 fixtures with `-fno-exceptions -fno-rtti` on Linux. The Unreal plugin adds `UOpenUIWorldRenderer`, Blueprint-extensible `UOpenUIWorldBinding` objects and `UOpenUIAnchorComponent`. One session drives the Slate panel and the level at the same time. No webview and no JavaScript runtime. MIT license, no Epic source or assets | 8, 9, 10, U6, W1, W2, W3, W7, W8 |

What the world renderer adds to a screen in the level:

- A `BarChart` becomes lit meshes on four piers. A `LineChart` becomes a ribbon in the air. A `Callout` changes real lights in the level. A shadow-casting key light illuminates all of it.
- A `Metric` is attached to a moving actor through an anchor and travels with it.
- A `Button` in the answer starts gameplay. Gameplay writes a tool result back into the same answer through `UOpenUIView::SetToolResult`.

- A `Switch` and a `Slider` in the answer are bound to `$state`. An edit filters route arcs and turns a globe in the level in the same frame, while the stream is still arriving.

Components: the Unreal renderers draw the 25 components of the [demo library](examples/shared/demo-library.json). Six of them are native Slate controls and data widgets added for the globe demo: `Slider`, `Switch`, `CheckBox`, `Tabs` (with `TabItem`), `Progress` and `PieChart`. The two world demos add 6 world components (`Metric`, `Beacon`, `Callout`, `Globe`, `GeoPin`, `RouteArc`). A game adds its own with a `UOpenUIWorldBinding` in Blueprint or C++.

## Quick start: terminal

You need CMake 3.21 or later and a C++20 compiler.

```sh
cmake --preset release && cmake --build --preset release && ./build/release/examples/terminal/openui-term --library examples/shared/demo-library.json --stream examples/shared/streams/hero.oui
```

With Visual Studio the executable is `build/release/examples/terminal/Release/openui-term.exe`.

Measured configure, build and replay time on GitHub-hosted runners, `main` at `6869882` ([run 50698525546](https://github.com/hemaaanth/openui-unreal/actions/runs/50698525546)): Ubuntu 13.73 s, macOS 14.70 s, Windows latest 57.97 s, Windows 2022 33.74 s.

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

So 21,660 comparisons are C++ against JS. The other 10,830 check the reference against itself. Errors are compared by code and statement ID. The Level 2 fixtures cover interactions. The method and the normalisation rules are in [docs/conformance.md](docs/conformance.md).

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

These times cover parsing, evaluation and JSON encoding of the whole tree, without drawing. The exact lines are in [docs/evidence/stream-latency.txt](docs/evidence/stream-latency.txt). The method is in [docs/conformance.md](docs/conformance.md).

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
| Automation tests | `scripts/colab/test.sh` at `52cefc9`: `OPENUI_TESTS passed=8 failed=0`. Five `OpenUI.Stream` tests and three `OpenUI.World` tests (`Growth`, `Placement`, `Feedback`), run headless (Null RHI) | [unreal-world.txt](docs/evidence/unreal-world.txt) |
| World video | `scripts/colab/capture.sh world` at `52cefc9`: `OPENUI_CAPTURE_OK world.mp4`, Vulkan on the NVIDIA L4. H.264, 1920 × 1080, 30 fps, 1,170 frames, 39.0 s | [world.mp4](docs/media/world.mp4), [unreal-world.txt](docs/evidence/unreal-world.txt) |
| Wall screen and flat screen still work | `scripts/colab/capture.sh both` at `52cefc9`: both modes print the same five script markers as the first captures | [unreal-world.txt](docs/evidence/unreal-world.txt) |

| Bars grow | Critical alert | Drone in flight | Alert cleared |
| --- | --- | --- | --- |
| [![Load bars growing on the piers](docs/media/world-bars.jpg)](docs/media/world-bars.jpg) | [![Red alarm light at berth D4](docs/media/world-critical.jpg)](docs/media/world-critical.jpg) | [![The drone carries the streamed text and the distance](docs/media/world-flight.jpg)](docs/media/world-flight.jpg) | [![Final wide view after the alert clears](docs/media/world-final.jpg)](docs/media/world-final.jpg) |

One frame per second: [contact sheet 1](docs/media/world-sheet-1.jpg), [contact sheet 2](docs/media/world-sheet-2.jpg).

How the demo is built:

- The answer is a recorded file and the two button presses are scripted, so the capture is reproducible. The drone route is game code. The game simulates the flight and writes the distance back into the answer.
- The bar binding colours a bar as a warning from 80 upward. This is renderer policy (`WarnAt`, editable), not part of the answer.
- `Beacon`, `Metric`, `Callout` and the `Dispatch` action are defined by the demo's [world library](unreal/OpenUIRoom/Content/World/world-library.json). They show how a game adds its own components and actions.
- The three world tests check bindings, anchors and the feedback loop.
- The geometry is made at run time from `/Engine/BasicShapes` meshes, the basic shape material, the engine widget material and engine lights. The repository has no art assets.

## Unreal Engine 5.9: the globe and six Slate controls

The second world demo is a relay network on a globe. One streamed answer builds the globe, eight stations and nine routes in the level. The same answer builds a Slate panel with live controls beside it. The controls are bound to `$state` in the answer, so an edit changes the 3D world in the same frame.

| Backbone only | All nine routes | Turned east | End of stream |
| --- | --- | --- | --- |
| [![The switch is off. Three backbone arcs stay and the progress bar shows 3 of 9](docs/media/globe-backbone.jpg)](docs/media/globe-backbone.jpg) | [![All nine route arcs over the Atlantic stations](docs/media/globe-network.jpg)](docs/media/globe-network.jpg) | [![The slider is at 84 and the globe shows Mumbai and Singapore](docs/media/globe-east.jpg)](docs/media/globe-east.jpg) | [![Final view with the full network and the Slate panel](docs/media/globe-final.jpg)](docs/media/globe-final.jpg) |

One frame per second: [contact sheet 1](docs/media/globe-sheet-1.jpg), [contact sheet 2](docs/media/globe-sheet-2.jpg). The full capture is [docs/media/globe.mp4](docs/media/globe.mp4).

- Six new native Slate components: `Slider`, `Switch`, `CheckBox`, `Tabs` (with `TabItem`), `Progress` and `PieChart`. `Slider`, `Switch`, `CheckBox` and `Tabs` write their value to a `$state` variable in the core session.
- `UOpenUIView::SetControlValue` is callable from Blueprint and C++. It edits a control by name through the same session path as a user edit. Gameplay code, tests and the capture script use it.
- Three world bindings in the game module. `Globe` turns a lit sphere with a grid and a simplified map, and its children turn with it. `GeoPin` places a station by latitude and longitude. `RouteArc` raises a path above a great circle.

The [recorded answer](unreal/OpenUIRoom/Content/World/globe.oui) has 33 lines. These six carry the interaction. `...` shortens the child list:

```
earth = Globe($lon * 1, [nyc, lis, dkr, ...])
enabled = $routes == true || $routes == "true"
hop = RouteArc(41, -74, 39, -9, enabled, "relay")
filter = Switch("routes", "Show relay links", $routes)
bearing = Slider("lon", -90, 120, 3, $lon, "Longitude")
load = Progress(enabled ? 9 : 3, 9, "Visible routes")
```

The capture log gives the frame of each event. Time is the frame number divided by 30. The stream has 1,853 bytes.

| Time | Log event | What you see |
| --- | --- | --- |
| 0.0 s | `Globe` binding at byte 248 | The lit globe appears with its grid and map |
| 1.0 s to 3.8 s | Eight `GeoPin` bindings | The stations light up one by one, from New York to Singapore |
| 4.2 s to 7.5 s | Nine `RouteArc` bindings, `visible=9` | Three gold backbone arcs and six cyan relay arcs rise over the globe |
| 12.2 s | `$routes` = `false` at byte 1,668, then `visible=3` | The scripted input turns the `Switch` off. Six relay arcs leave the globe in the same frame and `Progress` shows 3 / 9 |
| 14.3 s | `$routes` = `true` at byte 1,700, then `visible=9` | The `Switch` goes back on. All nine arcs return and `Progress` shows 9 / 9 |
| 15.7 s to 19.2 s | `$lon` from -21 to 84 in steps of 3, bytes 1,720 to 1,772. `target=84 yaw=84.0` at 19.7 s | The script drags the `Slider` east. The globe, its stations and its arcs turn to Mumbai and Singapore |
| 20.3 s to 23.3 s | `$lon` from 81 back to -9, bytes 1,789 to 1,834 | The `Slider` moves west and the globe turns back to the Atlantic stations |
| 25.3 s | `bytes=1853 visible=9 target=-9 yaw=-9.0` | The whole answer has arrived. The globe rests at longitude -9 with all nine routes |

All 71 scripted edits (2 on the `Switch`, 69 on the `Slider`) happen before the last byte of the stream arrives. The Slate panel keeps streaming its briefing text during every edit.

| Check | Result | Evidence |
| --- | --- | --- |
| Build and link | `scripts/colab/build.sh` at `d183051`: 36 of 36 actions, `Result: Succeeded`, `OPENUI_BUILD_OK` | [unreal-globe-build.log](docs/evidence/unreal-globe-build.log) |
| Automation tests | `scripts/colab/test.sh` at `d183051`: `OPENUI_TESTS passed=10 failed=0`. The eight earlier tests plus `OpenUI.Slate.Controls` and `OpenUI.World.Globe`, run headless (Null RHI) | [unreal-globe.txt](docs/evidence/unreal-globe.txt) |
| Globe video | `scripts/colab/capture.sh globe` at `d183051`: `OPENUI_CAPTURE_OK globe.mp4`, Vulkan on the NVIDIA L4. H.264, 1920 × 1080, 30 fps, 780 frames, 26.0 s | [globe.mp4](docs/media/globe.mp4), [unreal-globe.txt](docs/evidence/unreal-globe.txt) |
| CI | 8 of 8 jobs pass at `d183051`. The core is unchanged | [run 50736629490](https://github.com/hemaaanth/openui-unreal/actions/runs/50736629490) |
| Earlier demos | `capture.sh world`, `room` and `flat` at `d183051` all end with `OPENUI_CAPTURE_OK`. The new `world.mp4` and `flat.mp4` match the published files byte for byte (same SHA-256) | [unreal-globe-regression.txt](docs/evidence/unreal-globe-regression.txt) |
How the demo is built:

- The answer is a recorded file and the control edits are scripted, so the capture is reproducible. The station labels, the traffic numbers and the network are illustrative.
- `OpenUI.World.Globe` checks the switch, the slider, the actor positions and that actors keep their identity while more chunks arrive. `OpenUI.Slate.Controls` checks the six Slate components.
- The geometry is made at run time from the `/Engine/BasicShapes` sphere and cube and the basic shape material. The repository has no art assets.

## Unreal Engine 5.9: Slate/UMG screen and 3D room

See [docs/unreal.md](docs/unreal.md) for the build, test and capture commands. The build, test and capture results below come from one Colab L4 VM (Ubuntu 24.04) with Epic's prebuilt UE 5.9.0 Linux editor (changelist `61469031`). The compile-only source check is a separate, earlier run against engine source headers.

| Check | Result | Evidence |
| --- | --- | --- |
| Build and link | `scripts/colab/build.sh` at `a2e18e0`: 29 of 29 actions, Clang 20.1.8, `Result: Succeeded`, `OPENUI_BUILD_OK`. Modules linked: `OpenUIRuntime`, `OpenUIEditor`, `OpenUITests`, `OpenUIRoom` | [unreal-build.log](docs/evidence/unreal-build.log) |
| Automation tests | `scripts/colab/test.sh` at `3196f33`: `OPENUI_TESTS passed=5 failed=0`, run headless (Null RHI) | [unreal-tests.txt](docs/evidence/unreal-tests.txt) |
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

The build and the videos used commit `a2e18e0`. The test run used `3196f33`. Between the two commits only `scripts/colab/test.sh` and `docs/unreal.md` changed, so the tested binaries are the ones built from `a2e18e0`.

Scope and requirements:

- **Unreal target: Linux with UE 5.9.0.** Built, tested and captured with Epic's prebuilt Linux editor on an NVIDIA L4 (Vulkan).
- **Reproducible demos.** The demos replay recorded streams with scripted input. They need no network and no model key.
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

MIT. See [LICENSE](LICENSE). OpenUI fixtures and ported language logic come from [thesysdev/openui](https://github.com/thesysdev/openui) under MIT; see [NOTICE](NOTICE). The music and sound effects in `world-with-audio.mp4` and `globe-with-audio.mp4` were generated with ElevenLabs. Unreal Engine is a trademark of Epic Games, Inc. This project is not affiliated with Epic Games or Thesys.
