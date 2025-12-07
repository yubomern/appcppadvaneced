#include "TaskManager.hpp"
#include <algorithm>
#include <memory>


TaskManager::TaskManager(HWND handleNotif) {

    this->m_hwndNotify = handleNotif;
}


TaskManager :: ~TaskManager() { stop_all(); }


void TaskManager::add_task(std::shared_ptr<Task> task)
{
    {
        std::lock_guard<std::mutex> lg(m_mutex);
        m_tasks.push_back(task);
    }




}


void TaskManager::start_all() {

    std::lock_guard<std::mutex>  lg(m_mutex);

    for (auto& t : m_tasks) t->start();
    notify_ui();
}


void TaskManager::stop_all() {
    std::lock_guard<std::mutex> lg(m_mutex);
    for (auto& t : m_tasks) {
        t->request_stop();
    }
    notify_ui();
}

std::vector<std::pair<std::string, TaskState>> TaskManager::snapshot() {
    std::vector<std::pair<std::string, TaskState>> out;
    std::lock_guard<std::mutex> lg(m_mutex);
    for (auto& t : m_tasks) {
        out.emplace_back(t->get_Name(), t->get_State());
    }
    return out;
}

void  TaskManager::notify_ui() {

    if (m_hwndNotify && ::IsWindow(m_hwndNotify)) ::PostMessage(m_hwndNotify, WM_TAST_UPDATE, 0, 0);
}

