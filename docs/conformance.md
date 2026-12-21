# OpenUI Lang conformance

The C++ core passed **71 of 71** fixture checks. The streaming oracle found **0 mismatches in 32,490 comparisons**. These results cover the inputs listed in the [report](../tools/oracle/report.json).

## Build and test

Run from the repository root. The core needs CMake 3.20 or later and C++20. Only the oracle needs Node and npm.

```sh
cmake --version
g++ --version
clang++ --version
for cxx in g++ clang++; do
  dir=build/check-$cxx
  cmake -S . -B "$dir" -DCMAKE_BUILD_TYPE=Release -DOPENUI_BUILD_EXAMPLES=OFF -DCMAKE_CXX_COMPILER="$cxx" -DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror -fno-exceptions -fno-rtti"
  cmake --build "$dir" -j4
  ctest --test-dir "$dir" -V
done
```

Local runs used CMake 3.25.1, GCC 12.2.0 and Clang 14.0.6 on Linux. Both compilers built the static library and printed these lines.

```text
conformance: level1 59/59 level2 12/12 total 71/71
session: keys, UTF-8, patches, merge, reset, state and events passed
boundaries: BOM, numbers and depth diagnostics passed
100% tests passed, 0 tests failed out of 2
```

[CI run 50687365416](https://github.com/hemaaanth/openui-unreal/actions/runs/50687365416) tested commit `7d7e6d1`. The build and test jobs passed on GCC 15.2.0, Clang 21.1.8, AppleClang 21.0.0.21000101, MSVC 19.44.35230.0 (Visual Studio 2022) and MSVC 19.52.37032.0. Each ran the two core tests and two terminal tests. The build log showed no compiler warnings. MSVC used `/W4`.

```sh
gh run view 50687365416 --log | grep -E 'CXX compiler identification|warning [A-Z]|warning:|conformance:|tests passed|oracle: inputs'
```

The Windows 2022 job used these commands.

```powershell
cmake --preset ci -G "Visual Studio 17 2022"
cmake --build --preset ci --parallel 2
ctest --preset ci --no-tests=error --verbose
```

## Fixture checks

The [fixtures](../spec/fixtures/1.0/README.md) come from [OpenUI at fa0fc41](https://github.com/thesysdev/openui/tree/fa0fc4132318cb869f4bca0d3193188f71f60fd4/spec/fixtures/1.0). See [NOTICE](../NOTICE) for the MIT license. Verify the files against a source archive with these commands.

```sh
ref=$(mktemp -d)
curl -fsSL https://codeload.github.com/thesysdev/openui/tar.gz/fa0fc4132318cb869f4bca0d3193188f71f60fd4 | tar xz -C "$ref" --strip-components=1 --wildcards '*/spec/fixtures/1.0/*'
diff -qr "$ref/spec/fixtures/1.0" spec/fixtures/1.0
```

The directory comparison found no changes. Git keeps LF endings in this directory on Windows. Inside multiline strings, both implementations preserve CRLF. Outside strings, CR is whitespace and LF ends a line. The oracle includes an explicit CRLF case.

The runner scans every case folder. It compares error counts as a multiset. An expected error without a statement ID can match any ID. It also checks the listed error object fields. It compares unresolved names and orphans as sets. It checks both chunked and joined input, statement order after editing, the tree round trip and field validation. A headless renderer mounts Form, Input and Button nodes. It replays each interaction and checks host events, state and any expected tool calls.

## Differential streaming

```sh
node -v
tools/oracle/run.sh
npm ls --prefix tools/oracle
node -p 'require("./tools/oracle/report.json").inputs.reduce((n,x)=>n+x.cuts,0)'
```

Node v22.24.0 used the locked `@openuidev/lang-core@1.3.0` package. The command printed `oracle: inputs 90 comparisons 32490 mismatches 0`. The JS evaluator also prints a warning for the fixture with an inline Query. The case stays in the comparison.

There are 54 program files, 4 joined chunk lists, 5 raw patches, 5 merged programs, 4 shared streams and 18 additional cases. The demo streams use the demo library. Other inputs use the fixture library.

There are 10,830 byte offsets, including the start and end of every input. Each cut starts a fresh stream. C++ receives the exact bytes. JS uses a streaming UTF-8 decoder. Both hold any partial code point until its remaining bytes arrive. Each cut has three comparisons.

1. Compare the C++ prefix with the JS streaming prefix.
2. Push the remaining bytes into C++ and end the stream. Compare with the JS batch parse.
3. Finish the JS stream. Compare with the same JS batch parse.

The new cases cover a UTF-8 byte order mark (BOM), numeric overflow, underflow and incomplete exponents. A prefix containing only the BOM is incomplete. A literal such as `1e-400` evaluates to zero. The value of `1e309` is positive infinity. A numeric prop accepts it. A string prop reports `type-mismatch`. A cut after `1e-` produces NaN.

The public JSON API writes non-finite numbers as null. The oracle reads the evaluated snapshot before JSON conversion. Both adapters encode NaN, Infinity and -Infinity as strings with a leading NUL. They double a leading NUL in ordinary strings. This keeps all three numbers distinct from null and from user text.

The first two checks compare the two implementations. The third checks the reference against itself. The oracle compares evaluated roots, errors, unresolved names, orphans, incomplete flags and state. It drops renderer keys from components. It sorts errors by code and statement ID and keeps duplicates. It compares unresolved names and orphans as sets. It preserves array order. The report lists every difference with the input, cut, check and both values. Any mismatch fails the command.

## One-byte pushes

Run the Release benchmark from the repository root.

```sh
cmake --preset ci
cmake --build --preset ci --parallel 2
./build/ci/core/openui-stream spec/fixtures/1.0/library.json --bench
```

On Windows with Visual Studio, use `./build/ci/core/Release/openui-stream.exe` with the same arguments.

The three `stream:` lines give total times for 20,480 one-byte pushes into 20 text nodes. A revision interval of 0 defers evaluation until the stream ends. The other runs read the revision every 256 bytes or every byte. Each total includes ending the stream, taking the final snapshot and decoding its JSON.

The two `latency:` lines measure one push and one snapshot at a time. The generated answer has 200 statements. A root Stack references four Cards. The Cards reference 195 Text, Metric and Tag nodes. Parents arrive before their children. The benchmark feeds the same answer in one-byte and 16-byte chunks. The last chunk can be shorter.

Each sample starts just before `push()` and ends when `snapshot()` returns. The steady clock measures parsing, evaluation and JSON encoding. It excludes session setup, JSON decoding, drawing, network activity and the final `end()` call. Every pass checks the final tree for the expected nodes, keys and types. It also checks that the stream is complete and that there are no errors, unresolved names or orphans.

Each chunk size gets two warm-up passes and 20 measured passes. Each pass starts a fresh session. `pushes` counts pushes in one pass. `samples` counts all timed pushes across the 20 measured passes. The benchmark sorts the pooled times and reports the nearest-rank median and 95th percentile, plus the maximum, in milliseconds. CI has no timing threshold.

[CI run 50724356925](https://github.com/hemaaanth/openui-unreal/actions/runs/50724356925) measured this 7,829-byte answer on Linux with GCC 15.2.0.

| Chunk size (bytes) | Pushes per pass | Samples | p50 (ms) | p95 (ms) | Max (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 7829 | 156580 | 0.250869 | 0.480978 | 0.674218 |
| 16 | 490 | 9800 | 0.254848 | 0.483378 | 0.544712 |

The [full benchmark log](evidence/stream-latency.txt) records the exact lines for Linux, macOS and both Windows images. These numbers come from one CI run on shared runners. Timing varies with runner load.

## Limits

The results apply to the tested corpus. The core uses synchronous tool responses registered by name. It has no network transport, timer refresh or asynchronous cancellation. The supplied custom function is Upper with ASCII case conversion. Sort approximates locale ordering. The field validator supports simple URL checks and a subset of regular expressions. It supports character classes, anchors and repetition. It lacks groups, alternatives and lookaround. The tests do not measure renderer performance or prove full JavaScript compatibility.

### Nesting limits

The parser limits expression depth to 96. It discards an expression above that limit and reports `parse-failed` on its statement. Evaluation and query dependency traversal each allow 128 active levels. A depth violation reports `runtime-error`. The evaluator also has a work budget of 100,000 expression visits. Large programs can return partial results.

These limits protect the host thread's stack. They differ from the JS package. With 300 pairs of parentheses around `1` in a state declaration, JS produces 1. C++ produces null and a diagnostic. With 300 nested arrays, JS can report unresolved references in the inner expression while it streams. C++ stops before reaching that expression. The `stream` CTest checks these diagnostics and a long reference chain. These depth-limit tests are outside the differential corpus.
