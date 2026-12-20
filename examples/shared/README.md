# Recorded OpenUI streams

The terminal and Unreal examples replay the same recorded text files. The
streams contain no live model output or network calls. The hero is a 2,470-byte
harbor briefing with a schedule, charts, a handoff form, and a closing checklist.
The smaller recordings isolate a table, a form, and parser recovery.
In the recovery recording, the first `update` has no required text. The later
statement with the same name replaces it.

## Library signatures

The demo uses the LibrarySpec format from `spec/fixtures/1.0/library.json`.
The names and positional arguments below follow [the upstream React UI
components](https://github.com/thesysdev/openui/tree/fa0fc4132318cb869f4bca0d3193188f71f60fd4/packages/react-ui/src/genui-lib)
at `@openuidev/lang-core@1.3.0` (MIT). A question mark marks an optional argument.

| Component | Positional arguments |
| --- | --- |
| Stack | `children, direction?, gap?, align?, justify?, wrap?` |
| Card | `children, variant?, direction?, gap?, align?, justify?, wrap?` |
| CardHeader | `title?, subtitle?` |
| TextContent | `text, size?` |
| Table | `columns` |
| Col | `label, data, type?` |
| BarChart | `labels, series, variant?, xLabel?, yLabel?, height?` |
| LineChart | `labels, series, variant?, xLabel?, yLabel?, height?` |
| Series | `category, values` |
| Form | `name, buttons, fields?` |
| FormControl | `label, input, hint?` |
| Buttons | `buttons, direction?` |
| Input | `name, placeholder?, type?, rules?, value?` |
| Select | `name, items, placeholder?, rules?, value?, size?` |
| SelectItem | `value, label` |
| Button | `label, action?, variant?, type?, size?` |
| Tag | `text, icon?, size?, variant?` |
| Separator | `orientation?, decorative?` |

All listed positional orders are upstream. The demo selects the general-purpose
`Card` signature. The chat library has a separate
`Card(children, sources?)` signature. The demo has no local component names or
positional arguments. Its schema narrows the Card child list and FormControl
input list to the components it supports. Chart series are explicit
`Series(...)` calls. Tag reserves the upstream icon slot, which the demo
leaves empty. The root is `Stack`. The C ABI represents bound field values
as a state reference.

## Check the recordings

```sh
npm ci --prefix examples/shared
npm test --prefix examples/shared
```

The check uses the official JS parser pinned to version 1.3.0. It also checks
that the broken prefix of `recovery.oui` reports an error.
