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

FILE: Methane/Graphics/Base/CommandQueueTracking.h
Base implementation of the command queue with execution tracking.

******************************************************************************/

#pragma once

#include "CommandQueue.h"

#include <Methane/Instrumentation.h>

#include <optional>
#include <queue>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <exception>

namespace Methane::Graphics::Rhi
{

struct ITimestampQueryPool;

} // namespace Methane::Graphics::Rhi

namespace Methane::Graphics::Base
{

class CommandListSet;

class CommandQueueTracking // NOSONAR - destructor is required
    : public CommandQueue
{
public:
    CommandQueueTracking(const Context& context, Rhi::CommandListType command_lists_type);
    ~CommandQueueTracking() override;

    // ICommandQueue interface
    void Execute(Rhi::ICommandListSet& command_lists, const Rhi::ICommandList::CompletedCallback& completed_callback = {}) override;

    // IObject interface
    bool SetName(std::string_view name) override;

    // CommandQueueTracking interface
    virtual void CompleteExecution(const Opt<Data::Index>& frame_index = { });
    virtual void WaitUntilCompleted(const Opt<Data::Index>& frame_index = { }, uint32_t timeout_ms = 0U);

    Ptr<CommandListSet> GetLastExecutingCommandListSet() const;
    Ptr<Rhi::ITimestampQueryPool> GetTimestampQueryPoolPtr() final;

protected:
    using CommandListSetsQueue = std::queue<Ptr<CommandListSet>>;

    template<bool const_access, typename MutexType>
    class CommandListSetsQueueGuard
    {
    public:
        using CommandListSetsQueueType = std::conditional_t<const_access, const CommandListSetsQueue, CommandListSetsQueue>;
        CommandListSetsQueueGuard(CommandListSetsQueueType& executing_command_lists, MutexType& mutex)
            : m_lock_guard(mutex)
            , m_command_lists_queue(executing_command_lists)
        { }

        CommandListSetsQueueType& GetCommandListsQueue() const noexcept { return m_command_lists_queue; }

    private:
        std::scoped_lock<MutexType> m_lock_guard;
        CommandListSetsQueueType&   m_command_lists_queue;
    };

    decltype(auto) GetExecutingCommandListsGuard() const
    {
        return CommandListSetsQueueGuard<true, decltype(m_executing_command_lists_mutex)>(m_executing_command_lists, m_executing_command_lists_mutex);
    }

    virtual void CompleteCommandListSetExecution(CommandListSet& executing_command_list_set);

    void ShutdownQueueExecution();

private:
    void InitializeTimestampQueryPool();
    Ptr<Rhi::ITimestampQueryPool> GetInitializedTimestampQueryPoolPtr() const;
    void CompleteExecutionSafely();
    void WaitForExecution() noexcept;
    bool IsExecutingCommandListsQueueEmpty() const;
    bool IsFrontListExecutingOnFrameIndex(const Opt<Data::Index>& frame_index) const noexcept;
    bool IsExecutingOnFrameIndex(const Opt<Data::Index>& frame_index) const noexcept;

    Ptr<CommandListSet> PopNextExecutingCommandListSet();

    template<typename CommandListSetFuncType>
    void ProcessExecutingCommandListSet(const Opt<Data::Index>& frame_index, const CommandListSetFuncType& process_func)
    {
        std::scoped_lock lock_guard(m_executing_command_lists_mutex);
        if (frame_index.has_value() && !IsExecutingOnFrameIndex(frame_index))
            return;

        while (!m_executing_command_lists.empty())
        {
            const bool is_frame_target = IsFrontListExecutingOnFrameIndex(frame_index);
            process_func(*m_executing_command_lists.front());
            m_executing_command_lists.pop();
            if (frame_index.has_value() && is_frame_target)
                break;
        }
        m_execution_waiting_condition_var.notify_one();
    }

    CommandListSetsQueue                  m_executing_command_lists;
    mutable TracyLockable(std::mutex,     m_executing_command_lists_mutex);
    TracyLockable(std::mutex,             m_execution_waiting_mutex);
    std::condition_variable_any           m_execution_waiting_condition_var;
    std::atomic<bool>                     m_execution_waiting{ true };
    // NOTE: std::thread is used instead of std::jthread, which the libc++ of the Android NDK provides
    //       only as an experimental feature, while the execution waiting thread is stopped with the
    //       m_execution_waiting flag and is joined explicitly, never with a std::stop_token.
    std::thread                           m_execution_waiting_thread; // NOSONAR - std::jthread is unavailable in the Android NDK
    std::exception_ptr                    m_execution_waiting_exception_ptr;
    std::atomic<bool>                     m_name_changed{ true };
    mutable Ptr<Rhi::ITimestampQueryPool> m_timestamp_query_pool_ptr;
    mutable TracyLockable(std::mutex,     m_timestamp_query_pool_mutex);
};

} // namespace Methane::Graphics::Base
