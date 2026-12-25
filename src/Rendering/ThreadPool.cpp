#include "ThreadPool.h"

ThreadPool::ThreadPool (unsigned int threadCount) {
  for (unsigned int i = 0; i < threadCount; i++) {
    workers.emplace_back([this]() {
      while (true) {
        std::function<void()> task;

        {
          std::unique_lock<std::mutex> lock (queueMutex);

          condition.wait(lock, [this]() {
            return stopping || !tasks.empty();
          });

          if (stopping && tasks.empty()) {
            return;
          }

          task = std::move(tasks.front());
          tasks.pop();
          activeTasks++;
        } // Lock goes out of scope and unlocks mutex

        task();

        {
          std::lock_guard<std::mutex> lock (queueMutex);
          activeTasks--;
          if (tasks.empty() && activeTasks == 0) {
            finishedCondition.notify_all();
          }
        }
      }
    });
  }
}

void ThreadPool::enqueue(std::function<void()> task) {
  {
    std::lock_guard<std::mutex> lock (queueMutex);
    tasks.push(std::move(task));
  }

  condition.notify_one();
}

void ThreadPool::wait() {
  std::unique_lock<std::mutex> lock(queueMutex);
  finishedCondition.wait(lock, [this]() {
    return tasks.empty() && activeTasks == 0;
  });
}

ThreadPool::~ThreadPool() {
  {
    std::lock_guard<std::mutex> lock (queueMutex);
    stopping = true;
  }

  condition.notify_all();

  for (std::thread& worker : workers) {
    worker.join();
  }
}
