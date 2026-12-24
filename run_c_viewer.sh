#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

PORT="8765"
ARGS=("$@")
for ((i=0; i<${#ARGS[@]}; i++)); do
  a="${ARGS[$i]}"
  if [[ "$a" == "--port" || "$a" == "-p" ]] && (( i + 1 < ${#ARGS[@]} )); then
    PORT="${ARGS[$((i+1))]}"
  elif [[ "$a" == --port=* ]]; then
    PORT="${a#--port=}"
  elif [[ "$a" =~ ^[0-9]+$ ]] && (( i == 0 )); then
    PORT="$a"
  fi
done

if [ ! -x ./embodied_server ] || [ src/c_server.c -nt ./embodied_server ] || [ src/world.c -nt ./embodied_server ] || [ src/world.h -nt ./embodied_server ]; then
  echo "Building native -O3 C server..."
  clang -O3 -march=native -std=c11 -Isrc src/world.c src/c_server.c -lm -o embodied_server
fi

echo "Opening http://127.0.0.1:${PORT} ..."
(sleep 0.4 && open "http://127.0.0.1:${PORT}") &
exec ./embodied_server "$@"
