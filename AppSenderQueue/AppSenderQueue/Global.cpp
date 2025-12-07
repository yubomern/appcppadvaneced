#include "Global.h"




void TaskQueue::push(std::shared_ptr<Task> t) {

	{
		std::lock_guard<std::mutex> lk(mtx);
		queues.push(std::move(t));
	}
	cv_.notify_one();


}
std::shared_ptr<Task> TaskQueue::pop_wait_or_stop(std::atomic<bool>& running)
{
	{
		std::unique_lock<std::mutex> lk(mtx);
		//this, &running
		cv_.wait(lk, [&]() {

			return !queues.empty() || !running.load();

			});
		if (queues.empty()) return nullptr;

		auto t = queues.front();
		queues.pop();
		return t;
	}
}
bool  TaskQueue::try_pop(std::shared_ptr<Task>& out) {
	std::lock_guard<std::mutex> lk(mtx);
	if (queues.empty()) return false;
	out = queues.front();
	queues.pop();
	return  true;
}


void TaskQueue::notify_all() { cv_.notify_all(); }
TaskQueue& TaskQueue::instance() {
	std::lock_guard<std::mutex> lk(mtx);
		static TaskQueue cfg;
		return cfg;
}


