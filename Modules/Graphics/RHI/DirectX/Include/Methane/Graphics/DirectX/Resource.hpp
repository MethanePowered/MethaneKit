/******************************************************************************

Copyright 2019-2020 Evgeny Gorodetskiy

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

FILE: Methane/Graphics/DirectX/Resource.h
DirectX 12 implementation of the resource interface.

******************************************************************************/

#pragma once

#include "IResource.h"
#include "DescriptorHeap.h"
#include "TransferCommandList.h"
#include "Device.h"
#include "DescriptorManager.h"
#include "ErrorHandling.h"

#include <Methane/Graphics/Base/Texture.h>
#include <Methane/Graphics/RHI/ICommandKit.h>
#include <Methane/Instrumentation.h>
#include <Methane/Checks.hpp>

#include <wrl.h>
#include <directx/d3d12.h>
#include <directx/d3dx12_core.h>
#include <cassert>

namespace Methane::Graphics::DirectX
{

namespace wrl = Microsoft::WRL;

struct IContext;
class DescriptorHeap;

template<typename ResourceBaseType> requires std::is_base_of_v<Base::Resource, ResourceBaseType>
class Resource // NOSONAR - destructor in use
    : public ResourceBaseType
    , public IResource
{
public:
    template<typename SettingsType>
    Resource(const Base::Context& context, const SettingsType& settings)
        : ResourceBaseType(context, settings, State::Common, State::Common)
        , m_dx_context(dynamic_cast<const IContext&>(context))
    { }

    ~Resource() override
    {
        for (const auto& [view_id, descriptor] : m_descriptor_by_view_id)
        {
            descriptor.heap.RemoveResource(descriptor.index);
        }

        try
        {
            // Resource released callback has to be emitted before native resource is released
            Data::Emitter<Rhi::IResourceCallback>::Emit(&Rhi::IResourceCallback::OnResourceReleased, std::ref(*this));
        }
        catch(const std::exception& e)
        {
            META_UNUSED(e);
            META_LOG("WARNING: Unexpected error during resource destruction: {}", e.what());
            assert(false);
        }
    }

    Resource(const Resource&) = delete;
    Resource(Resource&&) = delete;

    bool operator=(const Resource&) = delete;
    bool operator=(Resource&&) = delete;

    // IObject interface
    bool SetName(std::string_view name) override
    {
        META_FUNCTION_TASK();
        if (!Base::Resource::SetName(name))
            return false;

        if (m_resource_cptr)
        {
            m_resource_cptr->SetName(nowide::widen(name).c_str());
        }
        return true;
    }

    const DescriptorByViewId& GetDescriptorByViewId() const noexcept final { return m_descriptor_by_view_id; }

    void RestoreDescriptorViews(const DescriptorByViewId& descriptor_by_view_id) final
    {
        META_FUNCTION_TASK();
        META_CHECK_TRUE_DESCR(m_descriptor_by_view_id.empty(), "can not restore on resource with non-empty descriptor by view_id");
        m_descriptor_by_view_id = descriptor_by_view_id;
        for (const auto& [view_id, descriptor] : m_descriptor_by_view_id)
        {
            descriptor.heap.ReplaceResource(*this, descriptor.index);
            InitializeNativeViewDescriptor(view_id);
        }
    }

    // IResource overrides
    ID3D12Resource&                    GetNativeResourceRef() const final             { META_CHECK_NOT_NULL(m_resource_cptr); return *m_resource_cptr.Get(); }
    ID3D12Resource*                    GetNativeResource() const noexcept final       { return m_resource_cptr.Get(); }
    const wrl::ComPtr<ID3D12Resource>& GetNativeResourceComPtr() const noexcept final { return m_resource_cptr; }
    D3D12_GPU_VIRTUAL_ADDRESS          GetNativeGpuAddress() const noexcept final     { return m_resource_cptr ? m_resource_cptr->GetGPUVirtualAddress() : 0; }

protected:
    enum class TransferOperation
    {
        Upload,
        Readback
    };

    struct TransferBarriers
    {
        Ptr<Rhi::IResourceBarriers> sync_barriers_ptr;
        Ptr<Rhi::IResourceBarriers> begin_barriers_ptr;
    };

    const IContext& GetDirectContext() const noexcept { return m_dx_context; }
    void SetNativeResourceComPtr(const wrl::ComPtr<ID3D12Resource> resource_cptr) noexcept { m_resource_cptr = resource_cptr; }

    wrl::ComPtr<ID3D12Resource> CreateCommittedResource(const D3D12_RESOURCE_DESC& resource_desc, D3D12_HEAP_TYPE heap_type,
                                                        D3D12_RESOURCE_STATES resource_state, const D3D12_CLEAR_VALUE* clear_value_ptr = nullptr)
    {
        META_FUNCTION_TASK();
        wrl::ComPtr<ID3D12Resource> resource_cptr;
        const CD3DX12_HEAP_PROPERTIES heap_properties(heap_type);
        const wrl::ComPtr<ID3D12Device> native_device_cptr = GetDirectContext().GetDirectDevice().GetNativeDevice();
        ThrowIfFailed(
            native_device_cptr->CreateCommittedResource(
                &heap_properties,
                D3D12_HEAP_FLAG_NONE,
                &resource_desc,
                resource_state,
                clear_value_ptr,
                IID_PPV_ARGS(&resource_cptr)),
            native_device_cptr.Get()
        );
        return resource_cptr;
    }

    void InitializeCommittedResource(const D3D12_RESOURCE_DESC& resource_desc, D3D12_HEAP_TYPE heap_type,
                                     Rhi::ResourceState resource_state, const D3D12_CLEAR_VALUE* clear_value_ptr = nullptr)
    {
        META_FUNCTION_TASK();
        META_CHECK_DESCR(m_resource_cptr.Get(), !m_resource_cptr, "committed resource is already initialized");
        const D3D12_RESOURCE_STATES d3d_resource_state = IResource::GetNativeResourceState(resource_state);
        m_resource_cptr = CreateCommittedResource(resource_desc, heap_type, d3d_resource_state, clear_value_ptr);
        SetState(resource_state);
    }

    TransferCommandList& PrepareResourceTransfer(TransferOperation transfer_operation, Rhi::ICommandQueue& target_cmd_queue, State transfer_state)
    {
        META_FUNCTION_TASK();
        auto& transfer_cmd_list = dynamic_cast<TransferCommandList&>(GetContext().GetUploadCommandKit().GetListForEncoding());

        // Resources used by the command lists of COPY type have to stay in the Common state, which the copy
        // queue promotes to CopyDest or CopySource for the time of the copy itself: transitioning them
        // explicitly is reported by the DirectX debug layer as a mismatching command list type (1334)
        const bool is_copy_cmd_list = transfer_cmd_list.GetNativeCommandList().GetType() == D3D12_COMMAND_LIST_TYPE_COPY;
        const State target_state = is_copy_cmd_list ? State::Common : transfer_state;
        if (GetState() == target_state)
            return transfer_cmd_list;

        TransferBarriers& transfer_barriers = transfer_operation == TransferOperation::Upload ? m_upload_barriers : m_read_back_barriers;
        transfer_cmd_list.RetainResource(*this);

        if (is_copy_cmd_list)
        {
            // Transition to Common state is done with synchronization command list of DIRECT type,
            // because command lists of COPY type do not support resource state transitions.
            if (SetState(State::Common, transfer_barriers.sync_barriers_ptr) && transfer_barriers.sync_barriers_ptr)
            {
                Rhi::ICommandList& sync_cmd_list = GetContext().GetDefaultCommandKit(target_cmd_queue).GetListForEncoding(
                    static_cast<Rhi::CommandListId>(Rhi::CommandListPurpose::PreUploadSync));
                sync_cmd_list.SetResourceBarriers(*transfer_barriers.sync_barriers_ptr);
            }
            return transfer_cmd_list;
        }

        if (SetState(transfer_state, transfer_barriers.begin_barriers_ptr) && transfer_barriers.begin_barriers_ptr)
        {
            transfer_cmd_list.SetResourceBarriers(*transfer_barriers.begin_barriers_ptr);
        }

        return transfer_cmd_list;
    }

    const IResource::Descriptor& GetDescriptorByViewId(const ResourceView::Id& view_id)
    {
        META_FUNCTION_TASK();
        if (const auto it = m_descriptor_by_view_id.find(view_id);
            it != m_descriptor_by_view_id.end())
            return it->second;

        return m_descriptor_by_view_id.try_emplace(view_id, CreateResourceDescriptor(view_id.usage)).first->second;
    }

    static D3D12_CPU_DESCRIPTOR_HANDLE GetNativeCpuDescriptorHandle(const Descriptor& descriptor)
    {
        return descriptor.heap.GetNativeCpuDescriptorHandle(descriptor.index);
    }

    static D3D12_GPU_DESCRIPTOR_HANDLE GetNativeGpuDescriptorHandle(const Descriptor& descriptor)
    {
        return descriptor.heap.GetNativeGpuDescriptorHandle(descriptor.index);
    }

private:
    Rhi::IResource::Descriptor CreateResourceDescriptor(UsageMask usage)
    {
        META_FUNCTION_TASK();
        DescriptorManager& descriptor_manager = GetDirectContext().GetDirectDescriptorManager();
        const DescriptorHeap::Type heap_type = IResource::GetDescriptorHeapTypeByUsage(*this, usage);
        DescriptorHeap& heap = descriptor_manager.GetDescriptorHeap(heap_type);
        return IResource::Descriptor(heap, heap.AddResource(dynamic_cast<Base::Resource&>(*this)));
    }

    const IContext&             m_dx_context;
    DescriptorByViewId          m_descriptor_by_view_id;
    wrl::ComPtr<ID3D12Resource> m_resource_cptr;
    TransferBarriers            m_upload_barriers;
    TransferBarriers            m_read_back_barriers;
};

} // namespace Methane::Graphics::DirectX
