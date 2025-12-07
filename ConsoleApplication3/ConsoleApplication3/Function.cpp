

#include "Function.h"



std::string now_iso() {

	using namespace std::chrono;
	auto t = system_clock::now();
	auto  tt = system_clock::to_time_t(t);
	std::tm tm;

#if defined (_WIN32)
	localtime_s(&tm,&tt);


#else 
	localtime_r(&tt, &tm);

#endif 

	std::ostringstream ss; 
	ss << " time" << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
	return ss.str();
}

void log_action(const std::string& str)
{

	std::lock_guard<std::recursive_mutex> lk(tracesMtx);
	if (logFile.is_open()) {
		logFile << "[" << now_iso() << "] " << str << "\n";
		logFile.flush();
	}

}


void add_trace(const  Trace& t) {
	std::lock_guard<std::recursive_mutex> lk(tracesMtx);
	traces.push_back(t);
	std::ostringstream ss;
	ss << t .timestamp << " | " << t.who << " | " << t.action
		<< " | id=" << t.id << " cmd=" << t.command << " exec=" << (t.executed ? "true" : "false")
		<< " | client_id=" << t.client_id;
	log_action(ss.str());
}

// ---------- eqmx file save ----------
void save_eqmx(const Message& msg) {
	std::ofstream eqmx("eqmx.txt", std::ios::app);
	if (eqmx.is_open()) {
		eqmx << now_iso() << " | client_id=" << msg.client_id << " | id=" << msg.id << " | status=" << msg.status << " | command=" << msg.command << " | username=" << msg.username << " | login=" << msg.login << "\n";
		eqmx.close();
	}
}
// ---------- Read CONF.txt ----------
bool read_conf(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) return false;
    std::string line;
    std::string section;
    auto trim = [](std::string s)->std::string {
        size_t a = s.find_first_not_of(" \t");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t");
        return s.substr(a, b - a + 1);
        };
    while (std::getline(f, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        line = trim(line);
        if (line.empty()) continue;
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']') { section = line; continue; }
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string key = trim(line.substr(0, pos));
        std::string val = trim(line.substr(pos + 1));
        std::string s = section;
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        if (s.find("sender") != std::string::npos) {
            if (key == "username") conf.sender_user = val;
            else if (key == "login") conf.sender_login = val;
        }
        else if (s.find("reciver") != std::string::npos || s.find("receiver") != std::string::npos) {
            if (key == "username") conf.receiver_user = val;
            else if (key == "login") conf.receiver_login = val;
        }
        else if (s.find("conf_glob") != std::string::npos) {
            if (key == "host") conf.host = val;
            else if (key == "port") conf.port = std::stoi(val);
            else if (key == "web_port") conf.web_port = std::stoi(val);
        }
        else {
            if (key == "host") conf.host = val;
            if (key == "port") conf.port = std::stoi(val);
            if (key == "web_port") conf.web_port = std::stoi(val);
        }
    }
    return true;
}
std::string mapToJsonString(const std::map<std::string, std::string>& m) {

    return "{data:app}";
}

