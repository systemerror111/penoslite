#!/bin/sh
# PenOS Lite OCL face installer. Runs on the pen as root.
# Usage: ocl_install.sh <file.ocl>
# Installs to /sys_data/panel/ocl/<id>/<version>/
# Status: /tmp/pen_ocl_status ->  OK|id|version|target|name  or  FAIL|reason
P=/sys_data/panel
ST=/tmp/pen_ocl_status
LOG=$P/logs/ocl-install.log
FILE="$1"
TMP=/tmp/pen_ocl_x

fail() {
    printf 'FAIL|%s\n' "$*" > "$ST"
    printf '%s FAIL %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$*" >> "$LOG"
    rm -rf "$TMP"
    exit 1
}
mkdir -p "$P/logs" "$P/ocl" "$P/media/packages"
[ -f "$FILE" ] || fail "file not found"
rm -rf "$TMP"
mkdir -p "$TMP" || fail "mkdir failed"
tar -xzf "$FILE" -C "$TMP" || fail "not a valid tar.gz ocl"
[ -f "$TMP/manifest.json" ] || fail "manifest.json missing"
MF="$TMP/manifest.json"
FLAT=/tmp/pen_ocl_mf
tr -d '\n\r' < "$MF" > "$FLAT"
get() {
    grep -o "\"$1\"[[:space:]]*:[[:space:]]*\"[^\"]*\"" "$FLAT" | head -1 | sed 's/^[^:]*:[[:space:]]*"//; s/"$//'
}
ID=$(get id)
VER=$(get version)
NAME=$(get name)
TARGET=$(get target)
OVERLAY=$(grep -o '"overlay"[[:space:]]*:[[:space:]]*[a-z]*' "$FLAT" | head -1 | grep -c 'true')
[ -n "$ID" ] || fail "missing id"
[ -n "$VER" ] || fail "missing version"
[ -n "$TARGET" ] || TARGET=clock
case "$ID$VER" in
    *[!A-Za-z0-9._-]*) fail "id/version invalid chars" ;;
esac
case "$TARGET" in
    clock|lock|both) ;;
    *) fail "target must be clock|lock|both" ;;
esac
[ -f "$TMP/index.html" ] || [ -f "$TMP/face.rgb565" ] || fail "need index.html or face.rgb565"
DEST="$P/ocl/$ID/$VER"
rm -rf "$DEST"
mkdir -p "$DEST" || fail "mkdir dest failed"
cp -r "$TMP/." "$DEST/" || fail "copy failed"
printf 'OK|%s|%s|%s|%s\n' "$ID" "$VER" "$TARGET" "$NAME" > "$ST"
printf '%s OK %s %s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$ID" "$VER" "$TARGET" >> "$LOG"
rm -rf "$TMP"
exit 0
