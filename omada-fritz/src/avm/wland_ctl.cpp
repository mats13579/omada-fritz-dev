#include "openomada/avm/wland_ctl.hpp"

#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cctype>

namespace openomada::avm {

// Helper: strip log prefix "[timestamp] wland_ctl[pid]: [INFO] function():line: "
static std::string strip_log_line(const std::string& line) {
    size_t wland = line.find("wland_ctl[");
    if (wland != std::string::npos) {
        size_t info = line.find("[INFO]", wland);
        if (info != std::string::npos) {
            size_t last_colon = info;
            while (true) {
                size_t next = line.find(": ", last_colon + 2);
                if (next == std::string::npos) break;
                last_colon = next;
            }
            std::string rest = line.substr(last_colon + 2);
            size_t start = rest.find_first_not_of(" \t");
            if (start != std::string::npos) {
                return rest.substr(start);
            }
        }
    }
    return line;
}

static std::string strip_log(const std::string& output) {
    std::string result;
    std::istringstream iss(output);
    std::string line;
    while (std::getline(iss, line)) {
        std::string clean = strip_log_line(line);
        if (!result.empty()) result += "\n";
        result += clean;
    }
    return result;
}

// Helper: extract value after "field: " from a line
static bool extract_colon(const std::string& line, const std::string& field, std::string& value) {
    size_t pos = line.find(field + ":");
    if (pos == std::string::npos) return false;
    size_t start = line.find_first_not_of(" \t", pos + field.size() + 1);
    if (start == std::string::npos) return false;
    size_t end = line.find("\n", start);
    if (end == std::string::npos) end = line.size();
    value = line.substr(start, end - start);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return true;
}

static bool extract_colon_int(const std::string& line, const std::string& field, int& value) {
    std::string val;
    if (!extract_colon(line, field, val)) return false;
    try {
        value = std::stoi(val);
        return true;
    } catch (...) {
        return false;
    }
}

static bool extract_colon_int64(const std::string& line, const std::string& field, int64_t& value) {
    std::string val;
    if (!extract_colon(line, field, val)) return false;
    try {
        value = std::stoll(val);
        return true;
    } catch (...) {
        return false;
    }
}

// Helper: extract value after "field = value"
static bool extract_eq(const std::string& line, const std::string& field, std::string& value) {
    size_t pos = line.find(field + " =");
    if (pos == std::string::npos) return false;
    size_t start = line.find_first_not_of(" \t", pos + field.size() + 2);
    if (start == std::string::npos) return false;
    size_t end = line.find("\n", start);
    if (end == std::string::npos) end = line.size();
    value = line.substr(start, end - start);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return true;
}

static bool extract_eq_int(const std::string& line, const std::string& field, int& value) {
    std::string val;
    if (!extract_eq(line, field, val)) return false;
    try {
        value = std::stoi(val);
        return true;
    } catch (...) {
        return false;
    }
}

static bool extract_eq_int64(const std::string& line, const std::string& field, int64_t& value) {
    std::string val;
    if (!extract_eq(line, field, val)) return false;
    try {
        value = std::stoll(val);
        return true;
    } catch (...) {
        return false;
    }
}

// Helper: extract "tx: N, rx: M" from mimo_streams line
static bool extract_mimo(const std::string& line, int& tx, int& rx) {
    size_t pos = line.find("mimo_streams =");
    if (pos == std::string::npos) return false;
    std::string rest = line.substr(pos + 12);
    size_t tx_pos = rest.find("tx:");
    if (tx_pos == std::string::npos) return false;
    size_t tx_start = rest.find_first_not_of(" \t", tx_pos + 3);
    if (tx_start == std::string::npos) return false;
    size_t tx_end = rest.find(",", tx_start);
    if (tx_end == std::string::npos) tx_end = rest.size();
    std::string tx_str = rest.substr(tx_start, tx_end - tx_start);
    try { tx = std::stoi(tx_str); } catch (...) { tx = 0; }

    size_t rx_pos = rest.find("rx:");
    if (rx_pos == std::string::npos) return false;
    size_t rx_start = rest.find_first_not_of(" \t", rx_pos + 3);
    if (rx_start == std::string::npos) return false;
    size_t rx_end = rest.find(",", rx_start);
    if (rx_end == std::string::npos) rx_end = rest.size();
    std::string rx_str = rest.substr(rx_start, rx_end - rx_start);
    try { rx = std::stoi(rx_str); } catch (...) { rx = 0; }

    return true;
}

// Helper: extract primary channel from "channel_ex = lowest: N, primary: M, highest: P"
static bool extract_channel_ex(const std::string& line, int& channel) {
    size_t pos = line.find("channel_ex =");
    if (pos == std::string::npos) return false;
    std::string rest = line.substr(pos + 12);
    size_t primary_pos = rest.find("primary:");
    if (primary_pos == std::string::npos) return false;
    size_t start = rest.find_first_not_of(" \t", primary_pos + 8);
    if (start == std::string::npos) return false;
    std::string num_str = rest.substr(start);
    size_t comma = num_str.find(",");
    if (comma != std::string::npos) num_str = num_str.substr(0, comma);
    try {
        channel = std::stoi(num_str);
        return true;
    } catch (...) {
        return false;
    }
}

// Helper: extract rate from "rate = XXX kbps" or "rate = XXXMBit/s"
static bool extract_rate(const std::string& line, const std::string& field, int64_t& value) {
    std::string val;
    if (!extract_eq(line, field, val)) return false;
    // Remove trailing text like "kbps" or "MBit/s"
    size_t first_digit = val.find_first_of("0123456789");
    if (first_digit == std::string::npos) return false;
    std::string num_str = val.substr(first_digit);
    size_t comma = num_str.find(",");
    if (comma != std::string::npos) num_str = num_str.substr(0, comma);
    try {
        value = std::stoll(num_str);
        return true;
    } catch (...) {
        return false;
    }
}

std::string run_wland_ctl(const std::vector<std::string>& args) {
    std::string cmd = "/usr/bin/wland_ctl";
    for (const auto& arg : args) {
        cmd += " ";
        cmd += arg;
    }

    std::string output;
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        std::cerr << "wland_ctl: failed to open pipe\n";
        return "";
    }

