# OpenUI terminal

`openui-term` renders an OpenUI Lang stream in a terminal. It uses the core
patches to retain one render node per key. Each update redraws changed rows in
the terminal. The last frame goes into normal terminal scrollback.

## Build and replay

Run these commands from the repository root with CMake 3.21 or later and a
C++20 compiler.

```sh
cmake --preset release && cmake --build --preset release && ./build/release/examples/terminal/openui-term --library examples/shared/demo-library.json --stream examples/shared/streams/hero.oui
```

With Visual Studio, the executable is
`build/release/examples/terminal/Release/openui-term.exe`. Use a UTF-8 terminal
with a font that includes box drawing and block characters.

The hero is a recorded model-style answer. Replay defaults to 180 characters
per second in 32-byte chunks. Use `--cps 0` to run without a delay. Set
`--chunk N` to change the maximum number of bytes per update.

Use `-` to read live text. Standard input is processed as bytes arrive.

```sh
some-llm-cli | ./build/release/examples/terminal/openui-term --library examples/shared/demo-library.json -
```

Redirected output is plain by default. Use `--plain` to get plain frames in
a terminal too. A line containing `--- frame ---` marks each new frame.
Use `--width N` to set the line width. Redirected output defaults to 80 columns.

Add `--interactive` to a file replay to use the keyboard once it ends. Tab
and the arrow keys move focus. Type or use Backspace in an Input. Press Enter
on a Button to run its core action. Assistant messages are displayed locally.
Press Esc to exit.

## Recording

The [asciinema recording](media/hero.cast) shows the hero at its default replay
speed. Play it from the repository root.

```sh
asciinema play examples/terminal/media/hero.cast
```

## Tests

```sh
cmake --preset ci
cmake --build --preset ci --parallel 2
ctest --preset ci --no-tests=error
```

The two terminal tests replay the hero from a file and stdin. Both compare the
last frame with the checked-in 80-column frame. The tests allow the core's
revision counter to vary.

<details>
<summary>Captured final frame from the recorded hero</summary>

```text
╭──────────────────────────────────────────────────────────────────────────────╮
│ Harbor operations                                                            │
│ Morning briefing · Tuesday, 06:00 local                                      │
│                                                                              │
│ The morning tide gives crews an extra hour at the outer berths. Keep the tug │
│ at North Pier until the pilot confirms the wind reading.                     │
│ ‹ Pilot on duty ›  ‹ Outer berths open ›  ‹ Review at 09:00 ›                │
╰──────────────────────────────────────────────────────────────────────────────╯
╭──────────────────────────────────────────────────────────────────────────────╮
│ Berth schedule                                                               │
│ Six vessel movements from 06:10 to 10:30                                     │
│                                                                              │
│ Time  │ Vessel    │ Berth   │ Movement                                       │
│ ──────┼───────────┼─────────┼─────────                                       │
│ 06:10 │ Northstar │ North 2 │ Arrive                                         │
│ 06:40 │ Juniper   │ East 1  │ Depart                                         │
│ 07:25 │ Tern      │ East 3  │ Arrive                                         │
│ 08:15 │ Bluefin   │ South 1 │ Shift                                          │
│ 09:05 │ Meridian  │ North 2 │ Depart                                         │
│ 10:30 │ Cedar Bay │ Outer 4 │ Arrive                                         │
│                                                                              │
│ All times are local. The pilot confirms arrivals by radio before each berth  │
│ handoff.                                                                     │
╰──────────────────────────────────────────────────────────────────────────────╯
╭──────────────────────────────────────────────────────────────────────────────╮
│ Morning traffic                                                              │
│ Planned vessel movements and forecast wind                                   │
│                                                                              │
│ Vessels                                                                      │
│ Vessel movements                                                             │
│ 06 │ █████████ 2                                                             │
│ 07 │ ██████████████ 3                                                        │
│ 08 │ ██████████████████ 4                                                    │
│ 09 │ ████████████████████████████████ 7                                      │
│ 10 │ ███████████████████████ 5                                               │
│ 11 │ ██████████████ 3                                                        │
│ 12 │ █████████ 2                                                             │
│                                                                              │
│ ──────────────────────────────────────────────────────────────────────────── │
│ Knots                                                                        │
│ Wind (kt)                                                                    │
│ 17 │                   ▄▄▀█▀▀▀▄▄▄                                            │
│    │                ▄▀▀          █▀▀▀▄▄▄                                     │
│    │         ▄▄▄▀▀▀█                    █▀▀▀▄▄▄                              │
│    │  ▄▄▄▀▀▀█                                  █                             │
│ 9  │ █                                                                       │
│      06     07     08     09     10     11     12                            │
│                                                                              │
╰──────────────────────────────────────────────────────────────────────────────╯
╭──────────────────────────────────────────────────────────────────────────────╮
│ Send the shift handoff                                                       │
│ Use the contact and watch below to prepare a short dispatch note.            │
│                                                                              │
│ On-duty contact: ⟦ Maya Chen ⟧                                               │
│ Watch: ⟦ Dawn watch ▾ ⟧                                                      │
│                                                                              │
│ [ Draft handoff ]  [ Use dawn watch ]                                        │
╰──────────────────────────────────────────────────────────────────────────────╯
╭──────────────────────────────────────────────────────────────────────────────╮
│ Before the next watch                                                        │
│ Three items to confirm                                                       │
│                                                                              │
│ Pilot: confirm the outer berth wind reading at 09:00.                        │
│ Dispatch: keep South 1 clear until Bluefin completes its shift.              │
│ Next watch: send the berth schedule with the updated wind forecast.          │
╰──────────────────────────────────────────────────────────────────────────────╯

2470 bytes  ·  rev 78  ·  complete  ·  0 errors
```

</details>
