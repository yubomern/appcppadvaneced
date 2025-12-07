// AppWebv1.cpp


#include "Include.hpp"
#pragma comment(lib,"Ws2_32.lib")


class Logger {

private  :
    Logger() = default;
    Logger& operator = (const Logger&) = delete;
    Logger(const Logger&) = delete;
    std::mutex _logmtx;
    std::string now_() {
        using namespace std::chrono;
        //auto t = std::ctime(nullptr);
        auto tcr=system_clock::now();
        auto tt_ = system_clock::to_time_t(tcr);
        char buf[32];
        strcpy_s(buf, sizeof(buf), "time starting");
        buf[strcspn(buf, "\n")] = '\0';
       // std::strftime(buf, sizeof(buf), "F %T ", std::localtime(&tt_));
        return std::string(buf);


    }

public  :
    static Logger& logInstance() {
        static Logger  logvfg;
        return logvfg; 
    }
    template<typename ... Args > 
    void lgo(Args && ...args) {
        std::unique_lock<std::mutex> lk_(_logmtx);
        (std::cout <<... << args )<< std::endl;

    }


};

class App {

private  :
    std::mutex _app;
    Logger &logger=Logger::logInstance();
    std::vector<std::function<int(int)>> funcs;
    std::vector <std::future<int>> futs;

public :
    template <typename ...Args  >
    void log(Args &&... arg)
    {
        std::unique_lock<std::mutex> lk_(_app);
        (std::cout << ... << arg) << std::endl;
    }
    App() {
        
        funcs.push_back([](int x) {return x * 2; });
        funcs.push_back([](int y) {
            int res = 1;
            for (int i = 0; i < y; i++)
                res *= i;
            return res;

            });
    }
    App & ruuner() {
        logger.lgo("app waiting for running ...");
        for (size_t i=0 ; i < 10 ; i++)
        for (auto& t : funcs) {
            futs.emplace_back(std::async(std::launch::async, t, i));
        }
        return *this;
    }
    void loop() {
        logger.lgo("app waiting for esults");
        for (auto& f : futs)
        {
            int r = f.get(); logger.lgo("result", r);

        }
           
    }

    void show() { logger.lgo("app finished"); }



};


// ==== Fonctions mathématiques ====
int task1(int x) { return x * 2; }
int task2(int x) { return x * 3; }
int task3(int a, int b) { return a + b; }
int task4(int a, int b) { return a - b; }
int task5(int a, int b) { return a * b; }

// ==== Variables globales ====
std::mutex mtx_;
std::condition_variable cv_;
std::vector<std::string> results;
bool running = true;

// ==== Logger en arrière-plan ====
void loggerThread() {
    while (running) {
        {
            std::unique_lock<std::mutex> lock(mtx_);
            if (!results.empty()) {
                std::string msg = results.back();
                results.pop_back();
                lock.unlock();

                // On logge dans la console
                std::cout << "[Logger] " << msg << std::endl;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

// ==== Exécutions async / thread ====
void runTasks() {
    // Thread avec task1
    std::thread([&] {
        int r = task1(10);
        {
            std::lock_guard<std::mutex> lk(mtx_);
            std::ostringstream oss;
            oss << "Task1(10) = " << r;
            results.push_back(oss.str());
        }
        cv_.notify_one();
        }).detach();

    // async avec task2
    auto fut2 = std::async(std::launch::async, task2, 5);
    {
        int r = fut2.get();
        std::lock_guard<std::mutex> lk(mtx_);
        std::ostringstream oss;
        oss << "Task2(5) = " << r;
        results.push_back(oss.str());
    }

    // packaged_task avec task3
    std::packaged_task<int(int, int)> pt(task3);
    auto fut3 = pt.get_future();
    std::thread(std::move(pt), 7, 8).detach();
    {
        int r = fut3.get();
        std::lock_guard<std::mutex> lk(mtx_);
        std::ostringstream oss;
        oss << "Task3(7+8) = " << r;
        results.push_back(oss.str());
    }

    // Soustraction (task4)
    std::thread([&] {
        int r = task4(20, 6);
        std::lock_guard<std::mutex> lk(mtx_);
        std::ostringstream oss;
        oss << "Task4(20-6) = " << r;
        results.push_back(oss.str());
        }).detach();

    // Multiplication (task5)
    auto fut5 = std::async(std::launch::async, task5, 4, 5);
    {
        int r = fut5.get();
        std::lock_guard<std::mutex> lk(mtx_);
        std::ostringstream oss;
        oss << "Task5(4*5) = " << r;
        results.push_back(oss.str());
    }
}

// ==== Partie GUI Windows/GDI ====
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static std::vector<std::string> display;
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        // Dessiner les résultats
        int y = 20;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            display = results; // copie pour affichage
        }
        for (auto& line : display) {
            TextOutA(hdc, 10, y, line.c_str(), (int)line.size());
            y += 20;
        }

        EndPaint(hwnd, &ps);
    } break;

    case WM_DESTROY:
        running = false;
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// ==== Entrée principale ====
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    // Lancer le logger
    std::thread(loggerThread).detach();

    // Lancer les calculs
    runTasks();

    // ==== Créer fenêtre Win32 ====
    const char CLASS_NAME[] = "CalcWindow";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = (LPCWSTR)CLASS_NAME;

    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(
        0,(LPCWSTR) CLASS_NAME, L"MultiThread Calc + Logger (GDI)",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        500, 400, NULL, NULL, hInstance, NULL);

    if (!hwnd) return 0;

    ShowWindow(hwnd, nCmdShow);

    // Boucle des messages Windows
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        InvalidateRect(hwnd, NULL, TRUE);
    }

    return 0;
}
int main() {

    App app;
    app.ruuner().loop();
    app.show();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));


    HINSTANCE hInstance = GetModuleHandle(nullptr);
    return   WinMain(hInstance, nullptr, GetCommandLineA(), SW_SHOW);
}