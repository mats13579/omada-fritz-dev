#pragma once

#include "openomada/application/inform.hpp"

namespace openomada::application {

class CpuRamInformProvider : public InformProvider {
public:
    InformSnapshot build(bool need_reply, std::uint64_t uptime_seconds) override;

private:
    std::uint64_t cpu_usage_percent() const;
    std::uint64_t memory_usage_percent() const;
};

} // namespace openomada::application
