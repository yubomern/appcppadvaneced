// mqqcapp.cpp : Ce fichier contient la fonction 'main'. L'exécution du programme commence et se termine à cet endroit.
//

// Appvb.cpp  -- single-file demo: Task GUI + minimal MQTT client + TCP command server
// No external libs. Uses WinSock2 and plain Win32 GDI.
// Build on Visual Studio (linker: Ws2_32.lib, gdi32.lib, user32.lib)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <mutex>
#include <thread>
#include <atomic>
#include <chrono>
#include <sstream>
#include <map>
#include <iomanip>
#include <array>

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

// *--- your Task and TaskManager headers (assumed present) ---*
#include "Task.hpp"
#include "TaskManager.hpp"

// ---------- constants / globals ----------
static const wchar_t* CLASS_NAME = L"MultithreadStatusWindow";
static HWND g_hwnd = nullptr;
static std::unique_ptr<TaskManager> g_taskManager;

// Custom message from tasks to UI to repaint
#ifndef WM_TAST_UPDATE
#define WM_TAST_UPDATE (WM_USER + 101)
#endif

// ---------- Minimal MQTT client using WinSock (MQTT 3.1.1: CONNECT, PUBLISH, DISCONNECT) ----------
class MqttSimpleClient {
public:
    MqttSimpleClient(const std::string& host, int port) :
        host_(host), port_(port), sock_(INVALID_SOCKET), connected_(false) {
    }

    ~MqttSimpleClient() { disconnect(); }

    bool connectToServer(const std::string& clientId = "cppClient") {
        if (connected_) return true;

        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            std::cerr << "[MQTT] WSAStartup failed\n";
            return false;
        }

        sock_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock_ == INVALID_SOCKET) {
            std::cerr << "[MQTT] socket() failed\n";
            WSACleanup();
            return false;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons((u_short)port_);
        inet_pton(AF_INET, host_.c_str(), &addr.sin_addr);

        if (::connect(sock_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
            std::cerr << "[MQTT] connect failed: " << WSAGetLastError() << "\n";
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
            WSACleanup();
            return false;
        }

        // Build and send CONNECT
        std::vector<uint8_t> connectPkt;
        buildConnectPacket(connectPkt, clientId);
        if (!sendAll(connectPkt.data(), (int)connectPkt.size())) {
            cleanupOnError();
            return false;
        }

        // Wait for CONNACK (4 bytes min for MQTT 3.1.1)
        uint8_t buf[4];
        int r = recv(sock_, (char*)buf, sizeof(buf), 0);
        if (r < 4) {
            std::cerr << "[MQTT] failed to receive CONNACK\n";
            cleanupOnError();
            return false;
        }
        // CONNACK first byte should be 0x20, return code at byte 3 (0x00 = success)
        if (buf[0] != 0x20 || buf[3] != 0x00) {
            std::cerr << "[MQTT] CONNACK returned error (code=" << (int)buf[3] << ")\n";
            cleanupOnError();
            return false;
        }

        connected_ = true;
        std::cout << "[MQTT] Connected to " << host_ << ":" << port_ << "\n";
        return true;
    }

    void publish(const std::string& topic, const std::string& message) {
        if (!connected_) {
            std::cerr << "[MQTT] publish requested while not connected\n";
            return;
        }
        std::vector<uint8_t> pkt;
        buildPublishPacket(pkt, topic, message);
        sendAll(pkt.data(), (int)pkt.size());
    }

    void disconnect() {
        if (sock_ != INVALID_SOCKET) {
            uint8_t disc[] = { 0xE0, 0x00 }; // DISCONNECT fixed header
            sendAll(disc, 2);
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
        }
        if (connected_) {
            WSACleanup();
            connected_ = false;
        }
    }

private:
    std::string host_;
    int port_;
    SOCKET sock_;
    bool connected_;

    bool sendAll(const void* data, int len) {
        int sent = 0;
        const char* p = (const char*)data;
        while (sent < len) {
            int n = ::send(sock_, p + sent, len - sent, 0);
            if (n == SOCKET_ERROR) {
                std::cerr << "[MQTT] send error: " << WSAGetLastError() << "\n";
                return false;
            }
            sent += n;
        }
        return true;
    }

    void cleanupOnError() {
        if (sock_ != INVALID_SOCKET) {
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
        }
        WSACleanup();
        connected_ = false;
    }

    void encodeRemainingLength(std::vector<uint8_t>& out, size_t length) {
        do {
            uint8_t byte = length % 128;
            length /= 128;
            if (length > 0) byte |= 128;
            out.push_back(byte);
        } while (length > 0);
    }

    void buildConnectPacket(std::vector<uint8_t>& out, const std::string& clientId) {
        std::string proto = "MQTT";
        uint8_t protoLevel = 4; // 3.1.1
        uint8_t flags = 0x02; // clean session
        uint16_t keepAlive = 60;

        std::vector<uint8_t> vh;
        vh.push_back(0);
        vh.push_back((uint8_t)proto.size());
        vh.insert(vh.end(), proto.begin(), proto.end());
        vh.push_back(protoLevel);
        vh.push_back(flags);
        vh.push_back((uint8_t)(keepAlive >> 8));
        vh.push_back((uint8_t)(keepAlive & 0xFF));

        std::vector<uint8_t> payload;
        payload.push_back(0);
        payload.push_back((uint8_t)clientId.size());
        payload.insert(payload.end(), clientId.begin(), clientId.end());

        out.push_back(0x10); // CONNECT
        size_t rem = vh.size() + payload.size();
        encodeRemainingLength(out, rem);
        out.insert(out.end(), vh.begin(), vh.end());
        out.insert(out.end(), payload.begin(), payload.end());
    }

    void buildPublishPacket(std::vector<uint8_t>& out, const std::string& topic, const std::string& msg) {
        std::vector<uint8_t> vh;
        vh.push_back(0);
        vh.push_back((uint8_t)topic.size());
        vh.insert(vh.end(), topic.begin(), topic.end());

        std::vector<uint8_t> payload(msg.begin(), msg.end());

        out.push_back(0x30); // PUBLISH, QoS 0
        size_t rem = vh.size() + payload.size();
        encodeRemainingLength(out, rem);
        out.insert(out.end(), vh.begin(), vh.end());
        out.insert(out.end(), payload.begin(), payload.end());
    }
};

