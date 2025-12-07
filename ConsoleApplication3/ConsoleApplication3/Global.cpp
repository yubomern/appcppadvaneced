#include "Global.h"




std::string g_str_logger="Global.h";
std::atomic<bool> running(true);
std::queue<Message> senderQueue;
std::queue<Outgoing> mqttOutQueue;
std::queue<Message> receiverExecQueue;

std::recursive_mutex mtx;
std::condition_variable_any cv_sender_to_mqtt;
std::condition_variable_any cv_mqtt_to_receiver;
Config conf;

std::vector<Trace> traces;
std::recursive_mutex tracesMtx;
std::ofstream logFile;

Message lastReceived;
std::recursive_mutex lastReceivedMtx;
std::string file_content;
std::string lastPublishedJson;
std::recursive_mutex lastPublishedMtx;