#include "Include.h"
#include <iostream>
#include <sstream>
#include <fstream>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>


#if defined(_WIN32)
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#endif

static std::atomic<int> glob_file_counter{ 0 };
static std::mutex cout_mutex;

void execute_file(ThreadSafeQueue<int>& ts, const std::string& command) {
    FILE* fpipe = _popen(command.c_str(), "r");
    if (!fpipe) {
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cerr << "Failed to open pipe for command: " << command << std::endl;
        return;
    }

    char buffer[512];
    int j = 0;

    while (fgets(buffer, sizeof(buffer), fpipe)) {
        {
            std::lock_guard<std::mutex> lock(cout_mutex);
            std::cout << "[EXEC] " << buffer;
        }
        ts.push(j++);
        glob_file_counter++;
    }

    _pclose(fpipe);
}

void producer(ThreadSafeQueue<int>& s) {
    for (int i = 0; i < 10; i++) {
        s.push(i);
        {
            std::lock_guard<std::mutex> lock(cout_mutex);
            std::cout << "[Producer] Pushed " << i << std::endl;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

void consumer(ThreadSafeQueue<int>& s) {
    int value;
    for (int i = 0; i < 10; i++) {
        s.wait_and_pop(value);
        std::lock_guard<std::mutex> lock(cout_mutex);
        std::cout << "[Consumer] Got " << value << std::endl;
    }
}

void consumer_file(ThreadSafeQueue<int>& ts) {
    int value;
    int processed = 0;
    while (processed < glob_file_counter.load() || glob_file_counter == 0) {
        if (ts.try_pop(value)) {
            std::lock_guard<std::mutex> lock(cout_mutex);
            std::cout << "[Consumer_File] " << value << std::endl;
            processed++;
        }
        else {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
}

int main() {
    ThreadSafeQueue<int> ts;
    std::string command = "python app.py";

    std::thread t1(producer, std::ref(ts));
    std::thread t2(consumer, std::ref(ts));
    std::thread t3(execute_file, std::ref(ts), command);
    std::thread t4(consumer_file, std::ref(ts));

    t1.join();
    t2.join();
    t3.join();
    t4.join();

    std::cout << "All tasks complete!" << std::endl;
    return 0;
}