// ---------- Command server & status store ----------
struct ClientStatus {
    std::string id;
    bool alarmed;
    std::chrono::system_clock::time_point lastUpdate;
};

class CommandServer {
public:
    CommandServer(int port, MqttSimpleClient& mqttClient)
        : port_(port), mqtt_(mqttClient), stopFlag_(false) {
    }

    void start() {
        stopFlag_.store(false);
        serverThread_ = std::thread(&CommandServer::serverLoop, this);
    }

    void stop() {
        stopFlag_.store(true);
        // trigger a dummy connection to release accept()
        triggerAcceptBreak();
        if (serverThread_.joinable()) serverThread_.join();
    }

    std::map<std::string, ClientStatus> snapshot() {
        std::lock_guard<std::mutex> lk(mu_);
        return statuses_;
    }
    MqttSimpleClient& mqtt_;
private:
    int port_;
   
    std::atomic<bool> stopFlag_;
    std::thread serverThread_;
    std::mutex mu_;
    std::map<std::string, ClientStatus> statuses_;
    SOCKET listenSock_ = INVALID_SOCKET;

    void triggerAcceptBreak() {
        // connect locally to wake accept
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
        // Lightweight WSAStartup (may be already called by MQTT)
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            std::cerr << "[CMD-SRV] WSAStartup failed\n";
            return;
        }

