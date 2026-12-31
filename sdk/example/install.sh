#!/bin/sh
# Runs on the pen as root, cwd = install dir, env:
#   PENOS_ROOT=/sys_data/panel  PPK_DIR=<install dir>  PPK_ID=...  PPK_VERSION=...
set -e
mkdir -p "$PENOS_ROOT/bin"
ln -sf "$PPK_DIR/bin/hello" "$PENOS_ROOT/bin/hello" 2>/dev/null || true
echo "installed hello -> $PENOS_ROOT/bin/hello"
