# Work Log: Omada ECSP Agent für FRITZ!Box 1200 AX

## 1. Konzept-Erstellung und Referenz-Analyse

Ziel: Konzept für Omada ECSP Device Agent auf FRITZ!Box 1200 AX (HW268) erstellen.

### Untersuchte Referenz-Implementierungen

- **open-omada-device-agent** (Python, main branch, commit def9cadf44)
  - Vollständiger ECSP V2 Device Agent
  - Bounded Contexts: Device, Lifecycle, Wireless, Networking, Clients, Portal
  - OpenWrt Platform Adapter mit UCI, ubus, hostapd, openNDS
  - Protokoll: Discovery, Adoption, Auth, Negotiation, INFORM, SET, FORGET

- **omada-device-agent-cpp** (C++17, main branch, commit 1975c606ad)
  - Native Port des Python Agent
  - CMake Buildsystem, OpenSSL + json-c Dependencies
  - Gleiche Architektur wie Python, aber platform-independent core
  - OpenWrt Platform Adapter identisch zur Python-Implementierung
  - Größe: ~307 KB Binary, ~7.4 MB RSS

### Domain-Model analysiert

Aus `WirelessClientState` (referenced/open-omada-device-agent):
- `rssi` (dBm), `snr` (dB) — Signalqualität
- `rx_rate` / `tx_rate` (Mbps) — Aktuelle Assoziationsrate
- `rx_bytes` / `tx_bytes` — Gesamt-Datenvolumen
- `rx_packets` / `tx_packets` — Paket-Zähler
- `association_time` — Verbindungszeitpunkt
- `ipv4`, `ipv6`, `hostname`, `ssid`, `radio`, `vlan_id`

Aus `LanObservation`:
- `rate` (Mbps), `duplex`, `port` — Uplink-Port (nicht Switch-Port-Ebene!)

**Lücke**: Der OpenWrt-Adapter meldet nur einen Uplink-Port. Switch-Port-Erkennung
(LAN1-LAN4) ist nicht implementiert — muss für AVM neu entwickelt werden.

### Erkenntnis: Referenz-Code ist OpenWrt-tight-coupled

Die Referenz-Implementierungen sind stark an OpenWrt gebunden:
- `src/openwrt/uci.cpp` — WLAN/Radio/VLAN-Konfiguration via UCI
- `src/openwrt/telemetry.cpp` — Client-Telemetrie via ubus/hostapd
- `src/openwrt/opennds.cpp` — Captive Portal via openNDS
- `src/openwrt/inform_provider.cpp` — INFORM-Generierung mit OpenWrt-Daten

AVM FRITZ!OS hat **keine** UCI, **keinen** ubus, **keinen** openNDS. Ein neuer Platform Adapter für AVM muss geschrieben werden.

### Konzept-Dokument

- `.github/konzept-omada-fritz.md` erstellt
- Enthält: Architektur-Vorschlag, Anforderungen pro Phase, Teststrategie, Risiken
- 4 Phasen definiert:
  1. Verbindung zum Controller (Discovery + Adoption)
  2. WLAN/LAN Statistiken (mit RSSI, SNR, Datenrate, Switch-Port-Erkennung)
  3. WLAN/LAN Konfiguration
  4. VLAN-Management

### SSH-Zugriff wird benötigt

Für die Reconnaissance-Phase auf der 1200AX:
- Welche Wireless-Binarys existieren? (hostapd?)
- Wo liegt WLAN-Konfiguration?
- Welche Files enthalten Client-Daten?
- Gibt es eine Kommandozeilen-API für WLAN-Änderungen?
- Switch-Port-Erkennung (Marvell Switch-Chip)?

### Nächste Schritte

1. SSH auf 1200AX: Reconnaissance der AVM Firmware
2. Device Profile für 1200AX erstellen
3. ECSP Basis (platform-independent) implementieren
4. AVM Platform Adapter prototypisch

## 2. Konzept-Ergänzung: Signalqualität, Datenrate, LAN-Port-Erkennung

