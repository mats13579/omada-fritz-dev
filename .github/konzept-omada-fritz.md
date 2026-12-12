# Konzept: Omada ECSP Agent für FRITZ!Box 1200 AX

## 1. Ausgangslage

Die Referenz-Implementierungen (`open-omada-device-agent` in Python und `omada-device-agent-cpp` in C++) sind für **OpenWrt** geschrieben und stark an OpenWrt-spezifische APIs gebunden:

| OpenWrt-API | Verwendung in Referenz-Code | AVM FRITZ!OS-Alternativbedarf |
|---|---|---|
| `uci` | WLAN/Radio/SSID/VLAN-Konfiguration | Keine UCI. AVM nutzt proprietäre Konfig. |
| `ubus` + `hostapd` | Client-Telemetrie, Radio-Status | AVM hat keinen ubus/hostapd ubus |
| `ndsctl` / `openNDS` | Captive Portal | Kein openNDS auf AVM |
| `conntrack` | Client-Deauth Flow-Cleanup | Möglicherweise verfügbar |
| `/tmp/dhcp.leases` | DHCP-Client-Erkennung | Möglicherweise verfügbar |
| sysfs LEDs | LED-Control | Möglicherweise verfügbar |

**Kernproblem**: Die Referenz-Implementierungen sind tightly coupled an OpenWrt. Für AVM Firmware muss ein komplett neuer Platform-Adapter geschrieben werden.

## 2. Architektur-Vorschlag

```
Controller (Omada Network Application)
    |
    | ECSP V2 — UDP :29810 (Discovery), TLS/TCP :29814 (Management)
    |
┌───┴─────────────────────────────────────────────────────────────┐
│                         Omada Agent                              │
│                                                                 │
│  ┌─────────────┐  ┌──────────────┐  ┌──────────────────────┐   │
│  │ ECSP Layer  │──▶│ Lifecycle    │──▶│ Configuration        │   │
│  │ (Protokoll) │  │ (State-Machine)│ │ (Domain-Model)       │   │
│  └─────────────┘  └──────────────┘  └──────────┬───────────┘   │
│                                                │               │
│  ┌──────────────────────────┐                  │ Port          │
│  │ Platform Adapter (AVM)   │◀─────────────────┘             │
│  │ - WLAN/Radio-Telemetrie  │                                  │
│  │ - Client-Erkennung       │                                  │
│  │ - Konfig-Anwendung       │                                  │
│  │ - VLAN-Management        │                                  │
│  └──────────────────────────┘                                  │
└─────────────────────────────────────────────────────────────────┘
```

### Schichten

1. **ECSP Layer** (aus Referenz-Code übernehmbar)
   - UDP Discovery, TLS/TCP Management Channel
   - JSON Frame Codec, ECSP Builder
   - Auth/Verification/Negotiation
   - Kann nahezu 1:1 aus `omada-device-agent-cpp` übernommen werden

2. **Lifecycle Layer** (aus Referenz-Code übernehmbar)
   - State Machine: Discovering → Adopting → Managed → Reconnecting
   - Managed Reconnect, Managed Rediscovery
   - Periodic INFORM (InformScheduler)
   - Managed Session Loop (INFORM + SET/FORGET)
   - Timeout vs. SSL-Fehler: EAGAIN → continue, SSL-Fehler → break

3. **Configuration Domain** (aus Referenz-Code übernehmbar)
   - Typed AP config model (radio, SSID, security, VLAN)
   - SET_REQUEST/SET_RESPONSE handling

4. **Platform Adapter (NEU — AVM/Freetz)**
   - Implementiert dieselben Ports wie der OpenWrt-Adapter
   - Nutzt AVM-spezifische Mechanismen für WLAN, Clients, VLANs
   - Keine Abhängigkeit von UCI, ubus, openNDS

## 3. AVM Platform-Adapter: Anforderungen pro Phase

### Phase 1: Verbindung zum Omada Controller (Discovery + Adoption)

**Implementiert:**
- UDP Discovery (`omada-device-agent-cpp` ist platform-unabhängig) ✅
- TLS Management Channel ✅
- PRE_ADOPT_REQUEST Handling ✅
- Device Account Verification (SHA-256 Auth) ✅
- Device/System Negotiation ✅
- Initial Sync ✅
- Managed Reconnect (3 Versuche, 1s Delay) ✅
- Session-State Persistence (save/load/clear, atomic write) ✅
- Managed Session Loop (INFORM + SET/FORGET) ✅
- InformScheduler (periodic INFORM_REQUEST alle 3s) ✅
- CpuRamInformProvider (CPU/RAM aus /proc/stat + /proc/meminfo) ✅
- handle_managed_request (SET_REQUEST → SET_RESPONSE, FORGET_REQUEST → FORGET_RESPONSE) ✅
- Timeout vs. SSL-Fehler: EAGAIN → continue, SSL-Fehler → break ✅

