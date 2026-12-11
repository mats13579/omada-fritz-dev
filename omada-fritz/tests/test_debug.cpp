#include <iostream>
#include <fstream>
#include <cassert>
#include <sstream>

#include "openomada/avm/wland_ctl.hpp"

static std::string read_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Cannot open " << path << std::endl;
        return "";
    }
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
}

int main() {
    std::cout << "=== Loading fixtures ===" << std::endl;

    // === Stations Parser Test ===
    std::cout << "\n=== Stations Parser ===" << std::endl;
    std::string stations_raw = read_file("tests/fixtures/stations_301.txt");
    std::cout << "Raw stations size: " << stations_raw.size() << " bytes" << std::endl;
    auto stations = openomada::avm::parse_wland_ctl_stations(stations_raw);
    std::cout << "Parsed " << stations.size() << " station(s)" << std::endl;
    for (size_t i = 0; i < stations.size(); i++) {
        std::cout << "  Station " << i << ": MAC=" << stations[i].mac.value()
                  << " RSSI=" << stations[i].rssi
                  << " Quality=" << stations[i].signal_quality
                  << " RX_cur=" << stations[i].rate_rx_current
                  << " TX_cur=" << stations[i].rate_tx_current
                  << " RX_max=" << stations[i].rate_rx_max
                  << " TX_max=" << stations[i].rate_tx_max
                  << " RX_str=" << stations[i].streams_rx
                  << " TX_str=" << stations[i].streams_tx << std::endl;
    }

    // === Role State 2.4GHz Parser Test ===
    std::cout << "\n=== Role State 2.4GHz ===" << std::endl;
    std::string state_2g_raw = read_file("tests/fixtures/role_state_301.txt");
    std::cout << "Raw state_2g size: " << state_2g_raw.size() << " bytes" << std::endl;
    auto state_2g = openomada::avm::parse_wland_ctl_role_state(state_2g_raw);
    std::cout << "2.4GHz: band=" << state_2g.band
              << " state=" << state_2g.state
              << " ch=" << state_2g.channel
              << " width=" << state_2g.channel_width
              << " tx_rate=" << state_2g.max_tx_rate
              << " rx_rate=" << state_2g.max_rx_rate
              << " mimo_tx=" << state_2g.mimo_tx
              << " mimo_rx=" << state_2g.mimo_rx
              << " load=" << state_2g.medium_load << std::endl;

    // === Role State 5GHz Parser Test ===
    std::cout << "\n=== Role State 5GHz ===" << std::endl;
    std::string state_5g_raw = read_file("tests/fixtures/role_state_302.txt");
    std::cout << "Raw state_5g size: " << state_5g_raw.size() << " bytes" << std::endl;
    auto state_5g = openomada::avm::parse_wland_ctl_role_state(state_5g_raw);
    std::cout << "5GHz: band=" << state_5g.band
              << " state=" << state_5g.state
              << " ch=" << state_5g.channel
              << " width=" << state_5g.channel_width
              << " tx_rate=" << state_5g.max_tx_rate
              << " rx_rate=" << state_5g.max_rx_rate
              << " mimo_tx=" << state_5g.mimo_tx
              << " mimo_rx=" << state_5g.mimo_rx
              << " load=" << state_5g.medium_load << std::endl;

    // === Roles Parser Test ===
    std::cout << "\n=== Roles Parser ===" << std::endl;
    std::string roles_raw = read_file("tests/fixtures/roles.txt");
    std::cout << "Raw roles size: " << roles_raw.size() << " bytes" << std::endl;
    auto roles = openomada::avm::parse_wland_ctl_roles(roles_raw);
    std::cout << "Parsed " << roles.size() << " role(s)" << std::endl;
    for (size_t i = 0; i < roles.size(); i++) {
        std::cout << "  Role " << i << ": id=" << roles[i].role_id
                  << " name=" << roles[i].name
                  << " band=" << roles[i].band
                  << " enabled=" << (roles[i].enabled ? "yes" : "no")
                  << " state=" << roles[i].state
                  << " bssid=" << roles[i].bssid
                  << " if=" << roles[i].if_name << std::endl;
    }

    // === ARP Parser Test ===
    std::cout << "\n=== ARP Parser ===" << std::endl;
    std::string arp_raw = read_file("tests/fixtures/arp.txt");
    std::cout << "Raw arp size: " << arp_raw.size() << " bytes" << std::endl;
    auto arp = openomada::avm::parse_arp_table(arp_raw);
    std::cout << "Parsed " << arp.size() << " entry/entries" << std::endl;
    for (size_t i = 0; i < arp.size(); i++) {
        std::cout << "  Entry " << i << ": " << arp[i].first << " -> " << arp[i].second << std::endl;
    }

    return 0;
}
