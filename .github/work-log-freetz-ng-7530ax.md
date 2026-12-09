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

## Nächste Schritte
1. [ ] `make menuconfig` starten: Target FRITZ!Box 7530 AX + FW wählen
2. [ ] Config auswählen (minimal/full/custom)
3. [ ] `make` ausführen (Build: ~30-60 Min.)
4. [ ] Ergebnis prüfen: `images/FRITZ.Box_7530_AX-*.image`
5. [ ] Flashen per `push_firmware` (Ethernet, Bootloader)

## Notes
- Freetz-NG Build erfolgt im Source-Tree (kein `O=`-Support)
- `.config` landet im Freetz-NG-Repo (`references/freetz-ng-7530ax/`)
- Build-Output: `references/freetz-ng-7530ax/images/`
