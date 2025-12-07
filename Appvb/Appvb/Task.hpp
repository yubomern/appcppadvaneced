#pragma once 

#include <string>
#include  <thread>
#include <sstream>
#include <functional>
#include <condition_variable>
#include <mutex>
#include <chrono>
#include <atomic>
#include <fstream>
#include <future>


enum class TaskState {

	READY ,
	RUNNING , 
	FINISHED  ,
	STOPPED ,
	Error ,
};



using  TaskFn = std::function <void(std::atomic<bool> &stopFla)>;




class Task {

private  : 

	void runn_wrapper();

	std::string m_name;
	TaskFn m_fn;
	std::atomic <TaskState> m_state;

	std::atomic <bool> m_stopFlag;


	std::future<void> m_future;
	std::thread m_thread;

	std::mutex m_joinMutex;
public  :

	Task(std::string, TaskFn);
	~Task();
	void start();
	void request_stop();
	void force_stop();
	TaskState get_State() const;
	TaskState set_State(TaskState s);
	void join();
	std::string get_Name() const;

	std::future<void>  get_future();
};
