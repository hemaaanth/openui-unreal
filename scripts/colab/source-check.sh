#!/usr/bin/env bash
# UE 5.9 source checkout after Setup.sh. Build the managed build tool only.
source "$(dirname "$0")/common.sh"
UE_SRC=${UE_SRC:-/content/ue-src/UnrealEngine}
build="$UE_SRC/Engine/Build/BatchFiles/Linux/Build.sh"
log="$output/source-check.log"
errors="$output/source-check-errors.log"
list="$output/source-check-files.txt"
: > "$errors"

# TargetDescriptor reads one absolute source path per line. Never give UBT an
# empty list, since that could select the entire editor target.
roots=("$PWD"/unreal/Plugins/OpenUI/Source/{OpenUIRuntime,OpenUIEditor,OpenUITests}
       "$PWD/unreal/OpenUIRoom/Source/OpenUIRoom")
sources=()
for root in "${roots[@]}"; do
    mapfile -t files < <(find "$root" -type f -name '*.cpp' | LC_ALL=C sort)
    if (( ! ${#files[@]} )); then
        echo "No source files under $root" | tee "$log" "$errors"
        echo "OPENUI_SRCCHECK_FAIL failed=1 of 1"
        exit 1
    fi
    sources+=("${files[@]}")
done
printf '%s\n' "${sources[@]}" >"$list"
chmod 644 "$list"

# BuildMode selects only the requested Clang actions. The action filter also
# excludes linking. Force internal UHT and disable PCHs and cached compiles.
compile_sources() {
    local dll="$UE_SRC/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"
    # Linux/Build.sh -buildubt builds the assembly but skips publication.
    if [[ ! -f $dll && ! -f $UE_SRC/Engine/Build/InstalledBuild.txt ]]; then
        run_ue bash "$UE_SRC/Engine/Build/BatchFiles/BuildUBT.sh" || return $?
    fi
    [[ -s $dll ]] || { echo "error: missing $dll" >&2; return 1; }
    run_ue bash "$build" OpenUIRoomEditor Linux Development \
        "-Project=$project" "-FileList=$list" -ActionTypeFilter=Compile \
        -ForceHeaderGeneration -NoUBTMakefiles -NoHotReload -NoEngineChanges \
        -NoPCH -NoSharedPCH -NoUBA -NoCache -NoXGE -NoFASTBuild -NoSNDBS -WaitMutex
}
started=$(date +%s%N)
status=0
progress source-check "$log" compile_sources || status=$?

python3 - "$list" "$log" "$errors" "$started" "$status" <<'PY'
import re
import sys
from pathlib import Path

manifest, log, errors = map(Path, sys.argv[1:4])
started, status = map(int, sys.argv[4:])
sources = [Path(line).relative_to(Path.cwd()) for line in manifest.read_text().splitlines()]
text = re.sub(r'\x1b\[[0-9;]*m', '', log.read_text(errors="replace"))
# ActionLogger prints completion records. Canceled actions have no record.
actions = re.findall(r'\[\d+/\d+\][^\n]*?\bCompile\s+(?:\[[^\]]+\]\s+)?(\S+\.cpp)(?=\s|$)', text)
diagnostics = [line for line in text.splitlines()
               if re.search(r'\b(?:fatal )?error(?:\s+[A-Z]+\d+)?:', line, re.I)]
problems = []
roots = [Path('unreal/OpenUIRoom/Intermediate'), Path('unreal/Plugins/OpenUI/Intermediate')]
for header in ('OpenUIView.generated.h', 'OpenUIRoomMode.generated.h'):
    if not any(p.stat().st_size for root in roots for p in root.rglob(header)):
        problems.append(f'Missing UHT output {header}')
# ClangSpecificFileAction registers a placeholder with a .n suffix. Clang
# writes the actual object to <module>/SingleFile/<source>.cpp.o.
results = {}
for source in sources:
    module = source.parts[source.parts.index("Source") + 1]
    suffix = f'{module}/SingleFile/{source.name}.o'
    objects = [p for root in roots for p in root.glob('**/' + suffix)
               if p.stat().st_mtime_ns >= started and p.stat().st_size > 0]
    if actions.count(source.name) != 1:
        problems.append(f'{source}: expected one compile action, saw {actions.count(source.name)}')
    elif len(objects) != 1:
        problems.append(f'{source}: expected one fresh {suffix}, found {len(objects)}')
    else:
        with objects[0].open('rb') as obj:
            if obj.read(4) == b'\x7fELF':
                results[source] = 0
                continue
        problems.append(f'{source}: invalid object {objects[0]}')
    results[source] = status or 1

# A global tool failure cannot turn into a pass even if objects were emitted.
if (status or problems or diagnostics) and all(rc == 0 for rc in results.values()):
    results = dict.fromkeys(sources, status or 1)
failed = sum(rc != 0 for rc in results.values())
if failed:
    if not diagnostics:
        diagnostics = text.splitlines()[-30:]
    diagnostics += problems
    print('\n'.join(diagnostics[:40]))
errors.write_text(''.join(line + '\n' for line in diagnostics))
for source, rc in results.items():
    print(f'OPENUI_SRCCHECK {source} rc={rc}')
if failed:
    print(f'OPENUI_SRCCHECK_FAIL failed={failed} of {len(sources)}')
    sys.exit(1)
print(f'OPENUI_SRCCHECK_OK files={len(sources)}')
PY
