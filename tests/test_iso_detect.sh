#!/usr/bin/env bash
# Windows and casper detection, including a UDF list longer than 64 KB.
set -euo pipefail
BIN=$1
for t in genisoimage 7z bsdtar; do command -v "$t" >/dev/null || { echo "skip: $t missing"; exit 77; }; done
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/win/sources" "$T/win/boot" "$T/live/casper"
for i in $(seq 1 1500); do : > "$T/win/boot/a_long_windows_media_file_name_$i.dll"; done
echo x > "$T/win/sources/install.wim"
echo x > "$T/live/casper/vmlinuz"
genisoimage -quiet -udf -V WIN -o "$T/win.iso" "$T/win"
genisoimage -quiet -J -r -V LIVE -o "$T/live.iso" "$T/live"
has() { "$BIN" probe "$1" --detail | grep -qx "$2" || { echo "FAIL: $1: expected '$2'"; exit 1; }; }
has "$T/win.iso" "windows: yes"
has "$T/win.iso" "casper: no"
has "$T/live.iso" "windows: no"
has "$T/live.iso" "casper: yes"
echo "iso detect OK"
