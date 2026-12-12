# Konzept: Adoption stabilisieren — warum der Controller bei "Provisioning" stehen bleibt

## 1. Problemstellung

Der Omada Controller zeigt das Gerät im Status **"Provisioning"** und wechselt nicht in "Connected".
Der Agent meldet erfolgreich INIT_SYNC_RESULT_ACK — der Adoption-Handshake (PRE_CONNECT → DEVICE_VERIFY → SYSTEM_VERIFY → DEVICE_NEGOTIATION → INIT_SYNC) ist durchgelaufen.

**Frage:** An welcher Stelle bleibt die Kommunikation stecken?

## 2. Controller-Seite: Was "Provisioning" bedeutet

Laut TP-Link-Dokumentation ist der Ablauf:

```
Pending → Adopting → Provisioning → Configuring → Connected
```

"Provisioning" ist eine **Übergangsphase**, in der der Controller versucht, die Verbindung zum Gerät herzustellen und Konfigurationsdaten zu übertragen.

Der Controller wechselt erst zu "Connected", wenn:
1. Der Adoption-Handshake erfolgreich abgeschlossen ist (INIT_SYNC_RESULT_ACK)
2. Der Agent periodic INFORMs sendet
3. Der Agent auf SET_REQUEST vom Controller antwortet (SET_RESPONSE)

## 3. Analyse: Wo es hängt

### 3.1 adoption.cpp (Referenz) vs. unsere Implementierung

**Referenz (omada-device-agent-cpp):**
- `run_v2_initial_sync()` sendet alle 10 Schritte korrekt
- Nach INIT_SYNC_RESULT_ACK: Managed Session Loop startet
- SET_REQUEST → `build_set_response_body_json()` + `build_set_response_json()`
- GET_REQUEST → `build_get_response_body_json()` + `build_get_response_json()`
- NOTIFY_REQUEST → `build_notify_reply_body_json()` + `build_notify_reply_json()`
- EVENT_PORTAL_AUTH → `build_portal_auth_reply_body_json()` + `build_portal_auth_reply_json()`
- FORGET_REQUEST → `build_forget_response_json()`

**Unsere Implementierung (managed_request_handler.cpp):**
- Manuell gebauter SET_RESPONSE: `configVersion`, `sequenceId`, `lanSetting` aus Request
- Manuell gebauter GET_RESPONSE: nur `sequenceId`
- Manuell gebauter FORGET_RESPONSE
- **KEIN NOTIFY_REQUEST Handling**
- **KEIN EVENT_PORTAL_AUTH Handling**

### 3.2 SET_RESPONSE Body-Format

**Referenz (configuration_exchange.cpp:231-276):**
```cpp
// build_set_response_body_json():
// 1. sequenceId aus Request extrahieren
// 2. configVersion oder configVersionInc aus Request extrahieren
// 3. applied_version berechnen
// 4. response_version = (errcode != kConfigOk) ? current_config_version : applied_version
// 5. Body: {"sequenceId":N,"errcode":N,"configVersion":N}
```

**Unsere Implementierung (managed_request_handler.cpp:105-132):**
```cpp
// Manueller Build:
body["configVersion"] = req_config_version;  // ← aus Request
body["sequenceId"] = req_sequence_id;        // ← aus Request
body["lanSetting"] = document["body"]["lanSetting"];
// FEHLT: "errcode" Feld
```

**Problem:** Der Controller erwartet `errcode` im SET_RESPONSE Body. Ohne `errcode` interpretiert der Controller die Antwort möglicherweise als fehlerhaft und bleibt im "Provisioning"-Status.

### 3.3 GET_RESPONSE Body-Format

**Referenz:**
```cpp
// get_body_json():
// {"sequenceId":N,"errcode":N,"unsupportedKeys":[...]}
```

**Unsere Implementierung:**
```cpp
body["sequenceId"] = state->sequence_id.value_or(0);
// FEHLT: "errcode" Feld
// FEHLT: "unsupportedKeys" Array
```

