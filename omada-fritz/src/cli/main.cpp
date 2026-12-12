#include <iostream>
#include <signal.h>
#include <thread>
#include <chrono>
#include <atomic>
#include <sstream>

#include "openomada/application/settings.hpp"
#include "openomada/avm/avm_inform_provider.hpp"
#include "openomada/avm/default_platform.hpp"
#include "openomada/domain/device_profile.hpp"
#include "openomada/lifecycle/adoption.hpp"
#include "openomada/lifecycle/discovery.hpp"
#include "openomada/lifecycle/managed_session.hpp"
#include "openomada/lifecycle/managed_request_handler.hpp"
#include "openomada/lifecycle/reconnect.hpp"
#include "openomada/lifecycle/session.hpp"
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

static std::string host_port(const std::string& host, std::uint16_t port) {
    return host + ":" + std::to_string(port);
}

static void run_managed_session_loop(
    openomada::transport::TlsFrameTransport& transport,
    const openomada::application::AgentSettings& settings,
    const openomada::domain::AccessPointProfile& profile,
    openomada::lifecycle::ManagedState& state,
    openomada::persistence::JsonSessionStateRepository& state_repo
) {
    using namespace openomada::lifecycle;

    // InformScheduler initialisieren
    InformScheduler scheduler(settings.inform_interval_ms);
    scheduler.start(state.sequence_id.value_or(0), 0);

    // InformProvider erstellen
    openomada::avm::DefaultAvmPlatform platform;
    openomada::avm::AvmInformProvider inform_provider(&platform);

    // ControllerSession erstellen
    openomada::lifecycle::ControllerSession controller_session;
    controller_session.transition(openomada::lifecycle::LifecycleState::Managed);

    std::cout << "Entering managed session loop." << std::endl;

    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
    ).count();

    while (!g_shutdown) {
        now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();

        // InformScheduler poll
        auto scheduled = scheduler.poll(now_ms);
        if (scheduled.due) {
            std::cout << "Sending INFORM_REQUEST seq=" << scheduled.seq
                      << " uptime=" << scheduled.uptime_seconds << "s" << std::endl;
            auto inform_status = openomada::lifecycle::send_inform(
                transport, settings, profile, inform_provider,
                state.controller_id, scheduled, now_ms
            );
            if (!inform_status.ok) {
                std::cerr << "INFORM send failed: " << inform_status.error << std::endl;
                break;
            }
        }

        // Managed requests empfangen und verarbeiten
        auto recv_result = transport.receive_payload();
        if (recv_result.ok && !recv_result.payload.empty()) {
            // Es gibt Daten
            std::string payload(recv_result.payload);
            std::cout << "Received managed request: " << payload.substr(0, 100) << std::endl;

            auto result = handle_managed_request(
                transport, settings, &state, payload, now_ms
            );

            if (!result.ok) {
                std::cerr << "Managed request handling failed: " << result.error << std::endl;
                break;
            }

            if (result.should_clear_state) {
                std::cout << "Clearing managed state (FORGET received)" << std::endl;
                state = openomada::lifecycle::ManagedState{};
                break;
            }

            if (result.should_end_session) {
                std::cout << "Ending managed session (FORGET received)" << std::endl;
                break;
            }

            if (result.action == ManagedRequestAction::SetResponse &&
                result.config_version.has_value() && result.sequence_id.has_value()) {
                state.config_version = static_cast<std::uint32_t>(*result.config_version);
                state.sequence_id = static_cast<std::uint32_t>(*result.sequence_id);
                state.updated_at = now_ms;

                // State speichern
                auto save_status = state_repo.save(state);
                if (!save_status.ok) {
                    std::cerr << "State save failed: " << save_status.error << std::endl;
                } else {
                    std::cout << "State saved to " << state_repo.path() << std::endl;
                }
            }
        } else if (!recv_result.ok) {
            // Timeout (EAGAIN/EWOULDBLOCK) → weiter im Loop
            if (recv_result.timeout) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
            // Echtes Fehler (SSL, Connection closed) → Session beenden
            std::cerr << "Receive error: " << recv_result.error << std::endl;
            break;
        }

        // Kurze Pause, um CPU zu schonen
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::cout << "Managed session loop ended." << std::endl;
}

