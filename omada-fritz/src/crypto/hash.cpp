// ECSP V2 legacy auth: SHA256(SHA256(username + MD5(password)) + random_key)

#include <openssl/evp.h>
#include <openssl/err.h>

#include <array>
#include <cctype>
#include <cstring>
#include <sstream>

namespace openomada::crypto {
namespace {

std::string md5_upper(std::string_view data) {
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) return {};
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digest_len = 0;
    EVP_DigestInit_ex(ctx, EVP_md5(), nullptr);
    EVP_DigestUpdate(ctx, data.data(), data.size());
    EVP_DigestFinal_ex(ctx, digest.data(), &digest_len);
    EVP_MD_CTX_free(ctx);
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(digest_len * 2);
    for (unsigned int i = 0; i < digest_len; ++i) {
        out.push_back(hex[(digest[i] >> 4) & 0x0F]);
        out.push_back(hex[digest[i] & 0x0F]);
    }
    return out;
}

std::string sha256_hex(std::string_view data) {
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) return {};
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int digest_len = 0;
    EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
    EVP_DigestUpdate(ctx, data.data(), data.size());
    EVP_DigestFinal_ex(ctx, digest.data(), &digest_len);
    EVP_MD_CTX_free(ctx);
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(digest_len * 2);
    for (unsigned int i = 0; i < digest_len; ++i) {
        out.push_back(hex[(digest[i] >> 4) & 0x0F]);
        out.push_back(hex[digest[i] & 0x0F]);
    }
    return out;
}

} // namespace

std::string calculate_md5_mode_auth(const std::string& username,
                                    const std::string& password,
                                    const std::string& random_key) {
    // ECSP V2 legacy auth:
    // 1. md5_password = MD5(plain_password) uppercase hex
    // 2. first_hash = SHA256(username + md5_password) uppercase hex
    // 3. device_auth = SHA256(first_hash + random_key) uppercase hex
    std::string md5_password = md5_upper(password);
    std::string first_hash_input = username + md5_password;
    std::string first_hash = sha256_hex(first_hash_input);
    std::string proof_input = first_hash + random_key;
    return sha256_hex(proof_input);
}

} // namespace openomada::crypto
