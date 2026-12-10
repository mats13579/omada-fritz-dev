# Freetz-NG Build: FRITZ!Repeater 1200 AX

## Status
Done

## Chronologie
- **10.01 — 01:17** — Build erfolgreich
  - Image: `images/1200AX_v1_08.51.all_freetz-ng-31217-d11f8ec334-ng26090_20261210-011703.image`
  - Größe: 30.2 MB
  - Kernel: 5.4.213 (GATE_08.50)
  - Kernel-Module: 77 Einträge
  - Source-FW: 268.08.51 rev138180 {ALL} [MyFRITZOS P1]

### 2026-12-09 — Setup & Vorbereitung
- **22:20** — Analyse gestartet: Freetz-NG Support für 1200AX geprüft
  - Device: FRITZ!Repeater 1200 AX v1 (HW268, ProductID: Fritz_Box_HW268)
  - Firmware 08.51 supported: ✅ {ALL} (getestet)
  - Flash-Method: FIT-Image via `push_firmware` (Bootloader EVA)
- **22:25** — Build-Strategie: Zwei Submodules (getrennte Builds)
- **22:30** — Submodule aktualisiert: `e7cb0e9e4b` (Feb 2024) → `ng26090` (Sep 2026)
- **22:35** — Upstream-Sync: Fork `origin/master` auf `d11f8ec334` (Dec 9, 2026)
  - Commit im Hauptrepo: `d4c4554` "freetz-ng: sync with upstream (Dec 9, 2026)"
- **22:38** — Dependencies geprüft (Debian 13 trixie x86_64)
  - 21/57 Pakete bereits installiert
  - 36 Pakete fehlten, alle in Debian 13 verfügbar
  - Install-Script: `etc/install-freetz-deps.sh`
- **22:40** — `make menuconfig` nicht headless ausführbar (ncurses-UI)
- **22:50** — Zwei Submodules eingerichtet (getrennte Builds):
  - `references/freetz-ng-1200ax` → 1200AX
  - `references/freetz-ng-7530ax` → 7530AX
  - Beide auf gleichem Upstream-Commit (d11f8ec334, Dec 9, 2026)
- **23:15** — Build-Infrastruktur:
  - Work-logs nach `.github/` verschoben
  - `builds/` → `etc/` umbenannt
  - `etc/build-freetz.sh` erstellt (menuconfig, build, flash)
  - Config-Workflow: `.config` → `etc/config-1200ax` (commitfähig)
- **23:55** — Configs gesichert:
  - `etc/config-1200ax` (3188 Zeilen)
  - `etc/config-7530ax` (3337 Zeilen)
  - Commit `b8f432b`

## Nächste Schritte
1. [x] Freetz-NG Dependencies installieren
2. [x] Menuconfig: `./etc/build-freetz.sh 1200ax menuconfig`
3. [x] Build: `./etc/build-freetz.sh 1200ax build`
4. [ ] Config aktualisieren: `cp references/freetz-ng-1200ax/.config etc/config-1200ax`
5. [ ] Flashen: `./etc/build-freetz.sh 1200ax flash` (Ethernet, Bootloader)

## Notes
- Freetz-NG Build erfolgt im Source-Tree (kein `O=`-Support)
- `.config` landet im Freetz-NG-Repo (`references/freetz-ng-1200ax/.config`)
- Build-Output: `references/freetz-ng-1200ax/images/`
- **Dependencies (2026-12-09 22:45):** 59/60 erfüllt
  - `libncurses5-dev` veraltet → `libncurses-dev` (v6.5) installiert, gleichwertig
  - Alle anderen 59 Pakete: ✅
  - `ncftp` noch nicht installiert → im Install-Script enthalten
- **[WSL2] Flash-Netzwerk (10.12.2026):**
  - `networkingMode=mirrored` in `.wslconfig` nötig (Verbindung zu Fritz!Box-Geräten)
  - Host-Adapter in Windows muss IP im `192.168.178.xxx`-Subnetz haben