    char buffer[4096];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
    }

    pclose(pipe);
    return output;
}

std::vector<ClientInfo> parse_wland_ctl_stations(const std::string& output) {
    std::vector<ClientInfo> clients;
    std::string clean = strip_log(output);
    std::istringstream iss(clean);
    std::string line;

    ClientInfo current;
    bool in_client = false;

    while (std::getline(iss, line)) {
        // Check for client MAC header: "Client [MAC]:"
        // Only match lines that start with "Client [" (not indented)
        if (line.rfind("Client [", 0) == 0 && line.find("]:") != std::string::npos) {
            size_t start = line.find("[");
            size_t end = line.find("]:");
            if (start != std::string::npos && end != std::string::npos) {
                std::string mac_str = line.substr(start + 1, end - start - 1);
                // Validate MAC format: XX:XX:XX:XX:XX:XX
                if (mac_str.size() == 17 && mac_str[2] == ':' && mac_str[5] == ':' &&
                    mac_str[8] == ':' && mac_str[11] == ':' && mac_str[14] == ':') {
                    try {
                        current = ClientInfo();
                        current.mac = domain::MacAddress(mac_str);
                        in_client = true;
                    } catch (const std::exception&) {
                        in_client = false;
                        continue;
                    }
                } else {
                    in_client = false;
                    continue;
                }
            }
        }

        if (!in_client) continue;

        int int_val = 0;
        int64_t int64_val = 0;

        if (extract_colon_int(line, "signal_rssi", int_val)) {
            current.rssi = int_val;
        }
        if (extract_colon_int(line, "signal_quality", int_val)) {
            current.signal_quality = int_val;
        }
        if (extract_colon_int64(line, "rate_rx_current", int64_val)) {
            current.rate_rx_current = int64_val;
        }
        if (extract_colon_int64(line, "rate_tx_current", int64_val)) {
            current.rate_tx_current = int64_val;
        }
        if (extract_colon_int64(line, "rate_rx_max", int64_val)) {
            current.rate_rx_max = int64_val;
        }
        if (extract_colon_int64(line, "rate_tx_max", int64_val)) {
            current.rate_tx_max = int64_val;
        }
        if (extract_colon_int(line, "streams_rx", int_val)) {
            current.streams_rx = int_val;
        }
        if (extract_colon_int(line, "streams_tx", int_val)) {
            current.streams_tx = int_val;
        }
    }

    if (in_client && current.mac.value() != "") {
        clients.push_back(std::move(current));
    }

    return clients;
}

