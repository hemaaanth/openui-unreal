# openui-unreal

An engine-free C++20 implementation of OpenUI Lang, with two renderers:

1. A cross-platform terminal app.
2. An Unreal Engine 5.9 Slate/UMG plugin that streams a model answer onto a wall screen in a 3D room.

Work in progress. Layout:

| Path | Content |
| --- | --- |
| `core/` | Engine-free C++20 OpenUI Lang core (lexer, parser, evaluator, reconciler, C ABI) |
| `spec/` | Vendored OpenUI conformance fixtures (MIT, from `thesysdev/openui`) |
| `tools/oracle/` | Differential streaming comparison against `@openuidev/lang-core@1.3.0` |
| `examples/terminal/` | Example 1: terminal renderer |
| `unreal/` | Example 2: Unreal Engine 5.9 plugin and the 3D room project |

MIT licensed.