**State-Format:**
- JSON, version=1, 0600 Berechtigungen
- Speicherort: `/var/mod/root/omada-fritz/state.json` (Freetz-Overlay)
- Inhalt: MAC, Controller-Host, Controller-ID, manage_port, site_id, username, config_version, sequence_id, updated_at

**Start-Verhalten:**
- State vorhanden → Managed Reconnect (3 Versuche, 1s Delay) → fallback zu Discovery
- State nicht vorhanden → Discovery (`isFactory=true`)
- Reconnect erfolgreich → Managed Session Loop (INFORM + SET/FORGET)

**Inform-Content (initial):**
- `cpu_usage`: CPU-Auslastung aus `/proc/stat` (user+system / total)
- `memory_usage`: RAM-Belegung aus `/proc/meminfo` (MemFree, MemTotal)
- Als `extra_body_members` im InformSnapshot

**Ergebnis:** Gerät erscheint im Omada Controller als "pending adoption" und wird nach Bestätigung "managed". Periodic INFORM mit CPU/RAM wird gesendet. SET/FORGET wird verarbeitet.

### Phase 2: WLAN und LAN Statistiken visualisieren

**Was funktioniert ohne AVM-Adapter:**
- INFORM_REQUEST Struktur (ECSP Layer)
- Client State Model (`WirelessClientState`)

**Was benötigt wird (reconnaissance-basiert):**
- **wland_ctl** — AVM proprietärer Wireless-Daemon-Control-Interface
  - `--get-stations <role_id>`: Clients mit MAC, signal_rssi, signal_quality, rate_tx/rate_rx (current & max), streams, band, channel
  - `--cfg-get-role-config <role_id>`: SSID, security, channel, band, wlan_mode, channel_width, power_level, features
  - `--cfg-get-role-state <role_id>`: max_tx/rx_rate, mimo_streams, channel_info, medium_channel_load
  - `--env-get-radio-load <radio_id>`: global_usage, own_tx_usage
  - `--cfg-get-roles`: Alle WLAN-Rollen (AP_HOME, AP_GUEST, REPEATER, etc.)
- **/proc/net/arp**: IP-to-MAC-Mapping für verbundene Clients
- **/proc/net/dev**: Interface-Statistiken (bytes, packets)

**Signalqualität (pro Client via wland_ctl --get-stations):**
- `signal_rssi`: Signalstärke in dBm (z.B. -61 dBm)
- `signal_quality`: Qualitätsindex (z.B. 73)
- `rate_tx_current` / `rate_rx_current`: Aktuelle Datenrate in kbps (z.B. 1000/65000 kbps)
- `rate_tx_max` / `rate_rx_max`: Maximale Datenrate in kbps (z.B. 72200 kbps)
- `streams_tx` / `streams_rx`: MIMO-Streams (z.B. 1/1)

**WLAN-Radio-Statistiken (pro Rolle via wland_ctl --cfg-get-role-state):**
- `max_tx_rate` / `max_rx_rate`: Max Rate (z.B. 286 MBit/s 2.4GHz, 1201 MBit/s 5GHz)
- `mimo_streams`: tx/rx Streams (z.B. tx: 2, rx: 2)
- `channel_info`: primary frequency, center frequency, width
- `medium_channel_load`: Kanalbelastung in % (z.B. 34%)
- `channel_width`: 20/40/80/160 MHz

**LAN-Telemetrie:**
- **FRITZ!Repeater 1200 AX hat KEINE LAN-Ports** — es ist ein Repeater, kein Router
- LAN-Port-Erkennung (Switch-Port-Mapping) gilt nur für Router (z.B. 7530AX)
- Für den Repeater: `lan` Bridge enthält nur wireless Interfaces (ath0, ath1)
- Uplink-Statistiken über `upstream` Interface (eth0)

**Ergebnis:** Clients erscheinen im Omada Controller mit MAC, IP (aus ARP), Signalstärke (RSSI), Datenrate, Datenvolumen.
          WLAN-Radio-Stats: Kanal, Bandbreite, MIMO-Streams, Kanalbelastung.
          LAN-Port-Erkennung: Nur für Router-Geräte (7530AX), nicht für Repeater (1200AX).

### Phase 3: WLAN und LAN Einstellungen setzen

