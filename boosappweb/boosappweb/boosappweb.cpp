// boosappweb_fixed.cpp
// Windows-only example (uses WinSock2). Compile with Ws2_32.lib
#include <iostream>
#include <string>
#include <atomic>
#include <sstream>
#include <fstream>
#include <thread>
#include <chrono>
#include <mutex>
#include <vector>
#include <queue>
#include <condition_variable>

#if defined(_WIN32)
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#pragma comment(lib, "Ws2_32.lib")
#endif

// ---------- Globals ----------
std::atomic<bool> running(true);
std::atomic<int> counter_file{ 0 };

// small helper for thread-safe logging
std::mutex cout_mtx;
void safe_print(const std::string& s) {
    std::lock_guard<std::mutex> lk(cout_mtx);
    std::cout << s << std::endl;
}

// Producer/consumer queue
std::mutex queue_mtx;
std::condition_variable cv;
std::queue<int> data_queue;
bool producer_finished = false;

// ---------- TcpServer (singleton) ----------
enum class StepSocket { START, INIT, CREATE, BIND, LISTEN, ACCEPTING, COMPLETE, KILLED = -1 };

class TcpServer {
private:
#if defined(_WIN32)
    WSADATA wsdata;
#endif
    SOCKET listen_socket = INVALID_SOCKET;
    sockaddr_in sock_service{};
    StepSocket steper = StepSocket::START;

    // private ctors for singleton
    TcpServer() = default;
    ~TcpServer() {
#if defined(_WIN32)
        if (listen_socket != INVALID_SOCKET) closesocket(listen_socket);
        WSACleanup();
#endif
    }
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    void init() {
        steper = StepSocket::INIT;
#if defined(_WIN32)
        int res = WSAStartup(MAKEWORD(2, 2), &wsdata);
        if (res != 0) {
            safe_print("WSAStartup failed");
            steper = StepSocket::KILLED;
            return;
        }
#endif
        steper = StepSocket::CREATE;
    }

    void create_socket() {
        steper = StepSocket::CREATE;
        listen_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listen_socket == INVALID_SOCKET) {
            safe_print("socket() failed");
#if defined(_WIN32)
            WSACleanup();
#endif
            steper = StepSocket::KILLED;
            return;
        }
        steper = StepSocket::BIND;
    }

    void bind_address(int port = 8089, const std::string& host = "0.0.0.0") {
        steper = StepSocket::BIND;
        sock_service.sin_family = AF_INET;
        sock_service.sin_addr.s_addr = INADDR_ANY; //inet_addr(host.c_str());
        sock_service.sin_port = htons(static_cast<u_short>(port));

        int res = ::bind(listen_socket, reinterpret_cast<sockaddr*>(&sock_service), sizeof(sock_service));
        if (res == SOCKET_ERROR) {
            safe_print(std::string("bind() failed, err: ") + std::to_string(WSAGetLastError()));
            closesocket(listen_socket);
#if defined(_WIN32)
            WSACleanup();
#endif
            steper = StepSocket::KILLED;
            return;
        }

        if (listen(listen_socket, SOMAXCONN) == SOCKET_ERROR) {
            safe_print(std::string("listen() failed, err: ") + std::to_string(WSAGetLastError()));
            closesocket(listen_socket);
            steper = StepSocket::KILLED;
            return;
        }

        // set non-blocking so accept() doesn't block forever and we can respond to running flag
#if defined(_WIN32)
        u_long mode = 1; // 1 -> non-blocking
        ioctlsocket(listen_socket, FIONBIO, &mode);
#endif

        steper = StepSocket::LISTEN;
    }

public:
    static TcpServer& instance() {
        static TcpServer s;
        return s;
    }

    // main runner: sets up socket and accepts connections in a non-blocking loop
    void runner_socket(int port = 8089) {
        // Don't hold any global mutex while doing blocking / system calls. Use safe_print only for console.
        if (steper == StepSocket::START) init();
        if (steper == StepSocket::INIT) create_socket();
        if (steper == StepSocket::CREATE) bind_address(port, "0.0.0.0");

        if (steper == StepSocket::KILLED) {
            safe_print("TcpServer failed during setup");
            return;
        }

        safe_print("TcpServer listening on port " + std::to_string(port));
        steper = StepSocket::ACCEPTING;

        // Accept loop: non-blocking accept + small sleep to avoid busy looping.
        while (running) {
            sockaddr_in client_addr;
            int addrlen = sizeof(client_addr);
            SOCKET client = accept(listen_socket, reinterpret_cast<sockaddr*>(&client_addr), &addrlen);
            if (client == INVALID_SOCKET) {
#if defined(_WIN32)
                int err = WSAGetLastError();
                if (err == WSAEWOULDBLOCK) {
                    // no connection pending, sleep shortly and check again
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    continue;
                }
                else {
                    safe_print(std::string("accept() error: ") + std::to_string(err));
                    break;
                }
#endif
            }
            else {
                // On accepted connection: handle in a detached worker thread or push to queue
                safe_print("Accepted connection - launching handler thread");
                std::thread([client]() {
                    // lightweight echo handler example:
                    char buffer[512];
                    int r = recv(client, buffer, sizeof(buffer) - 1, 0);
                    if (r > 0) {
                        buffer[r] = '\0';
                        safe_print(std::string("Received: ") + buffer);
                        // echo back
                        send(client, buffer, r, 0);
                    }
                    closesocket(client);
                    }).detach();
            }
        }

        // cleanup listening socket
        if (listen_socket != INVALID_SOCKET) {
            closesocket(listen_socket);
            listen_socket = INVALID_SOCKET;
        }
        steper = StepSocket::COMPLETE;
        safe_print("TcpServer stopped");
    }
};

