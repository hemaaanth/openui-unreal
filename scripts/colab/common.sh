#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
UE_ROOT=${UE_ROOT:-/content/ue59/UnrealEngine-5.9-prebuilt}
project="$PWD/unreal/OpenUIRoom/OpenUIRoom.uproject"
editor="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor"
output=$(realpath -m "${OPENUI_OUT:-$PWD/out/unreal}")
mkdir -p "$output"
user=${UE_USER:-uebuilder}
if (( EUID == 0 )); then
    id "$user" >/dev/null 2>&1 || useradd -m -s /bin/bash "$user"
    chown "$user" "$output"
    chown -R "$user" unreal/OpenUIRoom unreal/Plugins/OpenUI
else
    user=$(id -un)
fi
[[ $(id -u "$user") != 0 ]] || { echo "Unreal needs a non-root user" >&2; exit 1; }
runtime_dir="/tmp/openui-runtime-$(id -u "$user")"
install -d -m 700 -o "$user" "$runtime_dir"
run_ue() {
    local -a prefix=()
    if (( EUID == 0 )); then prefix=(runuser -u "$user" --); fi
    "${prefix[@]}" env HOME="$(getent passwd "$user" | cut -d: -f6)" XDG_RUNTIME_DIR="$runtime_dir" \
        LD_LIBRARY_PATH="${LD_LIBRARY_PATH:-}" "$@"
}
# Keep the Colab job runner informed while a child writes a full log.
progress() {
    local stage=$1 log=$2 pid status=0
    shift 2
    echo "OPENUI_START $stage"
    "$@" >"$log" 2>&1 &
    pid=$!
    while kill -0 "$pid" 2>/dev/null; do
        for ((i=0; i<20; i++)); do
            sleep 1
            kill -0 "$pid" 2>/dev/null || break
        done
        echo "OPENUI_PROGRESS $stage $(date -u +%T) $(wc -c <"$log") log bytes"
    done
    wait "$pid" || status=$?
    return "$status"
}

# Use the exact configuration that passed vulkaninfo. Do not execute the file.
use_gpu() {
    local -a selection
    mapfile -t selection < "$output/gpu.txt"
    gpu=${selection[0]}
    export VK_DRIVER_FILES=${selection[1]} VK_ICD_FILENAMES=${selection[1]}
    export LD_LIBRARY_PATH="${selection[2]:+${selection[2]}:}${LD_LIBRARY_PATH:-}"
    unset DISPLAY WAYLAND_DISPLAY
}

show_errors() {
    grep -im40 -E 'error:|fatal error|assertion failed|ensure condition failed|test completed.*fail|signal [0-9]|aborted' "$1" || tail -40 "$1"
}
