#!/bin/bash
set -u
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P) || exit 2
cd -- "$root" || exit 2
source compat/error-log.sh || exit 2
report=
phase=ARRANQUE
log_launch_failure() {
 if [[ -n $report ]]; then
  fifa14_error_log "$root" "$phase" "$1" "$report/launcher.log" "$report/integrity.log" "$report/game.log" "$report/exitwatch.log"
 else
  fifa14_error_log "$root" "$phase" "$1"
 fi
}
trap 'log_launch_failure "$?"' EXIT
mode=${1:-play}
case "$mode" in play|--check) ;; *) echo 'Uso: FIFA 14.sh [--check]';exit 2;;esac
source compat/portcompat.sh
source compat/memory-session.sh
portcompat_detect
if [[ $mode != --check ]];then portcompat_load_control Y;fi
portcompat_detect;portcompat_controls "$root/gamecontrollerdb.txt"
case $(uname -m) in aarch64|arm64|armv7l|armv8l) ;; *) echo 'Este cargador requiere ARM con soporte de 32 bits.';exit 8;;esac
mkdir -p reports userdata shaders
stamp=$(date -u +%Y%m%d-%H%M%S)-$$;report="$root/reports/run-$stamp";mkdir -p "$report"
printf '%s\n' "$report" >latest-report
exec >"$report/launcher.log" 2>&1
portcompat_report;portcompat_write_context "$report/environment.sh"
exec 9>/tmp/ports-android-display.lock
if command -v flock >/dev/null 2>&1; then flock -n 9 2>/dev/null || exit 3; fi
phase=INTEGRIDAD
if command -v python3 >/dev/null;then python3 verify-runtime.py >"$report/integrity.log" || exit 5
else sha256sum -c runtime.sha256 >"$report/integrity.log" || exit 5;fi
phase=ARRANQUE
ld32="$root/armhf/ld-linux-armhf.so.3"
for tool in "$ld32" ./fifa14-host ./fifa14-intro ./compat/exitwatch; do
 [[ -x $tool ]] || chmod u+x "$tool" 2>/dev/null || { echo "Sin permiso de ejecucion en $tool";exit 8; }
done
if ! LD_PRELOAD= LD_LIBRARY_PATH= "$ld32" --verify ./fifa14-host; then
 echo "El sistema no puede ejecutar ARM de 32 bits. Comprueba el soporte ARMhf del kernel y los permisos de la tarjeta."
 exit 8
fi
echo "Kernel $(uname -m) | motor ARMhf de 32 bits | firmware $PORTLANDIA_FIRMWARE"
fifa14_r13_device() {
 local video=${SDL_VIDEODRIVER:-} driver ver='v1.r13p0-01rel0.8747d14aec16ec21ac2b2da252c4ec5f' sum
 [[ -z ${DISPLAY:-} && -z ${WAYLAND_DISPLAY:-} && $(uname -r) == 4.4.* && -c /dev/mali0 ]] || return 1
 [[ ${video,,} == kmsdrm || -z $video ]] || return 1
 grep -aq 'rockchip,rk3326' /proc/device-tree/compatible 2>/dev/null || return 1
 for driver in /usr/lib/{aarch64-linux-gnu,arm-linux-gnueabihf}/libMali.so /usr/lib{,32,64}/libMali.so; do
  [[ -r $driver ]] && LC_ALL=C grep -aFq "$ver" "$driver" 2>/dev/null && return 0
 done
 [[ -r /boot/Image ]] || return 1
 sum=$(sha256sum /boot/Image) || return 1
 case ${sum%% *} in
  74fc69c7cf63fd54062cb8cba0c0e1f2ce90a62a8591fe97d34b51066d305b71|f98abef15a14ec8cd68d438e2a42db61cf848b5b4aa14d550aa44bec32eda208) return 0;;
 esac
 return 1
}
profile=${PORTLANDIA_PROFILE:-auto}
if [[ $profile == auto ]];then
 profile=firmware
 if fifa14_r13_device;then profile=r36;fi
