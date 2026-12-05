/******************************************************************************

Copyright 2021-2022 Evgeny Gorodetskiy

Licensed under the Apache License, Version 2.0 (the "License"),
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*******************************************************************************

FILE: Methane/Graphics/Base/CommandQueueTracking.cpp
Base implementation of the command queue with execution tracking.

******************************************************************************/

#include <Methane/Graphics/Base/CommandQueueTracking.h>
#include <Methane/Graphics/Base/CommandListSet.h>
#include <Methane/Graphics/Base/Context.h>

#include <Methane/Graphics/RHI/IQueryPool.h>
#include <Methane/Graphics/RHI/ISystem.h>

#include <Methane/TracyGpu.hpp>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>

#include <nowide/convert.hpp>
#include <stdexcept>
#include <cassert>

namespace Methane::Graphics::Base
{
static Tracy::GpuContext::Type ConvertSystemGraphicsApiToTracyGpuContextType(Rhi::NativeApi graphics_api)
{
    META_FUNCTION_TASK();
    switch (graphics_api)
    {
    case Rhi::NativeApi::Undefined: return Tracy::GpuContext::Type::Undefined;
    case Rhi::NativeApi::DirectX: return Tracy::GpuContext::Type::DirectX12;
    case Rhi::NativeApi::Vulkan: return Tracy::GpuContext::Type::Vulkan;
    case Rhi::NativeApi::Metal: return Tracy::GpuContext::Type::Metal;
    default: META_UNEXPECTED_RETURN(graphics_api, Tracy::GpuContext::Type::Undefined);
    }
};

CommandQueueTracking::CommandQueueTracking(const Context& context, Rhi::CommandListType command_lists_type)
    : CommandQueue(context, command_lists_type)
  , m_execution_waiting_thread(&CommandQueueTracking::WaitForExecution, this)
{
}

CommandQueueTracking::~CommandQueueTracking()
{
    META_FUNCTION_TASK();
    ShutdownQueueExecution();
}

void CommandQueueTracking::InitializeTimestampQueryPool() // NOSONAR - m_timestamp_query_pool_mutex is locked by the caller
{
    META_FUNCTION_TASK();
    constexpr uint32_t g_max_timestamp_queries_count_per_frame = 1000;
    m_timestamp_query_pool_ptr = Rhi::ITimestampQueryPool::Create(*this, g_max_timestamp_queries_count_per_frame); // NOSONAR - guarded by m_timestamp_query_pool_mutex in the caller
    if (!m_timestamp_query_pool_ptr) // NOSONAR - guarded by m_timestamp_query_pool_mutex in the caller
        return;

    const Rhi::ITimestampQueryPool::CalibratedTimestamps& calibrated_timestamps = m_timestamp_query_pool_ptr-> // NOSONAR - guarded by m_timestamp_query_pool_mutex in the caller
        GetCalibratedTimestamps();
    InitializeTracyGpuContext(
        Tracy::GpuContext::Settings(
            ConvertSystemGraphicsApiToTracyGpuContextType(Rhi::ISystem::GetNativeApi()),
            calibrated_timestamps.cpu_ts,
            calibrated_timestamps.gpu_ts,
            Data::ConvertFrequencyToTickPeriod(m_timestamp_query_pool_ptr->GetGpuFrequency()) // NOSONAR - guarded by m_timestamp_query_pool_mutex in the caller
        )
    );
}

void CommandQueueTracking::Execute(Rhi::ICommandListSet&                       command_lists,
                                   const Rhi::ICommandList::CompletedCallback& completed_callback)
{
    META_FUNCTION_TASK();
    CommandQueue::Execute(command_lists, completed_callback);

    if (!m_execution_waiting)
    {
        // The thread is joined only once, because this is reached by every execution
        // which follows the one that has stopped the waiting thread with an exception
        if (m_execution_waiting_thread.joinable())
            m_execution_waiting_thread.join();

        META_CHECK_NOT_NULL_DESCR(m_execution_waiting_exception_ptr,
                                  "Command queue '{}' execution waiting thread has unexpectedly finished", GetName());
        if (m_execution_waiting_exception_ptr)
            std::rethrow_exception(m_execution_waiting_exception_ptr);
    }

    auto&            command_lists_base = static_cast<CommandListSet&>(command_lists);
    std::scoped_lock lock_guard(m_executing_command_lists_mutex);
    m_executing_command_lists.push(command_lists_base.GetBasePtr());
    m_execution_waiting_condition_var.notify_one();
}

bool CommandQueueTracking::SetName(std::string_view name)
{
    META_FUNCTION_TASK();
    if (!CommandQueue::SetName(name))
        return false;

    m_name_changed = true;
    return true;
}

void CommandQueueTracking::CompleteExecution(const Opt<Data::Index>& frame_index)
{
    META_FUNCTION_TASK();
    ProcessExecutingCommandListSet(frame_index, [](const CommandListSet& command_list_set)
    {
        command_list_set.Complete();
    });
}

void CommandQueueTracking::WaitUntilCompleted(const Opt<Data::Index>& frame_index, uint32_t timeout_ms)
{
    META_FUNCTION_TASK();
    ProcessExecutingCommandListSet(frame_index, [timeout_ms](CommandListSet& command_list_set)
    {
        command_list_set.WaitUntilCompleted(timeout_ms);
    });
}

void CommandQueueTracking::WaitForExecution() noexcept
{
    try
    {
        do
        {
            std::unique_lock lock(m_execution_waiting_mutex);
            m_execution_waiting_condition_var.wait_for(lock, std::chrono::milliseconds(32),
                                                       [this]
                                                       {
                                                           // The executing command lists queue is modified by other threads
                                                           // (see Execute() and ProcessExecutingCommandListSet()), so it is
                                                           // read here under its own mutex rather than under the waiting mutex.
                                                           return !m_execution_waiting || !IsExecutingCommandListsQueueEmpty();
                                                       }
            );

            if (m_name_changed)
            {
                const std::string thread_name = fmt::format("{} Wait for Execution", GetName());
                META_THREAD_NAME(thread_name.c_str());
                m_name_changed = false;
            }

            // The loop is driven by the pop result only: testing m_executing_command_lists.empty() here
            // would be an unsynchronized read of the queue concurrently modified by the other threads.
            while (const Ptr<CommandListSet> command_list_set_ptr = PopNextExecutingCommandListSet())
            {
                CompleteCommandListSetExecution(*command_list_set_ptr);
            }

            // Keep a strong reference for the whole calibration, so that a concurrent
            // CompleteExecutionSafely() resetting the queue's pointer can not destroy the pool under us.
            if (const Ptr<Rhi::ITimestampQueryPool> timestamp_query_pool_ptr = GetInitializedTimestampQueryPoolPtr();
                timestamp_query_pool_ptr)
            {
                const Rhi::ITimestampQueryPool::CalibratedTimestamps calibrated_timestamps = timestamp_query_pool_ptr
                    ->Calibrate();
                GetTracyContext().Calibrate(calibrated_timestamps.cpu_ts, calibrated_timestamps.gpu_ts);
            }
        }
        while (m_execution_waiting);
    }
    catch (...)
    {
        m_execution_waiting_exception_ptr = std::current_exception();
        m_execution_waiting               = false;
    }
}

bool CommandQueueTracking::IsExecutingCommandListsQueueEmpty() const
{
    META_FUNCTION_TASK();
    std::scoped_lock lock_guard(m_executing_command_lists_mutex);
    return m_executing_command_lists.empty();
}

bool CommandQueueTracking::IsFrontListExecutingOnFrameIndex(const Opt<Data::Index>& frame_index) const noexcept
{
    const Ptr<CommandListSet> command_list_set_ptr = m_executing_command_lists.front();
    return command_list_set_ptr->GetFrameIndex() == frame_index;
}

bool CommandQueueTracking::IsExecutingOnFrameIndex(const Opt<Data::Index>& frame_index) const noexcept
{
    META_FUNCTION_TASK();
    // Command list sets are completed strictly in submission (FIFO) order, so a specific target frame_index
    // is not necessarily at the front of the queue - older frames (still executing or already completed, but
    // not yet popped by this or the background execution-waiting thread) can be queued ahead of it. Stopping
    // at the first front-queue mismatch (as opposed to draining through it) would silently skip waiting for
    // the target frame's command lists, leaving them in the 'Executing' state and causing a subsequent Reset()
    // of their command lists to fail.
    std::queue<Ptr<CommandListSet>> executing_command_lists = m_executing_command_lists;
    while (!executing_command_lists.empty())
    {
        if (executing_command_lists.front()->GetFrameIndex() == frame_index)
            return true;

        executing_command_lists.pop();
    }
    return false;
}

Ptr<CommandListSet> CommandQueueTracking::GetLastExecutingCommandListSet() const
{
    META_FUNCTION_TASK();
    std::scoped_lock lock_guard(m_executing_command_lists_mutex);
    return m_executing_command_lists.empty() ? Ptr<CommandListSet>() : m_executing_command_lists.back();
}

Ptr<Rhi::ITimestampQueryPool> CommandQueueTracking::GetTimestampQueryPoolPtr()
{
    META_FUNCTION_TASK();
    std::scoped_lock lock_guard(m_timestamp_query_pool_mutex);
    if (!m_timestamp_query_pool_ptr)
        InitializeTimestampQueryPool();

    return m_timestamp_query_pool_ptr;
}

Ptr<Rhi::ITimestampQueryPool> CommandQueueTracking::GetInitializedTimestampQueryPoolPtr() const
{
    META_FUNCTION_TASK();
    std::scoped_lock lock_guard(m_timestamp_query_pool_mutex);
    return m_timestamp_query_pool_ptr;
}

Ptr<CommandListSet> CommandQueueTracking::PopNextExecutingCommandListSet()
{
    META_FUNCTION_TASK();
    // The wait is performed here, while still holding the queue lock, so that popping a command list set
    // out of the queue and actually completing it are one atomic step from the point of view of other
    // callers (WaitUntilCompleted/CompleteExecution) - otherwise a concurrent caller could observe the
    // entry as already gone from the queue while it is still in the 'Executing' state, and skip waiting
    // for it, leading to a later Reset() of its command lists failing.
    std::scoped_lock lock_guard(m_executing_command_lists_mutex);
    if (m_executing_command_lists.empty())
        return {};

    META_CHECK_NOT_NULL(m_executing_command_lists.front());
    Ptr<CommandListSet> command_list_set_ptr = m_executing_command_lists.front();
    m_executing_command_lists.pop();
    command_list_set_ptr->WaitUntilCompleted();
    return command_list_set_ptr;
}

void CommandQueueTracking::CompleteCommandListSetExecution(CommandListSet&)
{
    META_FUNCTION_TASK();
    // NOTE: the completed command list set was already popped out of the executing queue by
    // PopNextExecutingCommandListSet(), atomically with waiting for its completion, and it must NOT be
    // popped here once more. The executing command lists mutex is released by the time this method is
    // called, so the main thread may have already re-executed the very same command list set object for
    // the next frame with the same frame buffer index, pushing it back to the front of the queue.
    // Popping the queue front here used to drop that new execution out of tracking, after which
    // WaitUntilCompleted() did not wait for it (IsExecutingOnFrameIndex() found nothing to wait for)
    // and the following Reset() of its command lists threw an exception on the 'Executing' state.
    // This method is kept as an extension point for the native command queue implementations,
    // which need to release per-execution resources of the completed command list set.
}

void CommandQueueTracking::ShutdownQueueExecution()
{
    META_FUNCTION_TASK();
    if (m_execution_waiting)
    {
        CompleteExecutionSafely();
        m_execution_waiting_condition_var.notify_one();
    }

    // NOTE: the thread is joined whenever it can be, also when it has already finished with an
    //       exception and has cleared the waiting flag itself, so that it is never left joinable
    //       for the destructor of std::thread, which terminates the process in that case.
    if (m_execution_waiting_thread.joinable())
        m_execution_waiting_thread.join();
}

void CommandQueueTracking::CompleteExecutionSafely()
{
    META_FUNCTION_TASK();
    std::unique_lock lock(m_execution_waiting_mutex);
    {
        std::scoped_lock timestamp_query_pool_lock_guard(m_timestamp_query_pool_mutex);
        m_timestamp_query_pool_ptr.reset();
    }

    try
    {
        // Do not use virtual call in destructor
        CommandQueueTracking::CompleteExecution();
    }
    catch (const std::exception& ex) // NOSONAR
    {
        META_UNUSED(ex);
        META_LOG("WARNING: Command queue '{}' has failed to complete command list execution, exception occurred: {}",
                 GetName(), ex.what());
        assert(false);
    }

    m_execution_waiting = false;
}
} // namespace Methane::Graphics::Base
