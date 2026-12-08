# omada-fritz-dev

Omada ECSP agent for AVM FRITZ! devices using Freetz-NG.

## Initial target

- FRITZ!Repeater 1200 AX
- AVM firmware with Freetz-NG

## Goals

- Implement Omada ECSP device communication
- Support device discovery and adoption
- Integrate with AVM WLAN functionality
- Investigate SSID and VLAN configuration
- Keep protocol implementation independent from platform-specific code

## Architecture

- `src/ecsp`: Omada ECSP protocol
- `src/platform/freetz`: AVM/Freetz backend
- `src/platform/openwrt`: OpenWrt reference backend
- `tests`: automated tests
- `docs`: technical documentation



## Referenz-Repositories und Git-Submodule

Die externen Referenzprojekte werden als Git-Submodule unter `references/` eingebunden. Dadurch bleiben sie eigenständige Git-Repositories und können unabhängig vom Hauptprojekt aktualisiert werden.

### Repository-Struktur

```text
|omada-fritz-dev/
|├── .git/
|├── .gitmodules
|├── .github/
|├── README.md
└── references/
    ├── open-omada-device-agent/
    ├── omada-device-agent-cpp/
    ├── freetz-ng/
    └── openwrt/
```

### Remotes der Referenz-Repositories

Jedes Referenz-Repository verwendet zwei Remotes:

| Remote | Zweck |
|---|---|
| `origin` | Eigener GitHub-Fork unter `mats13579` |
| `upstream` | Ursprüngliches Repository des jeweiligen Projekts |

Änderungen aus dem Upstream können zunächst lokal übernommen und anschließend in den eigenen Fork übertragen werden.

### Projekt klonen

Das Hauptprojekt einschließlich aller Submodule klonen:

```bash
git clone --recurse-submodules git@github.com:mats13579/omada-fritz-dev.git
cd omada-fritz-dev
```

Bei einem bereits vorhandenen Clone:

```bash
git pull
git submodule update --init --recursive
```

### Referenz-Repositories aktualisieren

Ein einzelnes Submodul aktualisieren:

```bash
cd references/open-omada-device-agent
git fetch upstream
git merge upstream/main
git push origin
```

Dabei ist `main` gegebenenfalls durch den tatsächlichen Upstream-Branch zu ersetzen.

Für weitere Referenz-Repositories entsprechend vorgehen.

### Submodule im Hauptprojekt aktualisieren

Ein Submodul verweist im Hauptprojekt immer auf einen festgelegten Commit. Nach einer Aktualisierung muss daher auch das Hauptprojekt den neuen Commit übernehmen:

```bash
cd ../..
git add references/open-omada-device-agent
git commit -m "Update open-omada-device-agent submodule"
git push
```

### Alle Submodule aktualisieren

Die folgenden Befehle holen die neuesten Änderungen aus den jeweils konfigurierten Upstream-Branches und aktualisieren die Submodule:

```bash
git submodule foreach 'git fetch upstream'
git submodule update --remote
```

Anschließend die aktualisierten Submodul-Commits im Hauptprojekt übernehmen:

```bash
git add references/
git commit -m "Update reference submodules"
git push
```

**Hinweis:** `git submodule update --remote` aktualisiert anhand des in `.gitmodules` konfigurierten Branches. Ist dort kein Branch festgelegt, wird standardmäßig der Remote-HEAD verwendet. Die Aktualisierung übernimmt nicht automatisch Änderungen in den eigenen Fork (`origin`).

### Wichtige Git-Regeln

- Änderungen innerhalb eines Submoduls werden im jeweiligen Repository committed und gepusht.
- Das Hauptprojekt speichert lediglich den verwendeten Commit jedes Submoduls.
- Nach Änderungen an Submodulen muss das Hauptprojekt ebenfalls committed und gepusht werden.
- Beim Wechsel zwischen Rechnern genügt ein `git pull` mit anschließendem `git submodule update --init --recursive`.
- Upstream-Änderungen werden bewusst übernommen und nicht automatisch ungeprüft integriert.

