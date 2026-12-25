#pragma once
#include <mysql.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>
#ifdef _WIN32
#include <windows.h>
#endif

class Database {
    MYSQL* connection_ = nullptr;
public:
    Database() = default;
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    ~Database() { if (connection_) mysql_close(connection_); }

    bool connect(const char* executable) {
        namespace fs = std::filesystem;
        fs::path directory = fs::absolute(executable).parent_path();
#ifdef _WIN32
        wchar_t buffer[32768]{};
        const auto length = GetModuleFileNameW(nullptr, buffer, 32768);
        if (length && length < 32768) directory = fs::path(buffer).parent_path();
#endif
        auto path = directory / "server_mysql.ini";
        if (!fs::exists(path)) path = directory / "server.mysql.ini";
        std::ifstream input(path);
        if (!input) {
            std::cerr << "[MySQL] Configuration missing: " << path << std::endl;
            return false;
        }
        auto trim = [](std::string value) {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) return std::string{};
            return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
        };
        std::unordered_map<std::string, std::string> config;
        std::string line;
        while (std::getline(input, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
            const auto equal = line.find('=');
            if (equal != std::string::npos) config[trim(line.substr(0, equal))] = trim(line.substr(equal + 1));
        }
        if (config["host"].empty() || config["user"].empty() || config["database"].empty()) {
            std::cerr << "[MySQL] Missing host, user or database." << std::endl;
            return false;
        }
        unsigned int port = 3306;
        try {
            if (!config["port"].empty()) {
                std::size_t parsed = 0;
                const auto value = std::stoul(config["port"], &parsed);
                if (parsed != config["port"].size() || value == 0 || value > 65535) throw 0;
                port = static_cast<unsigned int>(value);
            }
        } catch (...) {
            std::cerr << "[MySQL] Invalid port." << std::endl;
            return false;
        }
        std::cout << "[MySQL] Connecting to " << config["host"] << ':' << port << " / " << config["database"] << "..." << std::endl;
        connection_ = mysql_init(nullptr);
        if (!connection_) return false;
        unsigned int timeout = 5;
        mysql_options(connection_, MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
        mysql_options(connection_, MYSQL_SET_CHARSET_NAME, "utf8mb4");
        const auto pluginDirectory = (directory / "plugins").string();
        if (fs::exists(directory / "plugins"))
            mysql_options(connection_, MYSQL_PLUGIN_DIR, pluginDirectory.c_str());
        if (!mysql_real_connect(connection_, config["host"].c_str(), config["user"].c_str(),
            config["password"].c_str(), config["database"].c_str(), port, nullptr, 0)) {
            std::cerr << "[MySQL] Connection failed (error " << mysql_errno(connection_) << ")." << std::endl;
            return false;
        }
        std::cout << "[MySQL] Connected successfully. Server version: " << mysql_get_server_info(connection_) << std::endl;
        return true;
    }
};