        listenSock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listenSock_ == INVALID_SOCKET) {
            std::cerr << "[CMD-SRV] socket() failed\n";
            WSACleanup();
            return;
        }

        sockaddr_in bindAddr{};
        bindAddr.sin_family = AF_INET;
        bindAddr.sin_port = htons((u_short)port_);
        bindAddr.sin_addr.S_un.S_addr = htonl(INADDR_ANY);

        int yes = 1;
        setsockopt(listenSock_, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));

        if (bind(listenSock_, (sockaddr*)&bindAddr, sizeof(bindAddr)) == SOCKET_ERROR) {
            std::cerr << "[CMD-SRV] bind failed: " << WSAGetLastError() << "\n";
            closesocket(listenSock_);
            WSACleanup();
            return;
        }
        if (listen(listenSock_, SOMAXCONN) == SOCKET_ERROR) {
            std::cerr << "[CMD-SRV] listen failed: " << WSAGetLastError() << "\n";
            closesocket(listenSock_);
            WSACleanup();
            return;
        }

        std::cout << "[CMD-SRV] Listening on port " << port_ << "\n";

        // accept loop
        while (!stopFlag_.load()) {
            sockaddr_in clientAddr{};
            int addrlen = sizeof(clientAddr);
            SOCKET client = accept(listenSock_, (sockaddr*)&clientAddr, &addrlen);
            if (client == INVALID_SOCKET) {
                if (stopFlag_.load()) break;
                std::cerr << "[CMD-SRV] accept failed: " << WSAGetLastError() << "\n";
                continue;
            }

            // handle client in a short-lived thread to keep accept responsive
            std::thread(&CommandServer::handleClient, this, client).detach();
        }

        closesocket(listenSock_);
        listenSock_ = INVALID_SOCKET;
        WSACleanup();
        std::cout << "[CMD-SRV] Server stopped\n";
    }

    // Expected command format examples:
    //  "ID:123;CMD:ALARM\n"
    //  "ID:123;CMD:NOTALARM\n"
    void handleClient(SOCKET client) {
        // simple receive (short text)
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
        // parse ID and CMD
        std::string id, action;
        // naive parse
        // find "ID:" and "CMD:"
        size_t pid = cmd.find("ID:");
        size_t pcmd = cmd.find("CMD:");
        if (pid == std::string::npos || pcmd == std::string::npos) return;

        id = extractValue(cmd, pid + 3);
        action = extractValue(cmd, pcmd + 4);

        bool alarm = false;
        if (_stricmp(action.c_str(), "ALARM") == 0) alarm = true;
        else if (_stricmp(action.c_str(), "NOTALARM") == 0 || _stricmp(action.c_str(), "OK") == 0) alarm = false;
        else return; // unknown action

        {
            std::lock_guard<std::mutex> lk(mu_);
            ClientStatus cs;
            cs.id = id;
            cs.alarmed = alarm;
            cs.lastUpdate = std::chrono::system_clock::now();
            statuses_[id] = cs;
        }

        // notify UI
        if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);

        // publish to MQTT a simple payload
        std::ostringstream oss;
        oss << "{ \"id\": \"" << id << "\", \"alarmed\": " << (alarm ? "true" : "false") << " }";
        try {
            mqtt_.publish("devices/status", oss.str());
        }
        catch (...) {
            // ignore
        }

        std::cout << "[CMD] processed ID=" << id << " alarm=" << (alarm ? "YES" : "NO") << "\n";
    }

    static std::string extractValue(const std::string& s, size_t start) {
        size_t p = s.find(';', start);
        if (p == std::string::npos) p = s.size();
        std::string v = s.substr(start, p - start);
        // trim
        size_t a = v.find_first_not_of(" \r\n\t");
        if (a == std::string::npos) return "";
        size_t b = v.find_last_not_of(" \r\n\t");
        return v.substr(a, b - a + 1);
    }
};

