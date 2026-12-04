#pragma once

#include <atomic>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// Threads that share the work of a loop with the thread that starts it.
class ThreadPool {
public:
    // Number of threads that run a loop, including the one that starts it: with 1 everything runs there.
    explicit ThreadPool(std::size_t threadCount = GetDefaultThreadCount());

    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;

    ThreadPool& operator=(const ThreadPool&) = delete;

    ThreadPool(ThreadPool&&) = delete;

    ThreadPool& operator=(ThreadPool&&) = delete;

#pragma region Getters

    [[nodiscard]] std::size_t GetThreadCount() const;

    [[nodiscard]] static std::size_t GetDefaultThreadCount();

#pragma endregion

    // Splits [0, count) in chunks of chunkSize elements (the last one can be smaller) and calls function(begin, end) for each
    // of them, in any order and from any thread. Returns when they are all done.
    // A single chunk runs in the calling thread. So do all of them when the pool is already running a loop, e.g. in a nested
    // call. If function throws, the chunks not started yet are skipped, and an exception is rethrown here.
    // The function is called from several threads at once: it is taken, and called, as const.
    template<typename Function>
        requires std::invocable<const Function&, std::size_t, std::size_t>
    void ParallelFor(std::size_t count, std::size_t chunkSize, const Function& function);

private:
    struct Job {
        void (*Invoke)(const void* context, std::size_t begin, std::size_t end){};
        const void* Context{};
        std::size_t Count{};
        std::size_t ChunkSize{};

        std::atomic<std::size_t> NextChunk{0};
        std::exception_ptr Exception{};
    };

    void _run(Job&& job);

    // Runs the chunks of the job until there are none left.
    void _work(Job& job);

    void _runWorker();

    std::vector<std::thread> _workers{};

    // Protects the members below and Job::Exception.
    std::mutex _mutex{};

    std::condition_variable _wakeCondition{};

    std::condition_variable _doneCondition{};

    // The running job, as long as there are chunks to start.
    Job* _job{};

    // Workers that are running the job.
    std::size_t _activeWorkerCount{0};

    bool _isStopping{false};

    // Incremented at every job: also read without the mutex, by the workers that are about to sleep.
    std::atomic<uint64_t> _generation{0};

    std::atomic<bool> _isBusy{false};
};

template<typename Function>
    requires std::invocable<const Function&, std::size_t, std::size_t>
void ThreadPool::ParallelFor(const std::size_t count, const std::size_t chunkSize, const Function& function) {
    _run(Job{.Invoke = [](const void* const context, const std::size_t begin, const std::size_t end) {
                 (*static_cast<const Function*>(context))(begin, end);
             },
             .Context = std::addressof(function),
             .Count = count,
             .ChunkSize = chunkSize});
}
