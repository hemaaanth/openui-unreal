#!/usr/bin/env bash
source "$(dirname "$0")/common.sh"
case ${1:-both} in
    room|flat|world|globe) modes=("$1");;
    both) modes=(room flat);;
    all) modes=(room flat world globe);;
    *) echo "usage: $0 [room|flat|world|globe|both|all]" >&2; exit 2;;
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
    count=960
    moments=(0015-empty 0500-mid-stream 0707-typed-input 0760-button-focus 0858-scrolled 0940-final)
    if [[ $mode == world ]]; then
        extra+=(-OpenUIWorld)
        count=1170
        moments=(0015-empty 0295-beacons 0405-bars 0575-wind 0695-critical 0764-dispatch 0901-flight 1011-arrival 1110-final)
    fi
    if [[ $mode == globe ]]; then
        extra+=(-OpenUIGlobe)
        count=780
        moments=(0015-atlas 0115-stations 0330-network 0410-backbone 0530-rotation 0590-east 0760-final)
    fi
    if [[ $mode == flat ]]; then extra+=(-OpenUIFlat); fi
    progress "$mode" "$log" run_ue timeout -k 60s "${OPENUI_CAPTURE_TIMEOUT:-3h}" \
        "$editor" "$project" "${args[@]}" "${extra[@]}" "-ResX=$width" "-ResY=$height" \
        "-OpenUIFrames=$frames" "-OpenUIFrameCount=$count" || { show_errors "$log"; exit 1; }
    grep -E 'OPENUI_(SCRIPT|ACTION|ROOM|WORLD)' "$log" || :
    if [[ $mode == world ]]; then
        for event in 'Dispatch ' 'arrived ' 'tool_result .*distance=0 alert=resolved' 'ToAssistant '; do
            grep -qE "OPENUI_WORLD_ACTION $event" "$log" || { echo "Missing world event $event"; exit 1; }
        done
    fi
    if [[ $mode == globe ]]; then
        for event in 'SCRIPT frame=365 .*state=[$]routes value=false applied=1' \
                     'WORLD frame=365 .*pins=8 arcs=9 visible=3 ' \
                     'WORLD frame=430 .*pins=8 arcs=9 visible=9 ' \
                     'SCRIPT frame=575 .*state=[$]lon value=84 applied=1' \
                     'WORLD frame=590 .*visible=9 target=84 yaw=84.0' \
                     'WORLD frame=760 .*visible=9 target=-9 yaw=-9.0'; do
            grep -qE "OPENUI_$event" "$log" || { echo "Missing globe event $event"; exit 1; }
        done
    fi
    python3 - "$frames" "$width" "$height" "$count" <<'PY'
import pathlib, struct, sys
root = pathlib.Path(sys.argv[1])
for i in range(int(sys.argv[4])):
    p = root / f"frame-{i:04}.png"
    if not p.is_file(): sys.exit(f"Missing frame {p}")
    with p.open('rb') as f:
        header = f.read(24)
    if header[:8] != b'\x89PNG\r\n\x1a\n' or struct.unpack('>II',header[16:]) != tuple(map(int,sys.argv[2:4])):
        sys.exit(f"Wrong frame format or dimensions: {p}")
PY
    movie="$frames/$mode.mp4"
    progress "encode-$mode" "$output/$mode-encode.log" run_ue ffmpeg -nostdin -y -v error -xerror \
        -framerate 30 -start_number 0 -i "$frames/frame-%04d.png" -frames:v "$count" -an \
        -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p -movflags +faststart "$movie" || {
            tail -20 "$output/$mode-encode.log"; exit 1;
        }
    if [[ $(run_ue ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$movie") != "$count" ]]; then
        echo "Unexpected frame count in $movie" >&2
        exit 1
    fi
    for moment in "${moments[@]}"; do
        run_ue cp "$frames/frame-${moment%%-*}.png" "$output/$mode-${moment#*-}.png"
    done
    run_ue mv "$movie" "$output/$mode.mp4"
    echo "OPENUI_CAPTURE_OK $output/$mode.mp4"
done
