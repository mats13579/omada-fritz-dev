# omada-freetz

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
