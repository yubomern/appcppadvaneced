
#include "ThreadSafe.hpp"

template <typename T>
void producer(ThreadSafe <T>& th) {

	for (size_t i = 0; i < 20; i++) {
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
		T data = static_cast<T>(i * 10);
		th.push(data);

	}
}

template <typename T>
void consumer(ThreadSafe <T>& th) {

	for (size_t i = 0; i < 10; i++) {
		T val = th.pop();
		std::cout << " consumer  " << val << std::endl;
	}

}