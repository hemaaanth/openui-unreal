#!/usr/bin/env bash
# Headless Ubuntu 24.04. UBT uses the toolchain in the installed build.
source "$(dirname "$0")/common.sh"
if (( EUID == 0 )); then
    export DEBIAN_FRONTEND=noninteractive
    apt-get -qq update
    apt-get install -y --no-install-recommends ca-certificates curl ffmpeg python3 strace \
        vulkan-tools libvulkan1 libnss3 libxkbcommon0 fontconfig libsm6 libice6 libgl1 \
        libasound2t64 libegl1 libxi6 libxrandr2 libxrender1 libxcursor1 libxss1 libxinerama1 \
        libxcomposite1 libxdamage1 libxtst6 libgbm1 libpulse0 libgtk-3-0t64 libunwind8
fi
if [[ -x $editor ]]; then
    run_ue ldd "$editor" > "$output/editor-ldd.log"
    if grep 'not found' "$output/editor-ldd.log"; then exit 1; fi
fi
