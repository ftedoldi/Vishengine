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

/**
 * \brief Threads that share the work of a loop with the thread that starts it.
 */
class ThreadPool {
public:
    /**
     * \brief Starts the threads.
     * \param threadCount How many threads run a loop, with the one that starts it: with 1 everything runs there.
     */
    explicit ThreadPool(std::size_t threadCount = GetDefaultThreadCount());

    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;

    ThreadPool& operator=(const ThreadPool&) = delete;

    ThreadPool(ThreadPool&&) = delete;

    ThreadPool& operator=(ThreadPool&&) = delete;

#pragma region Getters

    /**
     * \brief Tells how many threads run a loop.
     * \return The number of threads, with the one that starts the loop.
     */
    [[nodiscard]] std::size_t GetThreadCount() const;

    /**
     * \brief Tells how many threads are worth using on this computer.
     * \return The number of threads, from 1 to 8.
     */
    [[nodiscard]] static std::size_t GetDefaultThreadCount();

#pragma endregion

    /**
     * \brief Runs a loop in chunks, in any order and in several threads, and returns when they are all done. A loop
     *  that begins while another one runs, e.g. inside it, stays in its thread.
     * \tparam Function A callable that takes the begin and the end of a chunk.
     * \param count How many elements the loop has.
     * \param chunkSize How many elements a chunk has, more than 0. The last one may have fewer, and a single one stays
     *  in the calling thread.
     * \param function Does the elements from begin to end, excluded. It is called as const, from several threads at
     *  once. If it throws, the chunks that are left are skipped and the exception comes out of here.
     */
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

    // Returns when there is a job after the one of lastGeneration, which becomes the new one, or false when the pool stops.
    [[nodiscard]] bool _waitForJob(uint64_t& lastGeneration);

    std::vector<std::thread> _workers{};

    // Protects the next three members and Job::Exception.
    std::mutex _mutex{};

    std::condition_variable _wakeCondition{};

    std::size_t _sleepingWorkerCount{0};

    bool _isStopping{false};

    // Incremented at every job, with the mutex. The workers that are about to sleep read it without.
    std::atomic<uint64_t> _generation{0};

    // The running job, as long as there are chunks to start. A worker counts itself, then reads it: see _run().
    std::atomic<Job*> _job{};

    // Workers that may be running the job.
    std::atomic<std::size_t> _activeWorkerCount{0};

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