**Was benötigt wird:**
- AVM WLAN-Konfiguration via Kommandozeile oder File:
  - SSID ändern (SSID_1, SSID_2, etc.)
  - WLAN-Sicherheit (WPA2/WPA3, Passwort)
  - WLAN-Band (2.4 GHz / 5 GHz)
  - Kanal, Sendeleistung
- LAN-Konfiguration (falls relevant):
  - LAN Bridge Settings
- SET_REQUEST parsing und Anwendung der Konfiguration auf AVM

**Ergebnis:** Omada Controller kann WLAN-Einstellungen der 1200AX ändern.

### Phase 4: VLANs konfigurieren

**Was benötigt wird:**
- AVM VLAN-Support verstehen:
  - Unterstützt die 1200AX VLANs?
  - Wie werden VLANs auf AVM konfiguriert (UCI-ähnlich oder proprietär)?
- SSID-to-VLAN Mapping
- Management VLAN
- DHCP Option 82

**Ergebnis:** Omada Controller kann VLANs und SSID-VLAN-Mapping auf der 1200AX setzen.

## 4. Entwicklungsumgebung und Teststrategie

### SSH-Zugriff ist unverzichtbar

Ja, SSH-Zugriff auf den 1200AX wird während der Entwicklung nötig sein. Notwendig für:

1. **Probing**: Welche Binarys, Dateien und APIs bietet die AVM Firmware?
   - `which hostapd`, `ps`, `ls /tmp/`, `cat /etc/config/*`
   - Welche Netzwerkdienste laufen?
   - Welche Files enthalten WLAN-Konfiguration?

2. **Debugging**: Agent-Log-Ausgabe und Protokoll-Trace
   - `tcpdump` auf Port 29810 und 29814
   - Agent stdout/stderr Logs

3. **Konfiguration**: Manuelle Einstellungen zum Testen
   - VLANs erstellen/testen
   - WLAN-Einstellungen ändern

### Test-Infrastruktur

| Komponente | Standort | Zugriff |
|---|---|---|
| FRITZ!Repeater 1200 AX | Heimnetz | SSH (Freetz-NG), Telnet/FTP (Bootloader) |
| Omada Controller | Heimnetz (VM/Container) | Web UI, SSH, tcpdump |
| Entwicklungsmaschine | WSL2 | git, cmake, python, ssh client |

### Entwicklungsschritte

1. **Reconnaissance** (auf 1200AX via SSH):
   - Welche Wireless-Binarys existieren? (hostapd, wpa_supplicant?)
   - Wo liegt WLAN-Konfiguration? (UCI-Dateien? Proprietär?)
   - Gibt es eine Kommandozeilen-API für WLAN-Änderungen?
   - Welche Files enthalten Client-Verbindungsdaten?

2. **ECSP Basis** (auf Entwicklungsmaschine):
   - `omada-device-agent-cpp` als Basis nehmen
   - Device Profile für 1200AX erstellen
   - Unit Tests mit fixture-basierten Controller-Frames

3. **Platform Adapter Prototyping** (auf 1200AX):
   - AVM Platform Adapter schreiben
   - Client-Erkennung implementieren
   - WLAN-Telemetrie implementieren
   - Gegen Omada Controller testen

4. **Konfig-Anwendung** (auf 1200AX):
   - SET_REQUEST → AVM-Konfiguration
   - Gegen Omada Controller testen

| 4. **VLAN-Unterstützung** (auf 1200AX):
   - VLAN-Config-Mechanismus auf AVM verstehen
   - Implementieren und testen

## 5. INFORM-Payload: CPU + WiFi + Radio (12.12.2026)

### Stand
- ✅ CPU-Statistiken: `cpu_usage`, `cpu_cores`, `cpu_freq`, `cpu_stat` aus `/proc/stat`
- ✅ WiFi-Clients: `clientStats` mit MAC, RSSI, RX/TX Rates aus `wland_ctl --get-stations`
- ✅ Radio-Statistiken: `radioStats` mit Band, Channel, MIMO, Load aus `wland_ctl --cfg-get-role-state`

### Bugs behoben
- CPU-JSON: early return schloss JSON vorzeitig → Fix: `return` mit vollständigem Fallback
- Stations-Parser: matchte wland_ctl-Hilfetexte → Fix: Zeilenanfang + MAC-Validierung
- Radio-Band: "2.4 GHz"/"5 GHz" nicht in Rolle-State-Output → Fix: channel_info kHz-Wert

### Status
- ⏳ Cross-Compile für ARM muss noch deployed werden
- ⏳ INFORM-Output gegen Controller verifizieren

## 6. Technische Risiken

