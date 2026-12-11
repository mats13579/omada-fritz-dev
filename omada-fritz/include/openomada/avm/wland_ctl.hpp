#pragma once

#include <string>
#include <vector>
#include <utility>

#include "openomada/avm/platform.hpp"

namespace openomada::avm {

/**
 * Parse wland_ctl --get-stations output
 * Returns vector of ClientInfo
 */
std::vector<ClientInfo> parse_wland_ctl_stations(const std::string& output);

/**
 * Parse wland_ctl --cfg-get-role-state output
 * Returns RadioState
 */
RadioState parse_wland_ctl_role_state(const std::string& output);

/**
 * Parse wland_ctl --cfg-get-roles output
 * Returns vector of WlanRole
 */
std::vector<WlanRole> parse_wland_ctl_roles(const std::string& output);

/**
 * Run wland_ctl command and return stdout
 */
std::string run_wland_ctl(const std::vector<std::string>& args);

/**
 * Parse /proc/net/arp output
 * Returns vector of (ip, mac) pairs
 */
std::vector<std::pair<std::string, std::string>> parse_arp_table(const std::string& output);

} // namespace openomada::avm
