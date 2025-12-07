// Appvb.cpp : Ce fichier contient la fonction 'main'. L'exécution du programme commence et se termine à cet endroit.
//

#if defined(__linux__) || defined(__APPLE__)
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <netdb.h>
#elif _WIN32
#include <winsock2.h>
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <vector>
#include <iostream>
#include <memory>
#include  <iomanip>
#include  <fstream>
#include  <sstream>
#include <mutex>
#include <chrono>
#include  <thread>
#include <windows.h>
#include <string>
#include <map>
#include <iomanip>
#include<ctime>


#include <cerrno>



#include <functional>
#include <algorithm>
#include <atomic>
#include <array>

#include "Task.hpp"
#include "TaskManager.hpp"
#pragma  comment (lib, "Ws2_32.lib")
#pragma  comment (lib, "gdi32.lib")
#pragma  comment (lib, "user32.lib")

#pragma comment(lib, "ws2_32.lib")

class MqttSimpleClient {
private:
    SOCKET sock;
    std::string host;
    int port;
    bool connected = false;

public:
    MqttSimpleClient(const std::string& h, int p) : host(h), port(p), sock(INVALID_SOCKET) {}

    bool connectToServer(const std::string& clientId = "cppClient") {
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "WSAStartup failed\n";
            return false;
        }

        sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == INVALID_SOCKET) {
            std::cerr << "socket() failed\n";
            WSACleanup();
            return false;
        }

        sockaddr_in serverAddr{};
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        inet_pton(AF_INET, host.c_str(), &serverAddr.sin_addr);

        std::cout << "[MQTT] Connecting to " << host << ":" << port << "...\n";
        if (::connect(sock, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "[MQTT] Connection failed: " << WSAGetLastError() << "\n";
            closesocket(sock);
            WSACleanup();
            return false;
        }

        // Build CONNECT packet
        std::vector<uint8_t> packet;
        buildConnectPacket(packet, clientId);

        // Send CONNECT
        send(sock, reinterpret_cast<const char*>(packet.data()), (int)packet.size(), 0);

        // Receive CONNACK
        char response[4];
        int len = recv(sock, response, sizeof(response), 0);
        if (len < 4 || response[0] != 0x20 || response[3] != 0x00) {
            std::cerr << "[MQTT] Connection refused or invalid CONNACK\n";
            closesocket(sock);
            WSACleanup();
            return false;
        }

        connected = true;
        std::cout << "[MQTT] Connected successfully to EMQX\n";
        return true;
    }

    void publish(const std::string& topic, const std::string& message) {
        if (!connected) {
            std::cerr << "[MQTT] Not connected!\n";
            return;
        }

        std::vector<uint8_t> packet;
        buildPublishPacket(packet, topic, message);

        send(sock, reinterpret_cast<const char*>(packet.data()), (int)packet.size(), 0);
        std::cout << "[MQTT] Published topic='" << topic << "' message='" << message << "'\n";
    }

    void disconnect() {
        if (connected) {
            uint8_t packet[2] = { 0xE0, 0x00 }; // DISCONNECT
            send(sock, reinterpret_cast<const char*>(packet), 2, 0);
        }
        closesocket(sock);
        WSACleanup();
        connected = false;
        std::cout << "[MQTT] Disconnected.\n";
    }

