# Write a compact report for the latest failed attempt.
fifa14_error_log() {
 local root=$1 phase=$2 result=$3 path pending
 shift 3
 case "$result" in 0|125|130|143) return 0;; esac
 pending=$(mktemp "$root/.fifa14-log.XXXXXX") || return 0
 if {
  printf 'FIFA 14\nFecha: %s\nFase: %s\nCodigo de salida: %s\n' "$(date '+%Y-%m-%d %H:%M:%S %z')" "$phase" "$result"
  printf 'Arquitectura: %s\nKernel: %s\n' "$(uname -m)" "$(uname -r)"
  for path in "$@"; do
   [[ -s $path ]] || continue
   printf '\n--- %s ---\n' "${path##*/}"
   tail -n 60 -- "$path" | cut -c1-600
  done
 } >"$pending" && mv -f -- "$pending" "$root/log.txt"; then
  return 0
 fi
 rm -f -- "$pending"
}
