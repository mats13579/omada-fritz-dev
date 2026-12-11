#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "openomada/avm/wland_ctl.hpp"
#include "openomada/avm/platform.hpp"

int main() {
    std::cout << "=== Omada Fritz wland_ctl Test ===" << std::endl;

    // Test 1: Get stations
    std::cout << "\n--- Stations (Role 301) ---" << std::endl;
    auto stations = openomada::avm::parse_wland_ctl_stations(
        openomada::avm::run_wland_ctl({"--get-stations", "301"})
    );
    std::cout << "Parsed " << stations.size() << " client(s)" << std::endl;
    for (const auto& client : stations) {
        std::cout << "  MAC: " << client.mac.value()
                  << " RSSI: " << client.rssi << " dBm"
                  << " Quality: " << client.signal_quality
                  << " RX: " << client.rate_rx_current << " kbps"
                  << " TX: " << client.rate_tx_current << " kbps"
                  << std::endl;
    }

    // Test 2: Get roles
    std::cout << "\n--- Roles ---" << std::endl;
    auto roles = openomada::avm::parse_wland_ctl_roles(
        openomada::avm::run_wland_ctl({"--cfg-get-roles"})
    );
    std::cout << "Parsed " << roles.size() << " role(s)" << std::endl;
    for (const auto& role : roles) {
        std::cout << "  Role " << role.role_id << ": "
                  << role.name << " (" << role.band << ") "
                  << "state: " << role.state
                  << " enabled: " << (role.enabled ? "yes" : "no")
                  << std::endl;
    }

    // Test 3: ARP table
    std::cout << "\n--- ARP Table ---" << std::endl;
    std::ifstream arp_file("/proc/net/arp");
    if (arp_file.is_open()) {
        std::string arp_output((std::istreambuf_iterator<char>(arp_file)),
                               std::istreambuf_iterator<char>());
        auto arp_entries = openomada::avm::parse_arp_table(arp_output);
        std::cout << "Parsed " << arp_entries.size() << " entry/entries" << std::endl;
        for (const auto& [ip, mac] : arp_entries) {
            std::cout << "  " << ip << " -> " << mac << std::endl;
        }
    } else {
        std::cerr << "Cannot open /proc/net/arp" << std::endl;
    }

    std::cout << "\n=== Test Complete ===" << std::endl;
    return 0;
}
