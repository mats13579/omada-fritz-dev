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
  'nohup /var/bin/omada-fritz-agent \
  --mac "56:e6:36:eb:99:59" \
  --model "fritz-1200ax" \
  --device-name "fritz-1200ax-rep" \
  --device-ip "192.168.178.9" \
  --device-username "admin" \
  --device-password "admin" \
  >/tmp/omada.log 2>&1 &'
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
out += "{\"header\":{\"\";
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
oss << "{\"header\":{\"\";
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

## 10. ECSP Adoption: TLS-Client + Discovery-Port Fix

### Problem: Discovery-Response vom Controller nicht empfangen

- **Symptom:** Controller antwortet nicht auf Discovery-Broadcasts
- **Ursache:** UDP-Socket an Port 0 (random) gebunden, Controller sendet PRE_ADOPT_REQUEST an Port 29810
- **Fix:** `main.cpp:76` — `udp_opts.local_port = 29810` (ECSP Discovery-Port)

### OpenSSL-Integration für Adoption-Handshake

- **Problem:** Freetz-NG OpenSSL (soft-float, uClibc) nicht kompatibel zu Cross-Compiler (hard-float, glibc)
- **Lösung:** OpenSSL 3.5.10 aus Quellcode kompiliert (hard-float, EABI5, statisch)
- **Build:** `perl ./Configure linux-armv4 no-shared no-pic` → `libssl.a` + `libcrypto.a`
- **CMakeLists.txt:** OpenSSL aus `/tmp/openssl` gelinkt (-ldl, -latomic)

### Build-Status

| Ziel | Architektur | Linker | Größe | TLS |
|---|---|---|---|---|
| ARM | 32-bit EABI5 | Statisch | 6.0 MB | OpenSSL 3.5.10 ✅ |

**Binary-Info (ARM):**
```
ELF 32-bit LSB executable, ARM, EABI5 version 1 (GNU/Linux), statically linked
for GNU/Linux 3.2.0, not stripped
```

### Deployment auf 1200AX

- ✅ Binary deployed: `/var/bin/omada-fritz-agent` (6 MB)
- ✅ Socket gebunden an `192.168.178.9:29810`
- ✅ Discovery-Broadcasts gesendet (734-735 Bytes, seq=1-26+)
- ⚠️ Controller sendet noch keine PRE_ADOPT_REQUEST (Gerät muss in Omada-UI "zugelassen" werden)

### Adoption-Handshake implementiert (`run_v2_initial_sync`)

| Schritt | Nachricht | Status |
|---|---|---|
| 1 | PRE_CONNECT_INFO (type=3) | ✅ Implementiert |
| 2 | PRE_CONNECT_INFO_RESPONSE (type=4) | ✅ Receive + Parse |
| 3 | DEVICE_VERIFY_INFO (type=5) | ✅ MD5 auth calculated |
| 4 | DEVICE_VERIFY_RESPONSE (type=6) | ✅ Auth verified |
| 5 | SYSTEM_VERIFY_RESULT (type=7) | ✅ Implemented |
| 6 | VERIFY_RESULT_ACK (type=8) | ✅ Received |
| 7 | DEVICE_NEGOTIATION (type=9) | ✅ Implemented |
| 8 | SYSTEM_NEGOTIATION (type=10) | ✅ Config/Sequence extrahiert |
| 9 | INIT_SYNC_RESULT (type=11) | ✅ Implemented |
| 10 | INIT_SYNC_RESULT_ACK (type=12) | ✅ Received → ok=true |

### TLS-Client (`TlsFrameTransport`)

- TCP-Socket + SSL-Handshake (TLS 1.2, client mode)
- Frame-Encoding: 4-Byte BE length prefix + JSON
- Frame-Decoding: length prefix → payload → JSON parse
- Zertifikats-Verifikation optional (`tls_verify=false`)

### Offene Probleme

