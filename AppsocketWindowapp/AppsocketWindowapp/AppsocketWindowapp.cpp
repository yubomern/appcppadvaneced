#include <iostream>
#include <string>
#include <atomic>
#include <thread>
#include <mutex>
#include <vector>
#include <condition_variable>
#include <queue>
#include <fstream>
#include <chrono>

#if defined (_WIN32)
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#pragma comment(lib, "Ws2_32.lib")
#endif

// ======================================================
// GLOBALS
std::atomic<bool> running(true);
std::mutex _mtx;
std::condition_variable cv;
std::queue<int> data_queue;
bool producer_finished = false;

// ======================================================
// Enum for server states
enum class StepSocket {
    START, INIT, CREATE, BIND, LISTEN, COMPLETE, KILLED = -1
};

// ======================================================
// TcpServer with chaining (using *this)
class TcpServer {
private:
    WSADATA wsdata{};
    int Iresult = 0;
    SOCKET socket_ = INVALID_SOCKET;
    sockaddr_in sock_service{};
    StepSocket steper = StepSocket::START;

    TcpServer() = default;

public:
    ~TcpServer() {
        if (socket_ != INVALID_SOCKET) closesocket(socket_);
        WSACleanup();
    }

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    static TcpServer& instance() {
        static TcpServer tfg;
        return tfg;
    }

    TcpServer& init() {
        steper = StepSocket::INIT;
        Iresult = WSAStartup(MAKEWORD(2, 2), &wsdata);
        if (Iresult != NO_ERROR) {
            std::cerr << "WSAStartup failed\n";
            steper = StepSocket::KILLED;
        }
        else {
            steper = StepSocket::CREATE;
        }
        return *this;
    }

