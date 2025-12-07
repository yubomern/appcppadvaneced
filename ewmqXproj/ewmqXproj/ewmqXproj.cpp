// emqx_server.cpp
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <thread>
#include <mutex>
#include <vector>
#include <deque>
#include <string>
#include <sstream>
#include <iostream>
#include <atomic>
#include <fstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <boost/asio.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/core.hpp>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

#pragma comment(lib, "ws2_32.lib")

// ------------------- Global -------------------
struct ClientInfo {
    int id;
    std::string ip;
    int port;
    SOCKET sock;
};

std::vector<ClientInfo> g_clients;
std::mutex g_clients_mutex;

std::deque<std::string> g_logs;
std::mutex g_logs_mutex;

std::atomic<bool> g_running{ true };

// ------------------- Helpers -------------------
void add_log(const std::string& msg) {
    std::lock_guard<std::mutex> lk(g_logs_mutex);
    auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::ostringstream oss;
    tm tt;
    //oss << "[" << std::put_time(localtime_s(&t,&tt), "%H:%M:%S") << "] " << msg;
    oss << msg << "\n";
    g_logs.push_back(oss.str());
    if (g_logs.size() > 100) g_logs.pop_front();
    std::cout << oss.str() << std::endl;
}

// ------------------- MQTT Helpers -------------------
// Simple CONNECT packet for MQTT 3.1.1
void mqtt_connect(ClientInfo& c, const std::string& username, const std::string& password) {
    unsigned char packet[128];
    int pos = 0;

    // Fixed header: CONNECT
    packet[pos++] = 0x10; // CONNECT
    packet[pos++] = 0;    // Remaining length placeholder

    // Variable header
    packet[pos++] = 0x00; packet[pos++] = 0x04; // Protocol Name length
    packet[pos++] = 'M'; packet[pos++] = 'Q'; packet[pos++] = 'T'; packet[pos++] = 'T';
    packet[pos++] = 0x04; // Protocol Level 4
    packet[pos++] = 0xC2; // Connect Flags (username + password + clean session)
    packet[pos++] = 0x00; packet[pos++] = 0x3C; // Keep Alive 60s

    // Payload: Client ID
    std::string client_id = "CPPClient" + std::to_string(c.id);
    packet[pos++] = 0x00; packet[pos++] = (unsigned char)client_id.size();
    for (auto ch : client_id) packet[pos++] = ch;

    // Payload: username
    packet[pos++] = 0x00; packet[pos++] = (unsigned char)username.size();
    for (auto ch : username) packet[pos++] = ch;

    // Payload: password
    packet[pos++] = 0x00; packet[pos++] = (unsigned char)password.size();
    for (auto ch : password) packet[pos++] = ch;

    packet[1] = pos - 2; // Set remaining length

    send(c.sock, (char*)packet, pos, 0);
    add_log("Client " + std::to_string(c.id) + " CONNECT sent");
}

// Simple PUBLISH packet
void mqtt_publish(ClientInfo& c, const std::string& topic, const std::string& message) {
    int len = (int)(topic.size() + message.size() + 5);
    std::vector<unsigned char> packet(len);

    int pos = 0;
    packet[pos++] = 0x30; // PUBLISH
    packet[pos++] = (unsigned char)(len - 2);

    // Topic
    packet[pos++] = 0x00; packet[pos++] = (unsigned char)topic.size();
    for (auto ch : topic) packet[pos++] = ch;

    // Message
    for (auto ch : message) packet[pos++] = ch;

    send(c.sock, (char*)packet.data(), pos, 0);
    add_log("Client " + std::to_string(c.id) + " PUBLISH to " + topic + ": " + message);
}

// ------------------- Client Thread -------------------
void client_thread_proc(ClientInfo c, const std::string& username, const std::string& password) {
    sockaddr_in serv{};
    serv.sin_family = AF_INET;
    inet_pton(AF_INET, c.ip.c_str(), &serv.sin_addr);
    serv.sin_port = htons(c.port);

    c.sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(c.sock, (sockaddr*)&serv, sizeof(serv)) == SOCKET_ERROR) {
        add_log("Client " + std::to_string(c.id) + " failed to connect");
        closesocket(c.sock);
        return;
    }
    add_log("Client " + std::to_string(c.id) + " connected");

    mqtt_connect(c, username, password);

    {
        std::lock_guard<std::mutex> lk(g_clients_mutex);
        g_clients.push_back(c);
    }

    char buf[512];
    while (g_running) {
        int bytes = recv(c.sock, buf, sizeof(buf) - 1, 0);
        if (bytes <= 0) break;
        buf[bytes] = '\0';
        add_log("Client " + std::to_string(c.id) + " received: " + std::string(buf));
    }

    closesocket(c.sock);
    add_log("Client " + std::to_string(c.id) + " disconnected");

    std::lock_guard<std::mutex> lk(g_clients_mutex);
    g_clients.erase(std::remove_if(g_clients.begin(), g_clients.end(),
        [&](const ClientInfo& x) { return x.id == c.id; }), g_clients.end());
}

