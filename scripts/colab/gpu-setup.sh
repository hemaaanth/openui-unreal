#!/usr/bin/env bash
source "$(dirname "$0")/common.sh"
if ! command -v vulkaninfo >/dev/null; then bash scripts/colab/deps.sh; fi
unset DISPLAY WAYLAND_DISPLAY
base_ld=${LD_LIBRARY_PATH:-}
probe_icd() {
    local kind=$1 icd=$2 libs=${3:-} device=NVIDIA
    [[ -f $icd ]] || return 1
    if [[ $kind == lavapipe ]]; then device=llvmpipe; fi
    if run_ue env VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd" \
        LD_LIBRARY_PATH="${libs:+$libs:}$base_ld" vulkaninfo --summary > "$output/vulkan.log" 2>&1 &&
        grep -iE "deviceName.*$device" "$output/vulkan.log"; then
        printf '%s\n' "$kind" "$icd" "$libs" > "$output/gpu.txt"
        echo "OPENUI_GPU_PATH $kind"
        exit 0
    fi
    tail -8 "$output/vulkan.log" >&2
    return 1
}
system_nvidia() {
    for path in /{etc,usr/share}/vulkan/icd.d/*nvidia*.json; do
        probe_icd nvidia "$path" || continue
    done
}
# Install the matching GL libraries privately. Leave CUDA and the kernel driver alone.
private_nvidia() {
    local version=$1 dir="$output/nvidia-$1"
    local url="https://download.nvidia.com/XFree86/Linux-x86_64/$version/NVIDIA-Linux-x86_64-$version.run"
    if [[ ! -f $dir/nvidia_icd.json ]]; then
        progress download "$output/nvidia-download.log" run_ue curl -fSL --retry 2 --max-time 300 \
            "$url" -o "$output/nvidia.run" || return 1
        progress extract "$output/nvidia-extract.log" run_ue sh "$output/nvidia.run" \
            --tmpdir "$output" --extract-only --target "$dir" || return 1
    fi
    local stem suffix api icd
    for stem in EGL_nvidia GLX_nvidia nvidia-{allocator,glcore,glvkspirv,gpucomp,tls,glsi,eglcore,rtcore}; do
        for suffix in "" .0 .1; do
            run_ue ln -sf "lib$stem.so.$version" "$dir/lib$stem.so$suffix" || return 1
        done
    done
    run_ue id
    ls -l /dev/nvidia* || :
    run_ue nvidia-smi -L || :
    for api in EGL GLX; do
        icd="$dir/openui-$api.json"
        echo "OPENUI_PROBE $api"
        run_ue python3 - "$dir" "$api" <<'PYTHON' || return 1
import json, pathlib, sys
root, api = pathlib.Path(sys.argv[1]), sys.argv[2]
config = json.loads((root / "nvidia_icd.json").read_text())
config["ICD"]["library_path"] = str(root / f"lib{api}_nvidia.so.0")
(root / f"openui-{api}.json").write_text(json.dumps(config))
PYTHON
        probe_icd nvidia "$icd" "$dir" || :
        if command -v strace >/dev/null; then
            run_ue env VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd" LD_LIBRARY_PATH="$dir:$base_ld" \
                strace -f -e trace=file -o "$dir/$api.trace" vulkaninfo --summary >/dev/null 2>&1 || :
            grep -E '/dev/nvidia|libnvidia-.*so.* = [0-9]|EACCES|EPERM' "$dir/$api.trace" | tail -18 || :
        fi
    done
    return 1
}
if [[ ${OPENUI_FORCE_MESA:-0} != 1 ]]; then
    system_nvidia
    driver=$(nvidia-smi --query-gpu=driver_version --format=csv,noheader 2>/dev/null | sed -n '1p' || :)
    if [[ $driver =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]]; then
        private_nvidia "$driver" || echo "NVIDIA archive unavailable or Vulkan probe failed"
        package="libnvidia-gl-${driver%%.*}"
        exact=$(apt-cache madison "$package" | awk -v v="$driver" '$3==v || index($3,v"-")==1 {print $3;exit}')
        if (( EUID == 0 )) && [[ -n $exact ]]; then
            apt-get install -y --no-install-recommends "$package=$exact" && system_nvidia
        fi
    fi
fi
if (( EUID == 0 )); then apt-get install -y --no-install-recommends mesa-vulkan-drivers; fi
for path in /{etc,usr/share}/vulkan/icd.d/lvp*.json; do
    probe_icd lavapipe "$path" || continue
done
echo "No usable Vulkan device" >&2
exit 1
