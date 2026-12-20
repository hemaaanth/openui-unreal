#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
: "${UE_ROOT:?Set UE_ROOT to the installed directory containing Engine}"
project="$PWD/unreal/OpenUIRoom/OpenUIRoom.uproject"
editor="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor"
output=$(realpath -m "${OPENUI_OUT:-$PWD/out/unreal}")
mkdir -p "$output"
run_ue() {
    if (( EUID == 0 )); then
        local user=${UE_USER:-unreal}
        id "$user" >/dev/null 2>&1 || useradd -m -s /bin/bash "$user"
        chown -R "$user" "$output" unreal/OpenUIRoom unreal/Plugins/OpenUI
        runuser -u "$user" -- env HOME="$(getent passwd "$user" | cut -d: -f6)" "$@"
    else
        "$@"
    fi
}