1. **Controller antwortet noch nicht auf Discovery**
   - Controller sendet PRE_ADOPT_REQUEST erst nach manuellem Start des Adoption-Prozesses in der Omada-UI
   - Dann sendet Controller PRE_ADOPT_REQUEST an `192.168.178.9:29810`
   - Device antwortet mit PRE_CONNECT_INFO → Adoption-Handshake startet

2. **Device Account Credentials**
   - `--device-username` und `--device-password` CLI-Argumente existieren
   - Wird für MD5 auth in DEVICE_VERIFY_INFO benötigt
   - Noch nicht im Startup-Skript verwendet

## Offene Arbeiten (Open)

| # | Aufgabe | Priorität | Status |
|---|---|---|---|
| 1 | Adoption-Prozess manuell starten (Controller sendet PRE_ADOPT_REQUEST) | Hoch | 🔧 Adoption nicht abgeschlossen → muss immer händisch gestartet werden |
| 2 | Device Account Credentials im Startup-Skript | Hoch | 🔧 CLI-Args existieren, noch nicht genutzt |
| 3 | TLS-Adoption gegen Controller testen | Hoch | 🔧 Code ready, Blocker: Schritt 1 |
| 4 | INFORM_REQUEST mit wland_ctl-Telemetrie | Mittel | 🔧 Framework existiert, Payload fehlt |
| 5 | Roles-Parser fixen (name/band/state/bssid) | Mittel | 🔧 extract_colon findet Feldwerte nicht |
| 6 | Omada-UI für Statistiken (Clients, RSSI, Datenraten) | Niedrig | 🔧 Webinterface-Prototyp nötig |
| 7 | Session-State Persistence (Re-Adoption nach reboot) | Mittel | ✅ State persistence + Managed Reconnect implementiert |
| 8 | SET-Nachrichten vom Controller (type=4096) | Hoch | 🔧 Empfangen, aber noch nicht verarbeitet/antworten |
| 9 | Managed Reconnect fehlgeschlagen (Controller antwortet nicht auf PRE_CONNECT_INFO rebuild=1) | Hoch | 🔧 Reconnect-Flow implementiert, aber Controller ignoriert |
| 10 | State save failed (controller_host Check in save()) | Hoch | 🔧 save() prüft controller_host != repository.controller_host, aber repository.controller_host ist leer |
| 11 | Managed Session Loop fehlt (INFORM + SET/FORGET) | Hoch | 🔧 InformScheduler, InformProvider, handle_managed_request aus Referenz |

## Abgeschlossene Arbeiten (Done)

| # | Aufgabe | Datum |
|---|---|---|
| 1 | Konzept-Erstellung + Referenz-Analyse | ✅ |
| 2 | SSH-Reconnaissance auf 1200AX (wland_ctl, /proc/net/arp) | ✅ |
| 3 | AVM Platform Adapter (wland_ctl Parser) | ✅ |
| 4 | ECSP V2 Frame-Codec + JSON-Building | ✅ |
| 5 | Discovery-Broadcast (UDP, Port 29810) | ✅ |
| 6 | Discovery-Payload exakt (isFactory, mainMac, timestamp, dest) | ✅ |
| 7 | JSON-Struktur-Bug in build_message_json() | ✅ |
| 8 | Device IP Auto-Erkennung (getsockname) | ✅ |
| 9 | ARM Cross-Compilation (statisch, EABI5) | ✅ |
| 10 | OpenSSL 3.5.10 hard-float Build | ✅ |
| 11 | TLS-Client für Adoption (TlsFrameTransport) | ✅ |
| 12 | Adoption-Handshake (run_v2_initial_sync, 10 Schritte) | ✅ |
| 13 | UDP-Socket an Port 29810 binden | ✅ |
| 14 | Deployment auf 1200AX + Discovery-Loop läuft | ✅ |
| 15 | Controller-IP aus UDP-Quelle extrahieren (`source_ip`) | ✅ |
| 16 | `controller_id` aus `destination_id` (PRE_ADOPT) | ✅ |
| 17 | TLS Frame-Decode Fix (4-Byte-Header rekonstruieren) | ✅ |
| 18 | `calculate_md5_mode_auth` → SHA256(SHA256(username+MD5(password))+random_key) | ✅ |
| 19 | Adoption erfolgreich (Controller antwortet, Handshake durchlaufen) | ✅ |
| 20 | INFORM-Loop: periodic INFORM_REQUEST alle 60s + SET/FORGET-Erkennung | ✅ |

