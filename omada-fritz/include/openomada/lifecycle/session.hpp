#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace openomada::lifecycle {

enum class LifecycleState {
    Discovering,
    Adopting,
    Verifying,
    Negotiating,
    Managed,
    Rebuilding,
    Disconnected,
};

const char* to_string(LifecycleState state) noexcept;
bool can_transition(LifecycleState from, LifecycleState to) noexcept;

struct ControllerSession {
    LifecycleState state{LifecycleState::Disconnected};
    std::optional<std::uint32_t> config_version{};
    std::optional<std::uint32_t> sequence_id{};

    bool transition(LifecycleState target) noexcept;
};

} // namespace openomada::lifecycle