// ---------- UI paint (shows statuses from CommandServer + tasks) ----------
void paint_tasks_and_status(HDC hdc, CommandServer* cmdSrv) {
    // paint tasks (if g_taskManager present)
    int y = 10;
    int h = 22;

    // 1) Render tasks snapshot (if any)
    if (g_taskManager) {
        auto snap = g_taskManager->snapshot();
        for (auto& p : snap) {
            std::wstring name(p.first.begin(), p.first.end());
            // simple box background
            RECT r = { 10, y, 520, y + h };
            HBRUSH br = CreateSolidBrush(RGB(200, 200, 240));
            FillRect(hdc, &r, br);
            DeleteObject(br);

            std::wostringstream oss;
            oss << name.c_str() << L" - "; // state textual not provided here per your Task impl
            // (we don't know TaskState mapping; keep simple)
            oss << L"(task)";

            SetBkMode(hdc, TRANSPARENT);
            DrawTextW(hdc, oss.str().c_str(), -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            y += h + 6;
        }
    }

    // 2) Render command server statuses
    if (cmdSrv) {
        auto snap = cmdSrv->snapshot();
        if (!snap.empty()) {
            // header
            RECT rh = { 10, y, 520, y + h };
            HBRUSH brh = CreateSolidBrush(RGB(240, 240, 240));
            FillRect(hdc, &rh, brh);
            DeleteObject(brh);
            DrawTextW(hdc, L"Device statuses:", -1, &rh, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            y += h + 6;
            for (auto& kv : snap) {
                const ClientStatus& cs = kv.second;
                std::ostringstream oss;
                oss << "ID:" << cs.id << "   " << (cs.alarmed ? "ALARM" : "OK");
                // convert to wide
                std::string s = oss.str();
                std::wstring ws(s.begin(), s.end());

                RECT r = { 10, y, 520, y + h };
                HBRUSH br = CreateSolidBrush(cs.alarmed ? RGB(255, 150, 150) : RGB(150, 255, 150));
                FillRect(hdc, &r, br);
                DeleteObject(br);

                SetBkMode(hdc, TRANSPARENT);
                DrawTextW(hdc, ws.c_str(), -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                y += h + 6;
            }
        }
    }
}

// ---------- Example tasks and wiring everything together ----------
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow);
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// We'll keep a pointer to CommandServer so paint function can access it
CommandServer* g_cmdServerPtr = nullptr;

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    // Register window class
    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(
        0, CLASS_NAME, L"Multithread Tasks Status + MQTT Bridge",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 640, 480,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) return 0;
    g_hwnd = hwnd;

    // Task manager exists; you already had this in your original app
    g_taskManager = std::make_unique<TaskManager>(g_hwnd);

    // ===== Create MQTT client and CommandServer Task =====
    // Change MQTT host/port to your EMQX instance as needed
    static MqttSimpleClient mqttClient("127.0.0.1", 1883);
    bool mqttOk = mqttClient.connectToServer("AppvbClient");

    // Create command server (port 5555)
    static CommandServer cmdSrv(5555, mqttClient);
    g_cmdServerPtr = &cmdSrv;

    // Create a Task that runs the command server and periodically publishes aggregated statuses
    auto mqttBridgeTask = std::make_shared<Task>("MQTT-ServerBridge", [&](std::atomic<bool>& stopFlag) {
        // start server
        cmdSrv.start();

        // periodically re-publish summarized statuses (every 5s) until stopped
        while (!stopFlag.load()) {
            // publish aggregated count
            auto snap = cmdSrv.snapshot();
            int total = (int)snap.size();
            int alarms = 0;
            for (auto& kv : snap) if (kv.second.alarmed) ++alarms;

            std::ostringstream summary;
            summary << "{ \"total\": " << total << ", \"alarms\": " << alarms << " }";

            // publish via underlying MQTT client
            // the MqttSimpleClient instance is referenced inside CommandServer - but for clarity we can publish here
            try {
                cmdSrv.mqtt_.publish("devices/summary", summary.str());
            }
            catch (...) { /* ignore publishing errors */ }

            // notify UI to repaint
            if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);

            // sleep with early exit
            for (int i = 0; i < 5 && !stopFlag.load(); ++i) std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        // stop server and exit
        cmdSrv.stop();
        });

    // Add the task so TaskManager controls it
    g_taskManager->add_task(mqttBridgeTask);

    // Example: create another simple background publisher task to demonstrate multiple tasks
    auto pubTask = std::make_shared<Task>("HeartbeatPublisher", [&](std::atomic<bool>& stopFlag) {
        int n = 0;
        while (!stopFlag.load()) {
            std::ostringstream msg;
            msg << "heartbeat " << n++;
            mqttClient.publish("devices/heartbeat", msg.str());
            if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);
            for (int i = 0; i < 3 && !stopFlag.load(); ++i) std::this_thread::sleep_for(std::chrono::seconds(1));
        }
        });
    g_taskManager->add_task(pubTask);

    // Show the window and start tasks via a timer (as in your original app)
    ShowWindow(hwnd, nCmdShow);
    SetTimer(hwnd, 1, 500, nullptr);

    // message loop
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // cleanup on exit
    g_taskManager.reset();
    mqttClient.disconnect();
    return 0;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        return 0;
    case WM_TIMER:
        if (wParam == 1) {
            KillTimer(hwnd, 1);
            if (g_taskManager) g_taskManager->start_all();
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_tasks_and_status(hdc, g_cmdServerPtr);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_TAST_UPDATE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) PostQuitMessage(0);
        else if (wParam == 'S') {
            if (g_taskManager) {
                g_taskManager->stop_all();
            }
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

// main wrapper if needed
int main() {
    HINSTANCE h = GetModuleHandle(nullptr);
    return wWinMain(h, nullptr, (PWSTR)GetCommandLineA(), SW_SHOW);
}


// Exécuter le programme : Ctrl+F5 ou menu Déboguer > Exécuter sans débogage
// Déboguer le programme : F5 ou menu Déboguer > Démarrer le débogage

// Astuces pour bien démarrer : 
//   1. Utilisez la fenêtre Explorateur de solutions pour ajouter des fichiers et les gérer.
//   2. Utilisez la fenêtre Team Explorer pour vous connecter au contrôle de code source.
//   3. Utilisez la fenêtre Sortie pour voir la sortie de la génération et d'autres messages.
//   4. Utilisez la fenêtre Liste d'erreurs pour voir les erreurs.
//   5. Accédez à Projet > Ajouter un nouvel élément pour créer des fichiers de code, ou à Projet > Ajouter un élément existant pour ajouter des fichiers de code existants au projet.
//   6. Pour rouvrir ce projet plus tard, accédez à Fichier > Ouvrir > Projet et sélectionnez le fichier .sln.
