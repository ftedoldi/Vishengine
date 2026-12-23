#pragma once

#include "Core/ThreadPool.h"

#include <algorithm>
#include <concepts>
#include <cstddef>

/**
 * \brief Loops that threads share when there are some.
 */
namespace VE::ThreadUtils {

/**
 * \brief Runs a loop in chunks, in the threads of a pool or in the calling one. The chunks are the same in both cases.
 * \tparam Function A callable that takes the begin and the end of a chunk.
 * \param threadPool The threads that share the loop, null to do the chunks in order in the calling thread.
 * \param count How many elements the loop has.
 * \param chunkSize How many elements a chunk has, more than 0. The last one may have fewer.
 * \param function Does the elements from begin to end, excluded. With a pool it is called from several threads at
 *  once.
 */
template<typename Function>
    requires std::invocable<const Function&, std::size_t, std::size_t>
void ForEachChunk(ThreadPool* threadPool, std::size_t count, std::size_t chunkSize, const Function& function);

}

template<typename Function>
    requires std::invocable<const Function&, std::size_t, std::size_t>
void VE::ThreadUtils::ForEachChunk(ThreadPool* const threadPool, const std::size_t count, const std::size_t chunkSize, const Function& function) {
    if (threadPool) {
        threadPool->ParallelFor(count, chunkSize, function);
        return;
    }
    for (std::size_t begin{0}; begin < count; begin += chunkSize) {
        function(begin, std::min(begin + chunkSize, count));
    }
}
