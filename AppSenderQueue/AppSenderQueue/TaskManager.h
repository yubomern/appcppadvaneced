#pragma once
#include "Include.h"
#include "Global.h"



class TaskManager : public std::enable_shared_from_this<TaskManager> {


private  :
	static std::mutex controlmutex_;
	std::atomic <bool> running_;
	TaskQueue taskQueue;
	TaskQueue seqQueue;
	std::vector <std::thread>  worker_;
	std::thread sequentielThread_;
	TaskManager() : running_(false) {}
	~TaskManager() {
		stop();
	}
	void worker_loop(int worker_id);
	void sequentiel_loop();

public :
	TaskManager(const TaskManager&) = delete;
	TaskManager& operator=(const TaskManager&) = delete;
	static std::shared_ptr<TaskManager> instance();
	void start(size_t  num_workers = 3);
	void stop();
	void submit_pararlele(int id  , TaskFn fn );
	void submit_sequenetiel(int id, TaskFn fn);
	bool  isRunning() const;



};


std::mutex TaskManager::controlmutex_;