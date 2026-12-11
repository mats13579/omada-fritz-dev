#include <iostream>
#include <signal.h>
#include <thread>
#include <chrono>
#include <atomic>

#include "openomada/application/settings.hpp"
#include "openomada/domain/device_profile.hpp"
#include "openomada/lifecycle/discovery.hpp"
#include "openomada/transport/udp_discovery.hpp"

static std::atomic<bool> g_shutdown{false};

static void signal_handler(int /*sig*/) {
    g_shutdown = true;
}

static void usage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " --mac <MAC> [--site-id <ID>]"
              << " --device-name <NAME> --model <MODEL>"
              << " --device-username <USERNAME>"
              << " --device-password <PASSWORD>"
              << std::endl;
}

int main(int argc, char** argv) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    openomada::application::AgentSettings settings;
    std::string site_id;

    // Minimal argument parsing
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--mac" && i + 1 < argc) {
            settings.mac = openomada::domain::MacAddress(argv[++i]);
        } else if (arg == "--site-id" && i + 1 < argc) {
            site_id = argv[++i];
            settings.site_id = site_id;
        } else if (arg == "--device-name" && i + 1 < argc) {
            settings.device_name = argv[++i];
        } else if (arg == "--model" && i + 1 < argc) {
            settings.model = argv[++i];
        } else if (arg == "--device-username" && i + 1 < argc) {
            settings.device_username = argv[++i];
        } else if (arg == "--device-password" && i + 1 < argc) {
            settings.device_password = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            return 0;
        }
    }

    if (!settings.mac.value().empty()) {
        // Lokale IP auto-erkennen aus /proc/net/fib_trie
        std::string detected = openomada::transport::detect_local_ip();
        if (!detected.empty()) {
            settings.device_ip = detected;
        }

        std::cout << "Starting discovery for " << settings.mac.value()
                  << " (device_ip=" << settings.device_ip << ")"
                  << std::endl;

        // Build device profile
        openomada::domain::AccessPointProfile profile(settings);

        // Open UDP discovery transport
        openomada::transport::UdpDiscoveryTransport udp;
        openomada::transport::UdpDiscoveryOptions udp_opts;
        udp_opts.local_ip = settings.device_ip;
        udp_opts.timeout_seconds = 1;
        auto status = udp.open(udp_opts);
        if (!status.ok) {
            std::cerr << "Failed to open UDP socket: " << status.error << std::endl;
            return 1;
        }

        // Send discovery broadcasts to subnet broadcast address
        openomada::transport::UdpEndpoint endpoint{"192.168.178.255", 29810};
        std::uint32_t seq = 1;

        std::cout << "Discovery loop started (Ctrl+C to stop)." << std::endl;

        while (!g_shutdown) {
            std::cout << "Sending discovery broadcast (seq=" << seq << ")..." << std::endl;
            auto send_status = openomada::lifecycle::send_discovery_once(
                udp, endpoint, settings, profile, seq, true, 0
            );
            seq++;

            if (!send_status.ok) {
                std::cerr << "Send error: " << send_status.error << std::endl;
            } else {
                // Try to receive PRE_ADOPT_REQUEST
                auto result = udp.receive_payload();
                if (result.ok && !result.payload.empty()) {
                    std::cout << "Received response (" << result.payload.size() << " bytes):" << std::endl;
                    std::cout << result.payload << std::endl;

                    auto pre_adopt = openomada::lifecycle::parse_pre_adopt_request(
                        result.payload, settings.controller_id, 29814
                    );
                    if (pre_adopt.ok) {
                        std::cout << "Pre-adopt: port=" << pre_adopt.adopt_port
                                  << " controller_id=" << pre_adopt.controller_id
                                  << " dest=" << pre_adopt.destination_id << std::endl;
                        // Discovery-Loop weiterlaufen lassen
                        // Adoption kann separat gestartet werden
                    }
                } else if (result.timeout) {
                    // Normal: kein Response, weiter im Loop
                } else {
                    std::cerr << "Receive error: " << result.error << std::endl;
                }
            }

            // 2 Sekunden warten vor nächstem Broadcast
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }

        std::cout << "Shutting down." << std::endl;
        udp.close();
    } else {
        usage(argv[0]);
        return 1;
    }

    return 0;
}