fi
[[ $profile == r36 || $profile == firmware ]] || exit 8
printf '%s\n' "$profile" >"$report/profile.txt"
pid= monitor= exitwatch_pid= clocks_guard= gpu_dir= frontend_stopped=0 clocks_started=0
clock_priv(){ if [[ $(id -u) == 0 ]];then "$@";elif command -v sudo >/dev/null 2>&1;then sudo -n "$@";else return 1;fi; }
finish(){
 result=$?;trap - EXIT INT TERM HUP
 if [[ -n $exitwatch_pid ]];then kill "$exitwatch_pid" 2>/dev/null || true;wait "$exitwatch_pid" 2>/dev/null || true;fi
 if [[ -n $clocks_guard ]];then kill "$clocks_guard" 2>/dev/null || true;wait "$clocks_guard" 2>/dev/null || true;fi
 if [[ -n $monitor ]];then kill "$monitor" 2>/dev/null || true;wait "$monitor" 2>/dev/null || true;fi
 if [[ -n $pid ]] && kill -0 "$pid" 2>/dev/null;then
  kill -TERM "$pid" 2>/dev/null || true
  for tick in {1..30};do kill -0 "$pid" 2>/dev/null || break;sleep 0.1 2>/dev/null || sleep 1;done
  kill -KILL "$pid" 2>/dev/null || true;wait "$pid" 2>/dev/null || true
 fi
 if [[ $clocks_started == 1 ]];then clock_priv python3 port_clocks.py restore "$report" >>"$report/clocks.log" 2>&1 || true;fi
 fifa14_memory_stop || true
 if [[ -n $gpu_dir ]];then for name in $gpu_names;do rm -f -- "$gpu_dir/$name";done;rmdir -- "$gpu_dir" 2>/dev/null || true;fi
 if [[ $frontend_stopped == 1 ]];then portcompat_priv systemctl start emulationstation.service || true;fi
 portcompat_finish
 log_launch_failure "$result"
 printf '%s\n' "$result" >"$report/exit-code";exit "$result"
}
trap finish EXIT
trap 'exit 143' TERM HUP
trap 'exit 130' INT
export HOME="$root/userdata" XDG_CONFIG_HOME="$root/userdata/.config" XDG_DATA_HOME="$root/userdata/.local/share"
export MALLOC_ARENA_MAX=2 SDL_GAMECONTROLLER_USE_BUTTON_LABELS=0 FIFA14_LETTERBOX=1
if [[ $profile == r36 ]]; then export ALSOFT_DRIVERS=alsa; else export ALSOFT_DRIVERS="${ALSOFT_DRIVERS:-alsa,pipewire,pulse}"; fi
export FIFA14_VSYNC=${FIFA14_VSYNC:-0}
export FIFA14_TARGET_FPS=${FIFA14_TARGET_FPS:-60}
export PORT_FPS_HUD=0
if [[ $mode == play && ${FIFA14_TEST_DETACHED:-0} == 1 ]] && systemctl is-active --quiet emulationstation.service;then
 portcompat_priv systemctl stop emulationstation.service || exit 7;frontend_stopped=1
fi
if [[ $profile == r36 ]];then
 gpu_dir=$(mktemp -d "$(portcompat_tmp_dir)/fifa14-gpu.XXXXXXXX") || exit 6
 gpu_names='libMali.so libmali.so libEGL.so libEGL.so.1 libGLESv2.so libGLESv2.so.2 libGLESv1_CM.so.1 libmali-bifrost-g31-rxp0-gbm.so libgbm.so libgbm.so.1'
 for name in $gpu_names;do ln -s "$root/graphics32/libMali.so" "$gpu_dir/$name" || exit 6;done
 export SDL_VIDEO_EGL_DRIVER="$root/graphics32/libMali.so" SDL_VIDEO_GL_DRIVER="$root/graphics32/libMali.so" SDL_VIDEODRIVER=kmsdrm SDL_AUDIODRIVER=alsa
 export ALSA_CONFIG_DIR="$root/armhf/share/alsa" ALSA_CONFIG_PATH="$root/armhf/share/alsa/alsa.conf" ALSA_PLUGIN_DIR="$root/armhf/lib/alsa-lib"
 unset LD_PRELOAD LD_LIBRARY_PATH
 # ld.so splits --preload on spaces. The launcher has already changed to the game directory.
 paths32="$gpu_dir:$root/armhf/lib"
 loader=("$ld32" --library-path "$paths32" --preload ./libfifa14.so)
 if [[ $mode == --check ]]; then
  "$ld32" --library-path "$paths32" --list ./fifa14-intro >"$report/intro-dependencies.txt" 2>&1 || { cat "$report/intro-dependencies.txt";exit 8; }
  "${loader[@]}" --list ./fifa14-host >"$report/game-dependencies.txt" 2>&1 || { cat "$report/game-dependencies.txt";exit 8; }
  grep -Fq './libfifa14.so' "$report/game-dependencies.txt" || exit 8
  for dep in graphics32/libMali.so armhf/lib/libasound.so.2 armhf/lib/libopenal.so.1 armhf/lib/libudev.so.1; do
   "$ld32" --library-path "$paths32" --list "$dep" >>"$report/graphics-audio.txt" 2>&1 || { cat "$report/graphics-audio.txt";exit 8; }
  done
 fi
