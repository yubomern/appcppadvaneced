#include "ConsumerProducer.hpp"
#include "ThreadSafe.hpp"

template <typename T>
void producer(ThreadSafe <T>& th);

template <typename T>
void consumer(ThreadSafe <T>& th); 