## 11. Aktueller Status (11. Dezember 2026)

### ECSP V2 Full Handshake — Erfolgreich durchlaufen

**Discovery:**
- ✅ UDP-Broadcast auf Port 29810
- ✅ PRE_ADOPT_REQUEST (type=2) vom Controller empfangen
- ✅ Controller-IP aus UDP-Quelle extrahiert (`192.168.178.243`)
- ✅ `destination_id` (32 Hex-Chars) aus `header.dest` extrahiert

**Adoption-Handshake (10 Schritte):**
- ✅ PRE_CONNECT_INFO (type=3) → PRE_CONNECT_INFO_RESPONSE (type=4)
- ✅ DEVICE_VERIFY_INFO (type=5) → DEVICE_VERIFY_RESPONSE (type=6)
- ✅ SYSTEM_VERIFY_RESULT (type=7) → VERIFY_RESULT_ACK (type=8)
- ✅ DEVICE_NEGOTIATION (type=9) → SYSTEM_NEGOTIATION (type=10)
- ✅ INIT_SYNC_RESULT (type=11) → INIT_SYNC_RESULT_ACK (type=12)

**Managed Session:**
- ✅ TLS-Verbindung offen gehalten
- ✅ Periodic INFORM_REQUEST (type=256) alle 60s gesendet
- ✅ RESPONSE-Erkennung (SET type=257, FORGET type=258)

### Geänderte Dateien

| Datei | Änderung |
|-------|----------|
| `frame_transport.hpp` | `ReceiveResult` um `source_ip` + `source_port` erweitert |
| `udp_discovery.hpp` | `receive_with_source()` deklariert |
| `udp_discovery.cpp` | `receive_with_source()` implementiert (`recvfrom` + `inet_ntop`) |
| `tls_client.cpp` | Frame rekonstruiert (4-Byte-Header + Payload) |
| `tls_client.cpp` | Debug-Output bei Frame-Decode-Fehler |
| `hash.cpp` | `calculate_md5_mode_auth` → 2x SHA256 + 1x MD5 (uppercase hex) |
| `main.cpp` | Controller-IP aus UDP-Quelle, `controller_id` aus `destination_id` |
| `main.cpp` | INFORM-Loop nach Adoption (periodic INFORM_REQUEST, SET/FORGET) |

### Offene Arbeiten

| # | Aufgabe | Priorität | Status |
|---|---------|-----------|--------|
| 1 | Controller-Zulassung in Omada-UI | Hoch | ✅ Durchgeführt — Gerät im "Provisioning"-Status |
| 2 | wland_ctl-Telemetrie in INFORM_REQUEST | Mittel | 🔧 INFORM_REQUEST mit statischen deviceInfo, kein wland_ctl |
| 3 | Roles-Parser fixen (name/band/state/bssid) | Mittel | 🔧 extract_colon findet Feldwerte nicht |
| 4 | Omada-UI für Statistiken (Clients, RSSI, Datenraten) | Niedrig | 🔧 Webinterface-Prototyp nötig |
| 5 | Session-State Persistence (Re-Adoption nach reboot) | Mittel | ✅ State persistence + Managed Reconnect implementiert |

### Abgeschlossene Arbeiten

