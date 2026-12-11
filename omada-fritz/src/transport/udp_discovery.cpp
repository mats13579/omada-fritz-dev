#include "openomada/transport/udp_discovery.hpp"

#include <array>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>

#include "openomada/protocol/frame_codec.hpp"

namespace openomada::transport {
namespace {

// Lokale IP-Adresse aus /proc/net/fib_trie ermitteln.
// Sucht nach "host LOCAL"-Einträgen im Subnet des Broadcast-Targets.
// Funktioniert auf embedded Linux (BusyBox), kein ip/ifconfig nötig.
std::string detect_local_ip_from_proc_fib_trie(std::string* error = nullptr) {
    std::string path = "/proc/net/fib_trie";
    std::ifstream file(path);
    if (!file.is_open()) {
        if (error) *error = "Cannot open " + path;
        return {};
    }

    std::string line;
    std::string content;
    while (std::getline(file, line)) {
        content += line + "\n";
    }

    // Pattern: "|-- <IP>\n              /32 host LOCAL"
    // Wir suchen nach "/32 host LOCAL" und extrahieren die IP aus der vorherigen Zeile
    std::size_t pos = 0;
    while (true) {
        std::size_t local_pos = content.find("host LOCAL", pos);
        if (local_pos == std::string::npos) break;

        // Zur vorherigen Zeile zurückgehen: "\n" vor der "host LOCAL"-Zeile finden
        std::size_t search_start = (local_pos > 32) ? local_pos - 32 : 0;
        std::size_t line_start = content.rfind("\n", search_start);
        line_start = (line_start == std::string::npos) ? 0 : line_start + 1;
        std::size_t line_end = content.find("\n", local_pos);
        if (line_end == std::string::npos) line_end = content.size();

        std::string prev_line = content.substr(line_start, line_end - line_start);

        // IP extrahieren: "|-- <IP>" oder "   |-- <IP>"
        std::size_t ip_pos = prev_line.find("|-- ");
        if (ip_pos == std::string::npos) {
            pos = local_pos + 10;
            continue;
        }

        std::size_t ip_start = ip_pos + 4;
        std::size_t ip_end = prev_line.find_first_of(" \t\n/", ip_start);
        if (ip_end == std::string::npos) ip_end = prev_line.size();

        std::string ip = prev_line.substr(ip_start, ip_end - ip_start);

        // Nur IPv4-Adressen (kein ::, kein link-local)
        if (ip.find(':') != std::string::npos) {
            pos = local_pos + 10;
            continue;
        }
        if (ip.rfind("169.254.", 0) == 0) {
            pos = local_pos + 10;
            continue;
        }
        if (ip == "0.0.0.0" || ip == "127.0.0.1") {
            pos = local_pos + 10;
            continue;
        }

        return ip;
    }

    if (error) *error = "No local IP found in /proc/net/fib_trie";
    return {};
}

TransportStatus errno_failure(const char* prefix) {
    std::string error(prefix);
    error += ": ";
    error += std::strerror(errno);
    return TransportStatus::failure(error);
}

} // namespace

std::string detect_local_ip(std::string* error) {
    return detect_local_ip_from_proc_fib_trie(error);
}

TransportStatus UdpDiscoveryTransport::open(const UdpDiscoveryOptions& options) {
    close();
    timeout_seconds_ = options.timeout_seconds;

    SocketFd candidate(socket(AF_INET, SOCK_DGRAM, 0));
    if (!candidate.valid()) {
        return errno_failure("socket");
    }

    // Allow reusing local port
    int reuse = 1;
    if (setsockopt(candidate.get(), SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        return errno_failure("setsockopt(SO_REUSEADDR)");
    }

    // Enable broadcast
    int broadcast = 1;
    if (setsockopt(candidate.get(), SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) < 0) {
        return errno_failure("setsockopt(SO_BROADCAST)");
    }

    // An lokale IP binden (wie nc -s <IP>)
    if (!options.local_ip.empty()) {
        sockaddr_in bind_addr{};
        bind_addr.sin_family = AF_INET;
        bind_addr.sin_port = htons(options.local_port);
        if (inet_pton(AF_INET, options.local_ip.c_str(), &bind_addr.sin_addr) != 1) {
            return errno_failure("inet_pton(local_ip)");
        }
        if (bind(candidate.get(), reinterpret_cast<sockaddr*>(&bind_addr), sizeof(bind_addr)) < 0) {
            std::string err_msg("bind(local_ip) failed: ");
            err_msg += std::strerror(errno);
            return TransportStatus::failure(err_msg);
        }
        std::cerr << "DEBUG: Socket bound to " << options.local_ip << ":" << options.local_port << std::endl;
    }

    std::string error;
    if (!set_socket_timeout(candidate.get(), timeout_seconds_, &error)) {
        return TransportStatus::failure(error);
    }
    if (options.local_port != 0 && options.local_ip.empty()) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(options.local_port);
        if (bind(candidate.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            return errno_failure("bind");
        }
    }

    socket_ = std::move(candidate);
    return TransportStatus::success();
}

TransportStatus UdpDiscoveryTransport::send_payload_to(const UdpEndpoint& endpoint, std::string_view payload) {
    if (!socket_.valid()) {
        return TransportStatus::failure("UDP discovery socket is not open");
    }
    if (payload.size() > protocol::kMaxDiscoveryPayload) {
        return TransportStatus::failure("discovery payload exceeds ECSP UDP safety limit");
    }

    addrinfo hints{};
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_family = AF_UNSPEC;

    addrinfo* addresses = nullptr;
    const std::string port_text = std::to_string(endpoint.port);
    const int gai = getaddrinfo(endpoint.host.c_str(), port_text.c_str(), &hints, &addresses);
    if (gai != 0) {
        std::string error("getaddrinfo: ");
        error += gai_strerror(gai);
        return TransportStatus::failure(error);
    }

    const std::vector<std::uint8_t> frame = protocol::encode_frame(payload);
    std::cerr << "DEBUG: frame size=" << frame.size() << " payload_size=" << payload.size() << std::endl;
    std::cerr << "DEBUG: payload=[" << payload << "]" << std::endl;
    bool sent = false;
    std::string last_error;
    for (addrinfo* ai = addresses; ai != nullptr; ai = ai->ai_next) {
        const ssize_t rc = sendto(socket_.get(), frame.data(), frame.size(), 0, ai->ai_addr, ai->ai_addrlen);
        if (rc == static_cast<ssize_t>(frame.size())) {
            sent = true;
            break;
        }
        last_error = std::strerror(errno);
    }
    freeaddrinfo(addresses);
    if (!sent) {
        return TransportStatus::failure(last_error.empty() ? "sendto failed" : last_error);
    }
    return TransportStatus::success();
}

ReceiveResult UdpDiscoveryTransport::receive_payload() {
    ReceiveResult result;
    if (!socket_.valid()) {
        result.error = "UDP discovery socket is not open";
        return result;
    }
    std::array<std::uint8_t, 65535> buffer{};
    const ssize_t rc = recv(socket_.get(), buffer.data(), buffer.size(), 0);
    if (rc < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            result.timeout = true;
            result.error = "UDP receive timeout";
        } else {
            result.error = std::strerror(errno);
        }
        return result;
    }
    auto decoded = protocol::decode_frame(buffer.data(), static_cast<std::size_t>(rc), protocol::kMaxDiscoveryPayload);
    if (!decoded.ok()) {
        result.error = "ECSP UDP frame decode failed";
        return result;
    }
    result.ok = true;
    result.payload = std::move(decoded.payload);
    return result;
}

ReceiveResult UdpDiscoveryTransport::receive_with_source() {
    ReceiveResult result;
    if (!socket_.valid()) {
        result.error = "UDP discovery socket is not open";
        return result;
    }
    std::array<std::uint8_t, 65535> buffer{};
    sockaddr_in src_addr{};
    socklen_t src_len = sizeof(src_addr);
    const ssize_t rc = recvfrom(socket_.get(), buffer.data(), buffer.size(), 0,
                                 reinterpret_cast<sockaddr*>(&src_addr), &src_len);
    if (rc < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            result.timeout = true;
            result.error = "UDP receive timeout";
        } else {
            result.error = std::strerror(errno);
        }
        return result;
    }
    // Quelle extrahieren
    char ip_str[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &src_addr.sin_addr, ip_str, sizeof(ip_str)) != nullptr) {
        result.source_ip = ip_str;
    }
    result.source_port = ntohs(src_addr.sin_port);
    auto decoded = protocol::decode_frame(buffer.data(), static_cast<std::size_t>(rc), protocol::kMaxDiscoveryPayload);
    if (!decoded.ok()) {
        result.error = "ECSP UDP frame decode failed";
        return result;
    }
    result.ok = true;
    result.payload = std::move(decoded.payload);
    return result;
}

} // namespace openomada::transport