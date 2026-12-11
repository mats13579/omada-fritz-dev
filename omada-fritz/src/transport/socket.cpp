#include "openomada/transport/socket.hpp"

#include <cerrno>
#include <cstring>
#include <sys/time.h>

namespace openomada::transport {

bool set_socket_timeout(int fd, std::uint32_t timeout_seconds, std::string* error) {
    struct timeval tv;
    tv.tv_sec = static_cast<time_t>(timeout_seconds);
    tv.tv_usec = 0;
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
        if (error) {
            *error = std::string("setsockopt(SO_RCVTIMEO): ") + std::strerror(errno);
        }
        return false;
    }
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) < 0) {
        if (error) {
            *error = std::string("setsockopt(SO_SNDTIMEO): ") + std::strerror(errno);
        }
        return false;
    }
    return true;
}

} // namespace openomada::transport