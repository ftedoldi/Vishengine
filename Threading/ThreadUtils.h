#pragma once

#include "Threading/ThreadPool.h"

#include <algorithm>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <span>
#include <vector>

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

/**
 * \brief Runs a loop in chunks, as ForEachChunk(), and gives each chunk an output that no other one writes.
 * \tparam Output What a chunk writes. It can be made without arguments.
 * \tparam Function A callable that takes the begin and the end of a chunk, and its output.
 * \param threadPool The threads that share the loop, null to do the chunks in order in the calling thread.
 * \param count How many elements the loop has.
 * \param chunkSize How many elements a chunk has, more than 0. The last one may have fewer.
 * \param outputs Where the outputs are kept from a loop to the next, so that they keep their memory. A chunk finds in
 *  its own what was left there.
 * \param function Does the elements from begin to end, excluded. With a pool it is called from several threads at
 *  once.
 * \return The outputs of this loop, in the order of the chunks, which does not depend on the threads.
 */
template<typename Output, typename Function>
    requires std::invocable<const Function&, std::size_t, std::size_t, Output&>
std::span<Output> CollectFromChunks(ThreadPool* threadPool, std::size_t count, std::size_t chunkSize, std::vector<Output>& outputs, const Function& function);

}

template<typename Function>
    requires std::invocable<const Function&, std::size_t, std::size_t>
void VE::ThreadUtils::ForEachChunk(ThreadPool* const threadPool, const std::size_t count, const std::size_t chunkSize, const Function& function) {
    assert(chunkSize > 0);
    if (threadPool) {
        threadPool->ParallelFor(count, chunkSize, function);
        return;
    }
    for (std::size_t begin{0}; begin < count; begin += chunkSize) {
        function(begin, std::min(begin + chunkSize, count));
    }
}

template<typename Output, typename Function>
    requires std::invocable<const Function&, std::size_t, std::size_t, Output&>
std::span<Output> VE::ThreadUtils::CollectFromChunks(ThreadPool* const threadPool, const std::size_t count, const std::size_t chunkSize,
                                                     std::vector<Output>& outputs, const Function& function) {
    assert(chunkSize > 0);
    const auto chunkCount{(count + chunkSize - 1) / chunkSize};
    if (outputs.size() < chunkCount) {
        outputs.resize(chunkCount);
    }
    ForEachChunk(threadPool, count, chunkSize, [&](const std::size_t begin, const std::size_t end) { function(begin, end, outputs[begin / chunkSize]); });
    return std::span{outputs}.first(chunkCount);
}