    TcpServer& create() {
        if (steper == StepSocket::KILLED) return *this;
        socket_ = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_ == INVALID_SOCKET) {
            std::cerr << "socket creation failed\n";
            steper = StepSocket::KILLED;
        }
        else {
            steper = StepSocket::BIND;
        }
        return *this;
    }

    TcpServer& bind_address(int port = 8089, std::string host = "127.0.0.1") {
        if (steper == StepSocket::KILLED) return *this;

        sock_service.sin_family = AF_INET;
        sock_service.sin_addr.s_addr = INADDR_ANY;
        sock_service.sin_port = htons(port);

        Iresult = bind(socket_, (sockaddr*)&sock_service, sizeof(sock_service));
        if (Iresult == SOCKET_ERROR) {
            std::cerr << "bind failed: " << WSAGetLastError() << "\n";
            steper = StepSocket::KILLED;
        }
        else {
            steper = StepSocket::LISTEN;
        }
        return *this;
    }

    TcpServer& listen_loop() {
        if (steper == StepSocket::LISTEN) {
            if (listen(socket_, SOMAXCONN) == SOCKET_ERROR) {
                std::cerr << "listen failed: " << WSAGetLastError() << "\n";
                steper = StepSocket::KILLED;
            }
            else {
                std::cout << "Server listening on port...\n";
                steper = StepSocket::COMPLETE;
            }
        }
        return *this;
    }

    void run() {
        if (steper == StepSocket::COMPLETE) {
            std::cout << "Server ready to accept clients...\n";
            while (running) {
                SOCKET client = accept(socket_, nullptr, nullptr);
                if (client != INVALID_SOCKET) {
                    std::lock_guard<std::mutex> lk(_mtx);
                    std::cout << "Client connected!\n";
                    closesocket(client);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        }
    }
};

// ======================================================
// Worker functions
void fileReader(const std::string& filename) {
    while (running) {
        std::ifstream in(filename);
        if (!in) {
            std::lock_guard<std::mutex> lk(_mtx);
            std::cerr << "error opening file: " << filename << "\n";
        }
        std::string line;
        while (std::getline(in, line)) {
            std::lock_guard<std::mutex> lk(_mtx);
            std::cout << "[FileReader] " << line << "\n";
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void calculator(int a, int b) {
    while (running) {
        {
            std::lock_guard<std::mutex> lk(_mtx);
            std::cout << "[Calculator] " << a << " * " << b << " = " << (a * b) << "\n";
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

void logger() {
    int tick = 0;
    while (running) {
        {
            std::lock_guard<std::mutex> lk(_mtx);
            std::cout << "[Logger] tick " << tick++ << "\n";
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
}

void lancer_app(const std::string& cmd) {
    FILE* pfile = _popen(cmd.c_str(), "r");
    if (!pfile) {
        std::lock_guard<std::mutex> lk(_mtx);
        std::cerr << "Error running: " << cmd << "\n";
        return;
    }

    char buffer[1024];
    while (running && fgets(buffer, sizeof(buffer), pfile)) {
        std::lock_guard<std::mutex> lk(_mtx);
        std::cout << "[Process] " << buffer;
    }
    _pclose(pfile);
}

void producer_server(int n = 10) {
    for (int i = 0; i < n; i++) {
        {
            std::lock_guard<std::mutex> lk(_mtx);
            data_queue.push(i);
            std::cout << "[Producer] produced " << i << "\n";
        }
        cv.notify_one();
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    {
        std::lock_guard<std::mutex> lk(_mtx);
        producer_finished = true;
    }
    cv.notify_all();
}

void consumer_(int id) {
    while (true) {
        std::unique_lock<std::mutex> lk(_mtx);
        cv.wait(lk, [] { return !data_queue.empty() || producer_finished; });

        if (data_queue.empty() && producer_finished) {
            std::cout << "[Consumer " << id << "] finished\n";
            break;
        }

        int data = data_queue.front();
        data_queue.pop();
        std::cout << "[Consumer " << id << "] consumed " << data << "\n";
    }
}

// ======================================================
// MAIN


class Foo {

public  :
    Foo& setA(int a) { this->a = a; return *this; }
    Foo* AddA(int others) {  a=this->a + others;  return this; }
    void print() { std::cout << a << std::endl; }
    void watch_Directory(const std::string& path) {
        HANDLE hdir = CreateFileA(
            path.c_str(),
            FILE_LIST_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
            NULL
        );
        if (hdir == INVALID_HANDLE_VALUE) {
            std::cerr << "error handle" << std::endl;
            return;
        }
        char buffer[1024];
        DWORD bytesReader;
        while (true) {
            if (ReadDirectoryChangesW(
                hdir,
                buffer,
                sizeof(buffer),
                TRUE, // watch subdirectories
                FILE_NOTIFY_CHANGE_FILE_NAME |
                FILE_NOTIFY_CHANGE_DIR_NAME |
                FILE_NOTIFY_CHANGE_SIZE |
                FILE_NOTIFY_CHANGE_LAST_WRITE,
                &bytesReader,
                NULL,
                NULL
            )) {
                FILE_NOTIFY_INFORMATION* fni = (FILE_NOTIFY_INFORMATION*)buffer;
                do {
                    std::wstring fileName(fni->FileName, fni->FileNameLength / sizeof(WCHAR));
                    std::wcout << L"Change detected: " << fileName << std::endl;

                    if (fni->NextEntryOffset == 0)
                        break;
                    fni = (FILE_NOTIFY_INFORMATION*)((char*)fni + fni->NextEntryOffset);
                } while (true);
            }
            Sleep(100); // avoid tight loop
        }

        CloseHandle(hdir);
    }


    
private  :
    int a;
};
int main() {
    TcpServer& tcp = TcpServer::instance();
    std::string  path = "C:\\Users\\hp\\Desktop\\postgrescpp\\AppsocketWindowapp\\AppsocketWindowapp";
    Foo f;
    f.setA(14).AddA(14)->print();
    std::cout << "watching file" << std::endl;
    tcp.init()
        .create()
        .bind_address(8089, "127.0.0.1")
        .listen_loop();

    std::vector<std::thread> threads;
    threads.emplace_back([&tcp] { tcp.run(); });
    threads.emplace_back(fileReader, "app.py");
    threads.emplace_back(calculator, 3, 7);
    threads.emplace_back(logger);
    threads.emplace_back(producer_server, 5);
    threads.emplace_back(consumer_, 1);
    threads.emplace_back(consumer_, 2);
    threads.emplace_back([&f,path] {
        f.AddA(18)->watch_Directory(path);
        });
    threads.emplace_back(lancer_app, "python app.py");
    threads.emplace_back([&f] {f.print(); });
    std::this_thread::sleep_for(std::chrono::seconds(10));
    running = false;

    for (auto& th : threads) if (th.joinable()) th.join();
    std::cout << "Application exiting...\n";
    return 0;
}