| Risiko | Wahrscheinlichkeit | Auswirkung | Mitigation |
|---|---|---|---|
| AVM Firmware hat keine CLI für WLAN-Config | Mittel | Hoch | Eventuell nur read-only Telemetrie möglich; Config via Web-API oder Firmware-modifikation |
| AVM Firmware hat kein hostapd | Mittel | Mittel | Client-Erkennung über andere Quellen (Switch-Telemetrie, DHCP) |
| AVM Firmware unterstützt keine VLANs für WLAN | Gering | Hoch | Phase 4 evtl. nicht realisierbar |
| OpenSSL/libjson-c auf 1200AX nicht verfügbar | Gering | Mittel | Freetz-NG kann Dependencies mitbringen |
| AVM Firmware-Updates überschreiben Agent | Mittel | Mittel | Agent muss in Freetz-NG Image integriert werden |

## 7. Empfohlene Technologie-Entscheidungen

### Sprache: C++17 (aus omada-device-agent-cpp)

**Begründung:**
- Referenz-Code ist bereits in C++17 geschrieben
- Geringerer RAM/Flash-Footprint als Python (relevant für 1200AX)
- CMake-Buildsystem, portabel
- AVM Firmware läuft auf ARM (Marvell), C++17 cross-compilable

### Platform Adapter Interface

```
// Pseudocode für das Interface des AVM Adapters
class AvmPlatformAdapter {
    // Client-Erkennung (WLAN + LAN)
    vector<ClientInfo> getConnectedClients();

    // Client-Informationen (aus WirelessClientState)
    //   mac, ipv4, ipv6, hostname, ssid, radio (2g/5g)
    //   rssi (dBm), snr (dB)
    //   rx_rate / tx_rate (Mbps — aktuelle Assoziationsrate)
    //   rx_bytes / tx_bytes (Gesamt-Datenvolumen)
    //   rx_packets / tx_packets
    //   association_time (Verbindungszeitpunkt)
    //   vlan_id (falls VLANs aktiv)
    //   portal_state (unknown/unauthenticated/authenticated)

    // LAN-Port-Mapping (Switch-Telemetrie)
    //   Welche MAC an welchem Port (LAN1-LAN4)?
    //   Link-Speed (100/1000 Mbps), Duplex, Port-Status
    vector<PortClientInfo> getLanPortClients();

    // WLAN-Telemetrie (pro Radio/SSID)
    WirelessStats getWirelessStats(string radioId);

    // LAN-Telemetrie (Uplink)
    LanStats getLanStats();

    // Konfig-Anwendung
    Result applyWirelessConfig(WirelessConfig config);
    Result applyNetworkConfig(NetworkConfig config);
    Result applyVlanConfig(VlanConfig config);

    // Fähigkeiten
    PlatformCapabilities getCapabilities();
};

// LAN-Port-Mapping Struktur
struct PortClientInfo {
    string mac;        // MAC des verbundenen Geräts
    int port;          // LAN-Port (1-4)
    int speed;         // Link-Speed in Mbps (100/1000)
    bool full_duplex;  // Full- oder Half-Duplex
    bool link_up;      // Port aktiv
};
```

Dieses Interface ermöglicht einen sauberen Trennung zwischen ECSP-Protokolllogik und AVM-spezifischer Implementierung.

### LAN-Port-Erkennung: Switch-Telemetrie auf der 1200AX

**WICHTIG: Die FRITZ!Repeater 1200 AX ist ein Repeater — KEINE LAN-Ports.**

Der Repeater hat nur:
- `eth0`: WAN-Port zum Upstream-Router (hier: down, da Wireless-Connection)
- `lan` Bridge: Enthält nur wireless Interfaces (ath0, ath1)
- `upstream` Interface: Verbindung zum Upstream-Router

LAN-Port-Erkennung (Switch-Port-Mapping) ist **nur für Router-Geräte** relevant:
- FRITZ!Box 7530 AX (Router) → 4x LAN-Ports + Switch-Chip
- FRITZ!Repeater 1200 AX (Repeater) → Keine LAN-Ports

Für den Repeater stattdessen:
- **wland_ctl --get-stations**: WLAN-Clients mit RSSI, Datenrate, Band
- **/proc/net/arp**: IP-to-MAC-Mapping für alle verbundenen Geräte
- **/proc/net/dev**: Interface-Statistiken (bytes, packets)

### Freetz-Build Status

Der Freetz-Build läuft gerade. Nach Abschluss steht das Image bereit für:
- SSH-Access zur Reconnaissance-Phase
- Installation des Omada-Agenten
- Live-Testing gegen den Omada Controller
