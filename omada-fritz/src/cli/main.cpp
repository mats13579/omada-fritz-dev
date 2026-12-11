#include <iostream>
#include <signal.h>
#include <thread>
#include <chrono>
#include <atomic>
#include <sstream>

#include "openomada/application/settings.hpp"
#include "openomada/domain/device_profile.hpp"
#include "openomada/lifecycle/adoption.hpp"
#include "openomada/lifecycle/discovery.hpp"
#include "openomada/persistence/session_state_repository.hpp"
#include "openomada/transport/tls_client.hpp"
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

        // Persistierten State prüfen → bei vorhandenem State: Managed Reconnect
        openomada::persistence::JsonSessionStateRepository state_repo(
            "/var/mod/root/omada-fritz/state.json",
            settings.mac,
            {}
        );
        auto load_result = state_repo.load();
        if (load_result.ok && load_result.found) {
            std::cout << "Persistierter State geladen: controller="
                      << load_result.state.controller_host
                      << " id=" << load_result.state.controller_id
                      << " port=" << load_result.state.manage_port << std::endl;

            // Managed Reconnect: direkt zum Controller verbinden
            std::string controller_host = load_result.state.controller_host;
            std::uint16_t adopt_port = load_result.state.manage_port;
            std::string controller_id = load_result.state.controller_id;

            std::cout << "Managed Reconnect zu " << controller_host
                      << ":" << adopt_port << " ..." << std::endl;

            openomada::transport::TlsFrameTransport tls;
            auto connect_status = tls.connect(controller_host, adopt_port, 15, false);
            if (!connect_status.ok) {
                std::cerr << "Reconnect connect failed: " << connect_status.error
                          << " — fallback zu Discovery" << std::endl;
                // Discovery-Flow
                goto run_discovery;
            }
            std::cout << "TLS connection established." << std::endl;

            // PRE_CONNECT_INFO mit rebuild=1 (managed_reconnect=true)
            openomada::lifecycle::AdoptionOptions adopt_opts;
            adopt_opts.managed_reconnect = true;
            adopt_opts.known_config_version = load_result.state.config_version;
            adopt_opts.timestamp_ms = 0;
            auto adoption_result = openomada::lifecycle::run_v2_initial_sync(
                tls, settings, profile, controller_id, adopt_opts
            );

            if (adoption_result.ok && adoption_result.initial_sync_complete) {
                std::cout << "Managed Reconnect erfolgreich! Controller-ID: "
                          << adoption_result.controller_id
                          << ", Username: " << adoption_result.username << std::endl;

                // State nach erfolgreichem Reconnect aktualisieren
                openomada::lifecycle::ManagedState state;
                state.version = 1;
                state.mac = settings.mac.value();
                state.controller_host = controller_host;
                state.controller_id = adoption_result.controller_id;
                state.manage_port = adopt_port;
                state.site_id = settings.site_id;
                state.username = adoption_result.username;
                state.config_version = adoption_result.config_version;
                state.sequence_id = adoption_result.sequence_id;
                state.updated_at = 0;

                auto save_status = state_repo.save(state);
                if (!save_status.ok) {
                    std::cerr << "State save failed: " << save_status.error << std::endl;
                }

                // Managed session
                std::uint32_t inform_seq = adoption_result.last_seq + 1;
                auto started_at = std::chrono::steady_clock::now();
                std::cout << "Entering managed session loop." << std::endl;

                while (!g_shutdown) {
                    std::this_thread::sleep_for(std::chrono::seconds(60));
                    if (g_shutdown) break;

                    auto now = std::chrono::steady_clock::now();
                    std::uint64_t uptime_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - started_at).count();
                    std::uint64_t uptime_sec = uptime_ms / 1000;

                    std::string body = "{\"needReply\":true,\"deviceInfo\":";
                    body += profile.inform_device_info_json(uptime_sec);
                    body += ",\"lanInfo\":{\"rate\":\"1000\",\"duplex\":1,\"port\":\"eth0\"}}";

                    std::string header = "{\"seq\":" + std::to_string(inform_seq)
                        + ",\"version\":\"" + settings.ecsp_version + "\""
                        + ",\"verCap\":" + std::to_string(settings.ecsp_ver_cap)
                        + ",\"device\":\"ap\""
                        + ",\"mac\":\"" + settings.mac.value() + "\""
                        + ",\"type\":256"
                        + ",\"error\":0"
                        + ",\"dest\":\"" + controller_id + "\""
                        + "}";

                    std::string inform_msg = "{\"header\":" + header + ",\"body\":" + body + "}";
                    std::cout << "Sending INFORM_REQUEST seq=" << inform_seq << " uptime=" << uptime_sec << "s" << std::endl;

                    auto inform_status = tls.send_payload(inform_msg);
                    if (!inform_status.ok) {
                        std::cerr << "INFORM send error: " << inform_status.error << std::endl;
                        break;
                    }

                    auto resp = tls.receive_payload();
                    if (resp.ok && !resp.payload.empty()) {
                        std::cout << "Received response: " << resp.payload << std::endl;
                        if (resp.payload.find("\"type\":257") != std::string::npos) {
                            std::cout << "Received SET message (type=257)" << std::endl;
                        } else if (resp.payload.find("\"type\":258") != std::string::npos) {
                            std::cout << "Received FORGET message (type=258)" << std::endl;
                        }
                    } else if (resp.timeout) {
                        std::cout << "INFORM sent, no response." << std::endl;
                    } else {
                        std::cerr << "INFORM response error: " << resp.error << std::endl;
                        break;
                    }

                    ++inform_seq;
                }

                std::cout << "Managed session loop ended." << std::endl;
            } else {
                std::cerr << "Managed Reconnect fehlgeschlagen: "
                          << openomada::lifecycle::to_string(adoption_result.error)
                          << " — fallback zu Discovery" << std::endl;
                // Discovery-Flow
                goto run_discovery;
            }

            tls.close();
        } else {
            std::cout << "Kein persistierter State — Discovery-Modus" << std::endl;
run_discovery:
            // Discovery-Flow
            // Open UDP discovery transport
            openomada::transport::UdpDiscoveryTransport udp;
            openomada::transport::UdpDiscoveryOptions udp_opts;
            udp_opts.local_ip = settings.device_ip;
            udp_opts.local_port = 29810;  // ECSP Discovery-Port — Controller sendet PRE_ADOPT hierhin
            udp_opts.timeout_seconds = 1;
            auto udp_status = udp.open(udp_opts);
            if (!udp_status.ok) {
                std::cerr << "Failed to open UDP socket: " << udp_status.error << std::endl;
                return 1;
            }

            // Send discovery broadcasts to subnet broadcast address
            openomada::transport::UdpEndpoint endpoint{"192.168.178.255", 29810};
            std::uint32_t seq = 1;
            std::string controller_id;
            std::string controller_host;  // IP aus UDP-Quelle
            std::uint16_t adopt_port = 29814;
            bool adopted = false;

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
                    // Try to receive PRE_ADOPT_REQUEST (mit Quelle)
                    auto result = udp.receive_with_source();
                    if (result.ok && !result.payload.empty()) {
                        std::cout << "Received response (" << result.payload.size() << " bytes) from "
                                  << result.source_ip << ":" << result.source_port << std::endl;
                        std::cout << result.payload << std::endl;

                        auto pre_adopt = openomada::lifecycle::parse_pre_adopt_request(
                            result.payload, settings.controller_id, 29814
                        );
                        if (pre_adopt.ok && pre_adopt.is_pre_adopt) {
                            std::cout << "Pre-adopt: port=" << pre_adopt.adopt_port
                                      << " controller_id=" << pre_adopt.controller_id
                                      << " dest=" << pre_adopt.destination_id << std::endl;
                            // Controller-IP aus dem UDP-Paket extrahieren
                            if (!result.source_ip.empty()) {
                                controller_host = result.source_ip;
                                std::cout << "Controller IP: " << controller_host << std::endl;
                            }
                            adopt_port = pre_adopt.adopt_port;
                            // dest-ID (32 Hex-Chars) als controller_id verwenden
                            if (!pre_adopt.destination_id.empty()) {
                                controller_id = pre_adopt.destination_id;
                            }
                            // Discovery-Loop beenden — Adoption starten
                            break;
                        } else if (pre_adopt.ok) {
                            std::cout << "Ignored non-PRE_ADOPT response" << std::endl;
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

            // Wenn wir einen PRE_ADOPT_REQUEST erhalten haben, jetzt adoptieren
            if (!controller_host.empty() && !adopted) {
                std::cout << "Connecting to controller " << controller_host
                          << ":" << adopt_port << " for adoption..." << std::endl;

                // TLS-Verbindung zum Management-Port aufbauen
                openomada::transport::TlsFrameTransport tls;
                auto connect_status = tls.connect(controller_host, adopt_port, 15, false);
                if (!connect_status.ok) {
                    std::cerr << "Failed to connect to management port: "
                              << connect_status.error << std::endl;
                    return 1;
                }
                std::cout << "TLS connection established." << std::endl;

                // Adoption-Handshake starten
                openomada::lifecycle::AdoptionOptions adopt_opts;
                auto adoption_result = openomada::lifecycle::run_v2_initial_sync(
                    tls, settings, profile, controller_id, adopt_opts
                );

                if (adoption_result.ok && adoption_result.initial_sync_complete) {
                    std::cout << "Adoption erfolgreich! Controller-ID: "
                              << adoption_result.controller_id
                              << ", Username: " << adoption_result.username
                              << std::endl;
                    adopted = true;

                    // State nach erfolgreicher Adoption speichern
                    openomada::persistence::JsonSessionStateRepository state_repo(
                        "/var/mod/root/omada-fritz/state.json",
                        settings.mac,
                        controller_host
                    );
                    openomada::lifecycle::ManagedState state;
                    state.version = 1;
                    state.mac = settings.mac.value();
                    state.controller_host = controller_host;
                    state.controller_id = adoption_result.controller_id;
                    state.manage_port = adopt_port;
                    state.site_id = settings.site_id;
                    state.username = adoption_result.username;
                    state.config_version = adoption_result.config_version;
                    state.sequence_id = adoption_result.sequence_id;
                    state.updated_at = 0;  // Wird von std::chrono generiert

                    auto save_status = state_repo.save(state);
                    if (!save_status.ok) {
                        std::cerr << "State save failed: " << save_status.error << std::endl;
                    } else {
                        std::cout << "State saved to " << state_repo.path() << std::endl;
                    }

                    // Managed session: periodic INFORM_REQUEST + handle SET/FORGET
                    std::uint32_t inform_seq = adoption_result.last_seq + 1;
                    auto started_at = std::chrono::steady_clock::now();
                    std::cout << "Entering managed session loop." << std::endl;

                    while (!g_shutdown) {
                        std::this_thread::sleep_for(std::chrono::seconds(60));
                        if (g_shutdown) break;

                        // Uptime berechnen
                        auto now = std::chrono::steady_clock::now();
                        std::uint64_t uptime_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - started_at).count();
                        std::uint64_t uptime_sec = uptime_ms / 1000;

                        // INFORM_REQUEST body bauen
                        std::string body = "{\"needReply\":true,\"deviceInfo\":";
                        body += profile.inform_device_info_json(uptime_sec);
                        body += ",\"lanInfo\":{\"rate\":\"1000\",\"duplex\":1,\"port\":\"eth0\"}}";

                        // ECSP header
                        std::string header = "{\"seq\":" + std::to_string(inform_seq)
                            + ",\"version\":\"" + settings.ecsp_version + "\""
                            + ",\"verCap\":" + std::to_string(settings.ecsp_ver_cap)
                            + ",\"device\":\"ap\""
                            + ",\"mac\":\"" + settings.mac.value() + "\""
                            + ",\"type\":256"  // InformRequest
                            + ",\"error\":0"
                            + ",\"dest\":\"" + controller_id + "\""
                            + "}";

                        std::string inform_msg = "{\"header\":" + header + ",\"body\":" + body + "}";
                        std::cout << "Sending INFORM_REQUEST seq=" << inform_seq << " uptime=" << uptime_sec << "s" << std::endl;

                        auto inform_status = tls.send_payload(inform_msg);
                        if (!inform_status.ok) {
                            std::cerr << "INFORM send error: " << inform_status.error << std::endl;
                            break;
                        }

                        // Auf RESPONSE warten (SET, FORGET, etc.)
                        auto resp = tls.receive_payload();
                        if (resp.ok && !resp.payload.empty()) {
                            std::cout << "Received response: " << resp.payload << std::endl;
                            // Simple response handling: check for SET/FORGET
                            if (resp.payload.find("\"type\":257") != std::string::npos) {
                                std::cout << "Received SET message (type=257)" << std::endl;
                            } else if (resp.payload.find("\"type\":258") != std::string::npos) {
                                std::cout << "Received FORGET message (type=258)" << std::endl;
                            }
                        } else if (resp.timeout) {
                            std::cout << "INFORM sent, no response." << std::endl;
                        } else {
                            std::cerr << "INFORM response error: " << resp.error << std::endl;
                            break;
                        }

                        ++inform_seq;
                    }

                    std::cout << "Managed session loop ended." << std::endl;
                } else {
                    std::cerr << "Adoption fehlgeschlagen: "
                              << openomada::lifecycle::to_string(adoption_result.error)
                              << " (" << adoption_result.detail << ")" << std::endl;
                    return 1;
                }

                tls.close();
            }

            udp.close();
        }
    } else {
        usage(argv[0]);
        return 1;
    }

    return 0;
}
