// eqmx_server.cpp
// Build (Linux):
//   g++ -std=c++17 eqmx_server.cpp -pthread -o eqmx_server
// Run:
//   sudo ./eqmx_server
//
// Requires: crow_all.h in include path (https://github.com/ipkn/crow/releases)

#include "crow_all.h"
#include <iostream>
#include <thread>
#include <mutex>
#include <deque>
#include <vector>
#include <sstream>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <algorithm>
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

// Helpers for cross-platform socket close
inline void close_socket(sock_t s) {
#if defined(_WIN32)
    closesocket(s);
#else
    close(s);
#endif
}

// Globals
std::mutex msg_mutex;
std::mutex clients_mutex;
std::deque<std::string> messages;
std::vector<sock_t> clients;

constexpr int MAX_CLIENTS = 32;

// Config
struct Config {
    std::string broker = "127.0.0.1";
    int broker_port = 1883;
    std::string client_id = "eqmx_default_client";
    std::string topic_prefix = "device";
    int web_port = 18084;
    std::string sender_user, sender_pass;
    std::string receiver_user, receiver_pass;
} cfg;

// Very small INI parser (sufficient for your format)
void load_config(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return;
    std::string line, section;
    while (std::getline(f, line)) {
        // trim
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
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

        if (section == "conf_glob") {
            if (key == "broker") cfg.broker = val;
            else if (key == "broker_port") cfg.broker_port = std::stoi(val);
            else if (key == "client_id") cfg.client_id = val;
            else if (key == "topic_prefix") cfg.topic_prefix = val;
            else if (key == "web_port") cfg.web_port = std::stoi(val);
        }
        else if (section == "sender") {
            if (key == "username") cfg.sender_user = val;
            else if (key == "login") cfg.sender_pass = val;
        }
        else if (section == "receiver") {
            if (key == "username") cfg.receiver_user = val;
            else if (key == "login") cfg.receiver_pass = val;
        }
    }
}

// --- Socket server (accepts raw TCP clients on cfg.broker_port) ---
void socket_server_thread() {
#if defined(_WIN32)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return;
    }
#endif

    sock_t server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket failed");
        return;
    }

    int opt = 1;
#if defined(_WIN32)
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(cfg.broker_port);

    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind failed (try sudo)");
        close_socket(server_fd);
        return;
    }

    listen(server_fd, MAX_CLIENTS);
    {
        std::lock_guard<std::mutex> lock(msg_mutex);
        messages.push_front("[SERVER] EQMX Socket server listening on port " + std::to_string(cfg.broker_port));
    }
    std::cout << "📡 EQMX Socket server listening on port " << cfg.broker_port << "...\n";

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
        if (activity < 0) {
            // select error
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // New connection
        if (FD_ISSET(server_fd, &readfds)) {
            sock_t new_socket = accept(server_fd, nullptr, nullptr);
            if (new_socket >= 0) {
                {
                    std::lock_guard<std::mutex> lock(clients_mutex);
                    if ((int)clients.size() < MAX_CLIENTS) {
                        clients.push_back(new_socket);
                        std::lock_guard<std::mutex> lg(msg_mutex);
                        messages.push_front("[SERVER] New EQMX client connected.");
                    }
                    else {
                        close_socket(new_socket);
                    }
                }
            }
        }

        // Existing clients
        std::vector<sock_t> to_remove;
        {
            std::lock_guard<std::mutex> lock(clients_mutex);
            for (auto sd : clients) {
                if (FD_ISSET(sd, &readfds)) {
                    memset(buffer, 0, sizeof(buffer));
                    int valread = recv(sd, buffer, sizeof(buffer) - 1, 0);
                    if (valread <= 0) {
                        // disconnected
                        to_remove.push_back(sd);
                    }
                    else {
                        std::string msg(buffer, buffer + valread);
                        {
                            std::lock_guard<std::mutex> lg(msg_mutex);
                            messages.push_front("[RECEIVED] " + msg);
                        }
                        std::cout << "[EQMX RECEIVED] " << msg << std::endl;
                    }
                }
            }

            // remove closed sockets
            for (auto sd : to_remove) {
                close_socket(sd);
                clients.erase(std::remove(clients.begin(), clients.end(), sd), clients.end());
                std::lock_guard<std::mutex> lg(msg_mutex);
                messages.push_front("[SERVER] A client disconnected.");
            }
        } // clients_mutex
    } // while
}

