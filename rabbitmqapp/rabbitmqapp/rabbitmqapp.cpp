// main.cpp
#define _CRT_SECURE_NO_WARNINGS
#pragma comment(lib, "ws2_32.lib")

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <sstream>
#include <fstream>
#include <deque>
#include <map>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <system_error>

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/version.hpp>
#include <boost/asio.hpp>
#include <boost/algorithm/string.hpp>
#pragma comment(lib,"Ws2_32.lib")

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

// ---------------- Configuration ----------------
const char* SERVER_ADDR = "127.0.0.1";
const char* SERVER_PORT = "5000";
const int BACKLOG = 10;
const int CLIENT_SEND_INTERVAL_MS = 1200;
const int DEFAULT_CLIENT_COUNT = 2;
const int WORKER_COUNT = 2;
const char* OUTPUT_FILENAME = "received_messages.csv";

// HTTP settings
const char* HTTP_ADDR = "0.0.0.0";
const unsigned short HTTP_PORT = 8082;

// ---------------- UI ----------------
static const char gClassName[] = "SocketServerClientGDIClass";
static const int WINDOW_W = 800;
static const int WINDOW_H = 480;

enum {
    IDC_BTN_START_SERVER = 101,
    IDC_BTN_STOP_SERVER,
    IDC_BTN_START_CLIENTS,
    IDC_BTN_STOP_CLIENTS,
    IDC_BTN_START_WORKERS,
    IDC_BTN_STOP_WORKERS
};

// ---------------- Globals ----------------
std::mutex g_logs_mutex;
std::vector<std::string> g_logs;

std::atomic<bool> g_server_running{ false };
SOCKET g_listen_socket = INVALID_SOCKET;
std::thread g_server_thread;

std::atomic<bool> g_clients_running{ false };
std::vector<std::thread> g_client_threads;

std::atomic<bool> g_workers_running{ false };
std::vector<std::thread> g_worker_threads;

// HTTP
std::atomic<bool> g_http_running{ false };
std::thread g_http_thread;

// Client sockets
std::mutex g_clients_mutex;
std::vector<SOCKET> g_active_client_sockets;

// Task queue
struct Task {
    std::string timestamp, client_ip, payload;
    int client_port;
};
std::mutex g_task_mutex;
std::condition_variable g_task_cv;
std::deque<Task> g_task_queue;

// Client messages for HTML table
std::mutex g_client_msg_mutex;
std::map<std::string, std::string> g_client_messages;

// Window handle
HWND g_hMainWnd = nullptr;

// ---------------- Helpers ----------------
std::string now_time_string() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[64];
    sprintf_s(buf, "%02d:%02d:%02d.%03d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return buf;
}

void add_log(const std::string& msg) {
    std::lock_guard<std::mutex> lk(g_logs_mutex);
    std::ostringstream oss;
    oss << "[" << now_time_string() << "] " << msg;
    g_logs.push_back(oss.str());
    if (g_logs.size() > 1200)
        g_logs.erase(g_logs.begin(), g_logs.begin() + 200);
    if (g_hMainWnd) InvalidateRect(g_hMainWnd, nullptr, FALSE);
}

// Safe socket close
void closesocket_safe(SOCKET& s) {
    if (s != INVALID_SOCKET) {
        shutdown(s, SD_BOTH);
        closesocket(s);
        s = INVALID_SOCKET;
    }
}

// ---------------- Threads ----------------

