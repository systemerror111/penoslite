#!/bin/sh
# Pen-side NetEase: resolve a free track and download it to the music library.
# Usage: ne_play.sh <id> <display name>
# Status file: /tmp/ne_play_status -> ok|/path/to.mp3  /  vip|  /  fail|
P=/sys_data/panel
ID=$1
NAME=$2
ST=/tmp/ne_play_status
U="/tmp/ne_url_$ID.json"
rm -f "$U"
"$P/store_get" \
    "https://music.163.com/api/song/enhance/player/url?id=$ID&ids=%5B$ID%5D&br=128000" \
    "$U" || { echo "fail|" > "$ST"; exit 1; }
if grep -q '"url":null' "$U"; then
    echo "vip|" > "$ST"
    exit 2
fi
URL=$(sed 's/.*"url":"\([^"]*\)".*/\1/' "$U" | sed 's/^http:/https:/')
if [ -z "$URL" ] || [ "$URL" = "$U" ]; then
    echo "fail|" > "$ST"
    exit 1
fi
SAFE=$(printf '%s' "$NAME" | tr -d '/\\?:*"<>|' | tr ' ' '_' | cut -c1-60)
[ -n "$SAFE" ] || SAFE="ne"
DEST="$P/media/music/NE_${ID}_${SAFE}.mp3"
PART="$DEST.part"
rm -f "$PART"
"$P/store_get" "$URL" "$PART" || { rm -f "$PART"; echo "fail|" > "$ST"; exit 1; }
[ -s "$PART" ] || { rm -f "$PART"; echo "fail|" > "$ST"; exit 1; }
mv -f "$PART" "$DEST" || { rm -f "$PART"; echo "fail|" > "$ST"; exit 1; }
echo "ok|$DEST" > "$ST"
exit 0
