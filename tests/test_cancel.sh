#!/usr/bin/env bash
# "cancel" on stdin stops the job and the tools it started.
set -u
RUFUX="$(readlink -f "${1:-./build/rufux}")"
TMP="$(mktemp -d)"
# The stopped job cannot remove its own cookie file, so this test does.
ls /tmp/rufux-msdl-* 2>/dev/null > "$TMP/before"
trap 'for f in /tmp/rufux-msdl-*; do grep -qxF "$f" "$TMP/before" || rm -f "$f"; done; rm -rf "$TMP"' EXIT
# A download tool that never finishes, standing in for any long-running step.
printf '#!/bin/sh\necho $$ > "%s/pid"\nexec sleep 30\n' "$TMP" > "$TMP/curl"
chmod +x "$TMP/curl"

start=$SECONDS
(for _ in $(seq 100); do [ -s "$TMP/pid" ] && break; sleep 0.1; done; echo cancel) |
  PATH="$TMP:$PATH" RUFUX_MSDL_NO_CACHE=1 "$RUFUX" download-windows --version 11 --edition 0 --list-langs --cancel-on-stdin >/dev/null 2>&1
rc=$?
[ -s "$TMP/pid" ] || { echo "FAIL: the job never started its tool"; exit 1; }
[ "$rc" != 0 ] && [ $((SECONDS - start)) -lt 15 ] || { echo "FAIL: not cancelled (rc=$rc)"; exit 1; }
sleep 0.5
# A zombie has exited and only waits to be reaped.
state="$(awk '/^State:/{print $2}' "/proc/$(cat "$TMP/pid")/status" 2>/dev/null)"
if [ -n "$state" ] && [ "$state" != Z ]; then echo "FAIL: tool still running"; exit 1; fi
echo "PASS: cancel stops the job and its tools"
