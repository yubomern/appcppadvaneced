#include <iostream>
#include <thread>
#include <mutex>
#include <map>
#include <atomic>
#include <string>
#include <chrono>
#include <sstream>
#include <algorithm>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#include <cctype>
#define SOCKET int
#define INVALID_SOCKET -1
#define closesocket close
#endif

struct ClientStatus {
    std::string id;
    bool alarmed;
    std::chrono::system_clock::time_point lastUpdate;
};

#pragma once
#pragma once
#include <iostream>
#include <string>
#include <vector>

#if defined (_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else  
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif 

class MqttSimpleClient {
private:
    std::string host_;
    int port_;
#if defined (_WIN32)
    SOCKET sock_;
#else 
    int sock_;
#endif 
    bool connected_;

public:
    MqttSimpleClient(const std::string& host, int port)
        : host_(host), port_(port), sock_(INVALID_SOCKET), connected_(false) {
    }

    ~MqttSimpleClient() { disconnect(); }

    bool connectToServer(const std::string& clientId = "cppClient") {
        if (connected_) return true;
#if defined (_WIN32)
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            std::cerr << "[MQTT] WSAStartup failed\n";
            return false;
        }
#endif

        sock_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock_ == INVALID_SOCKET) {
            std::cerr << "[MQTT] socket() failed\n";
#if defined (_WIN32)
            WSACleanup();
#endif
            return false;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port_);
        inet_pton(AF_INET, host_.c_str(), &addr.sin_addr);

        if (::connect(sock_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
            std::cerr << "[MQTT] connect() failed to " << host_ << ":" << port_ << "\n";
#if defined (_WIN32)  
            closesocket(sock_);
            WSACleanup();
#else 
            close(sock_);
#endif
            return false;
        }

        connected_ = true;
        std::cout << "[MQTT] Connected to broker " << host_ << ":" << port_ << "\n";

        // Minimal CONNECT packet
        std::string clientIdPayload = "\x00\x04MQTT\x04\x02\x00\x3C";
        clientIdPayload += '\x00';
        clientIdPayload += static_cast<char>(clientId.size());
        clientIdPayload += clientId;

        std::vector<uint8_t> packet;
        packet.push_back(0x10); // CONNECT
        packet.push_back((uint8_t)clientIdPayload.size());
        packet.insert(packet.end(), clientIdPayload.begin(), clientIdPayload.end());
        send(sock_, (const char*)packet.data(), packet.size(), 0);

        std::cout << "[MQTT] CONNECT sent\n";
        return true;
    }

    bool publish(const std::string& topic, const std::string& payload) {
        if (!connected_) return false;

        std::vector<uint8_t> pkt;
        pkt.push_back(0x30); // PUBLISH
        std::string msg;
        msg.push_back(0x00);
        msg.push_back(static_cast<char>(topic.size()));
        msg += topic;
        msg += payload;
        pkt.push_back((uint8_t)msg.size());
        pkt.insert(pkt.end(), msg.begin(), msg.end());

        send(sock_, (const char*)pkt.data(), pkt.size(), 0);
        std::cout << "[MQTT] Published topic=" << topic << " payload=" << payload << "\n";
        return true;
    }

    void disconnect() {
        if (!connected_) return;
#if defined (_WIN32) 
        closesocket(sock_);
        WSACleanup();
#else 
        close(sock_);
#endif
        connected_ = false;
        std::cout << "[MQTT] Disconnected\n";
    }
};


// Optional UI notification (dummy for cross-platform)
#ifdef _WIN32
#include <windows.h>
HWND g_hwnd = nullptr;
#define WM_TAST_UPDATE (WM_USER + 1)
#else
#define g_hwnd nullptr
#endif

class CommandServer {
public:
    CommandServer(int port, std::unique_ptr<MqttSimpleClient>& mqttClient)
        : port_(port), mqtt_(mqttClient), stopFlag_(false) {
    }

    void start() {
        stopFlag_.store(false);
        serverThread_ = std::thread(&CommandServer::serverLoop, this);
    }

    void stop() {
        stopFlag_.store(true);
        triggerAcceptBreak();
        if (serverThread_.joinable()) serverThread_.join();
    }

    std::map<std::string, ClientStatus> snapshot() {
        std::lock_guard<std::mutex> lk(mu_);
        return statuses_;
    }

private:
    int port_;
    std::atomic<bool> stopFlag_;
    std::thread serverThread_;
    std::mutex mu_;
    std::map<std::string, ClientStatus> statuses_;
    SOCKET listenSock_ = INVALID_SOCKET;
    std::unique_ptr<MqttSimpleClient>& mqtt_;

