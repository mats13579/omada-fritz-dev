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
    IMAGE_PATTERN="FRITZ.Repeater_1200_AX-*.image"
    ;;
  7530ax)
    SUBMODULE="references/freetz-ng-7530ax"
    CONFIG_SRC="${PROJECT_DIR}/etc/config-7530ax"
    CONFIG_DST="${PROJECT_DIR}/${SUBMODULE}/.config"
    IMAGE_PATTERN="FRITZ.Box_7530_AX-*.image"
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
    if [ ! -f "$CONFIG_SRC" ]; then
      echo "  ❌ Keine Config vorhanden: $CONFIG_SRC"
      echo "  → Zuerst menuconfig ausführen: $0 $1 menuconfig"
      exit 1
    fi
    echo "  → Kopiere $CONFIG_SRC → $CONFIG_DST"
    cp "$CONFIG_SRC" "$CONFIG_DST"
    cd "$SUBMODULE"
    make
    cd "$PROJECT_DIR"
    ;;
  flash)
    echo "=== Freetz-NG Flash: $1 ==="
    if [ ! -f "$CONFIG_SRC" ]; then
      echo "  ❌ Keine Config vorhanden: $CONFIG_SRC"
      echo "  → Zuerst menuconfig + build ausführen: $0 $1 menuconfig && $0 $1 build"
      exit 1
    fi
    echo "  → Kopiere $CONFIG_SRC → $CONFIG_DST"
    cp "$CONFIG_SRC" "$CONFIG_DST"
    cd "$SUBMODULE"
    # Prüfen ob Firmware-Image existiert
    IMAGE_FILE=$(ls -1 images/$IMAGE_PATTERN 2>/dev/null | head -1)
    if [ -z "$IMAGE_FILE" ]; then
      echo "  ❌ Kein Firmware-Image gefunden: images/$IMAGE_PATTERN"
      echo "  → Zuerst build ausführen: $0 $1 build"
      exit 1
    fi
    echo "  → Flash: $IMAGE_FILE"
    ./tools/push_firmware "$IMAGE_FILE"
    cd "$PROJECT_DIR"
    ;;
  *)
    echo "Unbekannter Befehl: $CMD"
    echo "Verfügt: menuconfig, build, flash"
    exit 1
    ;;
esac
