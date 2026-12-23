#include "ThreadPool.h"

#include <algorithm>
#include <cassert>
#include <chrono>

ThreadPool::ThreadPool(const std::size_t threadCount) {
    for (std::size_t i{1}; i < threadCount; ++i) {
        _workers.emplace_back([this] { _runWorker(); });
    }
}

ThreadPool::~ThreadPool() {
    {
        const std::lock_guard lock{_mutex};
        _isStopping = true;
    }
    _wakeCondition.notify_all();
    for (auto& worker : _workers) {
        worker.join();
    }
}

#pragma region Getters

std::size_t ThreadPool::GetThreadCount() const {
    return _workers.size() + 1;
}

std::size_t ThreadPool::GetDefaultThreadCount() {
    // Two hardware threads per core is the common case, and the loops are mostly limited by the memory: the second thread of a
    // core adds little. (0 means unknown.)
    return std::clamp<std::size_t>(std::thread::hardware_concurrency() / 2, 1, 8);
}

#pragma endregion

void ThreadPool::_run(Job&& job) {
    assert(job.ChunkSize > 0);
    if (job.Count == 0) {
        return;
    }
    const auto chunkCount{(job.Count - 1) / job.ChunkSize + 1};
    if (chunkCount == 1 || _workers.empty() || _isBusy.exchange(true, std::memory_order_acquire)) {
        for (std::size_t begin{0}; begin < job.Count; begin += job.ChunkSize) {
            job.Invoke(job.Context, begin, std::min(begin + job.ChunkSize, job.Count));
        }
        return;
    }

    _job = &job;
    std::size_t sleepingWorkerCount{};
    {
        const std::lock_guard lock{_mutex};
        ++_generation;
        sleepingWorkerCount = _sleepingWorkerCount;
    }
    for (std::size_t i{0}; i < std::min(chunkCount - 1, sleepingWorkerCount); ++i) {
        _wakeCondition.notify_one();
    }

    _work(job);

    // From now on no worker can start. One that counted itself before may have the job: its chunk is the last, so the wait is short.
    _job = nullptr;
    while (_activeWorkerCount != 0) {
        std::this_thread::yield();
    }
    _isBusy.store(false, std::memory_order_release);
    if (job.Exception) {
        std::rethrow_exception(job.Exception);
    }
}

void ThreadPool::_work(Job& job) {
    while (true) {
        const auto begin{job.NextChunk.fetch_add(1, std::memory_order_relaxed) * job.ChunkSize};
        if (begin >= job.Count) {
            return;
        }
        try {
            job.Invoke(job.Context, begin, std::min(begin + job.ChunkSize, job.Count));
        } catch (...) {
            const std::lock_guard lock{_mutex};
            job.Exception = std::current_exception();
            job.NextChunk.store(job.Count, std::memory_order_relaxed);
        }
    }
}

void ThreadPool::_runWorker() {
    uint64_t lastGeneration{0};
    while (_waitForJob(lastGeneration)) {
        // Counted first: who takes the job away afterwards waits for this worker.
        ++_activeWorkerCount;
        if (auto* const job{_job.load()}) {
            _work(*job);
        }
        --_activeWorkerCount;
    }
}

bool ThreadPool::_waitForJob(uint64_t& lastGeneration) {
    // Loops often come in a row: waking a thread takes longer than a short loop, so it waits a little before sleeping.
    constexpr std::chrono::microseconds spinTime{30};
    const auto spinEnd{std::chrono::steady_clock::now() + spinTime};
    while (_generation == lastGeneration && std::chrono::steady_clock::now() < spinEnd) {
        std::this_thread::yield();
    }

    if (_generation == lastGeneration) {
        std::unique_lock lock{_mutex};
        ++_sleepingWorkerCount;
        _wakeCondition.wait(lock, [this, lastGeneration] { return _isStopping || _generation != lastGeneration; });
        --_sleepingWorkerCount;
        if (_isStopping) {
            return false;
        }
    }
    lastGeneration = _generation;
    return true;
}
