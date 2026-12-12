#include "openomada/avm/default_platform.hpp"

#include <algorithm>
#include <iostream>
#include <map>

namespace openomada::avm {

// ── WLAN-Clients: alle enabled Roles durchgehen ────────────────

std::vector<ClientInfo> DefaultAvmPlatform::get_wlan_clients() {
    std::vector<ClientInfo> all;
    auto roles = get_wlan_roles();
    for (const auto& role : roles) {
        if (!role.enabled) continue;
        auto output = run_wland_ctl({"--get-stations", std::to_string(role.role_id)});
        auto clients = parse_wland_ctl_stations(output);
        for (auto& c : clients) {
            c.ssid = role.ssid;
            c.radio = role.band;
        }
        all.insert(all.end(), clients.begin(), clients.end());
    }
    return all;
}

// ── ARP-Clients ────────────────────────────────────────────────

std::vector<ClientInfo> DefaultAvmPlatform::get_arp_clients() {
    auto arp_entries = get_arp_table();
    std::map<std::string, std::string> mac_to_ip;
    for (const auto& [ip, mac] : arp_entries) {
        mac_to_ip[mac] = ip;
    }
    std::vector<ClientInfo> clients;
    clients.reserve(arp_entries.size());
    for (const auto& [ip, mac] : arp_entries) {
        ClientInfo c;
        try {
            c.mac = domain::MacAddress(mac);
        } catch (...) {
            continue;
        }
        c.ipv4 = ip;
        clients.push_back(std::move(c));
    }
    return clients;
}

// ── Alle verbundenen Clients (WLAN + ARP) ──────────────────────

std::vector<ClientInfo> DefaultAvmPlatform::get_connected_clients() {
    auto wlan = get_wlan_clients();
    auto arp = get_arp_clients();

    // Merge: ARP-IPs zu WLAN-Clients hinzufügen
    std::map<std::string, ClientInfo> by_mac;
    for (auto& c : wlan) {
        by_mac[c.mac.value()] = std::move(c);
    }
    for (auto& c : arp) {
        auto it = by_mac.find(c.mac.value());
        if (it != by_mac.end()) {
            it->second.ipv4 = c.ipv4;
        } else {
            by_mac[c.mac.value()] = std::move(c);
        }
    }

    std::vector<ClientInfo> result;
    result.reserve(by_mac.size());
    for (auto& [mac, c] : by_mac) {
        result.push_back(std::move(c));
    }
    return result;
}

// ── Radio-State 2.4 GHz ────────────────────────────────────────

RadioState DefaultAvmPlatform::get_radio_state_2g() {
    auto output = run_wland_ctl({"--cfg-get-role-state", "301"});
    return parse_wland_ctl_role_state(output);
}

// ── Radio-State 5 GHz ──────────────────────────────────────────

RadioState DefaultAvmPlatform::get_radio_state_5g() {
    auto output = run_wland_ctl({"--cfg-get-role-state", "302"});
    return parse_wland_ctl_role_state(output);
}

// ── WLAN-Rollen ────────────────────────────────────────────────

std::vector<WlanRole> DefaultAvmPlatform::get_wlan_roles() {
    auto output = run_wland_ctl({"--cfg-get-roles"});
    return parse_wland_ctl_roles(output);
}

// ── ARP-Tabelle ────────────────────────────────────────────────

std::vector<std::pair<std::string, std::string>> DefaultAvmPlatform::get_arp_table() {
    auto output = run_wland_ctl({"--get-arp"});
    return parse_arp_table(output);
}

} // namespace openomada::avm