private:
    void buildConnectPacket(std::vector<uint8_t>& out, const std::string& clientId) {
        std::string protocolName = "MQTT";
        uint8_t protocolLevel = 4; // MQTT 3.1.1
        uint8_t connectFlags = 0x02; // Clean session
        uint16_t keepAlive = 60;

        // Variable header
        std::vector<uint8_t> variableHeader;
        variableHeader.push_back(0);
        variableHeader.push_back((uint8_t)protocolName.size());
        variableHeader.insert(variableHeader.end(), protocolName.begin(), protocolName.end());
        variableHeader.push_back(protocolLevel);
        variableHeader.push_back(connectFlags);
        variableHeader.push_back(keepAlive >> 8);
        variableHeader.push_back(keepAlive & 0xFF);

        // Payload (Client ID)
        std::vector<uint8_t> payload;
        payload.push_back(0);
        payload.push_back((uint8_t)clientId.size());
        payload.insert(payload.end(), clientId.begin(), clientId.end());

        // Fixed header
        out.push_back(0x10); // CONNECT
        size_t remainingLength = variableHeader.size() + payload.size();
        encodeRemainingLength(out, remainingLength);

        // Append variable header + payload
        out.insert(out.end(), variableHeader.begin(), variableHeader.end());
        out.insert(out.end(), payload.begin(), payload.end());
    }

    void buildPublishPacket(std::vector<uint8_t>& out, const std::string& topic, const std::string& msg) {
        std::vector<uint8_t> variableHeader;
        variableHeader.push_back(0);
        variableHeader.push_back((uint8_t)topic.size());
        variableHeader.insert(variableHeader.end(), topic.begin(), topic.end());

        std::vector<uint8_t> payload(msg.begin(), msg.end());

        out.push_back(0x30); // PUBLISH, QoS 0
        size_t remainingLength = variableHeader.size() + payload.size();
        encodeRemainingLength(out, remainingLength);
        out.insert(out.end(), variableHeader.begin(), variableHeader.end());
        out.insert(out.end(), payload.begin(), payload.end());
    }

    void encodeRemainingLength(std::vector<uint8_t>& out, size_t length) {
        do {
            uint8_t byte = length % 128;
            length /= 128;
            if (length > 0) byte |= 128;
            out.push_back(byte);
        } while (length > 0);
    }
};



static const wchar_t* CLASS_NAME = L"MultithreadStatusWindow";
static HWND g_hwnd = nullptr;
static std::unique_ptr<TaskManager> g_taskManager;

typedef struct Data Data;
struct Data {
    int a;
    Data* next;
    Data (int val) :a (val) , next(nullptr){}
};


class Linked {
private :
    Data* head;
public  :
    ~Linked() {
        Data* cuurent = head;
        while (cuurent != nullptr) {
            Data* nextNode = cuurent->next;
            delete cuurent;
            cuurent = nextNode;

        }

        head = nullptr;
    }
    void insertAtBegining(int val) {

        Data* newNode = new Data(val);
        newNode->next = new Data(val);
        newNode->next = head;
        head = newNode;
    }

    void insertAtEnd(int val) {
        Data* newNode = new Data(val);
        if (head == nullptr) {
            head = newNode;
            return;
        }
        Data* curent_ = head;
        while (curent_->next != nullptr) {
            curent_ = curent_->next;
        }
        curent_->next = newNode;

    }
    void Display() {
        Data* cur = head;
        while (cur != nullptr) {
            std::cout << " curent  " << cur->a << "->"; 
            cur = cur->next;
        }
        std::cout << "nullptr" << std::endl;
    }



};
class App {
private  :
    static std::mutex  _mtx;
    int a;
    size_t  _ui; 
    std::shared_ptr<Linked>  lnlist;

public  :

    static App& instance() 
    {
        std::lock_guard<std::mutex> lk(_mtx);
        static App app_;
        return app_;
    }
    void  _next(int b) {
        this->a = b;

    }




};




void python_task_runner(std::atomic<bool>& stopFlag, const  std::string& cmd)
{


    FILE* pipe = _popen(cmd.c_str(), "r");

    if (!pipe) {
        std::cerr << "error lancer  task0  << " << std::endl;
        return;
    }
    std::array <char, 255> buffer{};

    while (fgets(buffer.data(), buffer.size(), pipe)) {
        if (stopFlag.load()) break;

        std::cout << "[PYTHON] " << buffer.data();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

    }

    _pclose(pipe);

}


// Forward declarations
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Simple helper to convert TaskState -> color + text
struct VisualInfo {
    COLORREF color;
    std::wstring text;
};
VisualInfo state_visual(TaskState s) {
    switch (s) {
    case TaskState::READY:   return { RGB(200,200,0), L"Ready" };   // yellow-ish
    case TaskState::RUNNING: return { RGB(255,220,0), L"Running" }; // yellow
    case TaskState::FINISHED:return { RGB(0,200,0), L"Finished" }; // green
    case TaskState::STOPPED: return { RGB(200,0,0), L"Stopped" };  // red
    case TaskState::Error:   return { RGB(150,0,0), L"Error" };    // dark red
    default: return { RGB(150,150,150), L"Unknown" };
    }
}