// ------------------- HTTP Server -------------------
void http_thread() {
    using namespace boost::asio;
    using namespace boost::beast;
    io_context ioc{ 1 };
    ip::tcp::acceptor acceptor{ ioc, ip::tcp::endpoint(ip::tcp::v4(), 8082) };
    add_log("HTTP server listening on port 8082");

    while (g_running) {
        ip::tcp::socket socket{ ioc };
        boost::system::error_code ec;
        acceptor.accept(socket, ec);
        if (ec) continue;

        beast::flat_buffer buffer;
        http::request<http::string_body> req;
        http::read(socket, buffer, req, ec);
        if (ec) continue;

        http::response<http::string_body> res{ http::status::ok, req.version() };
        res.set(http::field::server, "C++ EMQX");
        res.keep_alive(req.keep_alive());

        if (req.method() == http::verb::get && req.target() == "/status") {
            std::ostringstream oss;
            oss << "{ \"active_clients\": [";
            {
                std::lock_guard<std::mutex> lk(g_clients_mutex);
                for (auto& c : g_clients) {
                    oss << "{ \"id\": " << c.id << ", \"ip\":\"" << c.ip << "\", \"port\":" << c.port << "},";
                }
            }
            oss << "], \"logs\": [";
            {
                std::lock_guard<std::mutex> lk(g_logs_mutex);
                for (auto& l : g_logs) oss << "\"" << l << "\",";
            }
            oss << "]}";
            res.set(http::field::content_type, "application/json");
            res.body() = oss.str();
        }
        else if (req.method() == http::verb::post && req.target() == "/send") {
            std::string body = req.body();
            int client_id = 0;
            std::string topic, message;

            auto id_pos = body.find("\"client_id\":");
            if (id_pos != std::string::npos) client_id = std::stoi(body.substr(id_pos + 12));
            auto topic_pos = body.find("\"topic\":\"");
            if (topic_pos != std::string::npos) {
                auto end = body.find("\"", topic_pos + 9);
                topic = body.substr(topic_pos + 9, end - (topic_pos + 9));
            }
            auto msg_pos = body.find("\"message\":\"");
            if (msg_pos != std::string::npos) {
                auto end = body.find("\"", msg_pos + 11);
                message = body.substr(msg_pos + 11, end - (msg_pos + 11));
            }

            bool found = false;
            {
                std::lock_guard<std::mutex> lk(g_clients_mutex);
                for (auto& c : g_clients) {
                    if (c.id == client_id) {
                        mqtt_publish(c, topic, message);
                        found = true;
                        break;
                    }
                }
            }
            res.set(http::field::content_type, "application/json");
            res.body() = found ? "{\"status\":\"ok\"}" : "{\"status\":\"client_not_found\"}";
        }
        else {
            std::ifstream f("index.html");
            std::ostringstream html;
            html << f.rdbuf();
            res.set(http::field::content_type, "text/html");
            res.body() = html.str();
        }

        res.prepare_payload();
        http::write(socket, res, ec);
    }
}

// ------------------- Main -------------------
int main() {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    add_log("Starting C++ EMQX client manager...");

    // Start HTTP server
    std::thread(http_thread).detach();

    // Example: start 2 clients connecting to localhost:1883
    for (int i = 1; i <= 2; ++i) {
        ClientInfo c{ i, "127.0.0.1", 1883, INVALID_SOCKET };
        std::thread(client_thread_proc, c, "emqx_user", "mysecret").detach();
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    // Keep running
    std::string dummy;
    std::cout << "Press Enter to exit...\n";
    std::getline(std::cin, dummy);
    g_running = false;
    std::this_thread::sleep_for(std::chrono::seconds(1));
    WSACleanup();
    return 0;
}
