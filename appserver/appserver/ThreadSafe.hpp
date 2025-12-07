#pragma once


#include "Include.h"
#include <iostream>

template<typename T>
class ThreadSafe {
public :
	inline void push(T value) {
		{
			std::lock_guard<std::mutex> lk(mutex_queue);
			queus.push(value);
			cv_.notify_one();
		}

	}
	inline T pop() {
		{
			std::unique_lock<std::mutex> lk(mutex_queue);

			cv_.wait(lk, [this] {
				return !queus.empty();
				});

			T val = std::move(queus.front());
			queus.pop();
			return val;
		}
	}


private:
	mutable std::mutex mutex_queue;
	std::condition_variable cv_;
	std::queue<T>queus;

};


