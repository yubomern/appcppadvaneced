#pragma once
// eqmx_server.cpp
// g++ -std=c++17 eqmx_server.cpp -pthread -o eqmx_server
// sudo ./eqmx_server

#include "crow_all.h"
#include <iostream>
#include <thread>
#include <mutex>
#include <deque>
#include <vector>
#include <sstream>
#include <fstream>
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <cmath>

#if defined(_WIN32)
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#pragma comment(lib, "Ws2_32.lib")
using sock_t = SOCKET;
#else
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
using sock_t = int;
#endif

inline void close_socket(sock_t s) {
#if defined(_WIN32)
    closesocket(s);
#else
    close(s);
#endif
}

// Global shared containers
std::mutex msg_mutex;
std::mutex clients_mutex;
std::deque<std::string> messages;
std::vector<sock_t> clients;
constexpr int MAX_CLIENTS = 32;

// EQMX configuration
struct Config {
    std::string broker = "127.0.0.1";
    int broker_port = 1883;
    std::string client_id = "eqmx_default";
    int web_port = 8080;
    std::string sender_user = "sdkf1";
    std::string sender_pass = "SdkF1sdkf1";
    std::string receiver_user = "eqmx";
    std::string receiver_pass = "eqmx";
} cfg;

// Minimal INI parser
void load_config(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line, section;
    while (std::getline(f, line)) {
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        key.erase(0, key.find_first_not_of(" \t"));
        key.erase(key.find_last_not_of(" \t") + 1);
        val.erase(0, val.find_first_not_of(" \t"));
        val.erase(val.find_last_not_of(" \t") + 1);
        if (key == "broker_port") cfg.broker_port = std::stoi(val);
        else if (key == "web_port") cfg.web_port = std::stoi(val);
        else if (key == "sender_user") cfg.sender_user = val;
        else if (key == "sender_pass") cfg.sender_pass = val;
    }
}

// Simple utility to send to all EQMX clients
void socket_send_to_all(const std::string& msg) {
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (auto sd : clients) {
        if (sd >= 0) send(sd, msg.c_str(), (int)msg.size(), 0);
    }
}

// EQMX Command interpreter (no DB)
std::string process_eqmx_command(const std::string& json_msg) {
    crow::json::rvalue data = crow::json::load(json_msg);
    if (!data) return "{\"status\":\"error\",\"msg\":\"invalid json\"}";

    std::string device = data.has("Device") ? data["Device"].s() : std::string("");
    std::string client = data.has("Client") ? data["Client"].s() : std::string("");
    std::string cmd = data.has("Command") ? data["Command"].s() : std::string("");
    std::string partition = data.has("Partition") ? data["Partition"].s() : std::string("");

    // Example interpretation similar to your old METHODE()
    std::string response;
    if (cmd == "1000") response = "GET_PARTITIONS_PARAM OK";
    else if (cmd == "1010") response = "GET_PARTITIONS_STATUS OK";
    else if (cmd == "1300") response = "Partition stay armed";
    else if (cmd == "1310") response = "Partition disarmed";
    else if (cmd == "2400") response = "DEVICE STATUS OK";
    else if (cmd == "3000") response = "ZONE PARAM OK";
    else response = "UNKNOWN CMD";

    std::ostringstream out;
    out << "{\"device\":\"" << device << "\",\"client\":\"" << client
        << "\",\"cmd\":\"" << cmd << "\",\"response\":\"" << response << "\"}";
    return out.str();
}

