#!/bin/sh
# PenOS Lite package installer. Runs on the pen as root.
# Usage: ppk_install.sh <file.ppk|file.papp>
# Installs .ppk to /sys_data/panel/ppk/<id>/<version> (runs install.sh if present)
# and .papp to /sys_data/panel/apps/<id>/<version>.
# Status: /tmp/pen_pack_status  ->  state|id|version|message
P=/sys_data/panel
ST=/tmp/pen_pack_status
LOG=$P/logs/pack-install.log
FILE="$1"
TMP=/tmp/pen_pack_x
ID=
VER=
NAME=

log() {
    printf '%s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$*" >> "$LOG"
}
st() {
    printf '%s|%s|%s|%s\n' "$1" "$ID" "$VER" "$2" > "$ST"
}
die() {
    log "FAIL $1"
    st "FAIL" "$1"
    rm -rf "$TMP"
    exit 1
}

mkdir -p "$P/logs" "$P/media/packages" "$P/ppk" "$P/apps"
[ -n "$FILE" ] && [ -f "$FILE" ] || die "file not found"
log "install $FILE"
rm -rf "$TMP"
mkdir -p "$TMP" || die "mkdir failed"
KIND=ppk
case "$FILE" in
    *.papp|*.PAPP) KIND=papp ;;
esac
st "RUNNING" "extract"
tar -xzf "$FILE" -C "$TMP" || die "not a valid tar.gz package"
[ -f "$TMP/manifest.json" ] || die "manifest.json missing"
MF="$TMP/manifest.json"
ID=$(sed -n 's/.*"id"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$MF" | head -1)
VER=$(sed -n 's/.*"version"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$MF" | head -1)
NAME=$(sed -n 's/.*"name"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$MF" | head -1)
[ -n "$ID" ] || die "manifest missing id"
[ -n "$VER" ] || die "manifest missing version"
case "$ID$VER" in
    *[!A-Za-z0-9._-]*) die "id/version has invalid chars" ;;
esac
if grep -q '"format"[[:space:]]*:[[:space:]]*"ppk"' "$MF"; then
    KIND=ppk
elif [ "$KIND" != "papp" ] && [ -f "$TMP/payload/app" ] && [ ! -f "$TMP/install.sh" ]; then
    KIND=papp
fi

if [ "$KIND" = "papp" ]; then
    st "RUNNING" "install papp"
    [ -f "$TMP/payload/app" ] || die "papp missing payload/app"
    DEST="$P/apps/$ID/$VER"
    mkdir -p "$DEST" "$P/apps/$ID/data" || die "mkdir dest failed"
    cp -f "$TMP/payload/app" "$DEST/app.new" &&
        chmod 755 "$DEST/app.new" &&
        mv -f "$DEST/app.new" "$DEST/app" || die "copy app failed"
    if [ -f "$TMP/payload/icon.rgb" ]; then
        cp -f "$TMP/payload/icon.rgb" "$DEST/icon.rgb.new" &&
            mv -f "$DEST/icon.rgb.new" "$DEST/icon.rgb" || die "copy icon failed"
    fi
    if [ -d "$TMP/payload/widgets" ]; then
        rm -rf "$DEST/widgets.new"
        mkdir -p "$DEST/widgets.new"
        cp -rf "$TMP/payload/widgets/." "$DEST/widgets.new/" || die "copy widgets failed"
        chmod 755 "$DEST/widgets.new"/* 2>/dev/null
        rm -rf "$DEST/widgets"
        mv "$DEST/widgets.new" "$DEST/widgets" || die "move widgets failed"
    fi
    cp -f "$MF" "$P/apps/$ID/manifest.json.new" &&
        mv -f "$P/apps/$ID/manifest.json.new" "$P/apps/$ID/manifest.json" ||
        die "copy manifest failed"
    printf '%s' "$VER" > "$P/apps/$ID/current.new" &&
        mv -f "$P/apps/$ID/current.new" "$P/apps/$ID/current" ||
        die "write current failed"
    sync
    rm -rf "$TMP"
    log "papp installed $ID $VER"
    st "OK" "papp installed"
    exit 0
fi

DEST="$P/ppk/$ID/$VER"
rm -rf "$DEST"
mkdir -p "$DEST" || die "mkdir dest failed"
if [ -d "$TMP/payload" ]; then
    cp -rf "$TMP/payload/." "$DEST/" || die "copy payload failed"
fi
cp -f "$MF" "$DEST/manifest.json" || die "copy manifest failed"
chmod -R 755 "$DEST" 2>/dev/null
if [ -f "$TMP/install.sh" ]; then
    st "RUNNING" "run install.sh"
    (
        cd "$DEST" &&
            PENOS_ROOT="$P" PPK_DIR="$DEST" PPK_ID="$ID" PPK_VERSION="$VER" \
            sh "$TMP/install.sh"
    ) >> "$LOG" 2>&1 || die "install.sh failed"
fi
if [ -f "$TMP/uninstall.sh" ]; then
    cp -f "$TMP/uninstall.sh" "$DEST/uninstall.sh" || true
fi
printf '%s' "$VER" > "$P/ppk/$ID/current.new" &&
    mv -f "$P/ppk/$ID/current.new" "$P/ppk/$ID/current" ||
    die "write current failed"
printf '%s\t%s\t%s\t%s\n' "$ID" "$VER" "$NAME" "$(date '+%Y-%m-%d %H:%M:%S')" \
    >> "$P/ppk/registry.tsv"
sync
rm -rf "$TMP"
log "ppk installed $ID $VER"
st "OK" "ppk installed"
exit 0
