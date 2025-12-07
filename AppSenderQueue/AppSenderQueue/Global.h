#pragma once
#include "Include.h"



using TaskFn = std::function <void(bool)>;



typedef struct   Task Taks;

struct Task {

	int id;
	TaskFn fn ;
	Task (int id , TaskFn fn) : id(id) , fn( std::move(fn)){}


};


class TaskQueue {

private  : 

	static std::mutex  mtx;
	std::condition_variable cv_; 
	std::queue <std::shared_ptr<Task>>  queues;

public  :
	TaskQueue() = default;

	TaskQueue(const TaskQueue&) = delete;
	TaskQueue& operator  = (const TaskQueue&) = delete;
	static TaskQueue& instance();
	void  notify_all();
	bool  try_pop(std::shared_ptr<Task> &out); 
	std::shared_ptr<Task>  pop_wait_or_stop(std::atomic<bool>& running);
	void push(std::shared_ptr<Task> t);

};


std::mutex  TaskQueue::mtx;