### 3.4 NOTIFY_REQUEST — komplett fehlen

**Referenz (Python adoption.py:425-461):**
```python
# NOTIFY_REQUEST mit nre=1 (no response expected):
#   → keine Antwort senden
# NOTIFY_REQUEST mit nre=0 oder ohne nre:
#   → NOTIFY_REPLY mit {"err":N,"nid":N,"sub":N,"rst":{"error":"unsupported notify request"}}
```

**Unsere Implementierung:**
- NOTIFY_REQUEST wird **nicht** behandelt
- `message_type_from_value()` kennt nur `SetRequest`, `GetRequest`, `ForgetRequest`
- NOTIFY_REQUEST wird als "Ignored" markiert

### 3.5 EVENT_PORTAL_AUTH — komplett fehlen

**Referenz (Python adoption.py:468-507):**
```python
# EVENT_PORTAL_AUTH:
#   → parsed.update.client_configs verarbeiten
#   → response: {"err":N}
```

**Unsere Implementierung:**
- EVENT_PORTAL_AUTH wird **nicht** behandelt
- `message_type_from_value()` kennt diesen Typ nicht

## 4. Hypothesen (priorisiert)

### H1: SET_RESPONSE Body enthält kein `errcode` Feld

**Begründung:**
- Controller erwartet `{"sequenceId":N,"errcode":N,"configVersion":N}`
- Unser Body enthält nur `{"configVersion":N,"sequenceId":N,"lanSetting":{...}}`
- Ohne `errcode` kann der Controller die Antwort nicht validieren
- Der Controller bleibt im "Provisioning"-Status, weil er auf eine gültige SET_RESPONSE wartet

**Verifizierung:**
- Log-Output von SET_REQUEST prüfen (wenn vorhanden)
- SET_RESPONSE Body mit Referenz-Implementierung vergleichen

### H2: NOTIFY_REQUEST wird ignoriert

**Begründung:**
- Controller sendet NOTIFY_REQUEST während "Provisioning"
- Unser Agent ignoriert diese Nachrichten
- Der Controller wartet auf eine Antwort und bleibt im "Provisioning"-Status

**Verifizierung:**
- tcpdump auf TLS-Port 29814 → NOTIFY_REQUEST sichtbar?
- Agent-Log → "Received managed request" mit NOTIFY_REQUEST?

### H3: InformScheduler sendet zu früh

**Begründung:**
- InformScheduler startet mit `interval_ms` (3000ms)
- First INFORM wird sofort nach Adoption gesendet
- Controller erwartet vielleicht keine INFORMs vor "Provisioning"

**Verifizierung:**
- Inform-Timing im Log prüfen
- Referenz: First INFORM mit `need_reply=True` nach INIT_SYNC

## 5. Diagnose-Plan

### Schritt 1: SET_REQUEST analysieren

```bash
# Auf 1200AX:
ssh root@192.168.178.9 'cat /tmp/omada-agent.log | grep -i "set\|request"'
```

**Erwartet:** Controller sendet SET_REQUEST während "Provisioning"
**Falls vorhanden:** SET_RESPONSE Body prüfen → enthält `errcode`?

### Schritt 2: NOTIFY_REQUEST analysieren

```bash
# tcpdump auf TLS-Port 29814
ssh root@192.168.178.9 'tcpdump -i eth0 -n -s 0 -w /tmp/omada.pcap port 29814'
```

**Erwartet:** NOTIFY_REQUEST (type=259 oder 260) sichtbar
**Falls vorhanden:** Agent antwortet?

### Schritt 3: Inform-Timing analysieren

```bash
ssh root@192.168.178.9 'cat /tmp/omada-agent.log | grep -i "inform\|seq"'
```

**Erwartet:** INFORM seq=2,3,4... alle ~3s
**Falls vorhanden:** Controller antwortet auf INFORM?

### Schritt 4: Referenz-Implementierung testen

