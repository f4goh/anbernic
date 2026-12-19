#!/bin/sh

# HELP: Amiga 500 / 500+ / 1200 Emulator (SDL2)
# ICON: amiga
# GRID: Amiga

. /opt/muos/script/var/func.sh

APP_BIN="amiga-arm64"
SETUP_APP "$APP_BIN" ""

cd /run/muos/storage/application/amiga

./$APP_BIN
