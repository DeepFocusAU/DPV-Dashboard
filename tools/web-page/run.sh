#!/bin/sh
# Tries out the boards' web page on a PC: sh run.sh 8080 handset, then open http://127.0.0.1:8080
# Then: sh run.sh 8080 sender. Needs g++. The page password is shown at the start.
here=$(cd "$(dirname "$0")" && pwd)
root="$here/../.."
out=$(mktemp -d)
trap 'rm -r "$out"' EXIT
board=$([ "$2" = sender ] && echo sender-lora32 || echo handset)
cat > "$out/dpv_build.h" <<EOF
#define DPV_BOARD "$board"
#define DPV_BUILD "pretend"
#define DPV_VERSION "1a2b3c4"
#define DPV_WIFI_SSID "HomeNetwork"
#define DPV_WIFI_PASSWORD "not a real one"
#define DPV_PAGE_PASSWORD ""
EOF
g++ -std=c++17 -Wall -DARDUINO -I"$here/stubs" -I"$out" -I"$root/lib/DpvWifi" -I"$root/lib/DpvApp" "$here/server.cpp" \
  "$root/lib/DpvWifi/DpvWifi.cpp" "$root/lib/DpvApp/SettingsForm.cpp" "$root/lib/DpvApp/DpvDefaults.cpp" -o "$out/server" || exit 1
"$out/server" "$@"