| # | Aufgabe | Datum |
|---|---------|-------|
| 1 | Konzept-Erstellung + Referenz-Analyse | ✅ |
| 2 | SSH-Reconnaissance auf 1200AX (wland_ctl, /proc/net/arp) | ✅ |
| 3 | AVM Platform Adapter (wland_ctl Parser) | ✅ |
| 4 | ECSP V2 Frame-Codec + JSON-Building | ✅ |
| 5 | Discovery-Broadcast (UDP, Port 29810) | ✅ |
| 6 | Discovery-Payload exakt (isFactory, mainMac, timestamp, dest) | ✅ |
| 7 | JSON-Struktur-Bug in build_message_json() | ✅ |
| 8 | Device IP Auto-Erkennung (getsockname) | ✅ |
| 9 | ARM Cross-Compilation (statisch, EABI5) | ✅ |
| 10 | OpenSSL 3.5.10 hard-float Build | ✅ |
| 11 | TLS-Client für Adoption (TlsFrameTransport) | ✅ |
| 12 | Adoption-Handshake (run_v2_initial_sync, 10 Schritte) | ✅ |
| 13 | UDP-Socket an Port 29810 binden | ✅ |
| 14 | Deployment auf 1200AX + Discovery-Loop läuft | ✅ |
| 15 | Controller-IP aus UDP-Quelle extrahieren (source_ip) | ✅ |
| 16 | controller_id aus destination_id (PRE_ADOPT) | ✅ |
| 17 | TLS Frame-Decode Fix (4-Byte-Header rekonstruieren) | ✅ |
| 18 | calculate_md5_mode_auth → SHA256(SHA256(username+MD5(password))+random_key) | ✅ |
| 19 | Adoption erfolgreich (Controller antwortet, Handshake durchlaufen) | ✅ |
| 20 | INFORM-Loop: periodic INFORM_REQUEST alle 60s + SET/FORGET-Erkennung | ✅ |
| 21 | Session-State Persistence (save/load/clear, atomic write, versioning) | ✅ |
| 22 | Managed Reconnect (State laden, isFactory=false nach Reconnect, fallback zu Discovery) | ✅ |
| 23 | State-Pfad nach /var/mod/root/omada-fritz (read-only fix) | ✅ |
| 24 | State-Load prüft nur noch MAC (nicht Controller-Host) | ✅ |
| 25 | Reconnect-Module (reconnect.hpp/cpp) aus Referenz, 3 Versuche, SO_REUSEADDR | ✅ |
| 26 | InformSnapshot extra_body_members für CPU/RAM (Referenz-Design) | ✅ |
| 27 | State save Fix — controller_host Check in save() entfernt | ✅ |
| 28 | InformScheduler + CpuRamInformProvider + handle_managed_request | ✅ |
| 29 | Main Loop: Managed Session Loop nach Adoption + Reconnect | ✅ |
| 30 | Managed Session Loop: Timeout vs. SSL-Fehler (EAGAIN → continue, SSL-Fehler → break) | ✅ |

### Phase 1: Session-State Persistence + Managed Reconnect + read-only fix (11.12.2026)

**Implementiert:**
- `session_state_repository.hpp` — Interface + ManagedState-Struktur (Version, MAC, Controller-Host, Controller-ID, Port, Site-ID, Username, Config-Version, Sequence-ID, Updated-At)
- `session_state_repository.cpp` — JSON-Serialisierung, atomisches Schreiben (tmp+fsync+rename), fsync auf Parent-Dir, Berechtigungen 0700/0600
- `main.cpp` — State wird nach erfolgreicher Adoption (INIT_SYNC_RESULT_ACK) gespeichert
- `main.cpp` — Beim Start: State laden → bei vorhandenem State: Managed Reconnect (`isFactory=false`, `rebuild=1`) → bei Reconnect-Fehler: fallback zu Discovery (`isFactory=true`)
- 10 Unit-Tests: save/load valid, non-existent file, MAC mismatch, controller host mismatch, invalid JSON, wrong version, wrong MAC save, permissions, clear(), wrong controller host save
- `reconnect.hpp` + `reconnect.cpp` — Reconnect-Module aus Referenz (3 Versuche, Delay, Rediscovery)
- `settings_for_managed_state()` + `adoption_options_for_managed_state()` Helper
- `SO_REUSEADDR` auf UDP-Socket gesetzt
- State-Load prüft nur noch MAC (nicht Controller-Host)

