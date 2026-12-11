#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "openomada/avm/wland_ctl.hpp"

static std::string read_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return "";
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
}

int main() {
    std::string roles_raw = read_file("tests/fixtures/roles.txt");
    std::cout << "=== Raw roles (first 500 chars) ===" << std::endl;
    std::cout << roles_raw.substr(0, 500) << std::endl;
    std::cout << "=== End raw ===" << std::endl;

    // Manually strip and show what the parser sees
    std::istringstream iss(roles_raw);
    std::string line;
    while (std::getline(iss, line)) {
        // Strip log prefix manually
        size_t wland = line.find("wland_ctl[");
        std::string stripped = line;
        if (wland != std::string::npos) {
            size_t info = line.find("[INFO]", wland);
            if (info != std::string::npos) {
                size_t colon = line.find(": ", info);
                if (colon != std::string::npos) {
                    std::string rest = line.substr(colon + 2);
                    size_t start = rest.find_first_not_of(" \t");
                    if (start != std::string::npos) {
                        stripped = rest.substr(start);
                    }
                }
            }
        }
        // Show stripped lines that contain role data
        if (stripped.find("Role_") != std::string::npos ||
            stripped.find("bssid:") != std::string::npos ||
            stripped.find("if_name:") != std::string::npos ||
            stripped.find("opmode:") != std::string::npos ||
            stripped.find("state:") != std::string::npos ||
            stripped.find("band:") != std::string::npos ||
            stripped.find("mac:") != std::string::npos) {
            std::cout << "STRIPPED: [" << stripped << "]" << std::endl;
        }
    }

    return 0;
}