RadioState parse_wland_ctl_role_state(const std::string& output) {
    RadioState state;
    std::string clean = strip_log(output);
    std::istringstream iss(clean);
    std::string line;

    while (std::getline(iss, line)) {
        int int_val = 0;
        int64_t int64_val = 0;

        // Detect band from channel_info kHz value
        if (line.find("channel_info") != std::string::npos) {
            size_t pos = line.find("primary:");
            if (pos != std::string::npos) {
                std::string rest = line.substr(pos + 8);
                size_t start = rest.find_first_not_of(" \t");
                if (start != std::string::npos) {
                    std::string num_str = rest.substr(start);
                    size_t comma = num_str.find(",");
                    if (comma != std::string::npos) num_str = num_str.substr(0, comma);
                    try {
                        long long khz = std::stoll(num_str);
                        if (khz < 3000000) state.band = "2g";
                        else if (khz >= 3000000) state.band = "5g";
                    } catch (...) {}
                }
            }
        }

        // Parse role state line: "Role '301', state: 'ON_AIR'"
        if (line.find("state: 'ON_AIR'") != std::string::npos) {
            state.state = "ON_AIR";
        }

        // Parse dynamic params with "=" format
        if (extract_eq_int(line, "channel", int_val)) {
            state.channel = int_val;
        }
        if (int_val == 0) {
            extract_channel_ex(line, int_val);
            if (int_val > 0) state.channel = int_val;
        }

        if (extract_eq_int(line, "channel_width", int_val)) {
            state.channel_width = int_val;
        }

        // max_tx_rate = 286MBit/s → parse number
        if (extract_rate(line, "max_tx_rate", int64_val)) {
            state.max_tx_rate = int64_val;
        }
        if (extract_rate(line, "max_rx_rate", int64_val)) {
            state.max_rx_rate = int64_val;
        }

        int tx = 0, rx = 0;
        if (extract_mimo(line, tx, rx)) {
            state.mimo_tx = tx;
            state.mimo_rx = rx;
        }

        // "medium channel load = 27%"
        if (extract_eq_int(line, "medium channel load", int_val)) {
            state.medium_load = int_val;
        }
    }

    return state;
}

std::vector<WlanRole> parse_wland_ctl_roles(const std::string& output) {
    std::vector<WlanRole> roles;
    std::string clean = strip_log(output);
    std::istringstream iss(clean);
    std::string line;

    WlanRole current;
    bool in_role = false;

    while (std::getline(iss, line)) {
        // Role header: "Role_301 (enabled)" or "Role_305 (disabled)"
        // Must start with "Role_" (not indented)
        if (line.rfind("Role_", 0) == 0 && line.find("(") != std::string::npos) {
            // Save previous role
            if (in_role && current.role_id > 0) {
                roles.push_back(std::move(current));
            }

            // Parse role header
            size_t start = line.find("Role_");
            if (start != std::string::npos) {
                std::string rest = line.substr(start + 5);
                size_t paren = rest.find("(");
                if (paren != std::string::npos) {
                    std::string id_str = rest.substr(0, paren);
                    try {
                        current = WlanRole();
                        current.role_id = std::stoi(id_str);
                        // Check enabled/disabled
                        std::string status = rest.substr(paren + 1);
                        size_t close = status.find(")");
                        if (close != std::string::npos) {
                            status = status.substr(0, close);
                        }
                        if (status == "enabled") {
                            current.enabled = true;
                        } else {
                            current.enabled = false;
                        }
                        in_role = true;
                    } catch (const std::exception&) {
                        in_role = false;
                    }
                }
            }
            continue;
        }

        if (!in_role) continue;

        // Parse role fields
        std::string val;
        if (extract_colon(line, "radio band:", val)) {
            if (val.find("2.4") != std::string::npos) current.band = "2g";
            else if (val.find("5") != std::string::npos) current.band = "5g";
        }

        if (extract_colon(line, "opmode:", val)) {
            current.name = val;
        }

        if (extract_colon(line, "state:", val)) {
            current.state = val;
        }

        if (extract_colon(line, "bssid:", val)) {
            current.bssid = val;
        }

        if (extract_colon(line, "if_name:", val)) {
            // Remove quotes and trailing comma
            if (!val.empty() && val[0] == '\'') val = val.substr(1);
            if (!val.empty() && val.back() == '\'') val.pop_back();
            if (!val.empty() && val.back() == ',') val.pop_back();
            current.if_name = val;
        }

        if (extract_colon(line, "mac:", val)) {
            current.mac = val;
        }
    }

    // Save last role
    if (in_role && current.role_id > 0) {
        roles.push_back(std::move(current));
    }

    return roles;
}

std::vector<std::pair<std::string, std::string>> parse_arp_table(const std::string& output) {
    std::vector<std::pair<std::string, std::string>> entries;
    std::istringstream iss(output);
    std::string line;

    // Skip header line
    std::getline(iss, line);

    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        std::istringstream field(line);
        std::string ip, hw_type, flags, mac, mask, device;
        if (field >> ip >> hw_type >> flags >> mac >> mask >> device) {
            entries.emplace_back(ip, mac);
        }
    }

    return entries;
}

} // namespace openomada::avm
