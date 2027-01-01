#!/bin/sh
# Run on the pen. Expects files under /tmp/penos-lite/.
# Writes only /sys_data/panel/** and /data/pre_run.sh.
set -e

P=/sys_data/panel
T=/tmp/penos-lite

mkdir -p "$P/www" "$P/media/music" "$P/media/images" "$P/config" "$P/logs"

# Keep one copy of the previous payload for rollback.
if [ -f "$P/panel" ] && [ ! -f "$P/panel.xiangsu" ]; then
  cp "$P/panel" "$P/panel.xiangsu"
fi
if [ -f /data/pre_run.sh ] && [ ! -f "$P/pre_run.sh.before" ]; then
  cp /data/pre_run.sh "$P/pre_run.sh.before"
fi

# Atomic replace: the old inode may still be mapped by a running panel.
install_atomic() {
  src=$1
  dst=$2
  mode=$3
  tmp="${dst}.new.$$"
  cp "$src" "$tmp"
  chmod "$mode" "$tmp"
  mv -f "$tmp" "$dst"
}

install_atomic "$T/panel" "$P/panel" 755
install_atomic "$T/index.html" "$P/www/index.html" 644
if [ -f "$T/libhidefb.so" ]; then
  install_atomic "$T/libhidefb.so" "$P/libhidefb.so" 755
fi
if [ -f "$T/ai_helper" ]; then
  install_atomic "$T/ai_helper" "$P/ai_helper" 755
fi
if [ -f "$T/imgdec" ]; then
  install_atomic "$T/imgdec" "$P/imgdec" 755
fi
if [ -f "$T/oclrender" ]; then
  install_atomic "$T/oclrender" "$P/oclrender" 755
fi
if [ -f "$T/store_get" ]; then
  install_atomic "$T/store_get" "$P/store_get" 755
fi
if [ -f "$T/store_install.sh" ]; then
  install_atomic "$T/store_install.sh" "$P/store_install.sh" 755
fi
if [ -f "$T/ne_play.sh" ]; then
  install_atomic "$T/ne_play.sh" "$P/ne_play.sh" 755
fi
if [ -f "$T/ppk_install.sh" ]; then
  install_atomic "$T/ppk_install.sh" "$P/ppk_install.sh" 755
fi
if [ -f "$T/ocl_install.sh" ]; then
  install_atomic "$T/ocl_install.sh" "$P/ocl_install.sh" 755
fi

if [ -f "$T/boot.sh" ]; then
  install_atomic "$T/boot.sh" "$P/boot.sh" 755
fi
if [ -f "$T/S65usb-gadget" ]; then
  install_atomic "$T/S65usb-gadget" "$P/S65usb-gadget" 755
fi

install_atomic "$T/pre_run.sh" /data/pre_run.sh 755

# Bundle apps: use the stock panel's app installer when the original panel is
# present. Skip a bundle whose version is already the installed current one.
if [ -x "$P/panel.xiangsu" ]; then
  for p in "$T"/*.papp; do
    [ -f "$p" ] || continue
    base=$(basename "$p" .papp)
    id=$(printf '%s' "$base" | sed 's/^pen-//; s/-[^-]*$//')
    ver=${base##*-}
    if [ -n "$id" ] && [ "$(cat "$P/apps/$id/current" 2>/dev/null)" = "$ver" ]; then
      echo "skip $id $ver (already installed)" >>"$P/logs/install-apps.log"
      continue
    fi
    "$P/panel.xiangsu" app install "$p" >>"$P/logs/install-apps.log" 2>&1 || true
  done
fi

sync
echo INSTALL_OK
