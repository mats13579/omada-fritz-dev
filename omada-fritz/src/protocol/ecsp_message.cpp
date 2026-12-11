#include "openomada/protocol/ecsp_message.hpp"

#include <sstream>

namespace openomada::protocol {

std::string json_escape(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (char c : value) {
        switch (c) {
            case '\\': result += "\\\\"; break;
            case '"': result += "\\\""; break;
            case '/': result += "\\/"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: result += c; break;
        }
    }
    return result;
}

std::string build_message_json(
    const EcspHeader& header,
    std::string_view body_json,
    bool include_body
) {
    std::ostringstream oss;
    oss << "{\"header\":{";

    if (header.seq.has_value()) {
        oss << "\"seq\":" << *header.seq << ",\"";
    }

    oss << "version\":\"" << header.version << "\",\"verCap\":"
        << header.ver_cap << ",\"device\":\"" << header.device
        << "\",\"mac\":\"" << header.mac.value() << "\",\"type\":"
        << to_underlying(header.type) << ",\"error\":" << header.error;

    if (!header.dest.empty()) {
        oss << ",\"dest\":\"" << header.dest << "\"";
    }

    if (header.timestamp.has_value()) {
        oss << ",\"timestamp\":" << *header.timestamp;
    }

    oss << "}";

    if (include_body) {
        oss << ",\"body\":" << body_json;
    }

    oss << "}";

    return oss.str();
}

} // namespace openomada::protocol