// ---------- Worker functions ----------

void fileReader(const std::string& filename) {
    // open and read file in a loop (example behavior: count lines)
    while (running) {
        std::ifstream in(filename);
        if (!in) {
            safe_print(std::string("error opening file ") + filename);
        }
        else {
            int local_count = 0;
            std::string line;
            while (std::getline(in, line)) {
                ++local_count;
            }
            // update shared counter cheaply
            counter_file += local_count;
            safe_print("fileReader read lines: " + std::to_string(local_count));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void calculator(int a, int b) {
    while (running) {
        int result = a * b;
        safe_print("calculator: a * b = " + std::to_string(result));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void logger_thread() {
    int tick = 0;
    while (running) {
        safe_print(std::string("tick ") + std::to_string(tick++));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

// lancer_app: run a command once, read its entire output and close.
// DO NOT hold global locks across blocking I/O.
void lancer_app_once(const std::string& cmd) {
#if defined(_WIN32)
    FILE* pipe = _popen(cmd.c_str(), "r");
    if (!pipe) {
        safe_print(std::string("Failed to run command: ") + cmd);
        return;
    }
    char buffer[512];
    std::string out;
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        // remove newline for nicer logging
        std::string s(buffer);
        if (!s.empty() && s.back() == '\n') s.pop_back();
        safe_print(std::string("[") + cmd + "] " + s);
    }
    _pclose(pipe);
#else
    (void)cmd; // not implemented on non-windows in this example
#endif
}

// Producer: pushes numbers to queue and notifies
void producer_server(int waitingcount = 10) {
    for (int i = 0; i < waitingcount; ++i) {
        {
            std::lock_guard<std::mutex> lk(queue_mtx);
            data_queue.push(i);
        }
        cv.notify_one();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    {
        std::lock_guard<std::mutex> lk(queue_mtx);
        producer_finished = true;
    }
    cv.notify_all();
}

// Consumer: pop items and handle them (calls lancer_app_once outside of locks!)
void consumer_(int id) {
    while (true) {
        int item = -1;
        {
            std::unique_lock<std::mutex> lk(queue_mtx);
            cv.wait(lk, [] { return !data_queue.empty() || producer_finished; });
            if (data_queue.empty() && producer_finished) {
                safe_print("consumer " + std::to_string(id) + " exiting");
                break;
            }
            item = data_queue.front();
            data_queue.pop();
        } // unlock BEFORE doing heavy work

        safe_print("consumer " + std::to_string(id) + " processing item " + std::to_string(item));
        // Example: spawn a short-lived process reading its output.
        // We call lancer_app_once synchronously here, but it's outside the queue lock.
        lancer_app_once("python -c \"print('hello from python', " + std::to_string(item) + ")\"");
    }
}

// ---------- main ----------
int main() {
    TcpServer& tcp = TcpServer::instance();

    // thread container
    std::vector<std::thread> threads;
    threads.reserve(16);

    // 1) start server runner in its own thread
    threads.emplace_back(&TcpServer::runner_socket, &tcp, 8089);

    // 2) file reader
    threads.emplace_back(fileReader, std::string("app.py"));

    // 3) producer + two consumers
    threads.emplace_back(producer_server, 5);
    threads.emplace_back(consumer_, 1);
    threads.emplace_back(consumer_, 2);

    // 4) logger + calculator
    threads.emplace_back(logger_thread);
    threads.emplace_back(calculator, 10, 5);

    // 5) run some external commands occasionally (example)
    threads.emplace_back([] { lancer_app_once("netstat -ano | findstr :5000"); });
    threads.emplace_back([] {lancer_app_once("python cuur.py"); });
    // Let the program run for a bit then stop
    std::this_thread::sleep_for(std::chrono::seconds(10));
    safe_print("main: requesting stop");
    running = false;

    // wake any waiting consumers
    cv.notify_all();

    for (auto& t : threads) {
        if (t.joinable()) t.join();
    }
    int a;
    safe_print("main: all threads joined. counter_file = " + std::to_string(counter_file.load()));
    std::cin >> a;
    return 0;
}
