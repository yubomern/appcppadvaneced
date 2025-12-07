#pragma once
#if defined (_WIN32)
#include<WinSock2.h>
#include  <WS2tcpip.h>
#include <Windows.h>
#pragma commant(lib,"WS2_32.lib")
#else 
#include  <sys/socket.h>
#include  <inetin/in.h>
#endif  
#include  <mutex>
#include <thread>
#include <vector>
#include  <queue>
#include  <string>
#include  <sstream>
#include  <fstream>
#include  <atomic>
#include  <deque>
#include  <condition_variable>
#include  <cctype>
#include  <boost/asio.hpp>
#include  <boost/beast/core.hpp>
#include  <boost/beast/http.hpp>
#include <iostream>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

typedef struct ClientInfo ClientInfo; 
struct ClientInfo {
	int id;
	std::string ip;
	int port;
	SOCKET sock;
};


std::vector<ClientInfo> g_clients;
std::mutex g_clients_mutex;
std::queue <std::string> g_logs;
std::mutex g_logs_mutex;
std::atomic<bool> g_running{ true };
std::deque <std::string> g_data;
const int MAX_DEQUE_SIZE = 1000;
template<typename T>
std::string typeToStr(T t) {
	std::stringstream ss(t);
	return ss.str();
}
void add_log(const std::string& msg)
{
	std::lock_guard<std::mutex> lk(g_logs_mutex);
	g_data.push_back(msg);
	if (g_data.size() > MAX_DEQUE_SIZE)
		g_data.pop_front();
	std::cout << msg << std::endl;
}












