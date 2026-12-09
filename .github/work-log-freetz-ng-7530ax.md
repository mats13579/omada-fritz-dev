# Freetz-NG Build: FRITZ!Box 7530 AX

## Status
Not Started

## Build-Info
- **Device:** FRITZ!Box 7530 AX
- **Firmware:** (noch nicht gewählt)
- **Freetz-NG:** ng26090 + Upstream-Sync (Commit d11f8ec334)
- **Quell-Repo:** `references/freetz-ng-7530ax`

## Chronologie

### 2026-12-09 — Setup
- **22:50** — Submodule `references/freetz-ng-7530ax` angelegt (Commit d11f8ec334)
- **23:15** — Build-Infrastruktur:
  - Work-logs nach `.github/` verschoben
  - `builds/` → `etc/` umbenannt
  - `etc/build-freetz.sh` erstellt (menuconfig, build, flash)
- **23:55** — Config gesichert:
  - `etc/config-7530ax` (3337 Zeilen)
  - Commit `b8f432b`

## Nächste Schritte
1. [ ] Menuconfig: `./etc/build-freetz.sh 7530ax menuconfig`
   - Target: FRITZ!Box 7530 AX
   - Firmware: wählen
   - Config: minimal/full/custom
2. [ ] Build: `./etc/build-freetz.sh 7530ax build` (~30-60 Min.)
3. [ ] Config sichern: `cp references/freetz-ng-7530ax/.config etc/config-7530ax`
4. [ ] Ergebnis prüfen: `references/freetz-ng-7530ax/images/FRITZ.Box_7530_AX-*.image`
5. [ ] Flashen: `./etc/build-freetz.sh 7530ax flash` (Ethernet, Bootloader)

## Notes
- Freetz-NG Build erfolgt im Source-Tree (kein `O=`-Support)
- `.config` landet im Freetz-NG-Repo (`references/freetz-ng-7530ax/.config`)
- Build-Output: `references/freetz-ng-7530ax/images/`
