// UUID v4 random generator using OpenSSL RAND_bytes.

#include "openomada/crypto/random.hpp"

#include <openssl/rand.h>

#include <cstdio>

namespace openomada::crypto {

namespace {

// UUID v4 layout: xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx
// where y is 8, 9, A, or B (10xx in binary).
static void uuid_v4_bytes(unsigned char* out) {
    RAND_bytes(out, 16);
    // Force version 4
    out[6] = (out[6] & 0x0f) | 0x40;
    // Force variant 1
    out[8] = (out[8] & 0x3f) | 0x80;
}

} // namespace

std::string random_uuid_v4() {
    unsigned char bytes[16];
    uuid_v4_bytes(bytes);

    char buf[37];
    std::snprintf(buf, sizeof(buf),
        "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        bytes[0], bytes[1], bytes[2], bytes[3],
        bytes[4], bytes[5],
        bytes[6], bytes[7],
        bytes[8], bytes[9],
        bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]);
    return std::string(buf);
}

} // namespace openomada::crypto
