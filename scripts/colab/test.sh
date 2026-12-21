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
# UE 5.9 on Linux can return 1 when TestExit forces shutdown.
forced_exit=no
if (( status == 1 )) && grep -Fq 'TestExit: Automation Test Queue Empty' "$log"; then
    forced_exit=yes
fi
if ! python3 - "$report/index.json" "$status" "$forced_exit" >"$summary" <<'PY'
import json, pathlib, sys
path = pathlib.Path(sys.argv[1])
results = {}
if path.is_file() and path.stat().st_size:
    results = {k.lower(): v for k,v in json.loads(path.read_bytes()).items()}
passed = results.get('succeeded', 0) + results.get('succeededwithwarnings', 0)
failed = results.get('failed', 0)
pending = results.get('notrun', 0) + results.get('inprocess', 0)
print(f"report={path} pending={pending} editor_exit={sys.argv[2]} forced_exit_after_testexit={sys.argv[3]}")
exit_ok = int(sys.argv[2]) == 0 or sys.argv[3] == 'yes'
if not results or pending or passed < 10 or failed or not exit_ok:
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
