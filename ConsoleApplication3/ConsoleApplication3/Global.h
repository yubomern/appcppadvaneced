#pragma once
#include <string>
#include  <iostream>
#include  <sstream>
#include  <fstream>
#include "Include.h"



typedef struct Message  Message;
typedef struct Outgoing  Outgoing;
typedef  struct  Trace Trace;
typedef  struct  Number Number;
typedef struct Config Config;
// ---------- Data structures ----------
struct Message {
    std::string id;
    std::string status;
    std::string command;
    std::string username;
    std::string login;
    std::string client_id;
};
struct Number {
    int a;
    std::string nb;
    Number* next;
};
struct Outgoing {
    std::string topic;
    std::string payload;
};

struct Trace {
    std::string id;
    std::string status;
    std::string command;
    std::string action;
    bool executed = false;
    std::string who;
    std::string timestamp;
    std::string client_id;
};
// ---------- Config ----------
struct Config {
    std::string sender_user = "testsender";
    std::string sender_login = "sender12";
    std::string receiver_user = "testreciever";
    std::string receiver_login = "testreciver12";
    std::string host = "127.0.0.1";
    int port = 1883;
    int web_port = 18084;
};
// ---------- Globals ----------
extern std::queue<Message> senderQueue;
extern std::queue<Outgoing> mqttOutQueue;
extern std::queue<Message> receiverExecQueue;
extern  Config conf;
extern std::recursive_mutex mtx;
extern std::condition_variable_any cv_sender_to_mqtt;
extern std::condition_variable_any cv_mqtt_to_receiver;
extern std::atomic<bool> running;

extern std::vector<Trace> traces;
extern std::recursive_mutex tracesMtx;
extern std::ofstream logFile;
extern std::string g_str_logger;
extern Message lastReceived;
extern std::recursive_mutex lastReceivedMtx;
extern  std::string file_content;
extern std::string lastPublishedJson;
extern  std::recursive_mutex lastPublishedMtx;