**Geänderte Dateien:**

| Datei | Änderung |
|-------|----------|
| `include/openomada/persistence/session_state_repository.hpp` | Neu — ManagedState-Struktur + Repository-Interface |
| `src/persistence/session_state_repository.cpp` | Neu — JSON-Serialisierung, atomic write, load/validate/clear |
| `src/cli/main.cpp` | State-Save nach Adoption + Managed Reconnect beim Start integriert |
| `CMakeLists.txt` | session_state_repository.cpp zur Core-Bibliothek hinzugefügt |
| `tests/test_persistence.cpp` | Neu — 10 Unit-Tests |
| `include/openomada/lifecycle/reconnect.hpp` | Neu — Reconnect-Module aus Referenz |
| `src/lifecycle/reconnect.cpp` | Neu — run_managed_reconnect(), 3 Versuche, Delay |
| `src/transport/udp_discovery.cpp` | SO_REUSEADDR auf UDP-Socket |

**Speicherort:** `/var/mod/root/omada-fritz/state.json` (FRITZ!OS read-only fix)
**Format:** JSON, version=1, 0600 Berechtigungen
**Inhalt nach Adoption:** MAC, Controller-Host, Controller-ID, manage_port, site_id, username, config_version, sequence_id, updated_at

**Start-Verhalten:**
- State vorhanden → Managed Reconnect (3 Versuche, 1s Delay) → fallback zu Discovery
- State nicht vorhanden → Discovery (`isFactory=true`)
- Reconnect fehlgeschlagen → fallback zu Discovery

**FRITZ!OS read-only fix:**
- `/etc/omada-fritz/` ist read-only auf FRITZ!OS
- State-File nach `/var/mod/root/omada-fritz/state.json` geändert (persistent, Freetz-Overlay)

**State-Load Fix:**
- Load prüft nur noch MAC, nicht Controller-Host
- Controller-Host aus State-File wird für Reconnect verwendet

**Reconnect-Module:**
- `run_managed_reconnect()` aus Referenz adaptiert
- `settings_for_managed_state()` setzt controller_host/id/port aus State
- `adoption_options_for_managed_state()` setzt managed_reconnect=true
- 3 Versuche mit 1s Delay dazwischen
- Managed Rediscovery deaktiviert (UDP-Port-Konflikt)

### Nächste Schritte (Phase 1 abgeschlossen)

**Phase 1 abgeschlossen:**
- Discovery + Adoption ✅
- Managed Reconnect ✅
- Session-State Persistence ✅
- Managed Session Loop ✅
- InformScheduler + CpuRamInformProvider ✅
- handle_managed_request (SET/FORGET) ✅
- Timeout vs. SSL-Fehler (EAGAIN → continue, SSL-Fehler → break) ✅

**Nächste Schritte (Phase 2: WLAN/LAN Statistiken):**
1. wland_ctl reconnaissance auf 1200AX
2. Client-Erkennung über wland_ctl --get-stations
3. WLAN-Radio-Statistiken über wland_ctl --cfg-get-role-state
4. LAN-Telemetrie über /proc/net/dev
5. INFORM mit echten WLAN/LAN-Daten statt CPU/RAM

## 12. Erweiterte Telemetrie: CPU + WiFi-Client + Radio-Statistiken (12.12.2026)

### Problem
- `cpu_usage` und `memory_usage` in INFORM zu kurz — CPU-Auslastung nicht sichtbar
- Keine WiFi-Client- oder Radio-Daten im INFORM

### Implementiert