```bash
# Python Reference auf WSL:
cd references/open-omada-device-agent
python3 -m open_omada_device_agent.adoption \
  --controller-host 192.168.178.243 \
  --adopt-port 29814 \
  --controller-id <ID> \
  --mac 56:e6:36:eb:99:59
```

**Erwartet:** Referenz-Implementierung erreicht "Connected"
**Falls erfolgreich:** Difference zwischen Referenz und unserer Implementierung analysieren

## 6. Implementierungsplan (nach Diagnose)

### P1: SET_RESPONSE Body korrigieren

**Datei:** `managed_request_handler.cpp` → `handle_managed_request()`

**Änderung:**
```cpp
// Vorher:
body["configVersion"] = req_config_version;
body["sequenceId"] = req_sequence_id;
body["lanSetting"] = document["body"]["lanSetting"];

// Nachher:
body["sequenceId"] = req_sequence_id;
body["errcode"] = 0;  // kConfigOk
body["configVersion"] = req_config_version;  // oder current_config_version bei Fehler
```

**Referenz:** `configuration_exchange.cpp:231-276` (`build_set_response_body_json`)

### P2: NOTIFY_REQUEST handling hinzufügen

**Datei:** `managed_request_handler.cpp` → `handle_managed_request()`

**Änderung:**
```cpp
if (*request_type == MessageType::NotifyRequest ||
    *request_type == MessageType::NotifyRequestV2) {
    // nre=1 prüfen → keine Antwort
    // Sonst: NOTIFY_REPLY mit {"err":1,"nid":N,"sub":N,"rst":{"error":"unsupported notify request"}}
}
```

**Referenz:** `configuration_exchange.cpp:325-366` (`build_notify_reply_body_json`, `build_notify_reply_json`)

### P3: EVENT_PORTAL_AUTH handling hinzufügen

**Datei:** `managed_request_handler.cpp` → `handle_managed_request()`

**Änderung:**
```cpp
if (*request_type == MessageType::EventPortalAuth) {
    // response: {"err":0} (kConfigOk)
}
```

**Referenz:** `configuration_exchange.cpp:368-401` (`build_portal_auth_reply_body_json`, `build_portal_auth_reply_json`)

### P4: GET_RESPONSE Body korrigieren

**Datei:** `managed_request_handler.cpp` → `handle_managed_request()`

**Änderung:**
```cpp
// Vorher:
body["sequenceId"] = state->sequence_id.value_or(0);

// Nachher:
body["sequenceId"] = req_sequence_id;
body["errcode"] = 1;  // kConfigError (unsupported)
body["unsupportedKeys"] = [...keys aus Request...];
```

**Referenz:** `configuration_exchange.cpp:293-309` (`build_get_response_body_json`)

## 7. Offene Fragen

1. **Welche message types sendet der Controller während "Provisioning"?**
   - SET_REQUEST? GET_REQUEST? NOTIFY_REQUEST? EVENT_PORTAL_AUTH?
   - tcpdump + Log-Analyse notwendig

2. **Antwortet der Controller auf INFORM_REQUEST?**
   - INFORM_RESPONSE (type=257)?
   - Fehler im INFORM-Body?

3. **Ist der TLS-Handshake korrekt?**
   - SNI hostname gesetzt?
   - Certificate verification disabled?

4. **Funktioniert die Sequenz-ID-Korrelation?**
   - Request seq → Response seq
   - Controller erwartet korrekte seq-Korrelation

## 8. Nächste Schritte

1. **Log-Analyse auf 1200AX** → SET_REQUEST, NOTIFY_REQUEST, INFORM
2. **tcpdump** → Alle Nachrichten auf TLS-Port 29814
3. **Referenz-Implementierung testen** → Python agent gegen Controller
4. **Difference analysieren** → Welche Body-Fields fehlen?
5. **Implementierung anpassen** → P1 (SET_RESPONSE errcode) priorisieren