static openomada::transport::TransportStatus send_managed_rediscovery(
    const openomada::lifecycle::ManagedState& state,
    const openomada::application::AgentSettings& settings
) {
    auto managed_settings = openomada::lifecycle::settings_for_managed_state(settings, state);
    openomada::domain::AccessPointProfile profile(managed_settings);
    openomada::transport::UdpDiscoveryTransport udp;
    openomada::transport::UdpDiscoveryOptions udp_opts;
    // Anderen lokalen Port verwenden als Discovery-Loop (29810), damit kein Konflikt
    udp_opts.local_port = managed_settings.local_discovery_port + 1;
    udp_opts.timeout_seconds = 1;
    auto opened = udp.open(udp_opts);
    if (!opened.ok) {
        std::cerr << "Managed rediscovery UDP open failed: " << opened.error << std::endl;
        return openomada::transport::TransportStatus::failure("UDP open failed: " + opened.error);
    }
    const auto sent = openomada::lifecycle::send_discovery_once(
        udp,
        {state.controller_host, managed_settings.discovery_port},
        managed_settings,
        profile,
        1,
        true,
        0
    );
    udp.close();
    if (!sent.ok) {
        std::cerr << "Managed rediscovery send failed: " << sent.error << std::endl;
        return openomada::transport::TransportStatus::failure("Rediscovery send failed: " + sent.error);
    }
    std::cout << "Managed rediscovery sent to " << host_port(state.controller_host, managed_settings.discovery_port) << std::endl;
    return openomada::transport::TransportStatus::success();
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

        // Persistierten State Repository erstellen
        openomada::persistence::JsonSessionStateRepository state_repo(
            "/var/mod/root/omada-fritz/state.json",
            settings.mac,
            {}
        );

        // Main loop: try reconnect, then discover/adopt, then managed session
        while (!g_shutdown) {
            // Phase 1: Managed Reconnect versuchen
            std::cout << "--- Managed Reconnect versuchen ---" << std::endl;

            auto adopt_fn = [&settings](const openomada::lifecycle::ManagedState& state) {
                std::string controller_host = state.controller_host;
                std::uint16_t adopt_port = state.manage_port;
                std::string controller_id = state.controller_id;

                std::cout << "Managed Reconnect zu " << host_port(controller_host, adopt_port) << " ..." << std::endl;

                openomada::transport::TlsFrameTransport tls;
                auto connect_status = tls.connect(controller_host, adopt_port, 15, false);
                if (!connect_status.ok) {
                    std::cerr << "Reconnect connect failed: " << connect_status.error << std::endl;
                    return openomada::lifecycle::AdoptionResult{false, false, false, openomada::lifecycle::AdoptionError::SendFailed, connect_status.error, {}, {}, {}, {}, 0};
                }
                std::cout << "TLS connection established." << std::endl;

                // PRE_CONNECT_INFO mit rebuild=1 (managed_reconnect=true)
                openomada::lifecycle::AdoptionOptions adopt_opts = openomada::lifecycle::adoption_options_for_managed_state(state);
                adopt_opts.timestamp_ms = 0;

                openomada::domain::AccessPointProfile profile(settings);
                auto adoption_result = openomada::lifecycle::run_v2_initial_sync(
                    tls, settings, profile, controller_id, adopt_opts
                );

                tls.close();
                return adoption_result;
            };

            auto rediscovery_fn = [](const openomada::lifecycle::ManagedState&) {
                return openomada::transport::TransportStatus::failure("managed rediscovery disabled");
            };

            openomada::lifecycle::ManagedReconnectOptions reconnect_opts;
            reconnect_opts.max_direct_attempts = 3;
            reconnect_opts.reconnect_delay_ms = 1000;

            auto reconnect_result = openomada::lifecycle::run_managed_reconnect(
                state_repo, reconnect_opts, adopt_fn, rediscovery_fn
            );

            std::cout << "Managed Reconnect outcome: "
                      << openomada::lifecycle::to_string(reconnect_result.outcome)
                      << " (attempts=" << reconnect_result.attempts << ")" << std::endl;
            if (!reconnect_result.error.empty()) {
                std::cerr << "Managed Reconnect error: " << reconnect_result.error << std::endl;
            }

            // Wenn Reconnect erfolgreich war, managed session starten
            if (reconnect_result.outcome == openomada::lifecycle::ManagedReconnectOutcome::DirectReconnectSucceeded) {
                std::cout << "Managed Reconnect erfolgreich! Controller-ID: "
                          << reconnect_result.adoption.controller_id
                          << ", Username: " << reconnect_result.adoption.username << std::endl;

                // State nach erfolgreichem Reconnect aktualisieren
                openomada::lifecycle::ManagedState state;
                state.version = 1;
                state.mac = settings.mac.value();
                state.controller_host = reconnect_result.state.controller_host;
                state.controller_id = reconnect_result.adoption.controller_id;
                state.manage_port = reconnect_result.state.manage_port;
                state.site_id = settings.site_id;
                state.username = reconnect_result.adoption.username;
                state.config_version = reconnect_result.adoption.config_version;
                state.sequence_id = reconnect_result.adoption.sequence_id;
                state.updated_at = 0;

                auto save_status = state_repo.save(state);
                if (!save_status.ok) {
                    std::cerr << "State save failed: " << save_status.error << std::endl;
                } else {
                    std::cout << "State saved to " << state_repo.path() << std::endl;
                }

                // TLS Transport für Managed Session erstellen
                openomada::transport::TlsFrameTransport tls;
                auto connect_status = tls.connect(state.controller_host, state.manage_port, 15, false);
                if (!connect_status.ok) {
                    std::cerr << "Managed session connect failed: " << connect_status.error << std::endl;
                    break;
                }
                std::cout << "TLS connection established for managed session." << std::endl;

                // Managed session loop starten
                openomada::domain::AccessPointProfile profile(settings);
                run_managed_session_loop(
                    tls, settings, profile, state, state_repo
                );
                tls.close();
                break;
            }

            // Phase 2: Discovery und Adoption
            std::cout << "--- Discovery und Adoption ---" << std::endl;
            std::cout << "Kein persistierter State oder Reconnect fehlgeschlagen — Discovery-Modus" << std::endl;

            // Discovery-Flow
            openomada::transport::UdpDiscoveryTransport udp;
            openomada::transport::UdpDiscoveryOptions udp_opts;
            udp_opts.local_ip = settings.device_ip;
            udp_opts.local_port = 29810;  // ECSP Discovery-Port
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
            std::string controller_host;
            std::uint16_t adopt_port = 29814;
            bool adopted = false;

            std::cout << "Discovery loop started (Ctrl+C to stop)." << std::endl;

            while (!g_shutdown) {
                std::cout << "Sending discovery broadcast (seq=" << seq << ")..." << std::endl;
                auto send_status = openomada::lifecycle::send_discovery_once(
                    udp, endpoint, settings, openomada::domain::AccessPointProfile(settings), seq, true, 0
                );
                seq++;

                if (!send_status.ok) {
                    std::cerr << "Send error: " << send_status.error << std::endl;
                } else {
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
                            if (!result.source_ip.empty()) {
                                controller_host = result.source_ip;
                                std::cout << "Controller IP: " << controller_host << std::endl;
                            }
                            adopt_port = pre_adopt.adopt_port;
                            if (!pre_adopt.destination_id.empty()) {
                                controller_id = pre_adopt.destination_id;
                            }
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

                std::this_thread::sleep_for(std::chrono::seconds(2));
            }

            // Wenn wir einen PRE_ADOPT_REQUEST erhalten haben, jetzt adoptieren
            if (!controller_host.empty() && !adopted) {
                std::cout << "Connecting to controller " << controller_host
                          << ":" << adopt_port << " for adoption..." << std::endl;

                openomada::transport::TlsFrameTransport tls;
                auto connect_status = tls.connect(controller_host, adopt_port, 15, false);
                if (!connect_status.ok) {
                    std::cerr << "Failed to connect to management port: "
                              << connect_status.error << std::endl;
                    return 1;
                }
                std::cout << "TLS connection established." << std::endl;

                openomada::lifecycle::AdoptionOptions adopt_opts;
                auto adoption_result = openomada::lifecycle::run_v2_initial_sync(
                    tls, settings, openomada::domain::AccessPointProfile(settings), controller_id, adopt_opts
                );

                if (adoption_result.ok && adoption_result.initial_sync_complete) {
                    std::cout << "Adoption erfolgreich! Controller-ID: "
                              << adoption_result.controller_id
                              << ", Username: " << adoption_result.username
                              << std::endl;
                    adopted = true;

                    // State speichern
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
                    } else {
                        std::cout << "State saved to " << state_repo.path() << std::endl;
                    }

                    // Managed session loop starten
                    openomada::domain::AccessPointProfile profile(settings);
                    run_managed_session_loop(
                        tls, settings, profile, state, state_repo
                    );
                    tls.close();

                } else {
                    std::cerr << "Adoption fehlgeschlagen: "
                              << openomada::lifecycle::to_string(adoption_result.error)
                              << " (" << adoption_result.detail << ")" << std::endl;
                    return 1;
                }
            }

            udp.close();
            break;
        }
    } else {
        usage(argv[0]);
        return 1;
    }

    return 0;
}
