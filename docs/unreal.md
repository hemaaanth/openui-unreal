# OpenUI for Unreal Engine 5.9

The target is the Epic prebuilt Linux editor. Run the sample uncooked with `-game`.
The sample reads a recorded OpenUI Lang answer from disk. It makes no model or network calls.
Input is scripted. The camera and room are built in C++.

## Verification status

| Check | Status |
| --- | --- |
| Compile-only source check (16 of 16 C++ files against UE 5.9.0 source headers) | Passed. Not linked, not run |
| Linux editor build | Pending |
| Slate automation with Null RHI | Pending |
| Wall screen rendering and scripted input | Pending |
| Flat screen rendering and scripted input | Pending |
| Video capture and GPU path | Pending |

`scripts/colab/gpu-setup.sh` was run on a Colab L4 with revision `85d7fee`.
The private EGL probe printed `OPENUI_GPU_PATH nvidia`. The device was an NVIDIA L4 with driver 580.82.07.
The fallback probe on revision `73e9d4b` printed `OPENUI_GPU_PATH lavapipe`.
Check the capture log before reporting the renderer. A successful probe alone cannot prove an Unreal capture.

No Unreal tests on Windows or macOS. No physical gamepad, VR, cooked build or packaged build tests.
The recordings are local fixtures. The renderer covers the shared demo library. Select cycles through choices on activation.
Charts draw grouped bars or straight line segments. Some optional style properties, including wrapping and chart variants, have no effect.

### Check the vendored core without Unreal

On Linux, Clang 14 compiled the plugin copy with exceptions and RTTI disabled.
The conformance test passed 71 of 71 fixtures. The session test passed.
These checks cover the core only. Run them from the repository root.

```bash
unreal/scripts/sync-core.sh --check
mkdir -p out/unreal-check
v=unreal/Plugins/OpenUI/Source/OpenUIRuntime/Private/Vendored
for test in conformance stream; do
    clang++ -std=c++20 -O1 -fno-exceptions -fno-rtti -Wall -Wextra -Wshadow -Werror \
        -I"$v/include" "$v"/src/*.cpp "core/tests/$test.cpp" -o "out/unreal-check/$test"
done
out/unreal-check/conformance spec/fixtures/1.0
out/unreal-check/stream spec/fixtures/1.0/library.json
```

## Use the plugin in a C++ project

Copy [OpenUI](../unreal/Plugins/OpenUI) to `YourProject/Plugins/OpenUI`. Keep the whole folder.
Enable OpenUI in the project. Add `OpenUIRuntime`, `Slate`, `SlateCore` and `UMG` to your module dependencies.
Rebuild the editor target. The core source and MIT notices travel with the plugin.
The editor preview and the sample tests also need the sample [Data](../unreal/OpenUIRoom/Content/Data) folder in `Content/Data`.

For a flat viewport, include `SOpenUIView.h`, `Engine/World.h` and `Engine/GameViewportClient.h`.
Run these lines in an actor after the viewport exists. Supply the library as an `FString` and chunks as UTF-8 byte arrays.

```cpp
auto View = SNew(SOpenUIView).LibraryJson(LibraryJson);
auto* Viewport = GetWorld()->GetGameViewport();
Viewport->AddViewportWidgetContent(View);
for (const auto& Bytes : Chunks) View->PushChunk(Bytes);
View->EndStream();
```

Keep the view for later chunks. Call `Reset()` before a new answer.
Remove it with `Viewport->RemoveViewportWidgetContent(View)`.
Use the game thread for every call.
Pass a map to `.Components(Registry)` to add a factory or replace a built-in one.
Each factory returns an `SOpenUIComponent`. Its `Apply` method receives the current children and bound value.
The view keeps the instance while the node key and component type stay the same.

## Use Blueprint

1. Add **OpenUI View** to a Widget Blueprint. Anchor it to fill the screen. Make it a variable.
2. Bind **On To Assistant**, **On Open Url**, **On Custom Action** and **On Stream State** as needed. The host decides which actions to allow.
3. Call **Play Recording** with the view, `Data/demo-library.json` and `Data/streams/hero.oui`. Paths start in `Content`.
4. Keep the returned player in a variable. Call **Advance** once per tick until it returns false.
5. Create the Widget Blueprint instance and use **Add to Viewport**. For a wall, use a world-space Widget Component.

For a host stream, call **Set Library Json**, **Push Chunk** for each byte array, then **End Stream**.
Use **Reset Stream** before replay. The **OpenUI Preview** editor tab reads the same project data.

