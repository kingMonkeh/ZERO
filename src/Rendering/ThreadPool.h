#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

class ThreadPool {
  private:
    std::vector<std::thread> workers;
    std::queue<std::function<void()>> tasks;
    std::mutex queueMutex;
    std::condition_variable condition;
    std::condition_variable finishedCondition;
    unsigned int activeTasks = 0;
    bool stopping = false;

  public:
    explicit ThreadPool (unsigned int threadCount);
    ~ThreadPool();
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    void enqueue (std::function<void()> task);
    void wait();

    unsigned int getThreadCount() const {
      return static_cast<unsigned int>(workers.size());
    }
};
