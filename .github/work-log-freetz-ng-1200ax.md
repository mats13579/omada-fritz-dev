# Freetz-NG Build: FRITZ!Repeater 1200 AX

## Status
Not Started

## Build-Info
- **Device:** FRITZ!Repeater 1200 AX (HW268)
- **Firmware:** 08.51 (aktuell auf Gerät)
- **Freetz-NG:** ng26090 + Upstream-Sync (Commit d11f8ec334)
- **Quell-Repo:** `references/freetz-ng-1200ax`

## Chronologie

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
1. [ ] Freetz-NG Dependencies installieren (`etc/install-freetz-deps.sh`)
2. [ ] Menuconfig: `./etc/build-freetz.sh 1200ax menuconfig`
   - Target: FRITZ!Repeater 1200 AX
   - Firmware: 08.51
   - Config: minimal/full/custom
3. [ ] Build: `./etc/build-freetz.sh 1200ax build` (~30-60 Min.)
4. [ ] Config sichern: `cp references/freetz-ng-1200ax/.config etc/config-1200ax`
5. [ ] Ergebnis prüfen: `references/freetz-ng-1200ax/images/FRITZ.Repeater_1200_AX-08.51.image`
6. [ ] Flashen: `./etc/build-freetz.sh 1200ax flash` (Ethernet, Bootloader)

## Notes
- Freetz-NG Build erfolgt im Source-Tree (kein `O=`-Support)
- `.config` landet im Freetz-NG-Repo (`references/freetz-ng-1200ax/.config`)
- Build-Output: `references/freetz-ng-1200ax/images/`
- **Dependencies (2026-12-09 22:45):** 59/60 erfüllt
  - `libncurses5-dev` veraltet → `libncurses-dev` (v6.5) installiert, gleichwertig
  - Alle anderen 59 Pakete: ✅
  - `ncftp` noch nicht installiert → im Install-Script enthalten
