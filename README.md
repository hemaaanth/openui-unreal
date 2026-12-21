# openui-unreal

OpenUI Lang 1.3.0 in C++20, with no engine dependency, and two renderers built on it:

1. **A terminal app (verified in CI).** It builds and replays recorded OpenUI Lang streams in about a minute on Linux, macOS and Windows.
2. **An Unreal Engine 5.9 plugin (source and compile-only check).** It is designed to stream recorded OpenUI Lang onto a wall screen in a small 3D room, or onto a flat screen, and to build native Slate/UMG widgets piece by piece. All 16 C++ files compile against the UE 5.9.0 source headers. Linking, Unreal tests and video capture are pending; they need a built UE 5.9 Linux engine.

Both renderers read the same streamed OpenUI Lang text and use the same engine-free C++20 core.

## Status

| Part | State | Proof |
| --- | --- | --- |
| C++20 core | 71 of 71 spec fixtures pass (59 Level 1, 12 Level 2) | [docs/conformance.md](docs/conformance.md), CI |
| Differential oracle | 32,490 comparisons, 0 mismatches against `@openuidev/lang-core@1.3.0` | [tools/oracle/report.json](tools/oracle/report.json), CI |
| Terminal example | Green on Linux, macOS, Windows (MSVC 19.44 and 19.52) | [CI run on `main`](https://github.com/hemaaanth/openui-unreal/actions/runs/50698525546) |
| Unreal 5.9 plugin and 3D room | Source in `unreal/`. **Compile-only check passed:** 16 of 16 C++ files compile against the UE 5.9.0 source headers. **Not linked. Not run.** Unreal tests and videos are pending; see [docs/unreal.md](docs/unreal.md) | [docs/evidence/unreal-source-check.log](docs/evidence/unreal-source-check.log), [docs/claims-ledger.md](docs/claims-ledger.md) |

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

See [docs/unreal.md](docs/unreal.md) for the build, test and capture commands. **Status: compile-only.** All 16 C++ files of the plugin and the room project compile against the Unreal Engine 5.9.0 source headers (tag `5.9.0-release`, commit `3eff677`). The check runs UnrealBuildTool and UnrealHeaderTool with the engine's bundled Clang 20.1.8 and Unreal's default warning settings for `BuildSettingsVersion.V8`. The log is in [docs/evidence/unreal-source-check.log](docs/evidence/unreal-source-check.log). A negative control (one `static_assert(false)` added to one file) makes the check fail on that file only.

**The Unreal code is not linked and not run.** No editor start, no automation test run, no video. Each line below states the design and the test intent until [docs/claims-ledger.md](docs/claims-ledger.md) marks it Verified.

- The plugin is in `unreal/Plugins/OpenUI`. Modules: `OpenUIRuntime`, `OpenUIEditor`, `OpenUITests`. All ship as source.
- The sample project is in `unreal/OpenUIRoom`. The camera stands in a small room made from basic engine shapes and lights. The answer streams onto a wall screen. The same widgets also run as a flat screen.
- A scripted input track moves the highlight, presses buttons, types and scrolls while text is still streaming. The automation tests are written to check that focus, typed text and scroll position are kept across updates. Result pending.

Plain limits:

- **The only Unreal target is Linux with UE 5.9.** Unreal on macOS and Windows is not tested.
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
| `docs/` | Conformance report, Unreal notes, claims ledger |

## License

MIT. See [LICENSE](LICENSE). OpenUI fixtures and ported language logic come from [thesysdev/openui](https://github.com/thesysdev/openui) under MIT; see [NOTICE](NOTICE). Unreal Engine is a trademark of Epic Games, Inc. This project is not affiliated with Epic Games or Thesys.
