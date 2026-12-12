// TLS-over-TCP FrameTransport for the ECSP management port.

#include "openomada/transport/tls_client.hpp"

#include <openssl/err.h>
#include <openssl/ssl.h>

#include <iostream>

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "openomada/protocol/frame_codec.hpp"

namespace openomada::transport {

namespace {

TransportStatus errno_failure(const char* prefix) {
    std::string error(prefix);
    error += ": ";
    error += std::strerror(errno);
    return TransportStatus::failure(error);
}

void drop_ssl_errors() {
    while (ERR_get_error() != 0) {
        // discard
    }
}

/// Read exactly `size` bytes from the SSL connection.
/// Handles SSL_ERROR_WANT_READ/WRITE by retrying (non-blocking mode).
static ssize_t ssl_read_exact(SSL* ssl_obj, void* out, std::size_t size) {
    char* buf = static_cast<char*>(out);
    std::size_t remaining = size;
    while (remaining > 0) {
        int rc = SSL_read(ssl_obj, buf, static_cast<int>(remaining));
        if (rc > 0) {
            buf += rc;
            remaining -= static_cast<std::size_t>(rc);
            continue;
        }
        int ssl_error = SSL_get_error(ssl_obj, rc);
        if (ssl_error == SSL_ERROR_WANT_READ || ssl_error == SSL_ERROR_WANT_WRITE) {
            // Retry — non-blocking SSL
            continue;
        }
        if (ssl_error == SSL_ERROR_ZERO_RETURN) {
            return -1; // peer closed
        }
        return -1;
    }
    return size;
}

/// Write all `size` bytes from `buf` via SSL.
/// Handles SSL_ERROR_WANT_READ/WRITE by retrying.
static bool ssl_write_all(SSL* ssl_obj, const void* buf, std::size_t size) {
    const char* data = static_cast<const char*>(buf);
    std::size_t remaining = size;
    while (remaining > 0) {
        int rc = SSL_write(ssl_obj, data, static_cast<int>(remaining));
        if (rc > 0) {
            data += rc;
            remaining -= static_cast<std::size_t>(rc);
            continue;
        }
        int ssl_error = SSL_get_error(ssl_obj, rc);
        if (ssl_error == SSL_ERROR_WANT_READ || ssl_error == SSL_ERROR_WANT_WRITE) {
            // Retry — non-blocking SSL
            continue;
        }
        return false;
    }
    return true;
}

} // namespace

TlsFrameTransport::TlsFrameTransport() : raw_fd_(-1), ssl_(nullptr), ctx_(nullptr) {}

TlsFrameTransport::~TlsFrameTransport() {
    close();
}

TransportStatus TlsFrameTransport::connect(const std::string& host,
                                           std::uint16_t port,
                                           std::uint32_t timeout_seconds,
                                           bool tls_verify,
                                           const std::string& tls_ca_file) {
    close();

    // Create TCP socket
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return errno_failure("socket");
    }

    // Set timeout
    struct timeval tv;
    tv.tv_sec = timeout_seconds;
    tv.tv_usec = 0;
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
        ::close(fd);
        return errno_failure("setsockopt(SO_RCVTIMEO)");
    }
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0) {
        ::close(fd);
        return errno_failure("setsockopt(SO_SNDTIMEO)");
    }

    // Resolve host
    addrinfo hints{}, *addresses = nullptr;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC;
    std::string port_str = std::to_string(port);
    if (getaddrinfo(host.c_str(), port_str.c_str(), &hints, &addresses) != 0) {
        ::close(fd);
        return TransportStatus::failure("getaddrinfo failed");
    }

    // Connect
    if (::connect(fd, addresses->ai_addr, addresses->ai_addrlen) < 0) {
        freeaddrinfo(addresses);
        ::close(fd);
        return TransportStatus::failure("connect failed");
    }
    freeaddrinfo(addresses);

    raw_fd_ = fd;

    // Create SSL context
    const SSL_METHOD* method = TLS_client_method();
    SSL_CTX* ctx = SSL_CTX_new(method);
    if (!ctx) {
        drop_ssl_errors();
        ::close(fd);
        return TransportStatus::failure("SSL_CTX_new failed");
    }

    SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
    SSL_CTX_set_max_proto_version(ctx, TLS1_2_VERSION);

    if (!tls_verify) {
        SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, nullptr);
    } else {
        SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
        if (!tls_ca_file.empty()) {
            if (SSL_CTX_load_verify_locations(ctx, tls_ca_file.c_str(), nullptr) != 1) {
                drop_ssl_errors();
                ::close(fd);
                return TransportStatus::failure("SSL_CTX_load_verify_locations failed");
            }
        } else {
            if (SSL_CTX_set_default_verify_paths(ctx) != 1) {
                drop_ssl_errors();
                ::close(fd);
                return TransportStatus::failure("SSL_CTX_set_default_verify_paths failed");
            }
        }
    }

    ctx_ = ctx;

    // Create SSL object
    SSL* ssl = SSL_new(ctx);
    if (!ssl) {
        drop_ssl_errors();
        ::close(fd);
        return TransportStatus::failure("SSL_new failed");
    }

    ssl_ = ssl;
    SSL_set_fd(ssl, fd);

    // Set SNI hostname — required by Omada Controller for site identification
    if (!host.empty()) {
        SSL_set_tlsext_host_name(ssl, host.c_str());
    }

    SSL_set_connect_state(ssl);

    // Perform TLS handshake
    int rc = SSL_connect(ssl);
    if (rc != 1) {
        int err = SSL_get_error(ssl, rc);
        std::string err_msg = "SSL_connect failed (error=";
        err_msg += std::to_string(err);
        err_msg += ")";
        drop_ssl_errors();
        close();
        return TransportStatus::failure(err_msg);
    }

    return TransportStatus::success();
}

