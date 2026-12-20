#!/usr/bin/env bash
source "$(dirname "$0")/common.sh"
case ${1:-both} in
    room|flat) modes=("$1");;
    both) modes=(room flat);;
    *) echo "usage: $0 [room|flat|both]" >&2; exit 2;;
esac
bash scripts/colab/gpu-setup.sh
use_gpu
args=(-game -vulkan -RenderOffscreen -windowed -ForceRes -UseFixedTimeStep -FPS=30
      -unattended -nosplash -nosound -stdout -FullStdOutLogOutput -NoP4 -NoCrashDialog -NoVSync)
width=1920 height=1080
if [[ $gpu == lavapipe ]]; then
    width=1280 height=720
    args+=(-AllowCPUDevices -sm5 "-ExecCmds=sg.ViewDistanceQuality 0,sg.ShadowQuality 0,sg.EffectsQuality 0,sg.PostProcessQuality 0,sg.TextureQuality 0,r.ScreenPercentage 100")
fi
for mode in "${modes[@]}"; do
    frames=$(run_ue mktemp -d "$output/$mode-frames.XXXXXX")
    log="$output/$mode.log"
    extra=()
    if [[ $mode == flat ]]; then extra+=(-OpenUIFlat); fi
    progress "$mode" "$log" run_ue timeout -k 60s "${OPENUI_CAPTURE_TIMEOUT:-3h}" \
        "$editor" "$project" "${args[@]}" "${extra[@]}" "-ResX=$width" "-ResY=$height" \
        "-OpenUIFrames=$frames" -OpenUIFrameCount=960 || { show_errors "$log"; exit 1; }
    grep -E 'OPENUI_(SCRIPT|ACTION|ROOM)' "$log" || :
    python3 - "$frames" "$width" "$height" <<'PY'
import pathlib, struct, sys
root = pathlib.Path(sys.argv[1])
for i in range(960):
    p = root / f"frame-{i:04}.png"
    if not p.is_file(): sys.exit(f"Missing frame {p}")
    with p.open('rb') as f:
        header = f.read(24)
    if header[:8] != b'\x89PNG\r\n\x1a\n' or struct.unpack('>II',header[16:]) != tuple(map(int,sys.argv[2:])):
        sys.exit(f"Wrong frame format or dimensions: {p}")
PY
    movie="$frames/$mode.mp4"
    progress "encode-$mode" "$output/$mode-encode.log" run_ue ffmpeg -nostdin -y -v error -xerror \
        -framerate 30 -start_number 0 -i "$frames/frame-%04d.png" -frames:v 960 -an \
        -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p -movflags +faststart "$movie" || {
            tail -20 "$output/$mode-encode.log"; exit 1;
        }
    if [[ $(run_ue ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$movie") != 960 ]]; then
        echo "Unexpected frame count in $movie" >&2
        exit 1
    fi
    for moment in 0015-empty 0500-mid-stream 0707-typed-input 0760-button-focus 0858-scrolled 0940-final; do
        run_ue cp "$frames/frame-${moment%%-*}.png" "$output/$mode-${moment#*-}.png"
    done
    run_ue mv "$movie" "$output/$mode.mp4"
    echo "OPENUI_CAPTURE_OK $output/$mode.mp4"
done
