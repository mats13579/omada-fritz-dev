#!/bin/bash
# Freetz-NG Build-Script
# Usage: ./build-freetz.sh <device> [target]
#   device: 1200ax | 7530ax
#   target: menuconfig | build | flash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

case "$1" in
  1200ax)
    SUBMODULE="references/freetz-ng-1200ax"
    CONFIG_SRC="${PROJECT_DIR}/etc/config-1200ax"
    CONFIG_DST="${PROJECT_DIR}/${SUBMODULE}/.config"
    ;;
  7530ax)
    SUBMODULE="references/freetz-ng-7530ax"
    CONFIG_SRC="${PROJECT_DIR}/etc/config-7530ax"
    CONFIG_DST="${PROJECT_DIR}/${SUBMODULE}/.config"
    ;;
  *)
    echo "Usage: $0 <1200ax|7530ax> [menuconfig|build|flash]"
    exit 1
    ;;
esac

CMD="${2:-build}"

cd "$PROJECT_DIR"

case "$CMD" in
  menuconfig)
    echo "=== Freetz-NG Menuconfig: $1 ==="
    if [ -f "$CONFIG_SRC" ]; then
      echo "  → Kopiere $CONFIG_SRC → $CONFIG_DST"
      cp "$CONFIG_SRC" "$CONFIG_DST"
    fi
    cd "$SUBMODULE"
    make menuconfig
    echo "  → Kopiere .config zurück nach $CONFIG_SRC"
    cp "$CONFIG_DST" "$CONFIG_SRC"
    cd "$PROJECT_DIR"
    ;;
  build)
    echo "=== Freetz-NG Build: $1 ==="
    if [ -f "$CONFIG_SRC" ]; then
      echo "  → Kopiere $CONFIG_SRC → $CONFIG_DST"
      cp "$CONFIG_SRC" "$CONFIG_DST"
    fi
    cd "$SUBMODULE"
    make
    cd "$PROJECT_DIR"
    ;;
  flash)
    echo "=== Freetz-NG Flash: $1 ==="
    if [ -f "$CONFIG_SRC" ]; then
      echo "  → Kopiere $CONFIG_SRC → $CONFIG_DST"
      cp "$CONFIG_SRC" "$CONFIG_DST"
    fi
    cd "$SUBMODULE"
    ./tools/push_firmware
    cd "$PROJECT_DIR"
    ;;
  *)
    echo "Unbekannter Befehl: $CMD"
    echo "Verfügt: menuconfig, build, flash"
    exit 1
    ;;
esac