// ---- Client handler (server side)
void client_handler_thread(SOCKET client_socket, std::string client_ip, int client_port) {
    add_log("Client handler started for " + client_ip + ":" + std::to_string(client_port));
    const int BUFSZ = 2048;
    char buf[BUFSZ];

    while (g_server_running.load()) {
        int bytes = recv(client_socket, buf, BUFSZ - 1, 0);
        if (bytes > 0) {
            buf[bytes] = '\0';
            Task t{ now_time_string(), client_ip, std::string(buf, bytes), client_port };
            {
                std::lock_guard<std::mutex> lk(g_task_mutex);
                g_task_queue.push_back(std::move(t));
            }
            g_task_cv.notify_one();

            // update HTML table
            {
                std::lock_guard<std::mutex> lk(g_client_msg_mutex);
                g_client_messages[client_ip] = std::string(buf, bytes);
            }
            add_log("Received " + std::to_string(bytes) + " bytes from " + client_ip);
        }
        else break;
    }

    closesocket_safe(client_socket);
    {
        std::lock_guard<std::mutex> lk(g_clients_mutex);
        auto it = std::find(g_active_client_sockets.begin(), g_active_client_sockets.end(), client_socket);
        if (it != g_active_client_sockets.end()) g_active_client_sockets.erase(it);
    }
    {
        std::lock_guard<std::mutex> lk(g_client_msg_mutex);
        g_client_messages.erase(client_ip);
    }
    add_log("Client handler exited for " + client_ip);
}

