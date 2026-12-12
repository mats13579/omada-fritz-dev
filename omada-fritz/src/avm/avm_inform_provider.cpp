#include "openomada/avm/avm_inform_provider.hpp"

#include <fstream>
#include <sstream>
#include <iostream>
#include <map>

#include "openomada/protocol/ecsp_message.hpp"

namespace openomada::avm {

AvmInformProvider::AvmInformProvider(AvmPlatform* platform)
    : platform_(platform) {}

// ── Helper: JSON-Felder bauen ──────────────────────────────────

static std::string quoted(std::string_view value) {
    std::string out = "\"";
    out += protocol::json_escape(value);
    out += "\"";
    return out;
}

static void append_uint_field(std::string& out, const char* key, std::uint64_t value) {
    out += ",\"";
    out += key;
    out += "\":";
    out += std::to_string(value);
}

static void append_int_field(std::string& out, const char* key, std::int64_t value) {
    out += ",\"";
    out += key;
    out += "\":";
    out += std::to_string(value);
}

// ── WiFi-Client-JSON direkt bauen (ohne Referenz-Abhängigkeit) ──

static std::string build_client_stats_json_direct(
    const std::vector<ClientInfo>& stations,
    const std::vector<std::pair<std::string, std::string>>& arp_table
) {
    // ARP-Tabelle in map<mac, ip>
    std::map<std::string, std::string> mac_to_ip;
    for (const auto& [ip, mac] : arp_table) {
        mac_to_ip[mac] = ip;
    }

    std::string out = "[";
    bool first = true;

    for (const auto& station : stations) {
        if (!first) out += ",";
        first = false;

        out += "{\"mac\":" + quoted(station.mac.omada());

        // IP aus ARP
        auto it = mac_to_ip.find(station.mac.value());
        if (it != mac_to_ip.end() && !it->second.empty()) {
            out += ",\"ip\":" + quoted(it->second);
        }

        // SSID
        if (!station.ssid.empty()) {
            out += ",\"ssid\":" + quoted(station.ssid);
        }

        // radio_id: 2g → 0, 5g → 1
        if (station.radio == "2g") {
            append_int_field(out, "rid", 0);
        } else if (station.radio == "5g") {
            append_int_field(out, "rid", 1);
        }

        // RSSI
        if (station.rssi >= -100) {
            append_int_field(out, "rssi", static_cast<std::int64_t>(station.rssi));
        }

        // Datenraten (kbps)
        if (station.rate_rx_current > 0) {
            append_uint_field(out, "rxR", static_cast<std::uint64_t>(station.rate_rx_current));
        }
        if (station.rate_tx_current > 0) {
            append_uint_field(out, "txR", static_cast<std::uint64_t>(station.rate_tx_current));
        }

        out += "}";
    }

    out += "]";
    return out;
}

// ── CPU-Statistiken (detailliert) ──────────────────────────────

std::string AvmInformProvider::build_cpu_stats_json() const {
    std::string out = "{";

    // /proc/stat lesen
    std::ifstream proc_stat("/proc/stat");
    if (!proc_stat.is_open()) {
        out += "\"cpu_usage\":0,";
        out += "\"cpu_cores\":0,";
        out += "\"cpu_freq\":\"N/A\"";
        out += ",\"cpu_stat\":{\"user\":0,\"nice\":0,\"system\":0,\"idle\":0,\"iowait\":0,\"irq\":0,\"softirq\":0,\"steal\":0}";
        out += "}";
        return out;
    }

    std::string line;
    std::getline(proc_stat, line);
    std::istringstream iss(line);
    std::string cpu;
    iss >> cpu;
    if (cpu != "cpu") {
        out += "\"cpu_usage\":0,";
        out += "\"cpu_cores\":0,";
        out += "\"cpu_freq\":\"N/A\"";
        out += ",\"cpu_stat\":{\"user\":0,\"nice\":0,\"system\":0,\"idle\":0,\"iowait\":0,\"irq\":0,\"softirq\":0,\"steal\":0}";
        out += "}";
        return out;
    }

    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
    iss >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;

    unsigned long long total = user + nice + system + idle + iowait + irq + softirq + steal;
    idle += iowait;

    // CPU-Usage als Differenz zum vorherigen Aufruf
    static unsigned long long prev_total = 0;
    static unsigned long long prev_idle = 0;
    unsigned int cpu_usage = 0;
    if (prev_total > 0) {
        unsigned long long diff_total = total - prev_total;
        unsigned long long diff_idle = idle - prev_idle;
        if (diff_total > 0) {
            cpu_usage = static_cast<unsigned int>(
                (1.0 - static_cast<double>(diff_idle) / static_cast<double>(diff_total)) * 100.0
            );
        }
    }
    prev_total = total;
    prev_idle = idle;

    append_int_field(out, "cpu_usage", cpu_usage);

    // CPU-Kerne aus /proc/cpuinfo
    std::ifstream cpuinfo("/proc/cpuinfo");
    int cores = 0;
    if (cpuinfo.is_open()) {
        std::string cpu_line;
        while (std::getline(cpuinfo, cpu_line)) {
            if (cpu_line.find("processor") != std::string::npos &&
                cpu_line.find(":") != std::string::npos) {
                cores++;
            }
        }
    }
    append_int_field(out, "cpu_cores", cores);

    // CPU-Frequenz aus /sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_freq_max
    std::ifstream freq("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_freq_max");
    if (freq.is_open()) {
        std::string freq_str;
        freq >> freq_str;
        long long freq_mhz = std::stoll(freq_str) / 1000;
        out += ",\"cpu_freq\":\"" + std::to_string(freq_mhz) + " MHz\"";
    }

    // cpu_stat details
    out += ",\"cpu_stat\":{";
    append_int_field(out, "user", user);
    append_int_field(out, "nice", nice);
    append_int_field(out, "system", system);
    append_int_field(out, "idle", idle);
    append_int_field(out, "iowait", iowait);
    append_int_field(out, "irq", irq);
    append_int_field(out, "softirq", softirq);
    append_int_field(out, "steal", steal);
    out += "}";

    out += "}";
    return out;
}

// ── WiFi-Client-Daten ──────────────────────────────────────────

std::string AvmInformProvider::build_client_stats_json() const {
    if (!platform_) return "";

    // Clients von wland_ctl
    auto clients = platform_->get_connected_clients();
    if (clients.empty()) return "";

    // ARP-Tabelle für IP-Zuordnung
    auto arp_entries = platform_->get_arp_table();

    return build_client_stats_json_direct(clients, arp_entries);
}

// ── Radio-Statistiken ──────────────────────────────────────────

std::string AvmInformProvider::build_radio_stats_json() const {
    if (!platform_) return "";

    std::string out = "[";
    bool first = true;

    // 2.4 GHz
    auto radio_2g = platform_->get_radio_state_2g();
    if (!radio_2g.band.empty()) {
        if (!first) out += ",";
        first = false;
        out += "{";
        append_int_field(out, "rid", 0);
        out += ",\"band\":\"" + radio_2g.band + "\"";
        out += ",\"channel\":" + std::to_string(radio_2g.channel);
        out += ",\"channelWidth\":" + std::to_string(radio_2g.channel_width);
        out += ",\"maxTxRate\":" + std::to_string(radio_2g.max_tx_rate);
        out += ",\"maxRxRate\":" + std::to_string(radio_2g.max_rx_rate);
        out += ",\"mimoStreams\":\"" + std::to_string(radio_2g.mimo_tx) + "x" + std::to_string(radio_2g.mimo_rx) + "\"";
        out += ",\"mediumChannelLoad\":" + std::to_string(radio_2g.medium_load);
        out += "}";
    }

    // 5 GHz
    auto radio_5g = platform_->get_radio_state_5g();
    if (!radio_5g.band.empty()) {
        if (!first) out += ",";
        first = false;
        out += "{";
        append_int_field(out, "rid", 1);
        out += ",\"band\":\"" + radio_5g.band + "\"";
        out += ",\"channel\":" + std::to_string(radio_5g.channel);
        out += ",\"channelWidth\":" + std::to_string(radio_5g.channel_width);
        out += ",\"maxTxRate\":" + std::to_string(radio_5g.max_tx_rate);
        out += ",\"maxRxRate\":" + std::to_string(radio_5g.max_rx_rate);
        out += ",\"mimoStreams\":\"" + std::to_string(radio_5g.mimo_tx) + "x" + std::to_string(radio_5g.mimo_rx) + "\"";
        out += ",\"mediumChannelLoad\":" + std::to_string(radio_5g.medium_load);
        out += "}";
    }

    out += "]";
    return out;
}

// ── InformSnapshot bauen ───────────────────────────────────────

application::InformSnapshot AvmInformProvider::build(
    bool need_reply,
    std::uint64_t uptime_seconds
) {
    application::InformSnapshot snapshot;
    snapshot.need_reply = need_reply;
    snapshot.uptime_seconds = uptime_seconds;

    // CPU (detailliert)
    snapshot.extra_body_members.push_back(
        {"cpuStats", build_cpu_stats_json()}
    );

    // WiFi-Client-Daten
    auto client_json = build_client_stats_json();
    if (!client_json.empty()) {
        snapshot.extra_body_members.push_back(
            {"clientStats", client_json}
        );
    }

    // Radio-Statistiken
    auto radio_json = build_radio_stats_json();
    if (!radio_json.empty()) {
        snapshot.extra_body_members.push_back(
            {"radioStats", radio_json}
        );
    }

    return snapshot;
}

} // namespace openomada::avm
