#pragma once

#include <string>
#include <stdexcept>
#include <algorithm>
#include <cctype>

namespace openomada::domain {

class MacAddress {
public:
    explicit MacAddress(std::string value) : value_(std::move(value)) {
        normalize();
    }

    MacAddress() : value_("00:00:00:00:00:00") {}

    std::string value() const noexcept { return value_; }

    std::string omada() const {
        std::string result;
        result.reserve(value_.size() + 5);
        for (char c : value_) {
            if (c == ':') {
                result += '-';
            } else if (c != ' ') {
                result += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
        }
        return result;
    }

private:
    void normalize() {
        // Normalize to lowercase colon format
        std::string normalized;
        normalized.reserve(value_.size());
        for (char c : value_) {
            if (c == ':' || c == '-' || c == '.') {
                normalized += ':';
            } else if (std::isalnum(static_cast<unsigned char>(c))) {
                normalized += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
        }
        // Remove extra colons
        std::string result;
        char prev = 0;
        for (char c : normalized) {
            if (c == ':' && prev == ':') {
                continue;
            }
            result += c;
            prev = c;
        }
        value_ = result;
    }

    std::string value_;
};

} // namespace openomada::domain