// EQMX Socket server thread
void socket_server_thread() {
#if defined(_WIN32)
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    sock_t server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) { perror("socket failed"); return; }
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(cfg.broker_port);

    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind failed"); close_socket(server_fd); return;
    }
    listen(server_fd, MAX_CLIENTS);

    std::cout << "📡 EQMX Socket listening on port " << cfg.broker_port << "...\n";

    fd_set readfds;
    char buffer[2048];
    while (true) {
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);
        sock_t max_sd = server_fd;

        {
            std::lock_guard<std::mutex> lock(clients_mutex);
            for (auto sd : clients) {
                FD_SET(sd, &readfds);
                if (sd > max_sd) max_sd = sd;
            }
        }

        int activity = select((int)max_sd + 1, &readfds, nullptr, nullptr, nullptr);
        if (activity < 0) continue;

        // new connection
        if (FD_ISSET(server_fd, &readfds)) {
            sock_t new_socket = accept(server_fd, nullptr, nullptr);
            if (new_socket >= 0) {
                std::lock_guard<std::mutex> lock(clients_mutex);
                clients.push_back(new_socket);
                std::cout << "[EQMX] new client connected\n";
            }
        }

        // existing clients
        std::vector<sock_t> to_remove;
        {
            std::lock_guard<std::mutex> lock(clients_mutex);
            for (auto sd : clients) {
                if (FD_ISSET(sd, &readfds)) {
                    memset(buffer, 0, sizeof(buffer));
                    int valread = recv(sd, buffer, sizeof(buffer) - 1, 0);
                    if (valread <= 0) {
                        to_remove.push_back(sd);
                        continue;
                    }
                    std::string msg(buffer, buffer + valread);
                    std::cout << "[EQMX RECEIVED] " << msg << std::endl;

                    // interpret EQMX message
                    std::string resp = process_eqmx_command(msg);
                    send(sd, resp.c_str(), (int)resp.size(), 0);

                    {
                        std::lock_guard<std::mutex> lg(msg_mutex);
                        messages.push_front("[RECEIVED] " + msg);
                    }
                }
            }

            for (auto sd : to_remove) {
                close_socket(sd);
                clients.erase(std::remove(clients.begin(), clients.end(), sd), clients.end());
            }
        }
    }
}

// Auth helper
bool check_sender_auth(const crow::json::rvalue& fields) {
    return fields.has("username") && fields.has("login") &&
        fields["username"].s() == cfg.sender_user &&
        fields["login"].s() == cfg.sender_pass;
}

int main() {
    load_config("conf_glob.ini");
    std::thread(socket_server_thread).detach();

    crow::SimpleApp app;
    crow::mustache::set_base("./templates");

    CROW_ROUTE(app, "/send").methods("POST"_method)
        ([](const crow::request& req) {
        auto fields = crow::json::load(req.body);
        if (!fields) return crow::response(400, "Invalid JSON");
        if (!check_sender_auth(fields)) return crow::response(403, "Invalid credentials");

        std::string id = fields.has("IDCodeAppariel") ? fields["IDCodeAppariel"].s() : std::string("");
        std::string client = fields.has("IDClient") ? fields["IDClient"].s() : std::string("");
        std::string cmd = fields.has("arg") ? fields["arg"].s() : std::string("");
        std::string partition = fields.has("IDPARTITION") ? fields["IDPARTITION"].s() : std::string("");

        std::ostringstream payload;
        payload << "{\"Device\":\"" << id << "\",\"Client\":\"" << client
            << "\",\"Command\":\"" << cmd << "\",\"Partition\":\"" << partition << "\"}";

        socket_send_to_all(payload.str());
        {
            std::lock_guard<std::mutex> lock(msg_mutex);
            messages.push_front("[SENT] " + payload.str());
        }
        std::cout << "[EQMX SENT] " << payload.str() << std::endl;
        return crow::response(200, "Sent");
            });

    CROW_ROUTE(app, "/messages")([] {
        crow::json::wvalue out = crow::json::wvalue::list();
        std::lock_guard<std::mutex> lock(msg_mutex);
        int i = 0;
        for (auto& m : messages) {
            out[i++] = m;
            if (i > 200) break;
        }
        return out;
        });

    std::cout << "🌐 Web dashboard on port " << cfg.web_port << std::endl;
    app.port(cfg.web_port).multithreaded().run();
    return 0;
}
