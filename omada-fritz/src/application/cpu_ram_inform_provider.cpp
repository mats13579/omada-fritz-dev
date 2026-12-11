#include "openomada/application/cpu_ram_inform_provider.hpp"

#include <fstream>
#include <sstream>

namespace openomada::application {

InformSnapshot CpuRamInformProvider::build(bool need_reply, std::uint64_t uptime_seconds) {
    InformSnapshot snapshot;
    snapshot.need_reply = need_reply;
    snapshot.uptime_seconds = uptime_seconds;
    snapshot.extra_body_members = {
        {"cpu_usage", {static_cast<int>(cpu_usage_percent())}},
        {"memory_usage", {static_cast<int>(memory_usage_percent())}}
    };
    return snapshot;
}

std::uint64_t CpuRamInformProvider::cpu_usage_percent() const {
    std::ifstream proc_stat("/proc/stat");
    if (!proc_stat.is_open()) return 0;
    std::string line;
    std::getline(proc_stat, line);
    std::istringstream iss(line);
    std::string cpu;
    iss >> cpu;
    if (cpu != "cpu") return 0;
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
    iss >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;
    unsigned long long total = user + nice + system + idle + iowait + irq + softirq + steal;
    idle += iowait;
    static unsigned long long prev_total = 0;
    static unsigned long long prev_idle = 0;
    if (prev_total == 0) {
        prev_total = total;
        prev_idle = idle;
        return 0;
    }
    unsigned long long diff_total = total - prev_total;
    unsigned long long diff_idle = idle - prev_idle;
    prev_total = total;
    prev_idle = idle;
    if (diff_total == 0) return 0;
    return static_cast<unsigned long long>((1.0 - static_cast<double>(diff_idle) / static_cast<double>(diff_total)) * 100.0);
}

std::uint64_t CpuRamInformProvider::memory_usage_percent() const {
    std::ifstream proc_meminfo("/proc/meminfo");
    if (!proc_meminfo.is_open()) return 0;
    unsigned long long mem_total = 0;
    unsigned long long mem_free = 0;
    unsigned long long buffers = 0;
    unsigned long long cached = 0;
    std::string key;
    std::string value;
    while (proc_meminfo >> key >> value) {
        if (key == "MemTotal:") {
            mem_total = std::stoul(value);
        } else if (key == "MemFree:") {
            mem_free = std::stoul(value);
        } else if (key == "Buffers:") {
            buffers = std::stoul(value);
        } else if (key == "Cached:") {
            cached = std::stoul(value);
        } else if (key == "Active:") {
            // Not used for now
        } else if (key == "Inactive:") {
            // Not used for now
        }
        if (mem_total > 0 && mem_free > 0) {
            break;
        }
    }
    if (mem_total == 0) return 0;
    unsigned long long used = mem_total - mem_free - buffers - cached;
    return static_cast<unsigned long long>((1.0 - static_cast<double>(mem_free) / static_cast<double>(mem_total)) * 100.0);
}

} // namespace openomada::application
