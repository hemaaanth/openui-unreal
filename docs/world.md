# OpenUI world renderer

A harbour operator sees a load bar on each pier and the same readings in a Slate panel.
A scripted button press dispatches a drone to D4. The game writes the distance back to the OpenUI session.
The distance and the latest sentence travel with the drone. The panel keeps the full transcript.
The drone leaves a lit route on the water. On arrival a cyan pulse travels across the berths.

The input is a [recorded answer](../unreal/OpenUIRoom/Content/World/world.oui) and a script.
The drone follows a local route. The distance is a simulated reading in metres.
The host handles the `ToAssistant` event locally. There is no network call.

## Run the harbour

Use the [Linux build instructions](unreal.md#build-and-run) for the uncooked UE 5.9 editor.
From the repository root, run the following command on a desktop.

```bash
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PWD/unreal/OpenUIRoom/OpenUIRoom.uproject" -game -OpenUIWorld -UseFixedTimeStep -FPS=30
```

For headless capture, run `scripts/colab/capture.sh world`.
The script requests 1,170 frames at 30 fps for a 39 second video.
It saves `world.mp4`, `world.log` and nine PNG stills under `out/unreal`.
Use `all` for room, flat and world. Use `both` for room and flat.

The [stage](../unreal/OpenUIRoom/Source/OpenUIRoom/OpenUIHarbour.cpp) advances the recording by byte ranges.
It slows down over chart numbers so the first digit can move a bar.
The log references `radio` before its text arrives. This gives the sign its anchor before the first character streams.
The byte offsets refer to the checked-in recording. Update the cues in `FeedRecording` if the bytes change.

| Script frame | What to look for |
| ---: | --- |
| 15 | Harbour table before the first byte |
| 295 | Four named beacons |
| 405 | Load bars growing on the piers |
| 575 | Wind ribbon above the rear quay |
| 695 | Critical alert and a camera move toward D4 |
| 764 | Focus on Dispatch drone |
| 790 | Scripted gamepad press |
| 901 | Flight, streaming callout and distance updates |
| 1011 | Arrival and the scripted all-clear press |
| 1110 | Wide view after the alert clears |

## One session feeds both renderers

`SOpenUIView` owns the core session. It applies the Slate patches first.
It then publishes the parsed snapshot root to `UOpenUIWorldRenderer` on the game thread.
The world renderer matches nodes by key and component type.
It compares nested props so a change to a child `Series` also updates the chart.
A change to unrelated text leaves the chart actors in place.
Resetting the stream or detaching the view unbinds the nodes.

The [world library](../unreal/OpenUIRoom/Content/World/world-library.json) adds `Metric`, `Beacon`, `Callout`
and optional anchors on `TextContent` and `Callout`. It also defines the custom action `Dispatch`.

| Input | World behaviour |
| --- | --- |
| `BarChart` and `Series` | Each label selects an anchor. Values set the target heights. A missing anchor uses a row starting at `ChartPad`. |
| `LineChart` and `Series` | Segments grow from the `Ribbon` anchor. Null samples break the line. |
| `Beacon(anchor, label, status)` | A point light, column and label mark the berth. A watched berth pulses faster during a critical alert. |
| `Metric(anchor, label, value, unit)` | A world-space sign displays the value and unit. |
| `TextContent(text, size, anchor)` | The sign changes as text arrives. Text without an anchor stays in Slate. |
| `Callout(severity, title, body, anchor)` | The title appears at the anchor. A critical alert dims the room and makes the D4 beacon pulse red. |
| `Button` | The core emits the action. The renderer routes custom actions to `OnAction`. |

The built-in charts use a local display scale and up to 128 samples per chart.
They use engine shapes, dynamic materials and real lights. A shadow-casting key light illuminates the model.
The world labels are small world-space widget components. The panel is a viewport widget.

## Add a binding

In Blueprint, add **Open UI World Renderer** to a host actor.
Add **Open UI Anchor Component** to each measured actor. Set **Anchor Name** to the chart label.
For example, give the outer berth the name `D4`.
The renderer finds anchors when you call **Attach View**. Call **Register Anchor** for later spawns.
For a moving actor, attach the anchor to its root and enable **Mobile Callout**.
A metric and a text node can use the same anchor. The two signs follow it between stream updates.
The text sign shows one sentence at a time. It uses a period followed by a space as the boundary.

1. Create a Blueprint subclass of `OpenUIWorldBinding`.
2. Override **Bind** to create your actor. Store the reference in the binding.
3. Override **Update** to change it. This event runs after Bind and on later changes.
   Use **Read String**, **Read Number**, **Read Numbers** or **Read Strings** with the node and property name.
   Use **Child Keys** and **Get Node** to read nested components.
4. Use **Resolve Anchor** with the node's anchor to get a world position. Override **Unbind** to release the actor.
5. Call **Register Binding** with the component name and your class. Then call **Attach View** with the same OpenUI View used by the HUD.

In C++, include `OpenUIWorldRenderer.h`. Override `Bind_Implementation`, `Update_Implementation`
and `Unbind_Implementation` on a subclass of `UOpenUIWorldBinding`.
For example, use your own `UBerthBinding` for beacons on an existing actor.

```cpp
auto* Spatial = NewObject<UOpenUIWorldRenderer>(this);
Spatial->RegisterComponent();
Spatial->RegisterBinding(TEXT("Beacon"), UBerthBinding::StaticClass());
Spatial->AttachView(View);
```

Registering another class replaces the binding. Passing a null class removes it.
Use unique anchor names in one world. Call `AttachView(nullptr)` to detach.

## Feed gameplay back into the answer

The game seeds `telemetry` with `View->SetToolResult`. This function is also available in Blueprint.
The dispatch button runs `@Run(flight)` before `@Dispatch("D4")`.
This starts the query while the stream is still open.
The host accepts only the expected action and berth. It moves the drone and writes updated JSON through the same view.

```cpp
View->SetToolResult(TEXT("telemetry"),
    TEXT("{\"distance\":145,\"severity\":\"critical\",\"title\":\"Crosswind at D4\",\"body\":\"Drone 07 en route.\"}"));
```

At zero distance, the game writes `resolved`. The answer changes the button action to `ToAssistant`.
The script presses the same focused button again. This sends the local report through the core.

## Check the result

Run `scripts/colab/test.sh` after building the editor target.
The three `OpenUI.World` tests use Null RHI. They do not inspect pixels.

- **Growth** checks a partial number, actor identity, additional nodes, type replacement and reset.
- **Placement** checks a moving anchor and the fallback row.
- **Feedback** registers a test host, clicks the Slate node, updates the query and checks the same HUD and world nodes through resolution. It moves an actor between chunks and checks that the metric and text follow it.

In the capture log, `OPENUI_WORLD_SPAWN` identifies a binding.
`OPENUI_WORLD` records stream bytes, counts, alert and drone state.
`OPENUI_WORLD_ACTION` records dispatch, tool writes, arrival and the local report.
Inspect the frames for readability, shadows and motion. The script checks the events and frame files only.

The world mode targets the Linux UE 5.9 editor. Physical gamepad input, VR, packaged builds and other platforms are outside this check.
