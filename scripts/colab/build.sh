#!/usr/bin/env bash
source "$(dirname "$0")/common.sh"
unreal/scripts/sync-core.sh --check
progress deps "$output/deps.log" bash scripts/colab/deps.sh || { tail -40 "$output/deps.log"; exit 1; }
log=$output/build.log
status=0
progress build "$log" run_ue bash "$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" OpenUIRoomEditor Linux Development \
    "-Project=$project" -WaitMutex -NoHotReloadFromIDE "$@" || status=$?
pattern='(^|[[:space:]:])(fatal )?error([[:space:]:]|$)|undefined (symbol|reference)|unhandled exception'
grep -iE -C3 "$pattern" "$log" >"$output/errors.log" || :
if (( status )); then
    if [[ -s $output/errors.log ]]; then
        grep -im40 -E "$pattern" "$log"
        echo "See $output/errors.log for context"
    else
        tail -40 "$log"
    fi
    exit "$status"
fi
echo OPENUI_BUILD_OK
