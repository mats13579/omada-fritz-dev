#pragma once

#include <cstdint>
#include <string>

#include <openssl/ssl.h>

#include "openomada/transport/frame_transport.hpp"
#include "openomada/transport/socket.hpp"

namespace openomada::transport {

/// TLS-over-TCP FrameTransport for the ECSP management port.
class TlsFrameTransport : public FrameTransport {
public:
    TlsFrameTransport();
    ~TlsFrameTransport() override;

    TlsFrameTransport(const TlsFrameTransport&) = delete;
    TlsFrameTransport& operator=(const TlsFrameTransport&) = delete;

    /// Connect to host:port and wrap with TLS.
    TransportStatus connect(const std::string& host,
                            std::uint16_t port,
                            std::uint32_t timeout_seconds,
                            bool tls_verify = false,
                            const std::string& tls_ca_file = {});

    // FrameTransport implementation
    TransportStatus send_payload(std::string_view payload) override;
    ReceiveResult receive_payload() override;

    void close() noexcept;

private:
    int raw_fd_{-1};
    SSL* ssl_{nullptr};
    SSL_CTX* ctx_{nullptr};
};

} // namespace openomada::transport