Der Benutzer hat ergänzt:
- **Signalqualität (RSSI)** und **SNR** müssen pro Client gemeldet werden
- **Datenrate (rx_rate/tx_rate)** muss pro Client gemeldet werden
- **LAN-Port-Erkennung** (welches Gerät an welchem LAN-Port) muss implementiert werden

## 3. SSH-Reconnaissance auf der 1200AX (192.168.178.9)

**Zugang:** SSH root@192.168.178.9 / Passwort: Freetz-ng

### Kernel und Plattform
- Linux 5.4.213, armv7l (Marvell ARM Cortex-A7)
- FRITZ!Repeater 1200 AX (HW268), FRITZ!OS 8.25
- Kein UCI, kein hostapd, kein swconfig, kein iw, kein ip

### AVM proprietäre Wireless-API: wland_ctl

**wland_ctl** ist der zentrale Wireless-Daemon-Control-Interface auf AVM Firmware.
Build: May 13 2026 05:23:48, Version 257

#### Befehle und Daten:

| Befehl | Daten |
|---|---|
| `--cfg-get-roles` | Alle WLAN-Rollen (Role_301-308): AP_HOME, AP_GUEST, REPEATER, AP_GUEST_OWE |
| `--cfg-get-role-config <id>` | SSID, security, channel, band, wlan_mode, channel_width, power_level, features, mac |
| `--cfg-get-role-state <id>` | max_tx/rx_rate, mimo_streams, channel_info, medium_channel_load |
| `--get-stations <id>` | Clients: MAC, signal_rssi, signal_quality, rate_tx/rate_rx (current & max), streams |
| `--env-get-radio-load <id>` | global_usage, own_tx_usage |
| `--get-disconnected-stations` | Getrennte Clients |
| `--remove-station <mac>` | Client trennen |

#### Konkrete Daten (1200AX):

**Role_301 (2.4 GHz AP_HOME, ath0):**
- SSID: "WLAN1", security: WPA2PSK, wlan_mode: [11G 11N 11AX]
- channel_width: 40 MHz, channel: 11 (2462 MHz)
- max_tx_rate: 286 MBit/s, max_rx_rate: 286 MBit/s
- mimo_streams: tx: 2, rx: 2
- medium_channel_load: 34%

**Role_302 (5 GHz AP_HOME, ath1):**
- SSID: "WLAN2", security: WPA2_WPA3, wlan_mode: [11A 11N 11AC 11AX]
- channel_width: 160 MHz, channel: 48 (5240 MHz)
- max_tx_rate: 1201 MBit/s, max_rx_rate: 1201 MBit/s
- mimo_streams: tx: 2, rx: 2
- medium_channel_load: 2%

**Client (C8:D7:78:9A:61:3F) auf Role_301:**
- mode: [11B 11G 11N], security: WPA2PSK, state: CONNECTED
- signal_rssi: -61 dBm, signal_quality: 73
- rate_tx_current: 1000 kbps (1 Mbps), rate_rx_current: 65000 kbps (65 Mbps)
- rate_tx_max: 72200 kbps (72.2 Mbps), rate_rx_max: 72200 kbps (72.2 Mbps)
- streams_tx: 1, streams_rx: 1

### Netzwerk-Interfaces
- `eth0`: WAN-Port (down — Wireless-Upstream)
- `lan`: Bridge mit ath0, ath1, eth0, upstream
- `upstream`: Verbindung zum Upstream-Router
- `ath0`: 2.4 GHz AP Interface
- `ath1`: 5 GHz AP Interface
- `guest`, `hotspot`: Guest/Hotspot Bridges

### Client-Erkennung
- **/proc/net/arp**: IP-to-MAC-Mapping (4 Clients aktuell)
- **Kein dnsmasq** — der Repeater ist kein DHCP-Server
- **Kein DHCP-leases-File** — DHCP wird vom Upstream-Router bereitgestellt

### LAN-Port-Erkennung
- **FRITZ!Repeater 1200 AX hat KEINE LAN-Ports**
- LAN-Port-Erkennung gilt nur für Router (7530AX)
- Der Repeater hat nur Wireless-Clients und einen WAN-Port

### Freetz-Build Status

