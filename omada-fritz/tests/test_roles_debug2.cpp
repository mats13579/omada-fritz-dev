#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#include "openomada/avm/wland_ctl.hpp"

static std::string read_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return "";
    return std::string((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
}

int main() {
    std::string raw = read_file("tests/fixtures/roles.txt");
    std::cout << "Raw size: " << raw.size() << std::endl;

    // We can't call strip_log directly (it's static), but we can check
    // what the roles parser actually sees by adding debug output to the parser.
    // For now, let's just verify the fixture data format.
    std::istringstream iss(raw);
    std::string line;
    int role_count = 0;
    while (std::getline(iss, line)) {
        if (line.find("Role_") != std::string::npos && line.find("(") != std::string::npos) {
            std::cout << "ROLE LINE: [" << line.substr(0, 80) << "..." << std::endl;
            role_count++;
        }
        if (line.find("bssid:") != std::string::npos) {
            std::cout << "FIELD LINE: [" << line.substr(0, 80) << "..." << std::endl;
        }
    }
    std::cout << "Total role lines: " << role_count << std::endl;

    // Now parse and show results
    auto roles = openomada::avm::parse_wland_ctl_roles(raw);
    std::cout << "\nParsed " << roles.size() << " roles:" << std::endl;
    for (size_t i = 0; i < roles.size(); i++) {
        std::cout << "  [" << roles[i].role_id << "] name=[" << roles[i].name
                  << "] band=[" << roles[i].band << "] enabled=" << roles[i].enabled
                  << " state=[" << roles[i].state << "] bssid=[" << roles[i].bssid
                  << "] if=[" << roles[i].if_name << "]" << std::endl;
    }

    return 0;
}
