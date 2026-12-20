#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
case ${1:-} in ""|--check) ;; *) echo "usage: $0 [--check]" >&2; exit 2;; esac
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp"/{Vendored,Data/streams}
cp -R core/include core/src "$tmp/Vendored/"
cp LICENSE NOTICE "$tmp/Vendored/"
cp examples/shared/demo-library.json "$tmp/Data/"
cp examples/shared/streams/*.oui "$tmp/Data/streams/"
for dst in unreal/Plugins/OpenUI/Source/OpenUIRuntime/Private/Vendored unreal/OpenUIRoom/Content/Data; do
    source_dir=$tmp/${dst##*/}
    if [[ ${1:-} == --check ]]; then
        diff -qr "$source_dir" "$dst"
    elif ! diff -qr "$source_dir" "$dst" >/dev/null 2>&1; then
        mkdir -p "$(dirname "$dst")"
        rm -rf "$dst"
        cp -R "$source_dir" "$dst"
    fi
done
