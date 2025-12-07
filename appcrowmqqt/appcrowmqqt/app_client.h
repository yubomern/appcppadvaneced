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