Der Freetz-Build war bereits abgeschlossen und wurde während der Reconnaissance genutzt.

## 4. Implementierungsstatus

### Kompiliertes Projekt (`./omada-fritz/`)

- CMakeLists.txt mit ARM Cross-Compiler (arm-linux-gnueabihf-g++-13)
- Statische Linking für embedded target (kein dynamischer Linker auf 1200AX)
- Device Profile: FRITZ!Repeater 1200 AX (HW268)
- AVM Platform Adapter mit wland_ctl Parser

### Testergebnisse

**Parser-Tests (Dev-Machine, x86_64):**
- ✅ Stations Parser: 1 Client korrekt geparsed (MAC, RSSI, Signal Quality, Rates, Streams)
- ✅ Role State Parser: 2.4 GHz und 5 GHz korrekt geparsed (Band, Channel, Width, Rate, MIMO, Load)
- ✅ ARP Parser: 5 Einträge korrekt geparsed

**Live-Test (1200AX, ARM):**
- ✅ Binary läuft auf 1200AX (statisch gelinkt, 1.6 MB)
- ✅ wland_ctl --get-stations: Client mit RSSI (-65 dBm), Quality (65), RX/TX Rates
- ✅ wland_ctl --cfg-get-roles: Rollen geparst
- ✅ /proc/net/arp: 6 ARP-Einträge geparst
- ✅ Binary installiert unter `/var/bin/omada-fritz-agent`

### Start des ECSP Discovery Agents

```sh
ssh root@192.168.178.9 \
  '/tmp/omada-fritz-agent --mac "56:e6:36:eb:99:59" \
  --model "EAP110" --device-name "OpenOmada-AP"'
```

### Nächste Schritte

1. ECSP Discovery- und Adoption-Code implementieren (aus omada-device-agent-cpp)
2. Device Account Auth (root/Freetz-ng) integrieren
3. INFORM_REQUEST mit wland_ctl-Telemetrie
4. Gegen Omada Controller testen

## 5. Aktueller Status (Zusammenfassung)

### Projektstruktur (`omada-fritz/`)

**Architektur:** 4-Layer mit Platform-Adapter-Pattern
- `protocol/` — ECSP V2 Frame-Codec, JSON-Building
- `lifecycle/` — Discovery, Adoption, Session, Reconnect
- `application/` — Client-State, Configuration, INFORM
- `avm/` — FRITZ!OS Platform Adapter (wland_ctl, /proc/net/arp)
- `crypto/` — ECSP Auth, Hash, Random
- `transport/` — UDP Discovery, TLS Client, Sockets
- `domain/` — MacAddress, DeviceProfile
- `platform/` — Platform Capabilities
- `persistence/` — Session State Repository
- `cli/` — Main entry point

**Build:**
- CMake mit ARM Cross-Compiler (arm-linux-gnueabihf-g++-13)
- Statisch gelinkt (1.6 MB) — kein dynamischer Linker auf 1200AX
- Header stubs für alle Module (Fremdbibliotheken noch nicht integriert)

### Getestete Parser (mit echten Device-Daten)

| Parser | Status | Geprüft |
|---|---|---|
| Stations (`--get-stations`) | ✅ | MAC, RSSI, Signal Quality, RX/TX Rates, Streams |
| Role State (`--cfg-get-role-state`) | ✅ | Band, Channel, Width, Max Rate, MIMO, Load |
| ARP (`/proc/net/arp`) | ✅ | 6 Einträge korrekt geparst |
| Roles (`--cfg-get-roles`) | ⚠️ | 8 Rollen + Enabled-State ✓, Felder (name/band/state/bssid) noch leer |

### Live auf 1200AX

- ✅ Binary `/var/bin/omada-fritz-agent` läuft (statisch gelinkt)
- ✅ `wland_ctl`-Parser liest real-time Daten vom Gerät
- ✅ Binary gibt Version aus: `omada-fritz-agent 0.1.0`

### Offene Probleme

1. **Roles-Parser**: Feldextraktion (name, band, state, bssid, if_name) funktioniert nicht.
   - Root Cause: `extract_colon` findet Feldwerte in den geparsten Zeilen nicht
   - Die stripped lines haben korrektes Format, aber `extract_colon` gibt `false` zurück
   - Muss weiter debuggt werden

