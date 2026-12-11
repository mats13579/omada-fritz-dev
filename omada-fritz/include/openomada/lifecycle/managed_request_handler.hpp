#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "openomada/application/settings.hpp"
#include "openomada/lifecycle/session.hpp"
#include "openomada/persistence/session_state_repository.hpp"
#include "openomada/transport/frame_transport.hpp"

namespace openomada::lifecycle {

enum class ManagedRequestAction {
    Ignored,
    SetResponse,
    GetResponse,
    NotifyReply,
    NotifyNoReply,
    ForgetResponse,
    PortalAuthResponse,
};

const char* to_string(ManagedRequestAction action) noexcept;

struct ManagedRequestResult {
    bool ok{false};
    ManagedRequestAction action{ManagedRequestAction::Ignored};
    bool response_sent{false};
    bool should_clear_state{false};
    bool should_end_session{false};
    std::optional<std::int64_t> config_version{};
    std::optional<std::int64_t> sequence_id{};
    std::string error{};
};

ManagedRequestResult handle_managed_request(
    transport::FrameTransport& transport,
    const application::AgentSettings& settings,
    ManagedState* state,
    std::string_view payload,
    std::uint64_t timestamp_ms = 0
);

} // namespace openomada::lifecycle
