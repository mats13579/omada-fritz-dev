#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "openomada/protocol/nlohmann_json.hpp"

namespace openomada::protocol {

class JsonDocument {
public:
    JsonDocument() noexcept = default;
    explicit JsonDocument(nlohmann::json object) noexcept : object_(std::move(object)) {}
    ~JsonDocument() = default;

    JsonDocument(const JsonDocument&) = default;
    JsonDocument& operator=(const JsonDocument&) = default;

    JsonDocument(JsonDocument&& other) noexcept = default;
    JsonDocument& operator=(JsonDocument&& other) noexcept = default;

    static JsonDocument parse(std::string_view text) noexcept;

    bool valid() const noexcept { return !object_.is_null(); }
    const nlohmann::json& get() const noexcept { return object_; }
    std::string dump() const;

private:
    nlohmann::json object_{};
};

const nlohmann::json& object_member(const nlohmann::json& object, const char* key) noexcept;
std::optional<std::string> json_string(const nlohmann::json& object) noexcept;
std::optional<std::int64_t> json_int(const nlohmann::json& object) noexcept;

std::optional<std::uint32_t> ecsp_header_type(const nlohmann::json& message) noexcept;
std::int32_t ecsp_header_error(const nlohmann::json& message) noexcept;
std::optional<std::uint32_t> ecsp_header_seq(const nlohmann::json& message) noexcept;
const nlohmann::json& ecsp_body(const nlohmann::json& message) noexcept;

} // namespace openomada::protocol