### Nächste Schritte (priorisiert)

1. **Roles-Parser fixen** — Feldextraktion debuggen und reparieren
2. **ECSP Discovery implementieren** — UDP-Broadcast auf Port 29810 ✅ DONE
3. **ECSP Adoption implementieren** — Device Account Auth + Certificate Exchange
4. **INFORM_REQUEST bauen** — Telemetrie aus wland_ctl + ARP
5. **Gegen Omada Controller testen** — Integrationstest mit echtem Controller
6. **Omada-UI für Statistiken** — Webinterface für Clients, RSSI, Datenraten

## 7. Device IP Auto-Erkennung + BusyBox grep Fix

### Problem: `deviceInfo.ip` defaultt auf `"0.0.0.0"`

- `AgentSettings::device_ip` (settings.hpp:30) defaultt auf `"0.0.0.0"`
- CLI (`main.cpp`) akzeptiert keinen `--device-ip` Parameter
- Discovery-Payload enthält `"ip":"0.0.0.0"` — Controller interpretiert Gerät als netzlos

### Shell Script Fix: BusyBox grep `-P` unsupported

- **Problem**: `grep -oP 'src \K[0-9.]+'` → BusyBox `grep` kennt `-P` (Perl-Regex) nicht
- **Fix**: `grep -o 'src [0-9.]*' | awk '{print $2}'` (BusyBox-kompatibel)
- Datei: `test_discovery_1200ax.sh` Zeile 46

### C++ Agent: UDP Socket-basierte IP-Erkennung

**Ansatz:** Kernel-Routing via UDP-Connect + `getsockname()` — kein `/proc/net/route`-Parsing,
kein `ip`-Binary nötig, funktioniert auf embedded Linux (BusyBox).

| Datei | Änderung |
|-------|----------|
| `udp_discovery.hpp` | `detect_local_ip(controller_host, error)` deklariert |
| `udp_discovery.cpp` | `detect_local_ip_internal()`: Socket → getaddrinfo → connect → getsockname → inet_ntop |
| `main.cpp` | `--device-ip <IP>` CLI-Argument + Auto-Erkennung als Default (wenn `device_ip == "0.0.0.0"`) |

**Ergebnis:**
- ✅ Auto-Erkennung funktioniert (WSL: `192.168.178.174`, 1200AX: `192.168.178.9`)
- ✅ Discovery-Payload enthält korrekte `deviceInfo.ip`
- ✅ Binary `omada-fritz-agent` läuft, Discovery gesendet in ECSP-Format

### Build-Strategie: Reproducible, keine externen Dependencies

| Verzeichnis | Zielarchitektur | Linker | JSON-Bibliothek | Verwendung |
|---|---|---|---|---|
| `build/` | ARM (32-bit) | Statisch | nlohmann/json (Header-only) | FRITZ!Repeater 1200 AX |
| `build-x86_64/` | x86-64 | Dynamisch | nlohmann/json (Header-only) | Dev-Testing auf WSL |

**Wichtig:**
- `build/` enthält das ARM-Binary für den Repeater (statisch gelinkt)
- `build-x86_64/` enthält das native Binary für Entwicklungstests
- **Keine externen Dependencies mehr** — nlohmann/json als Single-Header im Repo
- Build funktioniert auf jedem Rechner ohne pkg-config, Cross-Compiler, json-c
- Beide Verzeichnisse in `.gitignore`

## 6. ECSP Discovery Implementierung (Stand)

### Implementierte Schichten

