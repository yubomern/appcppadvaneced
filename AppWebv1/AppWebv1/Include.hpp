
#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <future>
#include <condition_variable>
#include <sstream>
#include <chrono>
#include <functional>
#include <cstdlib>


#include <cstdio>
#include <cstring>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <windows.h>
using tcp = boost::asio::ip::tcp;
namespace beast = boost::beast;
namespace http = beast::http;
// Optional boost includes (only if compiled with -DBOOST_WEB)
#ifdef BOOST_WEB
#include <boost/asio.hpp>
#include <boost/beast.hpp>
using tcp = boost::asio::ip::tcp;
namespace beast = boost::beast;
namespace http = beast::http;
#endif


/*
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <chrono>
#include <functional>
#include  <ctime>
#include <atomic>
#include  <numeric>
*/