// ---- Server acceptor
void server_thread_proc() {
    add_log("Server thread starting...");
    ADDRINFOA hints{}, * res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;
    if (getaddrinfo(SERVER_ADDR, SERVER_PORT, &hints, &res) != 0) {
        add_log("getaddrinfo failed");
        g_server_running.store(false);
        return;
    }

    g_listen_socket = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (g_listen_socket == INVALID_SOCKET) {
        add_log("socket() failed for listen");
        freeaddrinfo(res);
        g_server_running.store(false);
        return;
    }

    int opt = 1;
    setsockopt(g_listen_socket, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    if (bind(g_listen_socket, res->ai_addr, (int)res->ai_addrlen) == SOCKET_ERROR) {
        add_log("❌ bind() failed: " + std::to_string(WSAGetLastError()));
        freeaddrinfo(res);
        closesocket_safe(g_listen_socket);
        g_server_running.store(false);
        return;
    }
    freeaddrinfo(res);

    if (listen(g_listen_socket, BACKLOG) == SOCKET_ERROR) {
        add_log("listen() failed: " + std::to_string(WSAGetLastError()));
        closesocket_safe(g_listen_socket);
        g_server_running.store(false);
        return;
    }

    add_log("✅ Listening on " + std::string(SERVER_ADDR) + ":" + SERVER_PORT);

    while (g_server_running.load()) {
        sockaddr_in cli{};
        int len = sizeof(cli);
        SOCKET client = accept(g_listen_socket, (sockaddr*)&cli, &len);
        if (client == INVALID_SOCKET) {
            if (!g_server_running.load()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &cli.sin_addr, ip, sizeof(ip));
        int port = ntohs(cli.sin_port);

        {
            std::lock_guard<std::mutex> lk(g_clients_mutex);
            g_active_client_sockets.push_back(client);
        }

        try {
            std::thread(client_handler_thread, client, std::string(ip), port).detach();
        }
        catch (const std::system_error& e) {
            add_log(std::string("❌ Failed to spawn client thread: ") + e.what());
            closesocket_safe(client);
        }
    }
    closesocket_safe(g_listen_socket);
    add_log("Server thread exiting...");
}

// ---- Worker
void worker_thread_proc(int id) {
    add_log("Worker " + std::to_string(id) + " started");
    std::ofstream ofs(OUTPUT_FILENAME, std::ios::app);
    if (!ofs) add_log("Worker " + std::to_string(id) + " cannot open file!");

    while (g_workers_running.load()) {
        Task t;
        {
            std::unique_lock<std::mutex> lk(g_task_mutex);
            g_task_cv.wait_for(lk, std::chrono::milliseconds(500), [] { return !g_task_queue.empty(); });
            if (!g_task_queue.empty()) {
                t = std::move(g_task_queue.front());
                g_task_queue.pop_front();
            }
            else continue;
        }
        for (auto& c : t.payload) if (c == '\r' || c == '\n') c = ' ';
        ofs << "\"" << t.timestamp << "\",\"" << t.client_ip << "\"," << t.client_port << ",\"" << t.payload << "\"\r\n";
        ofs.flush();
        add_log("Worker " + std::to_string(id) + " wrote from " + t.client_ip);
    }
    ofs.close();
    add_log("Worker " + std::to_string(id) + " exiting");
}

// ---- Internal client
void internal_client_thread(int id) {
    add_log("Client[" + std::to_string(id) + "] starting");
    while (g_clients_running.load()) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in serv{};
        serv.sin_family = AF_INET;
        inet_pton(AF_INET, SERVER_ADDR, &serv.sin_addr);
        serv.sin_port = htons(atoi(SERVER_PORT));
        if (connect(s, (sockaddr*)&serv, sizeof(serv)) == SOCKET_ERROR) {
            add_log("Client[" + std::to_string(id) + "] connect failed");
            closesocket_safe(s);
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        add_log("Client[" + std::to_string(id) + "] connected");
        int c = 1;
        while (g_clients_running.load()) {
            std::ostringstream msg;
            msg << "Client" << id << " msg#" << c++ << " at " << now_time_string();
            send(s, msg.str().c_str(), (int)msg.str().size(), 0);
            std::this_thread::sleep_for(std::chrono::milliseconds(CLIENT_SEND_INTERVAL_MS));
        }
        closesocket_safe(s);
    }
    add_log("Client[" + std::to_string(id) + "] exiting");
}

// ---------------- Painting ----------------
void paint_logs(HDC hdc, RECT& rc) {
    SetBkMode(hdc, TRANSPARENT);
    HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    HFONT old = (HFONT)SelectObject(hdc, hFont);
    std::lock_guard<std::mutex> lk(g_logs_mutex);
    int y = 2;
    for (auto it = g_logs.rbegin(); it != g_logs.rend(); ++it) {
        TextOutA(hdc, 6, y, it->c_str(), (int)it->size());
        y += 16;
        if (y > rc.bottom - 20) break;
    }
    SelectObject(hdc, old);
}

// ---------------- HTTP helpers ----------------
std::string build_status_json() {
    std::lock_guard<std::mutex> lk1(g_logs_mutex);
    std::lock_guard<std::mutex> lk2(g_clients_mutex);
    std::lock_guard<std::mutex> lk3(g_task_mutex);

    std::ostringstream oss;
    oss << "{";
    oss << "\"server_running\": " << (g_server_running ? "true" : "false") << ",";
    oss << "\"clients_running\": " << (g_clients_running ? "true" : "false") << ",";
    oss << "\"workers_running\": " << (g_workers_running ? "true" : "false") << ",";
    oss << "\"active_clients_count\": " << g_active_client_sockets.size() << ",";
    oss << "\"queued_tasks\": " << g_task_queue.size() << ",";
    oss << "\"logs\": [";
    int start = (int)g_logs.size() > 5 ? (int)g_logs.size() - 5 : 0;
    for (size_t i = start; i < g_logs.size(); ++i) {
        std::string esc = g_logs[i];
        for (auto& c : esc) if (c == '\"') c = '\'';
        oss << "\"" << esc << "\"";
        if (i + 1 < g_logs.size()) oss << ",";
    }
    oss << "]}";
    return oss.str();
}

// HTTP: handle session
void handle_session(tcp::socket socket) {
    beast::error_code ec;
    beast::flat_buffer buffer;
    http::request<http::string_body> req;
    http::read(socket, buffer, req, ec);
    if (ec) return;

    if (req.method() == http::verb::get && req.target() == "/status") {
        std::string body = build_status_json();
        http::response<http::string_body> res{ http::status::ok, req.version() };
        res.set(http::field::server, "SocketGDI/Beast");
        res.set(http::field::content_type, "application/json");
        res.keep_alive(req.keep_alive());
        res.body() = body;
        res.prepare_payload();
        http::write(socket, res, ec);
    }
    else if (req.method() == http::verb::post && req.target() == "/send") {
        std::string body = req.body();
        std::vector<std::string> parts;
        boost::split(parts, body, boost::is_any_of("&"));
        std::string client_ip, message;
        for (auto& p : parts) {
            auto eq = p.find('=');
            if (eq != std::string::npos) {
                std::string key = p.substr(0, eq), val = p.substr(eq + 1);
                boost::replace_all(val, "+", " ");
                if (key == "client_ip") client_ip = val;
                if (key == "message") message = val;
            }
        }

        bool sent = false;
        {
            std::lock_guard<std::mutex> lk(g_clients_mutex);
            for (auto& s : g_active_client_sockets) {
                sockaddr_in addr; int len = sizeof(addr);
                getpeername(s, (sockaddr*)&addr, &len);
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
                if (client_ip == ip) {
                    send(s, message.c_str(), (int)message.size(), 0);
                    sent = true;
                    break;
                }
            }
        }

        http::response<http::string_body> res{ http::status::ok, req.version() };
        res.set(http::field::server, "SocketGDI/Beast");
        res.set(http::field::content_type, "text/plain");
        res.keep_alive(req.keep_alive());
        res.body() = sent ? "Message sent" : "Client not found";
        res.prepare_payload();
        http::write(socket, res, ec);
    }
    else {
        // Serve HTML
        std::ostringstream html;
        html << "<!doctype html><html><head><meta charset='utf-8'><title>Socket Status</title>"
            << "<meta http-equiv='refresh' content='3'></head><body><h2>Client Messages</h2>"
            << "<table border='1'><tr><th>IP</th><th>Message</th></tr>";
        {
            std::lock_guard<std::mutex> lk(g_client_msg_mutex);
            for (auto& kv : g_client_messages) {
                html << "<tr><td>" << kv.first << "</td><td>" << kv.second << "</td></tr>";
            }
        }
        html << "</table><h2>Send Message</h2>"
            << "<form method='POST' action='/send'>Client IP: <select name='client_ip'>";
        {
            std::lock_guard<std::mutex> lk(g_client_msg_mutex);
            for (auto& kv : g_client_messages)
                html << "<option value='" << kv.first << "'>" << kv.first << "</option>";
        }
        html << "</select><br>Message: <input type='text' name='message' size='50'><br>"
            << "<input type='submit' value='Send'></form></body></html>";

        http::response<http::string_body> res{ http::status::ok, req.version() };
        res.set(http::field::server, "SocketGDI/Beast");
        res.set(http::field::content_type, "text/html; charset=utf-8");
        res.keep_alive(req.keep_alive());
        res.body() = html.str();
        res.prepare_payload();
        http::write(socket, res, ec);
    }
    socket.shutdown(tcp::socket::shutdown_send, ec);
}

// HTTP listener thread
void http_server_thread() {
    try {
        net::io_context ioc{ 1 };
        tcp::acceptor acceptor{ ioc, tcp::endpoint{net::ip::make_address(HTTP_ADDR), HTTP_PORT} };
        add_log("HTTP server listening on port " + std::to_string(HTTP_PORT));
        g_http_running.store(true);

        while (g_http_running.load()) {
            tcp::socket socket{ ioc };
            beast::error_code ec;
            acceptor.accept(socket, ec);
            if (ec) { std::this_thread::sleep_for(std::chrono::milliseconds(200)); continue; }
            std::thread(&handle_session, std::move(socket)).detach();
        }
    }
    catch (const std::exception& ex) { add_log(std::string("HTTP exception: ") + ex.what()); }
    add_log("HTTP thread exiting");
}

// ---------------- Window Proc ----------------
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        CreateWindowA("BUTTON", "Start Server", WS_VISIBLE | WS_CHILD, 10, 5, 110, 28, hwnd, (HMENU)IDC_BTN_START_SERVER, nullptr, nullptr);
        CreateWindowA("BUTTON", "Stop Server", WS_VISIBLE | WS_CHILD, 130, 5, 110, 28, hwnd, (HMENU)IDC_BTN_STOP_SERVER, nullptr, nullptr);
        CreateWindowA("BUTTON", "Start Clients", WS_VISIBLE | WS_CHILD, 250, 5, 110, 28, hwnd, (HMENU)IDC_BTN_START_CLIENTS, nullptr, nullptr);
        CreateWindowA("BUTTON", "Stop Clients", WS_VISIBLE | WS_CHILD, 370, 5, 110, 28, hwnd, (HMENU)IDC_BTN_STOP_CLIENTS, nullptr, nullptr);
        CreateWindowA("BUTTON", "Start Workers", WS_VISIBLE | WS_CHILD, 490, 5, 110, 28, hwnd, (HMENU)IDC_BTN_START_WORKERS, nullptr, nullptr);
        CreateWindowA("BUTTON", "Stop Workers", WS_VISIBLE | WS_CHILD, 610, 5, 110, 28, hwnd, (HMENU)IDC_BTN_STOP_WORKERS, nullptr, nullptr);
        break;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BTN_START_SERVER:
            if (!g_server_running) { g_server_running.store(true); g_server_thread = std::thread(server_thread_proc); add_log("Server starting..."); }
            break;
        case IDC_BTN_STOP_SERVER:
            if (g_server_running) { g_server_running.store(false); closesocket_safe(g_listen_socket); if (g_server_thread.joinable()) g_server_thread.join(); add_log("Server stopped"); }
            break;
        case IDC_BTN_START_CLIENTS:
            if (!g_clients_running) {
                g_clients_running.store(true);
                for (int i = 0; i < DEFAULT_CLIENT_COUNT; ++i)
                    g_client_threads.emplace_back(internal_client_thread, i + 1);
                add_log("Clients starting...");
            }
            break;
        case IDC_BTN_STOP_CLIENTS:
            if (g_clients_running) { g_clients_running.store(false); for (auto& t : g_client_threads) if (t.joinable()) t.join(); g_client_threads.clear(); add_log("Clients stopped"); }
            break;
        case IDC_BTN_START_WORKERS:
            if (!g_workers_running) { g_workers_running.store(true); for (int i = 0; i < WORKER_COUNT; ++i) g_worker_threads.emplace_back(worker_thread_proc, i + 1); add_log("Workers starting..."); }
            break;
        case IDC_BTN_STOP_WORKERS:
            if (g_workers_running) { g_workers_running.store(false); g_task_cv.notify_all(); for (auto& t : g_worker_threads) if (t.joinable()) t.join(); g_worker_threads.clear(); add_log("Workers stopped"); }
            break;
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc); rc.top += 40;
        paint_logs(hdc, rc);
        EndPaint(hwnd, &ps);
        break;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default: return DefWindowProc(hwnd, msg, wp, lp);
    }
    return 0;
}

// ---------------- Main ----------------
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);

    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = gClassName;
    RegisterClassA(&wc);

    g_hMainWnd = CreateWindowA(gClassName, "Socket Server & Clients", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, WINDOW_W, WINDOW_H, nullptr, nullptr, hInst, nullptr);
    ShowWindow(g_hMainWnd, nCmdShow);
    UpdateWindow(g_hMainWnd);

    // Start HTTP server
    g_http_thread = std::thread(http_server_thread);

    MSG msg{};
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Cleanup
    g_server_running.store(false); closesocket_safe(g_listen_socket); if (g_server_thread.joinable()) g_server_thread.join();
    g_clients_running.store(false); for (auto& t : g_client_threads) if (t.joinable()) t.join();
    g_workers_running.store(false); g_task_cv.notify_all(); for (auto& t : g_worker_threads) if (t.joinable()) t.join();
    g_http_running.store(false); if (g_http_thread.joinable()) g_http_thread.join();
    WSACleanup();
    return 0;
}


int main() {
    HINSTANCE h = GetModuleHandle(nullptr);
    return WinMain(h, nullptr, GetCommandLineA(), SW_SHOWDEFAULT);
}