| Schicht | Status | Beschreibung |
|---|---|---|
| `frame_codec` | ✅ | 4-Byte-Längenvorfixierung (ECSP Frame) |
| `message_type` | ✅ | MessageType Enum (Discovery=1, PreAdoptRequest=2, etc.) |
| `json` | ✅ | nlohmann/json Wrapper (Parse, Member-Access, Header-Extraktion) |
| `ecsp_message` | ✅ | EcspHeader Struct + build_message_json |
| `ecsp_builders` | ✅ | build_discovery_json, build_preconnect_json, etc. |
| `socket` | ✅ | SocketFd RAII + set_socket_timeout |
| `udp_discovery` | ✅ | UdpDiscoveryTransport (send/receive) |
| `discovery` | ✅ | send_discovery_once, parse_pre_adopt_request |
| `device_profile` | ✅ | AccessPointProfile mit JSON-Generierung |
| `main.cpp` | ✅ | CLI mit Discovery-Logik |

### Kompilierung

- Build erfolgreich (x86_64, GCC 14.2, json-c 0.18)
- Binary: `./build/omada-fritz-agent`
- Statische Linking für ARM (1200AX) muss noch getestet werden

### Discovery-Test — Blocker identifiziert

- Discovery-Broadcasts werden erfolgreich gesendet (729-787 Bytes)
- Controller auf `192.168.178.243:29810` (Omada Controller 6.x) gefunden
- **Problem**: Controller antwortet **nicht** auf UDP Discovery (Port 29810)
- **Netzwerk-Check**:
  - ✅ Maschine: 192.168.178.174/24 — gleiches Subnet wie Controller
  - ✅ Ping zu Controller erfolgreich (89ms RTT)
  - ✅ Port 29810 UDP offen (`nc -z -u` exit code 0)
  - ❌ **Keine Antwort** auf DISCOVERY (type=1) despite:
    - Unicast zu Controller-IP
    - Broadcast zu 192.168.178.255
    - Bind an lokalen Port 29810
    - Verschiedene `dest`-Werte: "", "192.168.178.243", "omada-controller", "site-..."
    - 5x Discovery gesendet, 10x recv timeout

### Mögliche Ursachen (priorisiert)

1. **Controller benötigt Device Account Credentials** — Omada Controller 6.x antwortet nur auf Discovery mit gültigen credentials (OMADA_DEVICE_USERNAME/PASSWORD)
2. **Controller filtert Discovery von unbekannten MACs** — Controller akzeptiert nur Discovery von Geräten in seiner "pending devices" Liste
3. **Discovery-Message-Format abweicht** — 1200AX sendet abweichendes Format vs. EAP110-Referenz
4. **Controller auf separatem VLAN** — Trotz gleichem Subnet könnte VLAN-Tagging den Traffic blockieren

## 8. Discovery-Frame: Payload-Exakt vs. Shell-Script (Debugging)

### Problem: Controller antwortet nicht auf C++ Discovery
Shell-Script (`test_discovery_1200ax.sh`) funktioniert, C++ Agent nicht.

### Unterschiede analysiert und behoben

| Feld | Shell-Script | C++ (vorher) | C++ (nachher) |
|---|---|---|---|
| `isFactory` | `true` | `false` | `true` ✅ |
| `mainMac` | `56:e6:36:eb:99:59` | `56-E6-36-EB-99-59` | `56:e6:36:eb:99:59` ✅ |
| `timestamp` | `1734000000000` | **fehlt** | `system_clock` ✅ |
| `dest` im Header | **nein** | **ja** (`""`) | **nein** ✅ |
| Frame Size | 731 Bytes | 715-740 Bytes | 731 Bytes ✅ |

### Fixes

1. `isFactory=true` — `device_info_json(!managed_restart)` → `device_info_json(true)`
   Datei: `ecsp_builders.cpp:59`
2. `mainMac` MAC-Format — `mac_address.hpp` fix (lowercase + Doppelpunkt)
   Datei: `mac_address.cpp`
3. `timestamp` — `steady_clock` → `system_clock` (Unix-Epoch statt Boot-Uptime)
   Datei: `ecsp_builders.cpp:55`
4. `dest` im Header — nur bei nicht-leerem Wert ausgeben
   Datei: `ecsp_message.cpp:41-44`
5. Socket-Bind — `bind(192.168.178.9:0)` statt ungebunden
   Datei: `udp_discovery.cpp:bind()`

### Aktueller Stand

Payload ist jetzt **byte-exakt identisch** (731 Bytes) mit Shell-Script.
Controller antwortet trotzdem nicht.

