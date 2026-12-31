#!/bin/sh
# Custom PenOS Lite store installer. Runs on the pen.
# Usage: store_install.sh <id> <version> <download-url> [sha256]
# Writes only /sys_data/panel/** and /tmp.
# Status file: /tmp/pen_store_status  ->  state|id|version
P=/sys_data/panel
ST=/tmp/pen_store_status
LOG=$P/logs/store-install.log
ID="$1"
VER="$2"
URL="$3"
SHA="$4"
PAPP="/tmp/pen_store_$ID.papp"
TMP="/tmp/pen_store_x"

st() {
    printf '%s|%s|%s\n' "$1" "$ID" "$VER" > "$ST"
}
log() {
    printf '%s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$*" >> "$LOG"
}
die() {
    log "FAIL $1"
    st "失败"
    exit 1
}

mkdir -p "$P/logs"
case "$ID$VER" in
    *[!A-Za-z0-9._-]*) die "bad id/version" ;;
esac
[ -n "$ID" ] && [ -n "$VER" ] && [ -n "$URL" ] || die "missing args"
[ -x "$P/store_get" ] || die "store_get missing"

rm -rf "$TMP" "$PAPP"
mkdir -p "$TMP" || die "mkdir tmp failed"

st "下载中"
log "download $ID $VER $URL"
"$P/store_get" "$URL" "$PAPP" || die "download failed"
[ -s "$PAPP" ] || die "downloaded file empty"

if [ -n "$SHA" ]; then
    if command -v sha256sum >/dev/null 2>&1; then
        SUM=$(sha256sum "$PAPP" | awk '{print $1}')
        log "sha256 $SUM"
        [ "$SUM" = "$SHA" ] || { rm -f "$PAPP"; die "sha256 mismatch"; }
    else
        log "sha256sum unavailable, skipping check"
    fi
fi

st "安装中"
tar -xzf "$PAPP" -C "$TMP" || die "tar extract failed"
[ -f "$TMP/manifest.json" ] ||
    { rm -rf "$TMP" "$PAPP"; die "manifest missing"; }
[ -f "$TMP/payload/app" ] ||
    { rm -rf "$TMP" "$PAPP"; die "payload/app missing"; }
if ! grep -Eq "\"id\"[[:space:]]*:[[:space:]]*\"$ID\"" "$TMP/manifest.json"; then
    rm -rf "$TMP" "$PAPP"
    die "manifest id mismatch"
fi
if ! grep -Eq "\"version\"[[:space:]]*:[[:space:]]*\"$VER\"" "$TMP/manifest.json"; then
    rm -rf "$TMP" "$PAPP"
    die "manifest version mismatch"
fi

DEST="$P/apps/$ID/$VER"
mkdir -p "$DEST" "$P/apps/$ID/data" || die "mkdir dest failed"

cp -f "$TMP/payload/app" "$DEST/app.new" || die "copy app failed"
chmod 755 "$DEST/app.new" || die "chmod app failed"
mv -f "$DEST/app.new" "$DEST/app" || die "move app failed"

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

cp -f "$TMP/manifest.json" "$P/apps/$ID/manifest.json.new" &&
    mv -f "$P/apps/$ID/manifest.json.new" "$P/apps/$ID/manifest.json" ||
    die "copy manifest failed"

printf '%s' "$VER" > "$P/apps/$ID/current.new" &&
    mv -f "$P/apps/$ID/current.new" "$P/apps/$ID/current" ||
    die "write current failed"

sync
rm -rf "$TMP" "$PAPP"
log "installed $ID $VER"
st "完成"
exit 0