## Build and run

**Source check passed on Colab (Ubuntu 24.04).** 16 of 16 translation units compiled against UE 5.9.0 source headers at `3eff677`.
The check used UnrealBuildTool, UnrealHeaderTool and bundled Clang 20.1.8.
No link, no editor run, no tests run, no video.
After `Setup.sh`, run `UE_SRC=/content/ue-src/UnrealEngine UE_USER=uebuilder scripts/colab/source-check.sh`.

On Colab, a cgroup path containing `/..` can crash the bundled .NET runtime.
For this case, `common.sh` uses GCC to build a shim that gives Unreal processes a clean cgroup path and mount list.

Run these commands from the repository root. Set `UE_ROOT` to the directory that contains `Engine`.
Use a writable project checkout and an installed engine accessible to the build user.
The Colab scripts use Ubuntu 24.04 packages. When launched as root, they prepare dependencies and switch to `UE_USER` for Unreal.
On a workstation, run as a regular user with the dependencies installed.

```bash
export UE_ROOT=/content/ue59/UnrealEngine-5.9-prebuilt
export UE_USER=uebuilder
unreal/scripts/sync-core.sh --check
scripts/colab/build.sh
scripts/colab/test.sh
scripts/colab/capture.sh
```

Run `unreal/scripts/sync-core.sh` after changes to `core/include`, `core/src` or `examples/shared`.
The check compares the vendored source, notices and project data with their originals.
The project finds the sibling plugin through `AdditionalPluginDirectories`.

To run the room on a Linux desktop, use a regular user and a working display.
Append `-OpenUIFlat` for the viewport version. The desktop view stays open when the script ends.

```bash
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PWD/unreal/OpenUIRoom/OpenUIRoom.uproject" -game -UseFixedTimeStep -FPS=30
```

## What the automation checks

`scripts/colab/test.sh` runs `OpenUI.` with `-game -nullrhi -unattended -nosplash -stdout`.
It disables the room timeline so only the test controls focus.
The tests use Slate virtual windows. They do not check pixels.
On Linux, exit code 1 requires a passing report and a TestExit log entry confirming an empty queue.
It records the exit code and the reason in `tests.txt`.

| Test under `OpenUI.Stream` | Assertions |
| --- | --- |
| Continuity | Focus a button. Send a D-pad event to the input. Type with Slate, move the caret and scroll. Check the same root, button and editor pointers after every remaining byte. Check focus, text, caret, scroll offset and the value received by the core. |
| Button | Check button focus after each byte. Press the gamepad accept key. Check the host message. Reset and replay the same keys. |
| Unknown | Check the visible warning when the core drops an unknown component. |
| Recovery | Feed `recovery.oui` one byte at a time. Check that the corrected text arrives. |
| Hero | Replay `hero.oui`. Edit the contact, change the watch and press the button. Check both fields in the handoff event. |

## Headless capture

Run `scripts/colab/gpu-setup.sh` to probe Vulkan separately. Capture runs this probe automatically.
The script tries the system NVIDIA ICD first. It can extract matching user-space libraries into the output directory.
It then tries an exact package match and finally Mesa lavapipe. It leaves the kernel driver alone.
The probe and Unreal run under the same user with the same ICD.
Use `OPENUI_FORCE_MESA=1 scripts/colab/capture.sh room` to select software rendering.

`scripts/colab/capture.sh room` and `scripts/colab/capture.sh flat` run one mode each. The default runs both.
The command requests 1920 × 1080 on NVIDIA or 1280 × 720 with low settings on lavapipe.
The timeline requests 960 frames at 30 ticks per second. It advances the recording by three bytes per tick after the opening hold.
The script sends gamepad keys and text through Slate. The caption shows the recorded byte count and focus key.
Unreal requests a PNG each tick and exits after capture. Flat mode includes the viewport UI.
The script checks the frame sequence and uses FFmpeg to encode H.264.
Each mode saves stills for the opening, mid-stream, typed input, button focus, scroll and ending.

Output defaults to `out/unreal`. Set `OPENUI_OUT` to change it.
Look for `build.log`, `errors.log`, `tests.txt`, the automation report, `gpu.txt`, `room.log`, `flat.log`, `room.mp4` and `flat.mp4`.
Each capture uses a new frame directory. Check the exit code and the final marker for each run.
The success markers are `OPENUI_BUILD_OK`, `OPENUI_TESTS passed=N failed=0` and `OPENUI_CAPTURE_OK <file>`.
