#pragma once



#include <iostream>
#include <future>
#include <sstream>
#include <fstream>
#include <regex>
#include <condition_variable>
#include <cstdlib>
#include <thread>
#include <mutex>
#include <queue>
#include <atomic>
#include <vector>
#include <map>
#include <chrono>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <cstring>
#if defined _WIN32
#include <WinSock2.h>
#include <WS2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