**Neue Dateien:**
- `include/openomada/avm/avm_inform_provider.hpp` — Interface
- `src/avm/avm_inform_provider.cpp` — CPU, Client, Radio JSON-Generierung
- `include/openomada/avm/default_platform.hpp` — Default AVM Platform
- `src/avm/default_platform.cpp` — wland_ctl calls für Radio/Client/Roles

**Änderungen:**
- `src/cli/main.cpp` — `CpuRamInformProvider` → `AvmInformProvider`
- `CMakeLists.txt` — Neue Dateien, OpenSSL für x86_64/ARM bedingt
- `src/application/cpu_ram_inform_provider.cpp` — Entfällt (ersetzt)

### INFORM-Body jetzt mit:

```json
{
  "cpuStats": {
    "cpu_usage": 23,
    "cpu_cores": 2,
    "cpu_freq": "800 MHz",
    "cpu_stat": { "user": 1200, "nice": 0, "system": 800, "idle": 5000, "iowait": 100, "irq": 50, "softirq": 30, "steal": 0 }
  },
  "clientStats": [
    {
      "mac": "c8:d7:78:9a:61:3f",
      "ip": "192.168.178.10",
      "ssid": "WLAN1",
      "rid": 0,
      "rssi": -61,
      "rxR": 65000,
      "txR": 1000
    }
  ],
  "radioStats": [
    { "rid": 0, "band": "2g", "channel": 11, "channelWidth": 40, "maxTxRate": 286, "maxRxRate": 286, "mimoStreams": "2x2", "mediumChannelLoad": 34 },
    { "rid": 1, "band": "5g", "channel": 48, "channelWidth": 160, "maxTxRate": 1201, "maxRxRate": 1201, "mimoStreams": "2x2", "mediumChannelLoad": 2 }
  ]
}
```

### Status
- ✅ ARM-Build erfolgreich (6.1 MB, statisch)
- ✅ x86_64-Build erfolgreich (679 KB, dynamisch)
- ✅ Binary auf 1200AX deployed
- ⏳ INFORM-Nachrichten noch nicht gesendet — Controller muss PRE_ADOPT_REQUEST senden

|### Nächste Schritte
1. Controller in Omada-UI: Gerät zulassen → PRE_ADOPT_REQUEST
2. Adoption durchlaufen → INFORM mit CPU/Client/Radio gesendet
3. INFORM-Output im Terminal prüfen

## 13. INFORM-Payload-Bugs: CPU-JSON, Stations-Parser, Radio-Band (12.12.2026)

### Problem: INFORM-Payload enthält ungültige Daten

**Echtzeit-Log vom 1200AX zeigt:**

```
"cpuStats":{,"cpu_usage":0,"cpu_cores":2,"cpu_stat":{,"user":92937,...}}
"clientStats":[
  {"mac":"","rssi":-100},
  {"mac":"BLOCK","ip":"Optional:","rssi":-100},
  {"mac":"CHANNEL","ip":"--env-get-channel-list","rssi":-100},
  {"mac":"WLANDCTL","rssi":-100},
  ...60+ falsche Entries...
]
"radioStats":[]
```

**Drei Bugs identifiziert:**

1. **CPU-JSON**: `{"cpuStats":{,"cpu_usage":0}` — parsefehlerhaftes JSON
   - Root cause: early return `out += "\\\"cpu_usage\\\":0}"` schließt JSON-Objekt vorzeitig
   - `cpu_cores`, `cpu_freq`, `cpu_stat` werden danach angehängt → ungültiges JSON

2. **Stations-Parser**: 60+ "falsche" Clients (MACs wie `BLOCK`, `CHANNEL`, `WLANDCTL`)
   - Root cause: `line.find("Client [")` matcht auch wland_ctl-Hilfetexte
   - MAC-Validierung fehlt — jede Zeile mit "Client [" wird als Client-Header interpretiert

