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
        run_ue ln -sf "libGLX_nvidia.so.$version" "$dir/libGLX_nvidia.so.0" || return 1
        run_ue ln -sf "libEGL_nvidia.so.$version" "$dir/libEGL_nvidia.so.0" || return 1
        run_ue ln -sf "libnvidia-allocator.so.$version" "$dir/libnvidia-allocator.so.1" || return 1
        run_ue ln -sf "libnvidia-gpucomp.so.$version" "$dir/libnvidia-gpucomp.so.1" || return 1
    fi
    probe_icd nvidia "$dir/nvidia_icd.json" "$dir"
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
