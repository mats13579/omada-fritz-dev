#!/bin/sh
# ECSP Discovery Test — direkt vom 1200AX FRITZ!Repeater (reines Shell, kein Python)
#
# Sendet eine Discovery-Broadcast-Nachricht an den Omada Controller
# und lauscht auf PRE_ADOPT_REQUEST-Antworten.
#
# Verwendet nur POSIX-Shell-Befehle + nc (netcat).
#
# Usage:
#   chmod +x /tmp/test_discovery_1200ax.sh
#   /tmp/test_discovery_1200ax.sh

# ============================================================================
# Konfiguration
# ============================================================================

CONTROLLER_IP="192.168.178.243"
CONTROLLER_PORT=29810
BROADCAST_ADDR="192.168.178.255"
BROADCAST_PORT=29810

# LAN-MAC des 1200AX (bridge, vom Controller erkannt)
DEVICE_MAC="56:e6:36:eb:99:59"
DEVICE_MAC_LOWER="56:e6:36:eb:99:59"

# Model-Name
MODEL="EAP110"

# ============================================================================
# Hilfsfunktionen
# ============================================================================

# Zeichenzahl eines Strings
str_len() {
    printf '%s' "$1" | wc -c | tr -d ' '
}

# ============================================================================
# JSON-Payload erstellen
# ============================================================================

TIMESTAMP=$(date +%s)
TIMESTAMP_MS=$((TIMESTAMP * 1000))

# Lokale IP des 1200AX ermitteln
LOCAL_IP=$(ip route get 192.168.178.243 2>/dev/null | grep -o 'src [0-9.]*' | awk '{print $2}' || echo "192.168.178.9")

# Discovery-JSON (keine Leerzeichen, keine neuen Zeilen)
JSON_PAYLOAD="{\"header\":{\"seq\":1,\"version\":\"2.3.0\",\"verCap\":2,\"device\":\"ap\",\"mac\":\"${DEVICE_MAC_LOWER}\",\"type\":1,\"error\":0,\"timestamp\":${TIMESTAMP_MS}},\"body\":{\"deviceInfo\":{\"ip\":\"${LOCAL_IP:-192.168.178.9}\",\"isFactory\":true,\"name\":\"OpenOmada-AP\",\"model\":\"${MODEL}\",\"modelVersion\":\"4.0\",\"firmwareVersion\":\"5.0.4\",\"hardwareVersion\":\"4.0\",\"upTime\":0,\"cpuUti\":0,\"memUti\":0,\"wirelessLinked\":false,\"p2p\":false,\"supportBridge\":0,\"mainMac\":\"${DEVICE_MAC_LOWER}\"},\"deviceMisc\":{\"modelType\":\"NORMAL\",\"support_11ac\":false,\"support_lag\":false,\"supportMesh\":0,\"customizeRegion\":841,\"support_channelLimit\":false,\"channelLimit_mode\":0,\"supportDfs\":0,\"lanPortsNum\":1,\"lanVlanPorts\":[],\"lanPoePorts\":[],\"supportRoaming\":0},\"controllerSetting\":{\"controllerId\":\"\",\"destOmadacId\":\"\"}}}"

# Länge des JSON-Payloads
PAYLOAD_LEN=$(str_len "$JSON_PAYLOAD")

# ============================================================================
# Ausgabe
# ============================================================================

echo "============================================================"
echo "ECSP Discovery Test — direkt vom 1200AX (Shell, kein Python)"
echo "============================================================"
echo "Controller: ${CONTROLLER_IP}:${CONTROLLER_PORT}"
echo "Broadcast:  ${BROADCAST_ADDR}:${BROADCAST_PORT}"
echo "Device MAC: ${DEVICE_MAC}"
echo "Model:      ${MODEL}"
echo "JSON Length: ${PAYLOAD_LEN} bytes"
echo ""

# ============================================================================
# 4-Byte Big-Endian Length Prefix erstellen
# ============================================================================

# Funktion: Dezimal zu 4-Byte Big-Endian (hex)
dec_to_be4() {
    val=$1
    b1=$(( (val >> 24) & 0xFF ))
    b2=$(( (val >> 16) & 0xFF ))
    b3=$(( (val >> 8) & 0xFF ))
    b4=$(( val & 0xFF ))
    printf "\\x%02x\\x%02x\\x%02x\\x%02x" $b1 $b2 $b3 $b4
}

LENGTH_HEX=$(dec_to_be4 $PAYLOAD_LEN)
echo "Length Prefix (hex): ${LENGTH_HEX}"
echo ""

# ============================================================================
# Paket erstellen und senden
# ============================================================================

# Komplettes ECSP-Paket: 4-Byte Length + JSON
# printf format: \xHH für jedes Byte
PACKET="${LENGTH_HEX}${JSON_PAYLOAD}"

echo "Sending DISCOVERY (seq=1, isFactory=true)..."
echo "TX: $((4 + PAYLOAD_LEN)) bytes (4 byte header + ${PAYLOAD_LEN} byte JSON)"
echo "  Lokale IP: ${LOCAL_IP}"
echo ""

# Paket senden (nc ist zuverlässiger als /dev/tcp)
if command -v nc >/dev/null 2>&1; then
    # nc mit -u (UDP), -b (Broadcast erlauben), -s (lokal addr), -w1 (timeout)
    # Ziel: Broadcast-Adresse:Port
    printf '%b' "$PACKET" | nc -u -b -s $LOCAL_IP -p 0 -w1 $BROADCAST_ADDR $BROADCAST_PORT 2>/dev/null &
    NC_PID=$!
    
    # Kurz warten
    sleep 0.5
    
    # nc beenden
    kill $NC_PID 2>/dev/null
    wait $NC_PID 2>/dev/null
    
    echo "  ✓ Broadcast gesendet"
else
    echo "  ✗ nc (netcat) nicht verfügbar"
    exit 1
fi

# ============================================================================
# Auf Antwort lauschen (5 Sekunden)
# ============================================================================

echo ""
echo "Warte auf PRE_ADOPT_REQUEST (Timeout: 5s)..."
echo ""

# UDP-Listener mit nc
if command -v nc >/dev/null 2>&1; then
    # nc im Hintergrund auf Antwort lauschen lassen
    nc -u -l -p 0 -w5 2>/dev/null | while read -r line; do
        echo "RX: $line"
    done
    
    # Alternative: nc mit -q0 (sofort beenden nach EOF)
    # nc -u -l -p 0 -q0 2>/dev/null &
    # LISTENER_PID=$!
    # sleep 5
    # kill $LISTENER_PID 2>/dev/null
else
    echo "  ✗ nc nicht verfügbar — keine Antwort empfangen"
fi

echo ""
echo "============================================================"
echo "Test abgeschlossen."
echo "============================================================"
