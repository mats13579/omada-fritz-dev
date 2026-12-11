#include <iostream>
#include <thread>
#include <chrono>

#include "openomada/application/settings.hpp"
#include "openomada/domain/device_profile.hpp"
#include "openomada/lifecycle/discovery.hpp"
#include "openomada/transport/udp_discovery.hpp"

static void usage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " --mac <MAC> --controller <HOST> [--site-id <ID>]"
              << " --device-name <NAME> --model <MODEL>"
              << " [--device-ip <IP>]"
              << std::endl;
}

int main(int argc, char** argv) {
    openomada::application::AgentSettings settings;
    std::string controller_host;
    std::string site_id;

    // Minimal argument parsing
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--mac" && i + 1 < argc) {
            settings.mac = openomada::domain::MacAddress(argv[++i]);
        } else if (arg == "--controller" && i + 1 < argc) {
            controller_host = argv[++i];
            settings.controller_host = controller_host;
        } else if (arg == "--site-id" && i + 1 < argc) {
            site_id = argv[++i];
            settings.site_id = site_id;
        } else if (arg == "--device-name" && i + 1 < argc) {
            settings.device_name = argv[++i];
        } else if (arg == "--model" && i + 1 < argc) {
            settings.model = argv[++i];
        } else if (arg == "--device-ip" && i + 1 < argc) {
            settings.device_ip = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            return 0;
        }
    }

    if (!settings.mac.value().empty() && !controller_host.empty()) {
        // Lokale IP auto-erkennen, falls nicht explizit gesetzt
        if (settings.device_ip == "0.0.0.0") {
            std::string detected = openomada::transport::detect_local_ip(controller_host);
            if (!detected.empty()) {
                settings.device_ip = detected;
            }
        }

        std::cout << "Starting discovery for " << settings.mac.value()
                  << " at " << controller_host
                  << " (device_ip=" << settings.device_ip << ")"
                  << std::endl;

        // Build device profile
        openomada::domain::AccessPointProfile profile(settings);

        // Open UDP discovery transport
        openomada::transport::UdpDiscoveryTransport udp;
        auto status = udp.open({});
        if (!status.ok) {
            std::cerr << "Failed to open UDP socket: " << status.error << std::endl;
            return 1;
        }

        // Send discovery broadcasts to subnet broadcast address
        openomada::transport::UdpEndpoint endpoint{"192.168.178.255", 29810};
        for (int i = 0; i < 3; i++) {
            std::cout << "Sending discovery broadcast " << (i + 1) << "/3..." << std::endl;
            auto send_status = openomada::lifecycle::send_discovery_once(
                udp, endpoint, settings, profile, static_cast<uint32_t>(i + 1), true
            );
            if (!send_status.ok) {
                std::cerr << "Send error: " << send_status.error << std::endl;
            } else {
                std::cout << "Discovery sent successfully." << std::endl;
            }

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
                }
                break;
            } else if (result.timeout) {
                std::cout << "No response (timeout)." << std::endl;
            } else {
                std::cerr << "Receive error: " << result.error << std::endl;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }

        udp.close();
    } else {
        usage(argv[0]);
        return 1;
    }

    return 0;
}
