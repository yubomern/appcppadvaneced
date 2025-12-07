#pragma once

#include "Global.h"
extern  std::string now_iso();
extern  void log_action(const std::string& s);
extern  void add_trace(const Trace& t);
extern  void save_eqmx(const Message& msg);
extern  bool read_conf(const std::string& path);
extern  std::string mapToJsonString(const std::map<std::string, std::string>& m);