else
 unset ALSA_CONFIG_DIR ALSA_CONFIG_PATH ALSA_PLUGIN_DIR
 portcompat_apply_backends
 unset LD_PRELOAD
 source "$root/compat/portlibs.sh" || exit 4
 portlibs_select "$root" "$root/fifa14-host" || exit 4
 loader=(env LD_PRELOAD=./libfifa14.so "${PORTLIBS_PREFIX[@]}")
 if [[ $mode == --check ]]; then
  portlibs_select "$root" "$root/fifa14-intro" || exit 4
  echo "Perfil de firmware. SDL2 y cargadores verificados. La GPU debe ofrecer EGL y GLES ARMhf."
 fi
fi
if [[ $mode == --check ]];then
 echo "CHECK OK: ARMhf, menu y motor. Perfil $profile."
 exit 0
fi
rm -f -- quit.req capture.req controls.req input.req
set +u;portcompat_before_exec "$root/fifa14-host";result=$?;set -u
[[ $result == 0 ]] || exit "$result"
intro_result=0
phase=MENU_DE_CONTROLES
touch_choice="$report/touch-controls.choice"
if [[ -f reports/capture-intro-next ]];then
 export FIFA14_INTRO_CAPTURE="$report/intro.ppm"
 rm -f reports/capture-intro-next
fi
if [[ $profile == r36 ]];then
 env -u LD_PRELOAD -u LD_LIBRARY_PATH "$root/armhf/ld-linux-armhf.so.3" \
  --library-path "$gpu_dir:$root/armhf/lib" "$root/fifa14-intro" "$touch_choice" || intro_result=$?
else
 env -u LD_PRELOAD -u LD_LIBRARY_PATH bash "$root/compat/portlibs.sh" "$root" "$root/fifa14-intro" "$touch_choice" || intro_result=$?
fi
[[ $intro_result != 125 ]] || exit 0
[[ $intro_result == 0 ]] || exit "$intro_result"
IFS= read -r touch_mode <"$touch_choice" || exit 8
case "$touch_mode" in
 1|0) export FIFA14_TOUCH_BUTTONS="$touch_mode";;
 *) echo 'Seleccion de controles no valida.';exit 8;;
esac
phase=PARTIDA
fifa14_memory_start || true
if [[ ${PORTLANDIA_CLOCKS:-${FIFA14_CLOCKS:-1}} == 1 ]] && command -v python3 >/dev/null;then
 for path in /sys/class/devfreq/ff400000.gpu/min_freq /sys/class/devfreq/ff400000.gpu/max_freq /sys/class/devfreq/dmc/max_freq /sys/class/devfreq/dmc/min_freq /sys/devices/system/cpu/cpufreq/policy0/scaling_governor;do
  [[ ! -r $path ]] || printf '%s %s\n' "$path" "$(cat "$path")" >>"$report/clocks-before.tsv"
 done
 clocks_started=1
 clock_priv python3 port_clocks.py start >"$report/clocks.log" 2>&1 || true
fi
"${loader[@]}" ./fifa14-host >"$report/game.log" 2>&1 &
pid=$!;printf '%s\n' "$pid" >"$report/game.pid"
(unset LD_PRELOAD LD_LIBRARY_PATH; exec "$root/compat/exitwatch" "$pid" "$root/quit.req") >"$report/exitwatch.log" 2>&1 9>&- &
exitwatch_pid=$!
if [[ $clocks_started == 1 ]];then
 clock_priv python3 port_clocks.py guard "$pid" >>"$report/clocks.log" 2>&1 &
 clocks_guard=$!
fi
if [[ ${FIFA14_DIAGNOSTIC:-0} == 1 ]];then
 (
  while kill -0 "$pid" 2>/dev/null;do
   printf '%s ' "$(date +%s)";awk '/^(MemAvailable|SwapFree):/{printf "%s ",$0}END{print ""}' /proc/meminfo
   awk '/^(VmRSS|VmSwap):/{printf "%s ",$0}END{print ""}' "/proc/$pid/status" 2>/dev/null || true;sleep 2
  done
 ) >"$report/memory.log" 2>&1 &
 monitor=$!
fi
wait "$pid";result=$?;pid=
exit "$result"
