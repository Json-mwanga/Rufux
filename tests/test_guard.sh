#!/usr/bin/env bash
# A disk claimed by something else must not be written. Needs root and a loop device.
set -u
RUFUX="${1:-./build/rufux}"
[ "$(id -u)" = 0 ] && command -v losetup >/dev/null || { echo "SKIP: needs root"; exit 77; }
TMP="$(mktemp -d)"
DEV="" HOLD=""
trap '[ -n "$HOLD" ] && kill "$HOLD" 2>/dev/null; [ -n "$DEV" ] && losetup -d "$DEV"; rm -rf "$TMP"' EXIT
truncate -s 16M "$TMP/disk.img"
head -c 1M /dev/urandom > "$TMP/src.img"
DEV="$(losetup -f --show "$TMP/disk.img")" || { echo "SKIP: no loop device"; exit 77; }

# Hold an exclusive claim, as LVM, encrypted volumes and swap do.
python3 -c 'import os,sys,time; os.open(sys.argv[1], os.O_RDONLY|os.O_EXCL); print(flush=True); time.sleep(60)' "$DEV" > "$TMP/ready" &
HOLD=$!
for _ in $(seq 50); do [ -s "$TMP/ready" ] && break; sleep 0.1; done

if "$RUFUX" write "$TMP/src.img" "$DEV" --real --yes --allow-fixed >/dev/null 2>&1; then
  echo "FAIL: wrote to a claimed disk"; exit 1
fi
cmp -s -n 1048576 "$TMP/src.img" "$DEV" && { echo "FAIL: claimed disk was changed"; exit 1; }
echo "PASS: claimed disk refused"
kill "$HOLD"; wait "$HOLD" 2>/dev/null; HOLD=""
"$RUFUX" write "$TMP/src.img" "$DEV" --real --yes --allow-fixed --verify >/dev/null 2>&1 \
  || { echo "FAIL: free disk not written"; exit 1; }
echo "PASS: free disk written and verified"
