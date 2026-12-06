/******************************************************************************

Copyright 2019-2021 Evgeny Gorodetskiy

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

FILE: Methane/Graphics/Vulkan/Device.h
Vulkan implementation of the device interface.

******************************************************************************/

#pragma once

#include <Methane/Graphics/Base/Device.h>
#include <Methane/Graphics/RHI/ICommandQueue.h>
#include <Methane/Platform/AppEnvironment.h>
#include <Methane/Data/RangeSet.hpp>
#include <Methane/Memory.hpp>
#include <Methane/Instrumentation.h>

#include <vulkan/vulkan.hpp>
#include <map>
#include <mutex>
#include <deque>

namespace Methane::Graphics::Vulkan
{

class QueueFamilyReservation // NOSONAR
{
public:
    QueueFamilyReservation(uint32_t family_index, vk::QueueFlags queue_flags, uint32_t queues_count, bool can_present_to_window = false);
    ~QueueFamilyReservation();

    [[nodiscard]] vk::DeviceQueueCreateInfo MakeDeviceQueueCreateInfo() const noexcept;
    [[nodiscard]] uint32_t                  GetFamilyIndex() const noexcept      { return m_family_index; }
    [[nodiscard]] vk::QueueFlags            GetQueueFlags() const noexcept       { return m_queue_flags; }
    [[nodiscard]] uint32_t                  GetQueuesCount() const noexcept      { return m_queues_count; }
    [[nodiscard]] bool                      CanPresentToWindow() const noexcept  { return m_can_present_to_window; }
    [[nodiscard]] const std::vector<float>& GetPriorities() const noexcept       { return m_priorities; }
    [[nodiscard]] bool                      HasFreeQueues() const;
    [[nodiscard]] bool                      IsQueueSharingEnabled() const noexcept { return m_is_queue_sharing_enabled; }
    [[nodiscard]] uint32_t                  ClaimQueueIndex() const;
    [[nodiscard]] std::mutex&               GetQueueMutex(uint32_t queue_index) const;

    void ReleaseQueueIndex(uint32_t queue_index) const;
    void IncrementQueuesCount(uint32_t extra_queues_count);
    void EnableQueueSharing() noexcept { m_is_queue_sharing_enabled = true; }

private:
    uint32_t           m_family_index;
    vk::QueueFlags     m_queue_flags;
    uint32_t           m_queues_count;
    bool               m_can_present_to_window;
    std::vector<float> m_priorities;

    // Queue sharing is enabled when the device has fewer queues in the families supporting the required
    // types than the device capabilities ask for, so that a queue of this reservation is claimed by more
    // than one command queue instead of the device being rejected as incompatible (see Device.cpp).
    bool m_is_queue_sharing_enabled = false;

    // Queue indices are claimed and released by the command queues, which may be created and destroyed
    // from different threads, so the free indices set is guarded with the mutex.
    mutable Data::RangeSet<uint32_t>  m_free_indices;
    mutable TracyLockable(std::mutex, m_free_indices_mutex);

    // Number of the extra claims of each queue of this reservation, which are made when the free indices
    // are exhausted and queue sharing is enabled, used to release the shared claims before the free ones
    mutable std::vector<uint32_t> m_shared_claims_counts;
    mutable uint32_t              m_next_shared_queue_index = 0U;

    // Submissions to one Vulkan queue have to be synchronized externally, which the command queues sharing
    // it do with the mutex of its index, kept here because the reservation is what they have in common and
    // outlives every command queue using it. The deque is grown by IncrementQueuesCount() without moving
    // the mutexes it holds, which a vector could not do and a mutex would not allow, so that the references
    // taken by the command queues stay valid. It is guarded by m_free_indices_mutex, like the free
    // indices which are claimed and released together with these mutexes.
    mutable std::deque<std::mutex> m_queue_mutexes;
};

class Device final
    : public Base::Device
{
public:
    class IncompatibleException: public std::runtime_error
    {
    public:
        using runtime_error::runtime_error;
    };

    struct SwapChainSupport
    {
        vk::SurfaceCapabilitiesKHR capabilities;
        std::vector<vk::SurfaceFormatKHR> formats;
        std::vector<vk::PresentModeKHR> present_modes;
    };

    static Rhi::DeviceFeatureMask GetSupportedFeatures(const vk::PhysicalDevice& vk_physical_device);

    Device(const vk::PhysicalDevice& vk_physical_device, const vk::SurfaceKHR& vk_surface, const Capabilities& capabilities);

    // IDevice interface
    [[nodiscard]] Ptr<Rhi::IRenderContext> CreateRenderContext(const Methane::Platform::AppEnvironment& env, tf::Executor& parallel_executor, const Rhi::RenderContextSettings& settings) override;
    [[nodiscard]] Ptr<Rhi::IComputeContext> CreateComputeContext(tf::Executor& parallel_executor, const Rhi::ComputeContextSettings& settings) override;

    // IObject interface
    bool SetName(std::string_view name) override;

    [[nodiscard]] const QueueFamilyReservation* GetQueueFamilyReservationPtr(Rhi::CommandListType cmd_queue_type) const noexcept;
    [[nodiscard]] const QueueFamilyReservation& GetQueueFamilyReservation(Rhi::CommandListType cmd_queue_type) const;
    [[nodiscard]] SwapChainSupport GetSwapChainSupportForSurface(const vk::SurfaceKHR& vk_surface) const noexcept;
    [[nodiscard]] Opt<uint32_t> FindMemoryType(uint32_t type_filter, vk::MemoryPropertyFlags property_flags) const noexcept;

    const vk::PhysicalDevice&        GetNativePhysicalDevice() const noexcept { return m_vk_physical_device; }
    const vk::Device&                GetNativeDevice() const noexcept         { return m_vk_unique_device.get(); }
    const vk::QueueFamilyProperties& GetNativeQueueFamilyProperties(uint32_t queue_family_index) const;
    bool                             IsExtensionSupported(std::string_view required_extension) const;
    bool                             IsDynamicStateSupported() const noexcept { return m_is_dynamic_state_supported; }
    bool                             IsPrimitiveRestartAlwaysEnabled() const noexcept { return m_is_portability_subset_supported; }

private:
    using QueueFamilyReservationByType = std::map<Rhi::CommandListType, Ptr<QueueFamilyReservation>>;

    void ReserveQueueFamily(Rhi::CommandListType cmd_queue_type, uint32_t queues_count,
                            std::vector<uint32_t>& reserved_queues_count_per_family,
                            const vk::SurfaceKHR& vk_surface = vk::SurfaceKHR());

    Rhi::DeviceFeatureMask GetSupportedFeatures() const;

    vk::PhysicalDevice                     m_vk_physical_device;
    const std::vector<std::string>         m_supported_extension_names_storage;
    const std::set<std::string_view>       m_supported_extension_names_set;
    const bool                             m_is_dynamic_state_supported = false;
    const bool                             m_is_portability_subset_supported = false;
    std::vector<vk::QueueFamilyProperties> m_vk_queue_family_properties;
    vk::UniqueDevice                       m_vk_unique_device;
    QueueFamilyReservationByType           m_queue_family_reservation_by_type;
};

} // namespace Methane::Graphics::Vulkan
