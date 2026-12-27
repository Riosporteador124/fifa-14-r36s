#!/bin/bash
# Per-launch LZ4 ZRAM reserve (768 MiB) with page-cluster=0 and exact restore.
# Prevents OOM kills on 1 GiB RAM handhelds; respects firmware swap >= 256 MiB
# and PORTLANDIA_MEMORY=0.
fifa14_memory_priv(){
 if [[ $(id -u) == 0 ]];then "$@";elif command -v sudo >/dev/null 2>&1;then sudo -n "$@";else return 1;fi
}
fifa14_memory_set(){
 printf '%s\n' "$2" | fifa14_memory_priv tee "$1" >/dev/null 2>&1
}
fifa14_memory_tool(){
 local tool=$1 candidate;shift
 for candidate in "/usr/sbin/$tool" "/sbin/$tool" "/usr/bin/$tool" "/bin/$tool";do
  if [[ -x $candidate ]];then fifa14_memory_priv "$candidate" "$@";return $?;fi
 done
 for candidate in /usr/bin/busybox /bin/busybox;do
  if [[ -x $candidate ]];then fifa14_memory_priv "$candidate" "$tool" "$@";return $?;fi
 done
 return 127
}
FIFA14_OWNS_ZRAM=0
FIFA14_OLD_SWAPPINESS=
FIFA14_OLD_CLUSTER=
fifa14_memory_start(){
 local size total swap alg algorithms cand
 case ${PORTLANDIA_MEMORY:-auto} in
  0|off) return 0;;
  auto|1|on) ;;
  *) return 2;;
 esac
 [ -r /sys/block/zram0/disksize ] || return 0
 total=$(awk '/^MemTotal:/ {print $2}' /proc/meminfo 2>/dev/null || echo 0)
 swap=$(awk '/^SwapTotal:/ {print $2}' /proc/meminfo 2>/dev/null || echo 0)
 [ "${total:-0}" -gt 0 ] && [ "$total" -le 2097152 ] || return 0
 if [ "${swap:-0}" -ge 262144 ];then
  echo '[fifa14/memory] firmware swap active; preserving configuration'
  return 0
 fi
 exec 12>/tmp/fifa14-zram.lock || return 0
 if command -v flock >/dev/null 2>&1; then flock -n 12 2>/dev/null || return 0; fi
 size=$(cat /sys/block/zram0/disksize 2>/dev/null || echo 1)
 [ "$size" = 0 ] || return 0
 grep -q '^/dev/zram0 ' /proc/swaps 2>/dev/null && return 0
 grep -q '^/dev/zram0 ' /proc/mounts 2>/dev/null && return 0
 algorithms=$(cat /sys/block/zram0/comp_algorithm 2>/dev/null || true)
 alg=
 for cand in lz4 lzo deflate;do
  if grep -qw "$cand" <<<"$algorithms";then alg=$cand;break;fi
 done
 [ -z "$alg" ] || fifa14_memory_set /sys/block/zram0/comp_algorithm "$alg" || true
 fifa14_memory_set /sys/block/zram0/disksize 805306368 || return 0
 if fifa14_memory_tool mkswap /dev/zram0 >/dev/null 2>&1 && fifa14_memory_tool swapon -p 100 /dev/zram0;then
  FIFA14_OWNS_ZRAM=1
  FIFA14_OLD_SWAPPINESS=$(cat /proc/sys/vm/swappiness 2>/dev/null || true)
  FIFA14_OLD_CLUSTER=$(cat /proc/sys/vm/page-cluster 2>/dev/null || true)
  fifa14_memory_set /proc/sys/vm/swappiness 100 || true
  fifa14_memory_set /proc/sys/vm/page-cluster 0 || true
  echo "[fifa14/memory] ZRAM 768 MiB (${alg:-default}, page-cluster=0) active"
 else
  fifa14_memory_set /sys/block/zram0/reset 1 || true
 fi
 return 0
}
fifa14_memory_stop(){
 [ "${FIFA14_OWNS_ZRAM:-0}" = 1 ] || return 0
 [ -z "${FIFA14_OLD_SWAPPINESS:-}" ] || fifa14_memory_set /proc/sys/vm/swappiness "$FIFA14_OLD_SWAPPINESS" || true
 [ -z "${FIFA14_OLD_CLUSTER:-}" ] || fifa14_memory_set /proc/sys/vm/page-cluster "$FIFA14_OLD_CLUSTER" || true
 fifa14_memory_tool swapoff /dev/zram0 >/dev/null 2>&1 || true
 fifa14_memory_set /sys/block/zram0/reset 1 || true
 FIFA14_OWNS_ZRAM=0
 echo '[fifa14/memory] ZRAM released and vm settings restored'
 return 0
}