// Example worker functions
// 1) long running loop that checks stop flag
void example_worker(std::atomic<bool>& stopFlag) {
    // simulate work in steps and notify UI via PostMessage
    for (int i = 0; i < 10 && !stopFlag.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        // inform UI: we will post WM_TASK_UPDATE to the window
        if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);
    }
}

// 2) async pattern that itself creates a thread inside
void nested_async_worker(std::atomic<bool>& stopFlag) {
    // Start nested thread that simulates some subtask
    std::thread nested([](std::atomic<bool>& sf) {
        for (int j = 0; j < 5 && !sf.load(); ++j) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);
        }
        }, std::ref(stopFlag));

    // Meanwhile do this task's main loop
    for (int i = 0; i < 6 && !stopFlag.load(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);
    }

    // Join nested
    if (nested.joinable()) nested.join();
}

// UI: paint current tasks
void paint_tasks(HDC hdc) {
    if (!g_taskManager) return;
    auto snap = g_taskManager->snapshot();
    int y = 10;
    int h = 24;
    for (auto& p : snap) {
        std::wstring name;
        {
            // convert name to wide (assuming ASCII/UTF-8 safe short names)
            std::string n = p.first;
            name = std::wstring(n.begin(), n.end());
        }
        VisualInfo vi = state_visual(p.second);

        // draw rectangle background
        RECT r = { 10, y, 500, y + h };
        HBRUSH br = CreateSolidBrush(vi.color);
        FillRect(hdc, &r, br);
        DeleteObject(br);

        // draw text: "TaskName - StateText"
        std::wostringstream oss;
        oss << name << L" - " << vi.text;
        SetBkMode(hdc, TRANSPARENT);
        DrawTextW(hdc, oss.str().c_str(), -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        y += h + 6;
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(
        0,
        CLASS_NAME,
        L"Multithread Tasks Status",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 540, 420,
        nullptr,
        nullptr,
        hInstance,
        nullptr
    );

    if (!hwnd) return 0;
    g_hwnd = hwnd;

    // Create task manager with hwnd so tasks can PostMessage to it.
    g_taskManager = std::make_unique<TaskManager>(g_hwnd);

    // Create tasks with names. Some names include "async" to trigger std::async pattern
    auto t1 = std::make_shared<Task>("Task-1", [](std::atomic<bool>& stop) { example_worker(stop); });
    auto t2 = std::make_shared<Task>("Task-2-async", [](std::atomic<bool>& stop) { nested_async_worker(stop); });
    auto t4 = std::make_shared <Task>("python file", [path = "python app.py"](std::atomic<bool>& stop) {
        python_task_runner(stop, path);
        });

    auto t3 = std::make_shared<Task>("Task-3", [](std::atomic<bool>& stop) {

        // simulate different durations and occasional early stop
        for (int i = 0; i < 8 && !stop.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
            if (g_hwnd) PostMessage(g_hwnd, WM_TAST_UPDATE, 0, 0);
        }
        });

    g_taskManager->add_task(t1);
    g_taskManager->add_task(t2);
    g_taskManager->add_task(t3);
    g_taskManager->add_task(t4);

    auto mqttTask = std::make_shared<Task>("MQTT-Client", [](std::atomic<bool>& stopFlag) {
        MqttSimpleClient mqtt("127.0.0.1", 1883);
        if (!mqtt.connectToServer("MyCppClient")) return;

        for (int i = 0; i < 10 && !stopFlag.load(); ++i) {
            mqtt.publish("test/topic", "Hello from C++ " + std::to_string(i));
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }

        mqtt.disconnect();
        });
    g_taskManager->add_task(mqttTask);


    ShowWindow(hwnd, nCmdShow);

    // simple UI controls: Start button + Stop button using system timers or simple keys
    // We'll start tasks automatically after a brief moment using a timer
    SetTimer(hwnd, 1, 500, nullptr);

    // Standard message loop
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // cleanup
    g_taskManager.reset();
    return 0;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        return 0;

    case WM_TIMER:
        if (wParam == 1) {
            // Start tasks on first timer tick and kill timer
            KillTimer(hwnd, 1);
            if (g_taskManager) {
                g_taskManager->start_all();
            }
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        paint_tasks(hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_TAST_UPDATE:
        // UI got a notification that some task changed
        InvalidateRect(hwnd, nullptr, FALSE); // request repaint
        return 0;

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            PostQuitMessage(0);
        }
        else if (wParam == 'S') {
            // Stop all
            if (g_taskManager) {
                g_taskManager->stop_all();
            }
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        else if (wParam == 'R') {
            // Restart: (for demo - app exit and relaunch of tasks not implemented)
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
void fake_task(const std::string &name ,  int scondes) {


}

int maingdi() {

    HINSTANCE Hinstance = GetModuleHandle(nullptr);

    return wWinMain(Hinstance, nullptr, (PWSTR)GetCommandLineA(), SW_SHOW);
}
std::string mapToJason(std::map<std::string, std::string>& sdta)
{

    std::string  json = "{";

    for (auto it = sdta.begin(); it != sdta.end(); it++) {
        std::string temp = "\"" + it->first + "\":\"" + it->second + "\"";
        json.append(temp.c_str());

    }
    json + "}";
    return json;
}


    std::map<std::string, std::string> jsonToMap(const std::string & json) {
        std::map<std::string, std::string> result;
        std::string key, value;
        bool inKey = true;
        bool inString = false;
        std::string buffer;

        for (size_t i = 0; i < json.size(); ++i) {
            char c = json[i];

            if (c == '"') {
                inString = !inString;
                continue;
            }
            if (!inString && (c == '{' || c == '}' || c == ' ')) continue;

            if (!inString && c == ':') {
                key = buffer;
                buffer.clear();
                inKey = false;
                continue;
            }
            if (!inString && c == ',') {
                value = buffer;
                buffer.clear();
                result[key] = value;
                inKey = true;
                continue;
            }
            buffer += c;
        }

        // add last pair
        if (!buffer.empty() && !key.empty())
            result[key] = buffer;

        return result;
}

#include<boost/asio.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include <queue>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;


// ------------ globals -------
struct ClientInfo {
    int id;
    std::string ip;
    int port;
    SOCKET sock;
};

std::vector<ClientInfo>  g_clients;
std::mutex g_clients_mutex;
std::deque<std::string> g_logs;
std::mutex g_logs_mutex;
std::atomic<bool> g_running{ true };

// ---------------------- Helpers ----------------------
void add_log(const std::string& msg) {
    std::lock_guard<std::mutex> lk(g_logs_mutex);
    g_logs.push_back(msg);
    if (g_logs.size() > 1000) g_logs.pop_front();
    std::cout << msg << std::endl;
}






// ---------------------- MQTT TCP Helpers ----------------------
void mqtt_connect(ClientInfo& c, const std::string& username, const std::string& password) {
    // Minimal MQTT CONNECT packet (simplified, no error checks)
    std::vector<unsigned char> pkt = { 0x10 }; // MQTT CONNECT
    std::string payload = "\x00\x04MQTT\x04\x02\x00\x3c"; // protocol name, version, flags, keepalive
    payload += "\x00\x00"; // Client ID length 0
    pkt.push_back((unsigned char)payload.size());
    pkt.insert(pkt.end(), payload.begin(), payload.end());

    send(c.sock, (char*)pkt.data(), (int)pkt.size(), 0);
    add_log("MQTT CONNECT sent to client " + std::to_string(c.id));
}

void mqtt_publish(ClientInfo& c, const std::string& topic, const std::string& message) {
    std::vector<unsigned char> pkt;
    pkt.push_back(0x30); // PUBLISH
    unsigned char len = (unsigned char)(2 + topic.size() + message.size());
    pkt.push_back(len);
    pkt.push_back(0x00); pkt.push_back((unsigned char)topic.size());
    pkt.insert(pkt.end(), topic.begin(), topic.end());
    pkt.insert(pkt.end(), message.begin(), message.end());
    send(c.sock, (char*)pkt.data(), (int)pkt.size(), 0);
    add_log("MQTT PUBLISH to " + std::to_string(c.id) + " topic: " + topic);
}

// ---------------------- HTTP Server ----------------------
void http_thread() {
    net::io_context ioc{ 1 };
    tcp::acceptor acceptor{ ioc, tcp::endpoint(tcp::v4(), 8080) };
    add_log("HTTP server listening on port 8080...");

    while (g_running) {
        tcp::socket socket{ ioc };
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
            std::lock_guard<std::mutex> lk(g_clients_mutex);
            for (auto& c : g_clients)
                oss << "{ \"id\": " << c.id << ", \"ip\":\"" << c.ip << "\", \"port\":" << c.port << "},";
            oss << "], \"logs\": [";
            std::lock_guard<std::mutex> lk2(g_logs_mutex);
            for (auto& l : g_logs)
                oss << "\"" << l << "\",";
            oss << "]}";
            res.set(http::field::content_type, "application/json");
            res.body() = oss.str();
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

// ---------------------- TCP Client Thread ----------------------
void client_thread(ClientInfo c) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(c.port);
    inet_pton(AF_INET, c.ip.c_str(), &addr.sin_addr);

    c.sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(c.sock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        add_log("Failed to connect to " + c.ip);
        closesocket(c.sock);
        return;
    }
    add_log("Connected to " + c.ip);

    mqtt_connect(c, "admin", "mysecret");
    while (g_running) {
        mqtt_publish(c, "test/topic", "Hello from C++ client");
        std::this_thread::sleep_for(std::chrono::seconds(2));
    }
    closesocket(c.sock);
    add_log("Client disconnected " + c.ip);
}










#include  <atomic>
static  std::atomic<int> infoFlag(0);
static std::vector<std::thread> threads; 
static std::thread httpd(http_thread);
int main()
{

    Linked list;

    std::time_t t = std::time(nullptr);

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0 ) {
         
        std::cerr << "error creation socket" << std::endl;
        infoFlag.store(-1);
    }


    if (infoFlag.load() == 0) {

        g_clients.push_back({ 1,"127.0.0.1",1883,INVALID_SOCKET });
        g_clients.push_back({ 2, "127.0.0.1", 1883, INVALID_SOCKET });
        
        // Start client threads
        for (auto& c : g_clients)
            threads.emplace_back(client_thread, c);

   

    }

    list.insertAtBegining(10);
    list.insertAtEnd(20);
    list.insertAtBegining(5);
    list.insertAtEnd(30);
    list.Display();
    std::cout << "Hello World!\n";
    std::map<std::string, std::string> device = {
       {"id", "Client01"},
       {"status", "OK"},
       {"command", "NONE"},
       {"alarm", "false"}
    };
    

   const  std::string lnpy =std::string ("sshclient.exe");
    std::thread tssh([&lnpy]() {
        system("color 0b");
        system(lnpy.c_str());
        });
    tssh.detach();
    std::string json = mapToJason(device);
    std::cout << "[JSON Output] " << json << std::endl;
    auto ml = jsonToMap(json);
    std::cout << "map  dat  " << std::endl;
    std::for_each(ml.begin(),  ml.end(), [] (const std::pair<std::string , std::string>tpair){
        std::cout << tpair.first << std::endl; 
        std::cout << tpair.second << std::endl;
        });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    for ( auto it  = ml.begin() ; it != ml.end() ; it++ )
        std::cout << it->first << "  =  " << it->second << std::endl;
    int m = maingdi();
    if (infoFlag.load() == 0) {
        for (auto& t : threads)if (t.joinable()) t.join();
        if (httpd.joinable()) httpd.join();
        WSACleanup();

        std::cout << "press  enter to exit" << std::endl;
        std::cin.get();
    }
   

    return 0;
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