    void triggerAcceptBreak() {
        SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
        if (s == INVALID_SOCKET) return;
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons((u_short)port_);
        inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
        connect(s, (sockaddr*)&a, sizeof(a));
        closesocket(s);
    }

    void serverLoop() {
#ifdef _WIN32
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            std::cerr << "[CMD-SRV] WSAStartup failed\n";
            return;
        }
#endif
        listenSock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listenSock_ == INVALID_SOCKET) {
            std::cerr << "[CMD-SRV] socket() failed\n";
#ifdef _WIN32
            WSACleanup();
#endif
            return;
        }

        sockaddr_in bindAddr{};
        bindAddr.sin_family = AF_INET;
        bindAddr.sin_port = htons((u_short)port_);
        bindAddr.sin_addr.s_addr = htonl(INADDR_ANY);

        int yes = 1;
        setsockopt(listenSock_, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));

        if (bind(listenSock_, (sockaddr*)&bindAddr, sizeof(bindAddr)) < 0) {
            std::cerr << "[CMD-SRV] bind failed\n";
            closesocket(listenSock_);
#ifdef _WIN32
            WSACleanup();
#endif
            return;
        }

        if (listen(listenSock_, SOMAXCONN) < 0) {
            std::cerr << "[CMD-SRV] listen failed\n";
            closesocket(listenSock_);
#ifdef _WIN32
            WSACleanup();
#endif
            return;
        }

        std::cout << "[CMD-SRV] Listening on port " << port_ << "\n";

        while (!stopFlag_.load()) {
            sockaddr_in clientAddr{};
            socklen_t addrlen = sizeof(clientAddr);
            SOCKET client = accept(listenSock_, (sockaddr*)&clientAddr, &addrlen);
            if (client == INVALID_SOCKET) {
                if (stopFlag_.load()) break;
                std::cerr << "[CMD-SRV] accept failed\n";
                continue;
            }
            std::thread(&CommandServer::handleClient, this, client).detach();
        }

        closesocket(listenSock_);
        listenSock_ = INVALID_SOCKET;
#ifdef _WIN32
        WSACleanup();
#endif
        std::cout << "[CMD-SRV] Server stopped\n";
    }

    void handleClient(SOCKET client) {
        char buf[512];
        int r = recv(client, buf, (int)sizeof(buf) - 1, 0);
        if (r > 0) {
            buf[r] = '\0';
            std::string cmd(buf);
            trim(cmd);
            processCommand(cmd);
        }
        closesocket(client);
    }

    static void trim(std::string& s) {
        size_t a = s.find_first_not_of(" \r\n\t");
        if (a == std::string::npos) { s.clear(); return; }
        size_t b = s.find_last_not_of(" \r\n\t");
        s = s.substr(a, b - a + 1);
    }

    void processCommand(const std::string& cmd) {
        std::string id, action;
        size_t pid = cmd.find("ID:");
        size_t pcmd = cmd.find("CMD:");
        if (pid == std::string::npos || pcmd == std::string::npos) return;

        id = extractValue(cmd, pid + 3);
        action = extractValue(cmd, pcmd + 4);

#ifdef _WIN32
        bool alarm = (_stricmp(action.c_str(), "ALARM") == 0);
#else
        bool alarm = (strcasecmp(action.c_str(), "ALARM") == 0);
#endif
        if (!alarm && _stricmp(action.c_str(), "NOTALARM") != 0 && _stricmp(action.c_str(), "OK") != 0)
            return;

        {
            std::lock_guard<std::mutex> lk(mu_);
            ClientStatus cs;
            cs.id = id;
            cs.alarmed = alarm;
            cs.lastUpdate = std::chrono::system_clock::now();
            statuses_[id] = cs;
        }

#ifdef _WIN32
        if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);
#endif

        std::ostringstream oss;
        oss << "{ \"id\": \"" << id << "\", \"alarmed\": " << (alarm ? "true" : "false") << " }";
        try { mqtt_.get()->publish("devices/status", oss.str()); }
        catch (...) {}

        std::cout << "[CMD] processed ID=" << id << " alarm=" << (alarm ? "YES" : "NO") << "\n";
    }

    static std::string extractValue(const std::string& s, size_t start) {
        size_t p = s.find(';', start);
        if (p == std::string::npos) p = s.size();
        std::string v = s.substr(start, p - start);
        size_t a = v.find_first_not_of(" \r\n\t");
        if (a == std::string::npos) return "";
        size_t b = v.find_last_not_of(" \r\n\t");
        return v.substr(a, b - a + 1);
    }
};
