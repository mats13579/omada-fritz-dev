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
    int pass = 0, fail = 0;
    auto check = [&](const std::string& msg, bool cond) {
        if (cond) { pass++; std::cout << "  PASS: " << msg << std::endl; }
        else { fail++; std::cout << "  FAIL: " << msg << std::endl; }
    };

    // === Stations Parser Test ===
    std::cout << "\n=== Stations Parser ===" << std::endl;
    std::string stations_raw = read_file("tests/fixtures/stations_301.txt");
    auto stations = openomada::avm::parse_wland_ctl_stations(stations_raw);
    check("1 station found", stations.size() == 1);
    if (stations.size() >= 1) {
        check("MAC = c8:d7:78:9a:61:3f", stations[0].mac.value() == "c8:d7:78:9a:61:3f");
        check("RSSI = -65", stations[0].rssi == -65);
        check("Signal quality = 65", stations[0].signal_quality == 65);
        check("RX rate = 72200", stations[0].rate_rx_current == 72200);
        check("TX rate = 65000", stations[0].rate_tx_current == 65000);
        check("RX max = 72200", stations[0].rate_rx_max == 72200);
        check("TX max = 72200", stations[0].rate_tx_max == 72200);
        check("Streams RX = 1", stations[0].streams_rx == 1);
        check("Streams TX = 1", stations[0].streams_tx == 1);
    }

    // === Role State 2.4GHz Parser Test ===
    std::cout << "\n=== Role State 2.4GHz ===" << std::endl;
    std::string state_2g_raw = read_file("tests/fixtures/role_state_301.txt");
    auto state_2g = openomada::avm::parse_wland_ctl_role_state(state_2g_raw);
    check("Band = 2g", state_2g.band == "2g");
    check("State = ON_AIR", state_2g.state == "ON_AIR");
    check("Channel = 11", state_2g.channel == 11);
    check("Channel width = 20", state_2g.channel_width == 20);
    check("Max TX rate = 286", state_2g.max_tx_rate == 286);
    check("Max RX rate = 286", state_2g.max_rx_rate == 286);
    check("MIMO TX = 2", state_2g.mimo_tx == 2);
    check("MIMO RX = 2", state_2g.mimo_rx == 2);
    check("Load = 29", state_2g.medium_load == 29);

    // === Role State 5GHz Parser Test ===
    std::cout << "\n=== Role State 5GHz ===" << std::endl;
    std::string state_5g_raw = read_file("tests/fixtures/role_state_302.txt");
    auto state_5g = openomada::avm::parse_wland_ctl_role_state(state_5g_raw);
    check("Band = 5g", state_5g.band == "5g");
    check("State = ON_AIR", state_5g.state == "ON_AIR");
    check("Channel = 48", state_5g.channel == 48);
    check("Channel width = 80", state_5g.channel_width == 80);
    check("Max TX rate = 1201", state_5g.max_tx_rate == 1201);
    check("Max RX rate = 1201", state_5g.max_rx_rate == 1201);
    check("MIMO TX = 2", state_5g.mimo_tx == 2);
    check("MIMO RX = 2", state_5g.mimo_rx == 2);
    check("Load = 2", state_5g.medium_load == 2);

    // === Roles Parser Test ===
    std::cout << "\n=== Roles Parser ===" << std::endl;
    std::string roles_raw = read_file("tests/fixtures/roles.txt");
    auto roles = openomada::avm::parse_wland_ctl_roles(roles_raw);
    check("8 roles found", roles.size() == 8);

    if (roles.size() >= 8) {
        check("Role 301 name = AP_HOME", roles[0].name == "AP_HOME");
        check("Role 301 band = 2g", roles[0].band == "2g");
        check("Role 301 enabled", roles[0].enabled);
        check("Role 301 state = ON_AIR", roles[0].state == "ON_AIR");

        check("Role 302 name = AP_HOME", roles[1].name == "AP_HOME");
        check("Role 302 band = 5g", roles[1].band == "5g");
        check("Role 302 enabled", roles[1].enabled);

        check("Role 303 name = REPEATER", roles[2].name == "REPEATER");
        check("Role 303 band = 2g", roles[2].band == "2g");

        check("Role 304 name = REPEATER", roles[3].name == "REPEATER");
        check("Role 304 band = 5g", roles[3].band == "5g");

        check("Role 305 name = AP_GUEST", roles[4].name == "AP_GUEST");
        check("Role 305 disabled", !roles[4].enabled);
        check("Role 305 state = DEACTIVATED", roles[4].state == "DEACTIVATED");

        check("Role 306 name = AP_GUEST", roles[5].name == "AP_GUEST");
        check("Role 306 band = 5g", roles[5].band == "5g");

        check("Role 307 name = AP_GUEST_OWE", roles[6].name == "AP_GUEST_OWE");

        check("Role 308 name = AP_GUEST_OWE", roles[7].name == "AP_GUEST_OWE");
        check("Role 308 band = 5g", roles[7].band == "5g");
    }

    // === ARP Parser Test ===
    std::cout << "\n=== ARP Parser ===" << std::endl;
    std::string arp_raw = read_file("tests/fixtures/arp.txt");
    auto arp = openomada::avm::parse_arp_table(arp_raw);
    check("6 ARP entries", arp.size() == 6);

    if (arp.size() >= 6) {
        check("Entry 0: 192.168.178.174 -> e0:3a:aa:e9:68:99",
              arp[0].first == "192.168.178.174" && arp[0].second == "e0:3a:aa:e9:68:99");
        check("Entry 1: 192.168.178.39 -> 08:91:15:11:f1:0b",
              arp[1].first == "192.168.178.39" && arp[1].second == "08:91:15:11:f1:0b");
        check("Entry 5: 192.168.178.107 -> 50:e6:36:a8:ed:51",
              arp[5].first == "192.168.178.107" && arp[5].second == "50:e6:36:a8:ed:51");
    }

    std::cout << "\n=== Results: " << pass << " passed, " << fail << " failed ===" << std::endl;
    return fail > 0 ? 1 : 0;
}