TransportStatus TlsFrameTransport::send_payload(std::string_view payload) {
    if (ssl_ == nullptr || raw_fd_ < 0) {
        return TransportStatus::failure("TLS connection not open");
    }

    // Encode as ECSP frame (4-byte big-endian length prefix + JSON)
    const std::vector<std::uint8_t> frame = protocol::encode_frame(payload);

    // Send frame via SSL
    if (!ssl_write_all(ssl_, frame.data(), frame.size())) {
        drop_ssl_errors();
        return TransportStatus::failure("SSL_write failed");
    }

    return TransportStatus::success();
}

ReceiveResult TlsFrameTransport::receive_payload() {
    ReceiveResult result;
    if (ssl_ == nullptr || raw_fd_ < 0) {
        result.error = "TLS connection not open";
        return result;
    }

    // Read 4-byte length prefix
    std::array<unsigned char, 4> length_bytes{};
    ssize_t rc = ssl_read_exact(ssl_, length_bytes.data(), 4);
    if (rc < 0) {
        result.error = "SSL_read length prefix failed";
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            result.timeout = true;
        }
        return result;
    }

    // Decode length
    const std::uint32_t declared_length =
        (static_cast<std::uint32_t>(length_bytes[0]) << 24) |
        (static_cast<std::uint32_t>(length_bytes[1]) << 16) |
        (static_cast<std::uint32_t>(length_bytes[2]) << 8) |
        static_cast<std::uint32_t>(length_bytes[3]);

    if (declared_length == 0 || declared_length > protocol::kMaxTcpPayload) {
        result.error = "invalid frame length: " + std::to_string(declared_length);
        return result;
    }

    // Read payload
    std::vector<std::uint8_t> payload_data(declared_length);
    rc = ssl_read_exact(ssl_, payload_data.data(), declared_length);
    if (rc < 0) {
        result.error = "SSL_read payload failed";
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            result.timeout = true;
        }
        return result;
    }

    // Reconstruct full frame: 4-byte length prefix + payload
    std::vector<std::uint8_t> frame(protocol::kLengthSize + declared_length);
    frame[0] = static_cast<std::uint8_t>((declared_length >> 24) & 0xFFU);
    frame[1] = static_cast<std::uint8_t>((declared_length >> 16) & 0xFFU);
    frame[2] = static_cast<std::uint8_t>((declared_length >> 8) & 0xFFU);
    frame[3] = static_cast<std::uint8_t>(declared_length & 0xFFU);
    std::copy(payload_data.begin(), payload_data.end(), frame.begin() + protocol::kLengthSize);

    // Decode frame
    auto decoded = protocol::decode_frame(frame.data(), frame.size());
    if (!decoded.ok()) {
        std::cerr << "DEBUG: TLS frame decode failed"
                  << " declared_length=" << declared_length
                  << " frame_size=" << frame.size()
                  << " first_byte=0x" << std::hex << (int)frame[0] << std::dec
                  << " error=" << (int)decoded.error << std::endl;
        result.error = "frame decode failed";
        return result;
    }

    result.ok = true;
    result.payload = std::move(decoded.payload);
    return result;
}

void TlsFrameTransport::close() noexcept {
    if (ssl_) {
        SSL_shutdown(ssl_);
        SSL_free(ssl_);
        ssl_ = nullptr;
    }
    if (ctx_) {
        SSL_CTX_free(ctx_);
        ctx_ = nullptr;
    }
    if (raw_fd_ >= 0) {
        ::close(raw_fd_);
        raw_fd_ = -1;
    }
}

} // namespace openomada::transport
