#pragma once

#include <string>
#include <vector>

#include "openomada/application/inform.hpp"
#include "openomada/avm/platform.hpp"

namespace openomada::avm {

/**
 * AVM-spezifischer InformProvider.
 * Liest CPU-Statistiken, WiFi-Clients und Radio-Status via wland_ctl
 * und baut die extra_body_members für INFORM_REQUEST.
 */
class AvmInformProvider : public application::InformProvider {
public:
    explicit AvmInformProvider(AvmPlatform* platform);

    application::InformSnapshot build(
        bool need_reply,
        std::uint64_t uptime_seconds
    ) override;

private:
    // CPU-Statistiken detailliert (pro core, user/nice/system/iowait/irq/softirq/idle)
    std::string build_cpu_stats_json() const;

    // WiFi-Client-Daten aus wland_ctl + ARP
    std::string build_client_stats_json() const;

    // Radio-Statistiken aus wland_ctl
    std::string build_radio_stats_json() const;

    AvmPlatform* platform_;
};

} // namespace openomada::avm
