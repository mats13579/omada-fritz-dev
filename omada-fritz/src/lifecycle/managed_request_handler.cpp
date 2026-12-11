#include "openomada/lifecycle/managed_request_handler.hpp"

#include "openomada/protocol/ecsp_message.hpp"
#include "openomada/protocol/json.hpp"
#include "openomada/protocol/message_type.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace openomada::lifecycle {
namespace {

using namespace openomada::protocol;

std::optional<MessageType> message_type_from_value(std::uint32_t value) {
    switch (value) {
    case to_underlying(MessageType::SetRequest):
        return MessageType::SetRequest;
    case to_underlying(MessageType::GetRequest):
        return MessageType::GetRequest;
    case to_underlying(MessageType::NotifyRequest):
        return MessageType::NotifyRequest;
    case to_underlying(MessageType::ForgetRequest):
        return MessageType::ForgetRequest;
    case to_underlying(MessageType::ForgetRequestNoReset):
        return MessageType::ForgetRequestNoReset;
    default:
        return std::nullopt;
    }
}

const char* to_string(ManagedRequestAction action) noexcept {
    switch (action) {
    case ManagedRequestAction::Ignored:
        return "ignored";
    case ManagedRequestAction::SetResponse:
        return "set-response";
    case ManagedRequestAction::GetResponse:
        return "get-response";
    case ManagedRequestAction::NotifyReply:
        return "notify-reply";
    case ManagedRequestAction::NotifyNoReply:
        return "notify-no-reply";
    case ManagedRequestAction::ForgetResponse:
        return "forget-response";
    case ManagedRequestAction::PortalAuthResponse:
        return "portal-auth-response";
    }
    return "unknown";
}

} // namespace

ManagedRequestResult handle_managed_request(
    transport::FrameTransport& transport,
    const application::AgentSettings& settings,
    ManagedState* state,
    std::string_view payload,
    std::uint64_t timestamp_ms
) {
    if (state == nullptr) {
        ManagedRequestResult result;
        result.ok = false;
        result.error = "managed state is required";
        return result;
    }

    auto document = JsonDocument::parse(payload);
    if (!document.valid()) {
        ManagedRequestResult result;
        result.ok = false;
        result.error = "managed request must be a JSON object";
        return result;
    }

    auto type_value = ecsp_header_type(document.get());
    if (!type_value.has_value()) {
        ManagedRequestResult result;
        result.ok = false;
        result.error = "managed request is missing header.type";
        return result;
    }

    auto request_type = message_type_from_value(*type_value);
    if (!request_type.has_value()) {
        ManagedRequestResult result;
        result.ok = true;
        result.action = ManagedRequestAction::Ignored;
        return result;
    }

    ManagedRequestResult result;
    result.ok = true;

    if (*request_type == MessageType::SetRequest) {
        // Extract seq from payload
        auto seq = ecsp_header_seq(document.get());
        if (!seq.has_value()) {
            result.ok = false;
            result.error = "SET_REQUEST missing seq";
            return result;
        }

        // Build SET_RESPONSE body
        // The body should include config_version and sequence_id from the request
        auto req_seq = *seq;
        auto req_config_version = document.get()["body"].value("configVersion", 0);
        auto req_sequence_id = document.get()["body"].value("sequenceId", 0);

        // Build response body
        nlohmann::json body;
        body["configVersion"] = req_config_version;
        body["sequenceId"] = req_sequence_id;
        body["lanSetting"] = document.get()["body"]["lanSetting"];

        // Build SET_RESPONSE message
        auto body_json = body.dump();
        auto response = build_message_json(
            EcspHeader{
                req_seq,
                settings.ecsp_version,
                settings.ecsp_ver_cap,
                "ap",
                settings.mac,
                MessageType::SetResponse,
                0,
                state->controller_id,
                std::nullopt,
            },
            body_json
        );

        auto send_status = transport.send_payload(response);
        if (!send_status.ok) {
            result.ok = false;
            result.error = send_status.error;
            return result;
        }

        result.action = ManagedRequestAction::SetResponse;
        result.response_sent = true;
        result.config_version = req_config_version;
        result.sequence_id = req_sequence_id;

        // Update state
        state->config_version = static_cast<std::uint32_t>(req_config_version);
        state->sequence_id = static_cast<std::uint32_t>(req_sequence_id);

        return result;
    }

    if (*request_type == MessageType::GetRequest) {
        // Extract seq from payload
        auto seq = ecsp_header_seq(document.get());
        if (!seq.has_value()) {
            result.ok = false;
            result.error = "GET_REQUEST missing seq";
            return result;
        }

        // Build GET_RESPONSE body
        nlohmann::json body;
        body["sequenceId"] = state->sequence_id.value_or(0);

        // Build GET_RESPONSE message
        auto body_json = body.dump();
        auto response = build_message_json(
            EcspHeader{
                *seq,
                settings.ecsp_version,
                settings.ecsp_ver_cap,
                "ap",
                settings.mac,
                MessageType::GetResponse,
                0,
                state->controller_id,
                std::nullopt,
            },
            body_json
        );

        auto send_status = transport.send_payload(response);
        if (!send_status.ok) {
            result.ok = false;
            result.error = send_status.error;
            return result;
        }

        result.action = ManagedRequestAction::GetResponse;
        result.response_sent = true;

        return result;
    }

    if (*request_type == MessageType::ForgetRequest ||
        *request_type == MessageType::ForgetRequestNoReset) {
        // Extract seq from payload
        auto seq = ecsp_header_seq(document.get());
        if (!seq.has_value()) {
            result.ok = false;
            result.error = "FORGET_REQUEST missing seq";
            return result;
        }

        // Build FORGET_RESPONSE message
        auto response = build_message_json(
            EcspHeader{
                *seq,
                settings.ecsp_version,
                settings.ecsp_ver_cap,
                "ap",
                settings.mac,
                MessageType::ForgetResponse,
                0,
                state->controller_id,
                std::nullopt,
            }
        );

        auto send_status = transport.send_payload(response);
        if (!send_status.ok) {
            result.ok = false;
            result.error = send_status.error;
            return result;
        }

        result.action = ManagedRequestAction::ForgetResponse;
        result.response_sent = true;
        result.should_clear_state = true;
        result.should_end_session = true;

        return result;
    }

    result.action = ManagedRequestAction::Ignored;
    return result;
}

} // namespace openomada::lifecycle
