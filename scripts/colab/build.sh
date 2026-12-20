#!/usr/bin/env bash
source "$(dirname "$0")/common.sh"
bash scripts/colab/deps.sh
unreal/scripts/sync-core.sh --check
log=$output/build.log
status=0
progress build "$log" run_ue bash "$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" OpenUIRoomEditor Linux Development \
    "-Project=$project" -WaitMutex -NoHotReloadFromIDE "$@" || status=$?
grep -i -C3 'error' "$log" >"$output/errors.log" || true
if (( status )); then
    if [[ -s $output/errors.log ]]; then cat "$output/errors.log"; else tail -30 "$log"; fi
    exit "$status"
fi
echo OPENUI_BUILD_OK
