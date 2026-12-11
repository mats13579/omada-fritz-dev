#include "openomada/protocol/json.hpp"

#include <cstring>

namespace openomada::protocol {

JsonDocument JsonDocument::parse(std::string_view text) noexcept {
    try {
        return JsonDocument(nlohmann::json::parse(text.data(), text.data() + text.size()));
    } catch (...) {
        return JsonDocument();
    }
}

std::string JsonDocument::dump() const {
    if (!valid()) return "{}";
    return object_.dump();
}

const nlohmann::json& object_member(const nlohmann::json& object, const char* key) noexcept {
    static const nlohmann::json null_json;
    if (!object.is_object()) return null_json;
    auto it = object.find(key);
    return (it != object.end()) ? it.value() : null_json;
}

std::optional<std::string> json_string(const nlohmann::json& object) noexcept {
    try {
        if (object.is_string()) {
            return object.get<std::string>();
        }
    } catch (...) {
    }
    return std::nullopt;
}

std::optional<std::int64_t> json_int(const nlohmann::json& object) noexcept {
    try {
        if (object.is_number_integer()) {
            return object.get<std::int64_t>();
        }
    } catch (...) {
    }
    return std::nullopt;
}

std::optional<std::uint32_t> ecsp_header_type(const nlohmann::json& message) noexcept {
    if (!message.is_object()) return std::nullopt;
    auto* header = &object_member(message, "header");
    if (!header->is_object()) return std::nullopt;
    auto* type_obj = &object_member(*header, "type");
    if (!type_obj->is_number_unsigned() && !type_obj->is_number_integer()) return std::nullopt;
    auto val = json_int(*type_obj);
    if (val.has_value()) return static_cast<std::uint32_t>(*val);
    return std::nullopt;
}

std::int32_t ecsp_header_error(const nlohmann::json& message) noexcept {
    if (!message.is_object()) return 0;
    auto* header = &object_member(message, "header");
    if (!header->is_object()) return 0;
    auto* err_obj = &object_member(*header, "error");
    if (!err_obj->is_number_integer()) return 0;
    auto val = json_int(*err_obj);
    return val.has_value() ? static_cast<std::int32_t>(*val) : 0;
}

std::optional<std::uint32_t> ecsp_header_seq(const nlohmann::json& message) noexcept {
    if (!message.is_object()) return std::nullopt;
    auto* header = &object_member(message, "header");
    if (!header->is_object()) return std::nullopt;
    auto* seq_obj = &object_member(*header, "seq");
    if (!seq_obj->is_number_unsigned() && !seq_obj->is_number_integer()) return std::nullopt;
    auto val = json_int(*seq_obj);
    if (val.has_value()) return static_cast<std::uint32_t>(*val);
    return std::nullopt;
}

const nlohmann::json& ecsp_body(const nlohmann::json& message) noexcept {
    static const nlohmann::json null_json;
    if (!message.is_object()) return null_json;
    return object_member(message, "body");
}

} // namespace openomada::protocol