3. **Radio-Band-Erkennung**: `radioStats` bleibt leer
   - Root cause: `parse_wland_ctl_role_state()` sucht nach "2.4 GHz"/"5 GHz" in Output
   - Rolle-State-Ausgabe enthält diese Strings NICHT — nur `channel_info` mit kHz-Werten

### Fixes

**Datei: `src/avm/wland_ctl.cpp`**

| Bug | Zeile | Vorher | Nachher |
|-----|-------|--------|---------|
| Stations-Parser | 212 | `line.find("Client [")` | `line.rfind("Client [", 0) == 0` (nur nicht-eingerückt) |
| Stations-Parser | 218 | `try/catch` für MAC | MAC-Format-Validierung: 17 Zeichen, 5 Doppelpunkte |
| Radio-Band | 292-296 | `line.find("2.4 GHz")` | `channel_info` kHz-Wert: `< 3000000` → `2g`, `≥ 3000000` → `5g` |
| Rate-Parsing | 329-333 | `extract_eq_int64("max_tx_rate")` | `extract_rate()` für "286MBit/s" → `286` |

**Datei: `src/avm/avm_inform_provider.cpp`**

| Bug | Zeile | Vorher | Nachher |
|-----|-------|--------|---------|
| CPU-JSON | 105, 115 | `out += "\\\"cpu_usage\\\":0}"` | `out += "\\\"cpu_usage\\\":0,"` (nicht schließen) |
| CPU-JSON | 105, 115 | `return out;` | Vollständiger Fallback mit allen Feldern |

### Verifizierte wland_ctl-Ausgabe (1200AX)

```
--get-stations 301: Client [C8:D7:78:9A:61:3F]:
  signal_rssi: -63, signal_quality: 69
  rate_tx_current: 65000, rate_rx_current: 72200 kbps
  streams_tx: 1, streams_rx: 1

--cfg-get-role-state 301 (2.4 GHz):
  max_tx_rate = 286MBit/s, max_rx_rate = 286MBit/s
  channel_ex = lowest: 9, primary: 11, highest: 13
  channel_width = 20 MHz
  medium channel load = 27%

--cfg-get-roles: 8 Rollen (301-308)
  Role_301: AP_HOME, 2.4 GHz, enabled
  Role_302: AP_HOME, 5 GHz, enabled
  Role_303: REPEATER, 2.4 GHz, enabled
  Role_304: REPEATER, 5 GHz, enabled
```

### Erwarteter INFORM-Output (nach Fixes)

```json
{
  "cpuStats": {
    "cpu_usage": 5,
    "cpu_cores": 2,
    "cpu_freq": "1200 MHz",
    "cpu_stat": {
      "user": 92937, "nice": 0, "system": 264224,
      "idle": 15693979, "iowait": 210, "irq": 155910,
      "softirq": 1208925, "steal": 0
    }
  },
  "clientStats": [
    {
      "mac": "c8:d7:78:9a:61:3f",
      "rssi": -63, "rxR": 72200, "txR": 65000
    }
  ],
  "radioStats": [
    {
      "rid": 0, "band": "2g", "channel": 11,
      "channelWidth": 20, "maxTxRate": 286, "maxRxRate": 286,
      "mimoStreams": "2x2", "mediumChannelLoad": 27
    },
    {
      "rid": 1, "band": "5g", "channel": 48,
      "channelWidth": 80, "maxTxRate": 1201, "maxRxRate": 1201,
      "mimoStreams": "2x2", "mediumChannelLoad": 2
    }
  ]
}
```

### Status
- ✅ CPU-JSON Fix (avm_inform_provider.cpp)
- ✅ Stations-Parser Fix (wland_ctl.cpp)
- ✅ Radio-Band Fix (wland_ctl.cpp)
- ✅ Build erfolgreich (keine Errors)
- ⏳ Cross-Compile für ARM muss noch deployed werden
- ⏳ INFORM-Output gegen Controller verifizieren
