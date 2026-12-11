#include <iostream>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

#include "openomada/persistence/session_state_repository.hpp"
#include "openomada/domain/mac_address.hpp"

static std::string read_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return "";
    }
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
}

static void cleanup_file(const std::string& path) {
    unlink(path.c_str());
}

static void cleanup_dir(const std::string& path) {
    std::string cmd = "rmdir " + path + " 2>/dev/null";
    system(cmd.c_str());
}

int main() {
    int failures = 0;

    // === Test 1: Save and load valid state ===
    {
        std::cout << "\n=== Test 1: Save and load valid state ===" << std::endl;
        std::string path = "/tmp/test_state_1.json";
        cleanup_file(path);

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        openomada::lifecycle::ManagedState state;
        state.version = 1;
        state.mac = "56:e6:36:eb:99:59";
        state.controller_host = "192.168.178.243";
        state.controller_id = "621c54d2837c97f931e7018b75a397ea";
        state.manage_port = 29814;
        state.site_id = "default";
        state.username = "root";
        state.config_version = 1;
        state.sequence_id = 2;
        state.updated_at = 1797020000;

        auto save_result = repo.save(state);
        if (!save_result.ok) {
            std::cout << "FAIL: save() failed: " << save_result.error << std::endl;
            failures++;
        } else {
            std::cout << "OK: save() succeeded" << std::endl;
        }

        auto load_result = repo.load();
        if (!load_result.ok) {
            std::cout << "FAIL: load() failed: " << load_result.error << std::endl;
            failures++;
        } else if (!load_result.found) {
            std::cout << "FAIL: load() did not find state" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() succeeded" << std::endl;
            std::cout << "  mac=" << load_result.state.mac << std::endl;
            std::cout << "  controller_host=" << load_result.state.controller_host << std::endl;
            std::cout << "  controller_id=" << load_result.state.controller_id << std::endl;
            std::cout << "  manage_port=" << load_result.state.manage_port << std::endl;
            std::cout << "  username=" << load_result.state.username << std::endl;

            if (load_result.state.mac != "56:e6:36:eb:99:59") {
                std::cout << "FAIL: mac mismatch" << std::endl;
                failures++;
            }
            if (load_result.state.controller_host != "192.168.178.243") {
                std::cout << "FAIL: controller_host mismatch" << std::endl;
                failures++;
            }
            if (load_result.state.controller_id != "621c54d2837c97f931e7018b75a397ea") {
                std::cout << "FAIL: controller_id mismatch" << std::endl;
                failures++;
            }
            if (load_result.state.manage_port != 29814) {
                std::cout << "FAIL: manage_port mismatch" << std::endl;
                failures++;
            }
            if (load_result.state.username != "root") {
                std::cout << "FAIL: username mismatch" << std::endl;
                failures++;
            }
        }

        cleanup_file(path);
    }

    // === Test 2: Load non-existent file ===
    {
        std::cout << "\n=== Test 2: Load non-existent file ===" << std::endl;
        std::string path = "/tmp/test_state_2.json";
        cleanup_file(path);

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        auto load_result = repo.load();
        if (!load_result.ok) {
            std::cout << "FAIL: load() failed: " << load_result.error << std::endl;
            failures++;
        } else if (load_result.found) {
            std::cout << "FAIL: load() found state but file does not exist" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() correctly returned not found" << std::endl;
        }
    }

    // === Test 3: MAC mismatch ===
    {
        std::cout << "\n=== Test 3: MAC mismatch ===" << std::endl;
        std::string path = "/tmp/test_state_3.json";
        cleanup_file(path);

        // Save with MAC 56:e6:36:eb:99:59
        {
            openomada::persistence::JsonSessionStateRepository repo_a(
                path,
                openomada::domain::MacAddress("56:e6:36:eb:99:59"),
                "192.168.178.243"
            );

            openomada::lifecycle::ManagedState state;
            state.version = 1;
            state.mac = "56:e6:36:eb:99:59";
            state.controller_host = "192.168.178.243";
            state.controller_id = "621c54d2837c97f931e7018b75a397ea";
            state.manage_port = 29814;
            state.site_id = "default";
            state.username = "root";
            state.config_version = 1;
            state.sequence_id = 2;
            state.updated_at = 1797020000;

            repo_a.save(state);
        }

        // Load with different MAC
        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("aa:bb:cc:dd:ee:ff"),
            "192.168.178.243"
        );

        auto load_result = repo.load();
        if (!load_result.ok) {
            std::cout << "FAIL: load() failed: " << load_result.error << std::endl;
            failures++;
        } else if (load_result.found) {
            std::cout << "FAIL: load() found state but MAC should mismatch" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() correctly rejected MAC mismatch: " << load_result.error << std::endl;
        }

        cleanup_file(path);
    }

    // === Test 4: Controller host mismatch ===
    {
        std::cout << "\n=== Test 4: Controller host mismatch ===" << std::endl;
        std::string path = "/tmp/test_state_4.json";
        cleanup_file(path);

        // Save with controller 192.168.178.243
        {
            openomada::persistence::JsonSessionStateRepository repo_a(
                path,
                openomada::domain::MacAddress("56:e6:36:eb:99:59"),
                "192.168.178.243"
            );

            openomada::lifecycle::ManagedState state;
            state.version = 1;
            state.mac = "56:e6:36:eb:99:59";
            state.controller_host = "192.168.178.243";
            state.controller_id = "621c54d2837c97f931e7018b75a397ea";
            state.manage_port = 29814;
            state.site_id = "default";
            state.username = "root";
            state.config_version = 1;
            state.sequence_id = 2;
            state.updated_at = 1797020000;

            repo_a.save(state);
        }

        // Load with different controller host
        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.244"
        );

        auto load_result = repo.load();
        if (!load_result.ok) {
            std::cout << "FAIL: load() failed: " << load_result.error << std::endl;
            failures++;
        } else if (load_result.found) {
            std::cout << "FAIL: load() found state but controller host should mismatch" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() correctly rejected controller host mismatch: " << load_result.error << std::endl;
        }

        cleanup_file(path);
    }

    // === Test 5: Invalid JSON ===
    {
        std::cout << "\n=== Test 5: Invalid JSON ===" << std::endl;
        std::string path = "/tmp/test_state_5.json";
        cleanup_file(path);

        {
            int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (fd >= 0) {
                write(fd, "not valid json {{{", 18);
                close(fd);
            }
        }

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        auto load_result = repo.load();
        if (!load_result.ok) {
            std::cout << "FAIL: load() failed: " << load_result.error << std::endl;
            failures++;
        } else if (load_result.found) {
            std::cout << "FAIL: load() found state but JSON is invalid" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() correctly rejected invalid JSON: " << load_result.error << std::endl;
        }

        cleanup_file(path);
    }

    // === Test 6: Wrong version ===
    {
        std::cout << "\n=== Test 6: Wrong version ===" << std::endl;
        std::string path = "/tmp/test_state_6.json";
        cleanup_file(path);

        {
            int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (fd >= 0) {
                const char* data = R"({"version": 99, "mac": "56:e6:36:eb:99:59", "controller_host": "192.168.178.243", "controller_id": "621c54d2837c97f931e7018b75a397ea", "manage_port": 29814, "site_id": "default", "username": "root", "updated_at": 1797020000})";
                write(fd, data, strlen(data));
                close(fd);
            }
        }

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        auto load_result = repo.load();
        if (!load_result.ok) {
            std::cout << "FAIL: load() failed: " << load_result.error << std::endl;
            failures++;
        } else if (load_result.found) {
            std::cout << "FAIL: load() found state but version should be rejected" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() correctly rejected wrong version: " << load_result.error << std::endl;
        }

        cleanup_file(path);
    }

    // === Test 7: Save with wrong MAC ===
    {
        std::cout << "\n=== Test 7: Save with wrong MAC ===" << std::endl;
        std::string path = "/tmp/test_state_7.json";
        cleanup_file(path);

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        openomada::lifecycle::ManagedState state;
        state.version = 1;
        state.mac = "aa:bb:cc:dd:ee:ff";  // Wrong MAC
        state.controller_host = "192.168.178.243";
        state.controller_id = "621c54d2837c97f931e7018b75a397ea";
        state.manage_port = 29814;
        state.site_id = "default";
        state.username = "root";
        state.config_version = 1;
        state.sequence_id = 2;
        state.updated_at = 1797020000;

        auto save_result = repo.save(state);
        if (save_result.ok) {
            std::cout << "FAIL: save() succeeded with wrong MAC" << std::endl;
            failures++;
        } else {
            std::cout << "OK: save() correctly rejected wrong MAC: " << save_result.error << std::endl;
        }

        cleanup_file(path);
    }

    // === Test 8: Permissions check ===
    {
        std::cout << "\n=== Test 8: Permissions check ===" << std::endl;
        std::string path = "/tmp/test_state_8.json";
        cleanup_file(path);

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        openomada::lifecycle::ManagedState state;
        state.version = 1;
        state.mac = "56:e6:36:eb:99:59";
        state.controller_host = "192.168.178.243";
        state.controller_id = "621c54d2837c97f931e7018b75a397ea";
        state.manage_port = 29814;
        state.site_id = "default";
        state.username = "root";
        state.config_version = 1;
        state.sequence_id = 2;
        state.updated_at = 1797020000;

        auto save_result = repo.save(state);
        if (!save_result.ok) {
            std::cout << "FAIL: save() failed: " << save_result.error << std::endl;
            failures++;
        } else {
            struct stat st {};
            if (stat(path.c_str(), &st) == 0) {
                mode_t perm = st.st_mode & 0777;
                std::cout << "  File permissions: " << perm << " (expected 600)" << std::endl;
                if (perm != 0600) {
                    std::cout << "FAIL: file permissions should be 0600" << std::endl;
                    failures++;
                } else {
                    std::cout << "OK: file permissions are 0600" << std::endl;
                }
            } else {
                std::cout << "FAIL: cannot stat file" << std::endl;
                failures++;
            }
        }

        cleanup_file(path);
    }

    // === Test 9: clear() ===
    {
        std::cout << "\n=== Test 9: clear() ===" << std::endl;
        std::string path = "/tmp/test_state_9.json";
        cleanup_file(path);

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        openomada::lifecycle::ManagedState state;
        state.version = 1;
        state.mac = "56:e6:36:eb:99:59";
        state.controller_host = "192.168.178.243";
        state.controller_id = "621c54d2837c97f931e7018b75a397ea";
        state.manage_port = 29814;
        state.site_id = "default";
        state.username = "root";
        state.config_version = 1;
        state.sequence_id = 2;
        state.updated_at = 1797020000;

        repo.save(state);

        bool cleared = repo.clear();
        if (!cleared) {
            std::cout << "FAIL: clear() failed" << std::endl;
            failures++;
        } else {
            std::cout << "OK: clear() succeeded" << std::endl;
        }

        // Verify state is gone
        auto load_result = repo.load();
        if (load_result.found) {
            std::cout << "FAIL: load() found state after clear()" << std::endl;
            failures++;
        } else {
            std::cout << "OK: load() correctly returned not found after clear()" << std::endl;
        }
    }

    // === Test 10: Save with wrong controller host ===
    {
        std::cout << "\n=== Test 10: Save with wrong controller host ===" << std::endl;
        std::string path = "/tmp/test_state_10.json";
        cleanup_file(path);

        openomada::persistence::JsonSessionStateRepository repo(
            path,
            openomada::domain::MacAddress("56:e6:36:eb:99:59"),
            "192.168.178.243"
        );

        openomada::lifecycle::ManagedState state;
        state.version = 1;
        state.mac = "56:e6:36:eb:99:59";
        state.controller_host = "192.168.178.244";  // Wrong host
        state.controller_id = "621c54d2837c97f931e7018b75a397ea";
        state.manage_port = 29814;
        state.site_id = "default";
        state.username = "root";
        state.config_version = 1;
        state.sequence_id = 2;
        state.updated_at = 1797020000;

        auto save_result = repo.save(state);
        if (save_result.ok) {
            std::cout << "FAIL: save() succeeded with wrong controller host" << std::endl;
            failures++;
        } else {
            std::cout << "OK: save() correctly rejected wrong controller host: " << save_result.error << std::endl;
        }

        cleanup_file(path);
    }

    std::cout << "\n========================================" << std::endl;
    std::cout << "Total failures: " << failures << std::endl;
    std::cout << "========================================" << std::endl;

    return failures;
}
