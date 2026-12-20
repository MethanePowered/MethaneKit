# Methane Graphics RHI

**RHI** is a commonly used acronym for **Rendering Hardware Interface**,
an abstraction API of the low-level graphic APIs. Code of these modules is located in `Methane::Graphics::RHI` namespace:
- [Interface](Interface) module contains a set of common RHI data structures and
public virtual interfaces, which can be used in application code.
- [Impl](Impl) modules contains PIMPL classes used as convenience wrappers above
final graphics API implementation, which can be optionally inlined for performance.
These PIMPL classes can be also used in application code with more convenience and
performance than virtual interfaces. Tutorial applications are implemented with PIMPL clases.
- [Base](Base) implementation module with common logic reused by all native API implementations.
- Final RHI implementations with native graphics API:
  - [DirectX](DirectX) 12 API implementation module for Windows.
  - [Vulkan](Vulkan) API implementation module for Linux and Windows.
  - [Metal](Metal) API implementation module for MacOS, iOS and tvOS.
  - [Null](Null) API implementation is used internally for unit-tests development.

Native Graphics API implementation is selected automatically in CMake depending on
operating system and is controlled using variable `METHANE_GFX_API`.
DirectX API is selected on Windows by default, but can be changed to Vulkan
using CMake option `METHANE_GFX_VULKAN_ENABLED`.

## Intra-Domain Module Dependencies

```mermaid
graph TD;
    Interface-->Base;
    Base-->DirectX;
    Base-->Vulkan;
    Base-->Metal;
    Base-->Null;
    DirectX-->Impl;
    Vulkan-->Impl;
    Metal-->Impl;
    Null-->Impl;
```

## Public Interfaces

[Interface](Interface) module implements a set of [RHI object-oriented interfaces](Interface/Include/Methane/Graphics/RHI),
which make modern graphics programming easy and convenient in a platform and API independent way.
[RHI PIMPL classes](Impl/Methane/Graphics/RHI) are providing the same functionality with more convenience and performance.

![Graphics RHI Interfaces](../../../Docs/Diagrams/MethaneKit_Graphics_RHI.svg)

## Vulkan Command Queue Sharing

The Vulkan specification requires a device to expose a queue family supporting both graphics and compute,
but never requires more than a single queue in it, while the default device capabilities of Methane ask
for a render, a transfer and a compute queue, one of each. A device offering fewer queues than that is
used with its queues shared between the command list types instead of being rejected as incompatible,
which is what the software rendering device of the Android emulator and the mobile GPUs exposing a single
queue family need.

`Vulkan::Device::ReserveQueueFamily()` falls back to a family with no free queues left and hands the same
queue index out again, counting the shared claims separately from the free ones in
[Vulkan/Device.h](Vulkan/Include/Methane/Graphics/Vulkan/Device.h). Because `vkQueueSubmit` and
`vkQueuePresentKHR` require their queue to be synchronized externally, the command queues sharing one
Vulkan queue serialize their submissions with the mutex kept per queue index by the reservation, which
outlives every command queue using it.

## Unit Tests Coverage

See [Graphics RHI Tests description](/Tests/Graphics/RHI/README.md) for details on unit tests coverage.
