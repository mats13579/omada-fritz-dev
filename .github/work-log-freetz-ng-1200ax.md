# Freetz-NG Build: FRITZ!Repeater 1200 AX

## Status
In Progress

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
  - Install-Script: `builds/install-freetz-deps.sh`
- **22:40** — `make menuconfig` nicht headless ausführbar (ncurses-UI)
- **22:50** — Zwei Submodules eingerichtet (getrennte Builds):
  - `references/freetz-ng-1200ax` → 1200AX
  - `references/freetz-ng-7530ax` → 7530AX
  - Beide auf gleichem Upstream-Commit (d11f8ec334, Dec 9, 2026)

## Nächste Schritte
1. [ ] Freetz-NG Dependencies installieren (`install-freetz-deps.sh`)
2. [ ] `make menuconfig` starten: Target FRITZ!Repeater 1200 AX + FW 08.51
3. [ ] Config auswählen (minimal/full/custom)
4. [ ] `make` ausführen (Build: ~30-60 Min.)
5. [ ] Ergebnis prüfen: `images/FRITZ.Repeater_1200_AX-08.51.image`
6. [ ] Flashen per `push_firmware` (Ethernet, Bootloader)

## Notes
- Freetz-NG Build erfolgt im Source-Tree (kein `O=`-Support)
- `.config` landet im Freetz-NG-Repo (`references/freetz-ng-1200ax/`)
- Build-Output: `references/freetz-ng-1200ax/images/`
- **Dependencies (2026-12-09 22:45):** 59/60 erfüllt
  - `libncurses5-dev` veraltet → `libncurses-dev` (v6.5) installiert, gleichwertig
  - Alle anderen 59 Pakete: ✅
  - `ncftp` noch nicht installiert → im Install-Script enthalten
