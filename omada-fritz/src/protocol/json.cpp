#include "openomada/protocol/json.hpp"

#include <cstring>

namespace openomada::protocol {

JsonDocument::~JsonDocument() {
    if (object_) json_object_put(object_);
}

JsonDocument::JsonDocument(JsonDocument&& other) noexcept
    : object_(other.object_) {
    other.object_ = nullptr;
}

JsonDocument& JsonDocument::operator=(JsonDocument&& other) noexcept {
    if (this != &other) {
        if (object_) json_object_put(object_);
        object_ = other.object_;
        other.object_ = nullptr;
    }
    return *this;
}

JsonDocument JsonDocument::parse(std::string_view text) noexcept {
    json_tokener* tok = json_tokener_new();
    json_object* obj = json_tokener_parse_ex(tok, text.data(), static_cast<int>(text.size()));
    json_tokener_free(tok);
    if (!obj) return JsonDocument();
    return JsonDocument(obj);
}

std::string JsonDocument::dump() const {
    if (!valid()) return "{}";
    std::string s = json_object_to_json_string(object_);
    return s;
}

json_object* object_member(json_object* object, const char* key) noexcept {
    if (!object) return nullptr;
    json_object* result = nullptr;
    json_object_object_get_ex(object, key, &result);
    return result;
}

std::optional<std::string> json_string(json_object* object) noexcept {
    if (!object || json_object_get_type(object) != json_type_string) {
        return std::nullopt;
    }
    return std::string(json_object_get_string(object));
}

std::optional<std::int64_t> json_int(json_object* object) noexcept {
    if (!object) return std::nullopt;
    enum json_type type = json_object_get_type(object);
    if (type == json_type_int) {
        return static_cast<std::int64_t>(json_object_get_int64(object));
    }
    return std::nullopt;
}

std::optional<std::uint32_t> ecsp_header_type(json_object* message) noexcept {
    if (!message) return std::nullopt;
    auto* header = object_member(message, "header");
    if (!header) return std::nullopt;
    auto* type_obj = object_member(header, "type");
    if (!type_obj) return std::nullopt;
    auto val = json_int(type_obj);
    if (val.has_value()) return static_cast<std::uint32_t>(*val);
    return std::nullopt;
}

std::int32_t ecsp_header_error(json_object* message) noexcept {
    if (!message) return 0;
    auto* header = object_member(message, "header");
    if (!header) return 0;
    auto* err_obj = object_member(header, "error");
    if (!err_obj) return 0;
    return static_cast<std::int32_t>(json_int(err_obj).value_or(0));
}

std::optional<std::uint32_t> ecsp_header_seq(json_object* message) noexcept {
    if (!message) return std::nullopt;
    auto* header = object_member(message, "header");
    if (!header) return std::nullopt;
    auto* seq_obj = object_member(header, "seq");
    if (!seq_obj) return std::nullopt;
    auto val = json_int(seq_obj);
    if (val.has_value()) return static_cast<std::uint32_t>(*val);
    return std::nullopt;
}

json_object* ecsp_body(json_object* message) noexcept {
    if (!message) return nullptr;
    return object_member(message, "body");
}

} // namespace openomada::protocol