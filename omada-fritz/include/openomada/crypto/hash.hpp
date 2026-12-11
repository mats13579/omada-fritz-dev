#pragma once

#include <string>

namespace openomada::crypto {

// MD5(username + password + randomKey) — ECSP V2 legacy auth.
std::string calculate_md5_mode_auth(const std::string& username,
                                    const std::string& password,
                                    const std::string& random_key);

} // namespace openomada::crypto
