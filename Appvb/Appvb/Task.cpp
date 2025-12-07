#include "Task.hpp"
#include <iostream>
#include  <sstream>
#include <chrono>
#include  <exception>
#include <map>
#include <string>
#include <Windows.h>


Task::Task(std::string name, TaskFn fn) :
	m_name(std::move(name)),
	m_fn(fn),
	m_state(TaskState::READY),
	m_stopFlag(false) {

}



Task::~Task() {

	request_stop();
	if (m_thread.joinable()) {

		try {
			m_thread.join();
		}
		catch (...) {

		}

		if (m_future.valid()) {
			try {

			}
			catch (...) {

			}
		}
	}
}


void Task::start() {
	  
	TaskState expected = TaskState::READY;

	if (!m_state.compare_exchange_strong(expected, TaskState::RUNNING)) {

		return;
	}


	if (m_name.find("async") != std::string::npos) {

		m_future = std::async(std::launch::async, [this]() {
			 
			runn_wrapper();
			 
			});

	}
	else {
		m_thread = std::thread([this]() {
			runn_wrapper();
			});
	}


}


void Task::request_stop() {

	m_stopFlag.store(true);
}


void Task::force_stop() {
	request_stop();
}


std::string Task::get_Name()const {
	return m_name;
}

TaskState  Task::get_State() const {

	return m_state.load();
}
std::future<void>  Task::get_future() {
	return std::move(m_future);
}


void Task::runn_wrapper() {
	try {

		m_fn(m_stopFlag);
		if (m_stopFlag.load()) {
			m_state.store(TaskState::STOPPED);
		}
		else  m_state.store(TaskState::FINISHED);
	}
	catch (const std::exception &ex) {
		(void)ex;
		m_state.store(TaskState::Error);

		}
	catch (...) { m_state.store(TaskState::Error); }
}
void  Task::join() {

	std::lock_guard<std::mutex> lg(m_joinMutex);
	if (m_thread.joinable()) m_thread.join();
	if (m_future.valid()) m_future.wait();
}