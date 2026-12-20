#!/usr/bin/env bash
source "$(dirname "$0")/common.sh"
unset DISPLAY WAYLAND_DISPLAY
report=$(run_ue mktemp -d "$output/report.XXXXXX")
log="$output/tests.log"
status=0
progress tests "$log" run_ue timeout -k 30s "${OPENUI_TEST_TIMEOUT:-20m}" "$editor" "$project" \
    -game -OpenUITests -nullrhi -unattended -nosplash -nosound -stdout -FullStdOutLogOutput \
    -NoP4 -NoCrashDialog -ExecCmds="Automation RunTests OpenUI." \
    -TestExit="Automation Test Queue Empty" "-ReportExportPath=$report" || status=$?
summary="$output/tests.txt"
if ! python3 - "$report/index.json" "$status" >"$summary" <<'PY'
import json, pathlib, sys
path = pathlib.Path(sys.argv[1])
results = {}
if path.is_file():
    results = {k.lower(): v for k,v in json.loads(path.read_text(encoding='utf-8-sig')).items()}
passed = results.get('succeeded', 0) + results.get('succeededwithwarnings', 0)
failed = results.get('failed', 0)
pending = results.get('notrun', 0) + results.get('inprocess', 0)
print(f"report={path} pending={pending} exit={sys.argv[2]}")
if not results or pending or passed < 5 or failed or int(sys.argv[2]):
    print("Missing, incomplete or failing OpenUI automation run")
    print(f"OPENUI_TESTS passed={passed} failed={failed}")
    sys.exit(1)
print(f"OPENUI_TESTS passed={passed} failed={failed}")
PY
then
    show_errors "$log"
    cat "$summary"
    exit 1
fi
cat "$summary"
