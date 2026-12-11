#pragma once

#include <string>
#include <vector>
#include <utility>

#include "openomada/avm/platform.hpp"
#include "openomada/avm/wland_ctl.hpp"

namespace openomada::avm {

/**
 * Default AVM platform implementation using wland_ctl and /proc/net/arp
 */
class DefaultAvmPlatform : public AvmPlatform {
public:
    std::vector<ClientInfo> get_connected_clients() override;
    RadioState get_radio_state_2g() override;
    RadioState get_radio_state_5g() override;
    std::vector<WlanRole> get_wlan_roles() override;
    std::vector<std::pair<std::string, std::string>> get_arp_table() override;

private:
    std::vector<ClientInfo> get_wlan_clients();
    std::vector<ClientInfo> get_arp_clients();
};

} // namespace openomada::avm
