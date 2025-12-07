#pragma once
#include <mutex>
#include <thread>
#include  <condition_variable>
#include <queue>
#include  <map>
#include  <vector>


template<typename T>
class ThreadSafeQueue {

private  :
	mutable  std::mutex _mtx;
	std::queue<T> data_queue;
	std::condition_variable cv_;

public  :
	void push(T a) {

		std::lock_guard<std::mutex> lk(_mtx);
		data_queue.push(std::move(a));
		cv_.notify_one();

	}

	void wait_and_pop(T &value) {

		std::unique_lock<std::mutex> lk(_mtx);
		cv_.wait(lk, [this] {
			return !data_queue.empty();
			});
		value =std::move( data_queue.front());
		data_queue.pop();

	}

	bool  try_pop(T& value) {

		std::lock_guard<std::mutex> lk(_mtx);
		if (data_queue.empty()) {
			return false;

		}
		value = std::move(data_queue.front());
		data_queue.pop();
		return true;

	}


	bool  empty() const {

		std::lock_guard<std::mutex> lk(_mtx);
		return data_queue.empty();
	}
};