// Send data to all connected clients (thread-safe)
void socket_send_to_all(const std::string& msg) {
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (auto sd : clients) {
        if (sd >= 0) {
            send(sd, msg.c_str(), (int)msg.size(), 0);
        }
    }
}

// Helper: verify sender credentials
bool check_sender_auth(const crow::json::rvalue& fields) {
    if (!fields) return false;
    if (!fields.has("username") || !fields.has("login")) return false;
    std::string u = fields["username"].s();
    std::string p = fields["login"].s();
    return (u == cfg.sender_user && p == cfg.sender_pass);
}

int main() {
    // load config
    load_config("conf_glob.ini");

    // start socket server
    std::thread(socket_server_thread).detach();

    // Start Crow app
    crow::SimpleApp app;
    crow::mustache::set_base("./templates");

    // Serve static html files (reads from templates folder)
    CROW_ROUTE(app, "/sender")([]() {
        std::ifstream t("sender_app.html");
        std::stringstream ss; ss << t.rdbuf();
        return ss.str();
        });

    CROW_ROUTE(app, "/receiver")([]() {
        std::ifstream t("homerecever.html");
        std::stringstream ss; ss << t.rdbuf();
        return ss.str();
        });

    CROW_ROUTE(app, "/dashboard")([]() {
        std::ifstream t("homedashboard.html");
        std::stringstream ss; ss << t.rdbuf();
        return ss.str();
        });

    // messages endpoint: returns JSON array of recent messages
    CROW_ROUTE(app, "/messages")([]() {
        crow::json::wvalue out;
        std::lock_guard<std::mutex> lock(msg_mutex);
        // return up to 200 recent messages
        int idx = 0;
        out = crow::json::wvalue::list();
        for (auto& m : messages) {
            out[idx++] = m;
            if (idx >= 200) break;
        }
        return out;
        });

    // clients count endpoint
    CROW_ROUTE(app, "/clients")([]() {
        crow::json::wvalue out;
        std::lock_guard<std::mutex> lock(clients_mutex);
        out["count"] = (int)clients.size();
        return out;
        });

    // Sender POST -> /send (requires username + login + payload fields)
    CROW_ROUTE(app, "/send").methods("POST"_method)
        ([](const crow::request& req) {
        auto fields = crow::json::load(req.body);
        if (!fields) return crow::response(400, "Invalid JSON");

        if (!check_sender_auth(fields)) {
            return crow::response(403, "Invalid sender credentials");
        }

        // Accept fields: IDCodeAppariel, IDClient, arg, IDPARTITION
        std::string id = fields.has("IDCodeAppariel") ? fields["IDCodeAppariel"].s() : std::string("");
        std::string client = fields.has("IDClient") ? fields["IDClient"].s() : std::string("");
        std::string cmd = fields.has("arg") ? fields["arg"].s() : std::string("");
        std::string partition = fields.has("IDPARTITION") ? fields["IDPARTITION"].s() : std::string("");

        std::ostringstream payload;
        payload << "{"
            << "\"Device\":\"" << id << "\","
            << "\"Client\":\"" << client << "\","
            << "\"Command\":\"" << cmd << "\","
            << "\"Partition\":\"" << partition << "\"}";

        std::string p = payload.str();
        socket_send_to_all(p);

        {
            std::lock_guard<std::mutex> lock(msg_mutex);
            messages.push_front("[SENT] " + p);
        }

        std::cout << "[EQMX SENT] " << p << std::endl;
        return crow::response(200, "Message Sent");
            });

    // Quick login endpoint (for receiver if you want credential check)
    CROW_ROUTE(app, "/login").methods("POST"_method)
        ([](const crow::request& req) {
        auto fields = crow::json::load(req.body);
        if (!fields) return crow::response(400, "Invalid JSON");

        std::string user = fields.has("username") ? fields["username"].s() : std::string("");
        std::string pass = fields.has("login") ? fields["login"].s() : std::string("");

        crow::json::wvalue out;
        if ((user == cfg.receiver_user && pass == cfg.receiver_pass) ||
            (user == cfg.sender_user && pass == cfg.sender_pass)) {
            out["ok"] = true;
            out["msg"] = "ok";
        }
        else {
            out["ok"] = false;
            out["msg"] = "invalid credentials";
        }
        return crow::response{ out };
            });

    std::cout << "🌐 Web dashboard running on port " << cfg.web_port << " (open /sender /receiver /dashboard)\n";
    app.port(cfg.web_port).multithreaded().run();
    return 0;
}