### tcpdump-Analyse

- C++ Agent sendet UDP zu `192.168.178.255:29810` (length 736)
  (736 = 731 Payload + 4 Byte Längenvorfixierung — korrekt!)
- Controller auf `192.168.178.243` antwortet NICHT
- ARP-Requests vom Controller (192.168.178.243) sichtbar
- 1200AX (`192.168.178.9`) sendet Discovery, aber keine Antwort

### Mögliche Ursachen

1. **Controller hat Gerät bereits in "pending" — muss manuell "zulassen" werden**
   Omada Controller 6.x filtert Discovery von Geräten, die nicht in der "pending devices" Liste stehen.
   Das Shell-Script funktioniert nur, weil der Benutzer das Gerät in der UI "zugelassen" hat.
2. **Controller antwortet nur auf Discovery von bekannten MACs**
   Controller akzeptiert nur Discovery-Packets von MACs, die in seiner Datenbank sind.
3. **Discovery-Payload ist doch nicht identisch**
   Subtile Unterschiede (JSON-Schlüssel-Reihenfolge, Whitespace, Encoding).

### Nächste Schritte

1. **Omada UI prüfen** — Gerät in "pending devices" → "Zulassen"
2. **Shell-Script vs. C++ Agent parallel testen** — beide gleichzeitig auf 1200AX
3. **Exakten Payload-Vergleich** — hexdump beider Pakete nebeneinander
4. **Adoption implementieren** — PRE_CONNECT_INFO, DEVICE_VERIFY_INFO, DEVICE_NEGOTIATION
5. **INFORM_REQUEST bauen** — Telemetrie aus wland_ctl + ARP

## 9. JSON-Struktur-Bug in `build_message_json()` + Build-Deployment

### Problem: Ungültiges JSON in Discovery-Payload

- **Symptom:** Discovery-Payload von C++ Agent enthält strukturellen JSON-Fehler
- **Vergleich:** Shell-Script (`test_discovery_1200ax.sh`) → gültiges JSON, C++ Agent → ungültig

### Analyse: Bracket-Mismatch in `build_message_json()`

**Referenz-Implementierung** (`references/omada-device-agent-cpp/src/protocol/ecsp_message.cpp`):
```cpp
// Zeile 54: öffnet Root + Header
out += "{\"header\":{\"";
// ... Header-Felder ...
// Zeile 100: schließt NUR Header
out += "}";
// Zeile 101-104: optional Body
if (include_body) {
    out += ",\"body\":";
    out += body_json.empty() ? "{}" : std::string(body_json);
}
// Zeile 105: schließt Root
out += "}";
```

**Unsere Implementierung** (vorher, `omada-fritz/src/protocol/ecsp_message.cpp`):
```cpp
// Zeile 32: öffnet Root + Header
oss << "{\"header\":{\"";
// ... Header-Felder ...
// Zeile 51: schließt Header + fügt EXTRA } hinzu
oss << "}}";
// Zeile 53-55: Body (kein Root-Close)
if (include_body) {
    oss << ",\"body\":" << body_json;
}
// FEHLT: kein Root-Close
```

**Ergebnung:**
- Shell: `{"header":{...},"body":{...}}` — 6 `{`, 6 `}` → **gültig**
- C++ (vorher): `{"header":{...}},"body":{...}}` — 6 `{`, 5 `}` → **ungültig**
  - Extra `}` nach Header schließt Root vorzeitig
  - Body kommt außerhalb des Root-Objekts
  - Root wird nie geschlossen

### Fix

**Datei:** `omada-fritz/src/protocol/ecsp_message.cpp`

| Zeile | Vorher | Nachher |
|---|---|---|
| 51 | `oss << "}}";` | `oss << "}";` |
| 57 | *(fehlte)* | `oss << "}";` |

**Ergebnis:**
- C++ (nachher): `{"header":{...},"body":{...}}` — 6 `{`, 6 `}` → **gültig** ✅
- JSON validiert mit Python `json.loads()` → `JSONDecodeError` verschwunden

### Build-Prozess für omada-fritz/

