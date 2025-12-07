// simplified_runpy_with_futures.cpp
#include <iostream>
#include <thread>
#include <future>
#include <vector>
#include <chrono>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <string>
#include <atomic>
#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <Windows.h>
#endif

#define BUFFER_SIZE 8192

// Shared queue & sync for python output lines
std::mutex pymutex;
std::condition_variable cv_py;
std::deque<std::string> outputQueue;

// Count how many _runpy instances are currently running
std::atomic<int> runpy_count{ 0 };

// _runpy: reads lines from process and pushes them to the queue
int _runpy(const std::string& cmd_app) {
    FILE* pFile = _popen(cmd_app.c_str(), "r");
    if (!pFile) {
        std::lock_guard<std::mutex> lk(pymutex);
        outputQueue.emplace_back(std::string("[_runpy] popen failed for: ") + cmd_app);
        cv_py.notify_one();
        return -1;
    }

    runpy_count.fetch_add(1, std::memory_order_relaxed);
    char buffer[BUFFER_SIZE] = { 0 };

    while (fgets(buffer, sizeof(buffer), pFile)) {
        buffer[strcspn(buffer, "\n")] = '\0';
        {
            std::lock_guard<std::mutex> lk(pymutex);
            outputQueue.emplace_back(std::string("[") + cmd_app + "] " + buffer);
        }
        cv_py.notify_one();
    }

    _pclose(pFile);

    {
        std::lock_guard<std::mutex> lk(pymutex);
        outputQueue.emplace_back(std::string("[") + cmd_app + "] process ended");
    }
    cv_py.notify_one();

    runpy_count.fetch_sub(1, std::memory_order_relaxed);
    return 0;
}

// small helper to non-blocking-check a future and get result if ready
template<typename T>
bool try_get_future(std::future<T>& fut, T& out) {
    using namespace std::chrono_literals;
    if (fut.wait_for(0ms) == std::future_status::ready) {
        out = fut.get();
        return true;
    }
    return false;
}

int main() {
    std::cout << "Demo: launching multiple runpy with futures + condition_variable\n";

    // Launch some example futures (other tasks)
    std::vector<std::future<int>> futures;
    futures.push_back(std::async(std::launch::async, []() { std::this_thread::sleep_for(std::chrono::microseconds(200)); return 1; }));
    futures.push_back(std::async(std::launch::async, []() { std::this_thread::sleep_for(std::chrono::microseconds(400)); return 2; }));

    // Launch two python GUI processes (example) using async -> futures
    // Use "python -u gui.py" for unbuffered output if using Python
    futures.push_back(std::async(std::launch::async, _runpy, std::string("python -u gui.py")));
    futures.push_back(std::async(std::launch::async, _runpy, std::string("python -u gui.py")));

    // main loop: consume python output and poll futures without blocking main flow
    bool done_collecting_futures = false;
    std::vector<int> collected_future_results;
    collected_future_results.reserve(futures.size());

    while (true) {
        // Wait for up to 200ms for new output or timeout to poll futures often
        std::unique_lock<std::mutex> lk(pymutex);
        cv_py.wait_for(lk, std::chrono::milliseconds(200), [] { return !outputQueue.empty(); });

        // Drain queue
        while (!outputQueue.empty()) {
            std::string line = std::move(outputQueue.front());
            outputQueue.pop_front();
            lk.unlock();
            // process the line (printed here, but could be push to logger)
            std::cout << line << std::endl;
            lk.lock();
        }
        lk.unlock();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        // Poll futures: collect results when they're ready (non-blocking)
        for (auto it = futures.begin(); it != futures.end();) {
            // we cannot call get() on a future unless it is ready
            // try to get by checking wait_for(0)
            if (it->wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
                // get result (will not block)
                int v = it->get();
                collected_future_results.push_back(v);
                // erase future from vector by swapping with end
                it = futures.erase(it);
                continue;
            }
            ++it;
        }

        // Termination condition:
        // - no outstanding runpy processes (runpy_count == 0)
        // - and no pending output in queue
        // - and no remaining futures to wait for
        {
            std::lock_guard<std::mutex> lk2(pymutex);
            if (runpy_count.load(std::memory_order_relaxed) == 0 &&
                outputQueue.empty() &&
                futures.empty()) {
                break;
            }
        }

        // main can do other periodic work here if needed
        // std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    std::cout << "Collected future results: ";
    for (int v : collected_future_results) std::cout << v << " ";
    std::cout << std::endl;

    std::cout << "All done, exiting main.\n";
    return 0;
}
