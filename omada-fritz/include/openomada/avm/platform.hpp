#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "openomada/domain/mac_address.hpp"

namespace openomada::avm {

/**
 * Client information from wland_ctl --get-stations
 */
struct ClientInfo {
    domain::MacAddress mac;
    std::string ssid;
    std::string radio; // "2g" or "5g"
    int rssi{-100};    // dBm
    int signal_quality{0}; // 0-100
    int64_t rate_rx_current{0}; // kbps
    int64_t rate_tx_current{0}; // kbps
    int64_t rate_rx_max{0};     // kbps
    int64_t rate_tx_max{0};     // kbps
    int streams_rx{0};
    int streams_tx{0};
    std::string ipv4;
    std::string hostname;
};

/**
 * Radio state from wland_ctl --cfg-get-role-state
 */
struct RadioState {
    std::string band; // "2g" or "5g"
    std::string state; // "ON_AIR"
    int channel{0};
    int channel_width{0}; // MHz
    int64_t max_tx_rate{0}; // MBit/s
    int64_t max_rx_rate{0}; // MBit/s
    int mimo_tx{0};
    int mimo_rx{0};
    int medium_load{0}; // percentage
};

/**
 * WLAN role from wland_ctl --cfg-get-roles
 */
struct WlanRole {
    int role_id{0};
    std::string name; // "AP_HOME", "AP_GUEST", etc.
    std::string band; // "2g" or "5g"
    std::string ssid;
    std::string security; // "WPA2PSK", "WPA2_WPA3", etc.
    bool enabled{false};
    std::string state; // "ON_AIR", "DEACTIVATED", etc.
    std::string bssid;
    std::string if_name;
    std::string mac;
};

/**
 * AVM platform interface — uses wland_ctl and /proc/net/arp
 */
class AvmPlatform {
public:
    virtual ~AvmPlatform() = default;

    /**
     * Get all connected clients (WLAN + ARP)
     */
    virtual std::vector<ClientInfo> get_connected_clients() = 0;

    /**
     * Get radio state for 2.4 GHz
     */
    virtual RadioState get_radio_state_2g() = 0;

    /**
     * Get radio state for 5 GHz
     */
    virtual RadioState get_radio_state_5g() = 0;

    /**
     * Get all WLAN roles
     */
    virtual std::vector<WlanRole> get_wlan_roles() = 0;

    /**
     * Get ARP table entries
     */
    virtual std::vector<std::pair<std::string, std::string>> get_arp_table() = 0;
};

} // namespace openomada::avm