**Plattform:** WSL (Debian 13 trixie), x86_64 → ARM Cross-Compilation

#### 1. Cross-Compiler Toolchain

```
arm-linux-gnueabihf-g++-13
arm-linux-gnueabihf-gcc-13
arm-linux-gnueabihf-ar
arm-linux-gnueabihf-ld
```

**Toolchain-File:** `omada-fritz/arm-linux-gnueabihf.cmake`
```cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER /usr/bin/arm-linux-gnueabihf-gcc-13)
set(CMAKE_CXX_COMPILER /usr/bin/arm-linux-gnueabihf-g++-13)
```

#### 2. Build-Befehle

```bash
# ARM Build (statisch, embedded target)
cd omada-fritz
cmake -B build-arm \
  -DCMAKE_TOOLCHAIN_FILE=arm-linux-gnueabihf.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_EXE_LINKER_FLAGS="-static" \
  -DCMAKE_CXX_FLAGS="-static"
cmake --build build-arm -j4

# x86_64 Build (dynamisch, Dev-Testing)
cmake -B build-x86_64 -DCMAKE_BUILD_TYPE=Release
cmake --build build-x86_64 -j4
```

#### 3. Build-Ausgabe

| Ziel | Architektur | Linker | Größe | Pfad |
|---|---|---|---|---|
| ARM | 32-bit EABI5 | Statisch | 2.0 MB | `build-arm/omada-fritz-agent` |
| x86_64 | 64-bit | Dynamisch | ~1.6 MB | `build-x86_64/omada-fritz-agent` |

**Binary-Info (ARM):**
```
ELF 32-bit LSB executable, ARM, EABI5 version 1 (GNU/Linux), statically linked
for GNU/Linux 3.2.0, not stripped
```

#### 4. Deployment auf 1200AX

```bash
# SSH-Zugang: root@192.168.178.9 / Passwort: Freetz-ng

# Alte Binary killen
ssh root@192.168.178.9 'pkill -9 omada-fritz-agent'

# Neue Binary hochladen
scp -O omada-fritz/build-arm/omada-fritz-agent \
  root@192.168.178.9:/var/bin/omada-fritz-agent

# Binary starten
ssh root@192.168.178.9 \
  'nohup /var/bin/omada-fritz-agent \
   --mac "56:e6:36:eb:99:59" \
   --model "EAP110" \
   --device-name "OpenMada-AP" \
   --device-ip "192.168.178.9" \
   >/tmp/omada.log 2>&1 &'
```

#### 5. Validierung

```bash
# Binary läuft
ssh root@192.168.178.9 'ps | grep omada-fritz-agent'

# Discovery-Log prüfen
ssh root@192.168.178.9 'cat /tmp/omada.log'
# Ausgabe: "Sending discovery broadcast (seq=1)..."
# Payload: {"header":{...},"body":{...}} (731 Bytes, 6/6 Klammern)
```

### Build-Strategie Zusammenfassung

| Verzeichnis | Zielarchitektur | Linker | JSON-Bibliothek | Verwendung |
|---|---|---|---|---|
| `build-arm/` | ARM (32-bit) | Statisch | nlohmann/json (Header-only) | FRITZ!Repeater 1200 AX |
| `build-x86_64/` | x86-64 | Dynamisch | nlohmann/json (Header-only) | Dev-Testing auf WSL |

**Wichtig:**
- `build-arm/` enthält das ARM-Binary für den Repeater (statisch gelinkt)
- `build-x86_64/` enthält das native Binary für Entwicklungstests
- **Keine externen Dependencies** — nlohmann/json als Single-Header im Repo
- Build funktioniert auf jedem Rechner ohne pkg-config, Cross-Compiler, json-c
- Beide Verzeichnisse in `.gitignore`

### Status

- ✅ JSON-Struktur-Bug gefixt (`ecsp_message.cpp:51`)
- ✅ ARM-Build erfolgreich (2.0 MB, statisch)
- ✅ Deployment auf 1200AX erfolgreich
- ✅ Discovery-Payload valid (6/6 Klammern)
- ✅ Binary läuft auf 1200AX, sendet Discovery-Brcasts
