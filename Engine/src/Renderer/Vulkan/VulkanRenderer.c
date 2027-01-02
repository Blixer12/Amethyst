#include "VulkanRenderer.h"

#include "Renderer/CrystalDef.inl"
#include "Resources/ResourceDef.h"
#include "VulkanDef.inl"
#include "VulkanPlatform.h"
#include "VulkanDevice.h"
#include "VulkanSwapchain.h"
#include "VulkanCommandBuffer.h"
#include "VulkanUtils.h"
#include "VulkanImage.h"
#include "VulkanPipeline.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"
#include "Core/Event.h"

#include "Containers/Vector.h"

#include "Math/MathDef.h"

#include "Renderer/CrystalFrontend.h"

#include "Platform/Platform.h"

#include "Systems/ShaderSystem.h"
#include "Systems/MaterialSystem.h"
#include "Systems/TextureSystem.h"
#include "Systems/ResourceSystem.h"

// NOTE: If wanting to trace allocations, uncomment this.
// NOTE: Super verbose and should only be used to know what went wrong
// #ifndef FVULKAN_ALLOCATOR_TRACE
// #define FVULKAN_ALLOCATOR_TRACE 1
// #endif

// NOTE: To disable the custom allocator, comment this out or set to 0.
#ifndef FVULKAN_USE_CUSTOM_ALLOCATOR
#define FVULKAN_USE_CUSTOM_ALLOCATOR 1
#endif

static VulkanContext Context;

VKAPI_ATTR VkBool32 VKAPI_CALL VkDebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT MessageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT MessageTypes,
    const VkDebugUtilsMessengerCallbackDataEXT* CallbackData,
    void* UserData);

Int32 FindMemoryIndex(UInt32 TypeFilter, UInt32 PropertyFlags);

void CreateCommandBuffers(CrystalBackend* Backend);
Bool8 RecreateSwapchain(CrystalBackend* Backend);
Bool8 CreateModule(VulkanShader* Shader, VulkanShaderStageConfig Config, VulkanShaderStage* ShaderStage);
Bool8 VulkanBufferCopyRangeInternal(VkBuffer Source, UInt64 SourceOffset, VkBuffer Dest, UInt64 DestOffset, UInt64 Size);

#if FVULKAN_USE_CUSTOM_ALLOCATOR == 1
/**
* @brief Implementation of PFN_vkAllocationFunction.
* @link https://www.khronos.org/registry/vulkan/specs/1.3-extensions/man/html/PFN_vkAllocationFunction.html
*
* @param UserData User data specified in the allocator by the application.
* @param Size The size in bytes of the requested allocation.
* @param Alignment The requested alignment of the allocation in bytes. Must be a power of two.
* @param AllocationScope The allocation scope and lifetime.
* @return A memory block if successful; otherwise nullptr.
 */
void* VulkanAllocatorAllocation(void* UserData, size_t Size, size_t Alignment, VkSystemAllocationScope AllocationScope) {
    // Null MUST be returned if this fails.
    (void)UserData;
    (void)AllocationScope;
    if (Size == 0) {
        return nullptr;
    }

    void* Result = FMAllocateAligned(Size, (UInt16)Alignment, MEMORY_TAG_VULKAN);
#ifdef FVULKAN_ALLOCATOR_TRACE
    FLTRACE("Allocated block %p. Size=%llu, Alignment=%llu", Result, Size, Alignment);
#endif
    return Result;
}

/**
 * @brief Implementation of PFN_vkFreeFunction.
 * @link https://www.khronos.org/registry/vulkan/specs/1.3-extensions/man/html/PFN_vkFreeFunction.html
 *
 * @param UserData User data specified in the allocator by the application.
 * @param Memory The allocation to be freed.
 */
void VulkanAllocatorFree(void* UserData, void* Memory) {
    (void)UserData;
    if (!Memory) {
#ifdef FVULKAN_ALLOCATOR_TRACE
        FLTRACE("Block is null, nothing to free: %p", Memory);
#endif
        return;
    }

#ifdef FVULKAN_ALLOCATOR_TRACE
    FLTRACE("Attempting to free block %p...", Memory);
#endif
    UInt64 Size;
    UInt16 Alignment;
    Bool8 Result = FMGetMemorySizeAlignment(Memory, &Size, &Alignment);
    if (Result) {
#ifdef FVULKAN_ALLOCATOR_TRACE
        FLTRACE("Block %p found with size/alignment: %llu/%u. Freeing aligned block...", Memory, Size, Alignment);
#endif
        FMFreeAligned(Memory, Size, Alignment, MEMORY_TAG_VULKAN);
    } else {
        FLERROR("VulkanAllocatorFree failed to get alignment lookup for block %p.", Memory);
    }
}

/**
 * @brief Implementation of PFN_vkReallocationFunction.
 * @link https://www.khronos.org/registry/vulkan/specs/1.3-extensions/man/html/PFN_vkReallocationFunction.html
 *
 * @param UserData User data specified in the allocator by the application.
 * @param Original Either NULL or a pointer previously returned by VulkanAllocatorAllocation.
 * @param Size The size in bytes of the requested allocation.
 * @param Alignment The requested alignment of the allocation in bytes. Must be a power of two.
 * @param AllocationScope The scope and lifetime of the allocation.
 * @return A memory block if successful; otherwise nullptr.
 */
void* VulkanAllocatorReallocation(void* UserData, void* Original, size_t Size, size_t Alignment, VkSystemAllocationScope AllocationScope) {
    if (!Original) {
        return VulkanAllocatorAllocation(UserData, Size, Alignment, AllocationScope);
    }

    if (Size == 0) {
        VulkanAllocatorFree(UserData, Original);
        return nullptr;
    }

    // NOTE: if pOriginal is not null, the same alignment must be used for the new allocation as Original.
    UInt64 AllocationSize;
    UInt16 AllocationAlignment;
    Bool8 IsAligned = FMGetMemorySizeAlignment(Original, &AllocationSize, &AllocationAlignment);
    if (!IsAligned) {
        FLERROR("VulkanAllocatorReallocation of unaligned block %p", Original);
        return nullptr;
    }

    if (AllocationAlignment != Alignment) {
        FLERROR("Attempted realloc using a different alignment of %llu than the original of %hu.", Alignment, AllocationAlignment);
        return nullptr;
    }

#ifdef FVULKAN_ALLOCATOR_TRACE
    FLTRACE("Attempting to realloc block %p...", Original);
#endif

    void* Result = VulkanAllocatorAllocation(UserData, Size, AllocationAlignment, AllocationScope);
    if (Result) {
#ifdef FVULKAN_ALLOCATOR_TRACE
        FLTRACE("Block %p reallocated to %p, copying data...", Original, Result);
#endif

        // Copy over the original memory.
        UInt64 CopySize = (Size < AllocationSize) ? (UInt64)Size : AllocationSize;
        FMCopyMemory(Result, Original, CopySize);
#ifdef FVULKAN_ALLOCATOR_TRACE
        FLTRACE("Freeing original aligned block %p...", Original);
#endif
        // Free the original memory only if the new allocation was successful.
        FMFreeAligned(Original, AllocationSize, AllocationAlignment, MEMORY_TAG_VULKAN);
    } else {
#ifdef FVULKAN_ALLOCATOR_TRACE
        FLERROR("Failed to realloc %p.", Original);
#endif
    }

    return Result;
}

/**
 * @brief Implementation of PFN_vkInternalAllocationNotification.
 * Purely informational, nothing can really be done with this except to track it.
 * @link https://www.khronos.org/registry/vulkan/specs/1.3-extensions/man/html/PFN_vkInternalAllocationNotification.html
 *
 * @param PUserData User data specified in the allocator by the application.
 * @param Size The size of the allocation in bytes.
 * @param AllocationType The type of internal allocation.
 * @param AllocationScope The scope and lifetime of the allocation.
 */
void VulkanAllocatorInternalAllocation(void* PUserData, size_t Size, VkInternalAllocationType AllocationType, VkSystemAllocationScope AllocationScope) {
    (void)PUserData;
    (void)AllocationType;
    (void)AllocationScope;
#ifdef FVULKAN_ALLOCATOR_TRACE
    FLTRACE("External allocation of size: %llu", Size);
#endif
    FMAllocateReport((UInt64)Size, MEMORY_TAG_VULKAN_EXT);
}

/**
 * @brief Implementation of PFN_vkInternalFreeNotification.
 * Purely informational, nothing can really be done with this except to track it.
 * @link https://www.khronos.org/registry/vulkan/specs/1.3-extensions/man/html/PFN_vkInternalFreeNotification.html
 *
 * @param PUserData User data specified in the allocator by the application.
 * @param Size The size of the allocation to be freed in bytes.
 * @param AllocationType The type of internal allocation.
 * @param AllocationScope The scope and lifetime of the allocation.
 */
void VulkanAllocatorInternalFree(void* PUserData, size_t Size, VkInternalAllocationType AllocationType, VkSystemAllocationScope AllocationScope) {
    (void)PUserData;
    (void)AllocationType;
    (void)AllocationScope;
#ifdef FVULKAN_ALLOCATOR_TRACE
    FLTRACE("External free of size: %llu", Size);
#endif
    FMFreeReport((UInt64)Size, MEMORY_TAG_VULKAN_EXT);
}

/**
 * @brief Create a vulkan allocator object, filling out the function pointers
 * in the provided struct.
 *
 * @param Callbacks A pointer to the allocation callbacks structure to be filled out.
 * @return Bool8 True on success; otherwise false.
 */
Bool8 CreateVulkanAllocator(VkAllocationCallbacks* Callbacks) {
    if (Callbacks) {
        Callbacks->pfnAllocation = VulkanAllocatorAllocation;
        Callbacks->pfnReallocation = VulkanAllocatorReallocation;
        Callbacks->pfnFree = VulkanAllocatorFree;
        Callbacks->pfnInternalAllocation = VulkanAllocatorInternalAllocation;
        Callbacks->pfnInternalFree = VulkanAllocatorInternalFree;
        Callbacks->pUserData = &Context;
        return true;
    }

    return false;
}
#endif  // FVULKAN_USE_CUSTOM_ALLOCATOR == 1

Bool8 VulkanRendererInitialize(CrystalBackend* Backend, const CrystalBackendConfig* Config, UInt8* WindowRenderTargetCount) 
{
    // Function Pointers
    Context.FindMemoryIndex = FindMemoryIndex;
    Context.RenderFlagChanged = false;

    // NOTE: Custom allocator.
    #if FVULKAN_USE_CUSTOM_ALLOCATOR == 1
        Context.Allocator = FMAllocate(sizeof(VkAllocationCallbacks), MEMORY_TAG_RENDERER);
        if (!CreateVulkanAllocator(Context.Allocator)) {
            // If this fails, gracefully fall back to the default allocator.
            FLFATAL("Failed to create custom Vulkan allocator. Continuing using the driver's default allocator.");
            FMFree(Context.Allocator, sizeof(VkAllocationCallbacks), MEMORY_TAG_RENDERER);
            Context.Allocator = 0;
        }
    #else
        Context.Allocator = 0;
    #endif

    Context.FramebufferWidth = 1280;
    Context.FramebufferHeight = 720;

    // Setup Vulkan instance.
    VkApplicationInfo AppInfo = {0};
    AppInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    AppInfo.apiVersion = VK_API_VERSION_1_2; // Dynamic Rendering not used but I am going to require it later.
    AppInfo.pApplicationName = Config->ApplicationName;
    AppInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    AppInfo.pEngineName = "Amethyst Engine";
    AppInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);

    const char** RequiredExtensions = VectorCreate(const char*);
    VectorAppend(RequiredExtensions, &VK_KHR_SURFACE_EXTENSION_NAME);
    PlatformGetRequiredExtensions(&RequiredExtensions);
    UInt32 RequiredExtensionCount = VectorSize(RequiredExtensions);

    #if defined(_DEBUG)
    VectorAppend(RequiredExtensions, &VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    RequiredExtensionCount = VectorSize(RequiredExtensions);

    FLDEBUG("Required Extensions:");
    for (UInt32 i = 0; i < RequiredExtensionCount; ++i)
    {
        FLDEBUG(RequiredExtensions[i]);
    }
    #endif

    UInt32 AvailableExtensionCount = 0;
    vkEnumerateInstanceExtensionProperties(0, &AvailableExtensionCount, 0);
    VkExtensionProperties* AvailableExtensions = VectorReserve(VkExtensionProperties, AvailableExtensionCount);
    vkEnumerateInstanceExtensionProperties(0, &AvailableExtensionCount, AvailableExtensions);

    // Verify required extensions are available.
    for (UInt32 i = 0; i < RequiredExtensionCount; ++i) {
        Bool8 Found = false;
        for (UInt32 j = 0; j < AvailableExtensionCount; ++j) {
            if (StringsEqual(RequiredExtensions[i], AvailableExtensions[j].extensionName)) {
                Found = true;
                FLDEBUG("Required exension found: %s...", RequiredExtensions[i]);
                break;
            }
        }

        if (!Found) {
            FLFATAL("Required extension is missing: %s", RequiredExtensions[i]);
            return false;
        }
    }

    const char** RequiredValidationLayers = 0;
    UInt32 RequiredValidationLayersCount = 0;

    #if defined(_DEBUG)
    FLDEBUG("Validation layers enabled. Enumerating...");

    // The list of validation layers required.
    RequiredValidationLayers = VectorCreate(const char*);
    VectorAppend(RequiredValidationLayers, &"VK_LAYER_KHRONOS_validation");
    RequiredValidationLayersCount = VectorSize(RequiredValidationLayers);

    // Obtain a list of available validation layers
    UInt32 AvailableLayerCount = 0;
    VK_CHECK(vkEnumerateInstanceLayerProperties(&AvailableLayerCount, 0));
    VkLayerProperties* AvailableLayers = VectorReserve(VkLayerProperties, AvailableLayerCount);
    VK_CHECK(vkEnumerateInstanceLayerProperties(&AvailableLayerCount, AvailableLayers));

    // Verify all required layers are available.
    for (UInt32 i = 0; i < RequiredValidationLayersCount; ++i) {
        Bool8 Found = false;
        for (UInt32 j = 0; j < AvailableLayerCount; ++j) {
            if (StringsEqual(RequiredValidationLayers[i], AvailableLayers[j].layerName)) {
                Found = true;
                FLDEBUG("Found validation layer: %s...", RequiredValidationLayers[i]);
                break;
            }
        }

        if (!Found) {
            FLFATAL("Required validation layer is missing: %s", RequiredValidationLayers[i]);
            VectorDestroy(RequiredExtensions);
            VectorDestroy(RequiredValidationLayers);
            VectorDestroy(AvailableLayers);
            VectorDestroy(AvailableExtensions);
            return false;
        }
    }
    FLINFO("All required validation layers are present.");
    #endif

    #if defined(_DEBUG)
        // 1. Populate debug messenger parameters FIRST
        VkDebugUtilsMessengerCreateInfoEXT DebugCreateInfo = {0};
        DebugCreateInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
        DebugCreateInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT   |
                                          VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT; 
                                          // |
                                          // VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT;
        DebugCreateInfo.messageType     = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT    |
                                          VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                          VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
        DebugCreateInfo.pfnUserCallback = VkDebugCallback;
    #endif

        VkInstanceCreateInfo CreateInfo = {0};
        CreateInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        CreateInfo.pApplicationInfo = &AppInfo;
        CreateInfo.enabledExtensionCount = VectorSize(RequiredExtensions);
        CreateInfo.ppEnabledExtensionNames = RequiredExtensions;
        CreateInfo.enabledLayerCount = RequiredValidationLayersCount;
        CreateInfo.ppEnabledLayerNames = RequiredValidationLayers;

    #if FPLATFORM_APPLE == 1
        CreateInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
    #endif

    #if defined(_DEBUG)
        // 2. Chain into pNext to catch errors DURING vkCreateInstance and vkDestroyInstance
        CreateInfo.pNext = &DebugCreateInfo;
    #endif

        VkResult InstanceResult = vkCreateInstance(&CreateInfo, Context.Allocator, &Context.Instance);
        if (!VulkanResultIsSuccess(InstanceResult)) {
            // const char* ResultString = VulkanResultString(InstanceResult, true);
            FLFATAL("Vulkan instance creation failed with result: '%s'",  VulkanResultString(InstanceResult, true));
            return false;
        }
        FLINFO("Vulkan Instance created");

        // TODO: implement multi-threading.
        Context.MultithreadingEnabled = false;

        if (RequiredValidationLayers) {
            VectorDestroy(RequiredValidationLayers);
        }
#ifdef _DEBUG
        if (AvailableLayers) {
            VectorDestroy(AvailableLayers);
        }
#endif
        if (RequiredExtensions) {
            VectorDestroy(RequiredExtensions);
        }
        if (AvailableExtensions) {
            VectorDestroy(AvailableExtensions);
        }

    #if defined(_DEBUG)
        // 3. Register the persistent messenger for all API calls AFTER instance creation
        PFN_vkCreateDebugUtilsMessengerEXT Function =
            (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(Context.Instance, "vkCreateDebugUtilsMessengerEXT");
        FASSERT_MSG(Function, "Failed to create debug messenger!");
        VK_CHECK(Function(Context.Instance, &DebugCreateInfo, Context.Allocator, &Context.DebugMessenger));
        FLDEBUG("Vulkan debugger created.");
    #endif

    // Surface
    FLDEBUG("Creating Vulkan surface...");
    if (!PlatformCreateVulkanSurface(&Context)) {
        FLERROR("Failed to create platform surface!");
        return false;
    }
    FLDEBUG("Vulkan surface created.");

    FLDEBUG("Creating devices...");

    // Device Creation
    if (!VulkanDeviceCreate(&Context))
    {
        FLERROR("Failed to create Devices!");
        return false;
    }

    VulkanSwapchainCreate(&Context, Context.FramebufferWidth, Context.FramebufferHeight, Config->Flags, &Context.Swapchain);

    // Save off the number of Render Targets
    *WindowRenderTargetCount = Context.Swapchain.ImageCount;

    FLDEBUG("Creating Command Buffers...");
    CreateCommandBuffers(Backend);

    // Sync Objects Allocation
    Context.ImageAvailableSemaphores = VectorReserve(VkSemaphore, Context.Swapchain.MaxFramesInFlight);
    Context.QueueCompleteSemaphores = VectorReserve(VkSemaphore, Context.Swapchain.ImageCount);

    VkSemaphoreCreateInfo SemaphoreCreateInfo = {0};
    SemaphoreCreateInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    for (UInt32 i = 0; i < Context.Swapchain.MaxFramesInFlight; ++i) {
        vkCreateSemaphore(Context.Device.LogicalDevice, &SemaphoreCreateInfo, Context.Allocator, &Context.ImageAvailableSemaphores[i]);

        VkFenceCreateInfo FenceCreateInfo = {0};
        FenceCreateInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        FenceCreateInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        VK_CHECK(vkCreateFence(Context.Device.LogicalDevice, &FenceCreateInfo, Context.Allocator, &Context.InFlightFences[i]));
    }

    for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i)
    {
        vkCreateSemaphore(Context.Device.LogicalDevice, &SemaphoreCreateInfo, Context.Allocator, &Context.QueueCompleteSemaphores[i]);
        Context.ImagesInFlight[i] = 0;
    }

    // Create buffers

    // Geometry vertex buffer
    const UInt64 VertexBufferSize = sizeof(Vertex3D) * 1024 * 1024;
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_VERTEX, VertexBufferSize, true, &Context.ObjectVertexBuffer)) {
        FLERROR("Error creating vertex buffer.");
        return false;
    }
    CrystalRenderbufferBind(&Context.ObjectVertexBuffer, 0);

    // Geometry index buffer
    const UInt64 IndexBufferSize = sizeof(UInt32) * 1024 * 1024;
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_INDEX, IndexBufferSize, true, &Context.ObjectIndexBuffer)) {
        FLERROR("Error creating index buffer.");
        return false;
    }
    CrystalRenderbufferBind(&Context.ObjectIndexBuffer, 0);

    // Mark all geometries Invalid
    for (UInt32 i = 0; i < VulkanMaxGeometryCount; ++i)
    {
        Context.Geometries[i].ID = InvalidID;
    }

    FLINFO("Vulkan renderer initialized successfully");
    return true;
}


void VulkanRendererShutdown(CrystalBackend* Backend)
{
    (void)Backend;
    vkDeviceWaitIdle(Context.Device.LogicalDevice);

    CrystalRenderbufferDestroy(&Context.ObjectVertexBuffer);
    CrystalRenderbufferDestroy(&Context.ObjectIndexBuffer);
   
    for (UInt32 i = 0; i < Context.Swapchain.MaxFramesInFlight; ++i) {
        if (Context.ImageAvailableSemaphores[i]) {
            vkDestroySemaphore(
                Context.Device.LogicalDevice,
                Context.ImageAvailableSemaphores[i],
                Context.Allocator);
        }
        vkDestroyFence(Context.Device.LogicalDevice, Context.InFlightFences[i], Context.Allocator);
    }

    for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i) {
        if (Context.QueueCompleteSemaphores[i]) {
            vkDestroySemaphore(Context.Device.LogicalDevice, Context.QueueCompleteSemaphores[i], Context.Allocator);
        }
    }

    VectorDestroy(Context.ImageAvailableSemaphores);
    Context.ImageAvailableSemaphores = 0;

    VectorDestroy(Context.QueueCompleteSemaphores);
    Context.QueueCompleteSemaphores = 0;




    for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i)
    {
        if (Context.GraphicsCommandBuffers[i].Handle)
        {
            VulkanCommandBufferFree(
                &Context,
                Context.Device.GraphicsCommandPool,
                &Context.GraphicsCommandBuffers[i]);
            Context.GraphicsCommandBuffers[i].Handle = 0;
        }
    }
    VectorDestroy(Context.GraphicsCommandBuffers);
    Context.GraphicsCommandBuffers = 0;

    VulkanSwapchainDestroy(&Context, &Context.Swapchain);

    FLDEBUG("Destroying Vulkan device");
    VulkanDeviceDestroy(&Context);

    FLDEBUG("Destroying Vulkan Surface");
    if (Context.Surface)
    {
        vkDestroySurfaceKHR(Context.Instance, Context.Surface, Context.Allocator);
        Context.Surface = 0;
    }

    #ifdef _DEBUG
    FLDEBUG("Destroying Debugger...");
        if (Context.DebugMessenger)
        {
            PFN_vkDestroyDebugUtilsMessengerEXT Function = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(Context.Instance, "vkDestroyDebugUtilsMessengerEXT");
            Function(Context.Instance, Context.DebugMessenger, Context.Allocator);
        }
    #endif

    FLDEBUG("Destroying Instance...");
    vkDestroyInstance(Context.Instance, Context.Allocator);

    // Destroy the allocator callbacks if set.
    if (Context.Allocator) {
        FMFree(Context.Allocator, sizeof(VkAllocationCallbacks), MEMORY_TAG_RENDERER);
        Context.Allocator = 0;
    }
}

void VulkanRendererOnResized(CrystalBackend* Backend, UInt16 Width, UInt16 Height)
{
    (void)Backend;

    Context.FramebufferWidth = Width;
    Context.FramebufferHeight = Height;
    
    Context.FramebufferCurrentGeneration++;

    // FLTRACE("Vulkan Renderer Backend->Resized: Width/Height: %i/%i", Width, Height);
}

Bool8 VulkanRendererBeginFrame(CrystalBackend* Backend, Float32 DeltaTime)
{
    (void)Backend;

    Context.FrameDeltaTime = DeltaTime;

    VulkanDevice* Device = &Context.Device;

    if (Context.RecreateSwapchain) {
        VkResult Result = vkDeviceWaitIdle(Device->LogicalDevice);
        if (!VulkanResultIsSuccess(Result)) {
            FLERROR("VulkanRendererBeginFrame vkDeviceWaitIdle (1) failed: '%s'", VulkanResultString(Result, true));
            return false;
        }
        FLDEBUG("Recreating swapchain, booting...");
        return false;
    }

    // Check if the framebuffer has been resized. If so, a new swapchain must be created.
    // Also include a vsync changed check.
    if (Context.FramebufferCurrentGeneration != Context.FramebufferLastGeneration || Context.RenderFlagChanged) {
        VkResult Result = vkDeviceWaitIdle(Device->LogicalDevice);
        if (!VulkanResultIsSuccess(Result)) {
            FLERROR("VulkanRendererBeginFrame vkDeviceWaitIdle (2) failed: '%s'", VulkanResultString(Result, true));
            return false;
        }

        if (Context.RenderFlagChanged) {
            Context.RenderFlagChanged = false;
        }

        if (!RecreateSwapchain(Backend)) {
            return false;
        }

        FLDEBUG("Resized, booting...");
        return false;
    }

    VkResult Result = vkWaitForFences(Context.Device.LogicalDevice, 1, &Context.InFlightFences[Context.CurrentFrame], true, UINT64_MAX);
    if (!VulkanResultIsSuccess(Result)) {
        FLERROR("In-Flight Fence wait Failiure: Error: %s", VulkanResultString(Result, true));
        return false;
    }

     if (!VulkanSwapchainAcquireNextImageIndex(
            &Context,
            &Context.Swapchain,
            UINT64_MAX,
            Context.ImageAvailableSemaphores[Context.CurrentFrame],
            0,
            &Context.ImageIndex)) {
        return false;
    }

    // Begin recording the active command buffer
    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];
    VulkanCommandBufferReset(CommandBuffer);
    VulkanCommandBufferBegin(CommandBuffer, false, false, false);

    // Setup dynamic state
    Context.ViewportRectangle = (Vec4){.x = 0.0f, .y = (Float32)Context.FramebufferHeight, .z = (Float32)Context.FramebufferWidth, .w = -(Float32)Context.FramebufferHeight};
    VulkanRendererViewportSet(Context.ViewportRectangle);

    Context.ScissorRectangle = (Vec4){.x = 0, .y = 0, .z = Context.FramebufferWidth, .w = Context.FramebufferHeight};
    VulkanRendererScissorSet(Context.ScissorRectangle);

    return true;
}

Bool8 VulkanRendererEndFrame(CrystalBackend* Backend, Float32 DeltaTime)
{
    (void)DeltaTime;
    (void)Backend;

    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];

    VulkanCommandBufferEnd(CommandBuffer);

    if (Context.ImagesInFlight[Context.ImageIndex] != VK_NULL_HANDLE) {  // was frame
        VkResult Result = vkWaitForFences(Context.Device.LogicalDevice, 1, &Context.ImagesInFlight[Context.ImageIndex], true, UINT64_MAX);
        if (!VulkanResultIsSuccess(Result))
        {
            FLFATAL("VkFenceWait Error: %s", VulkanResultString(Result, true));
        }
    }

    // Mark the image fence as in-use by this frame.
    Context.ImagesInFlight[Context.ImageIndex] = Context.InFlightFences[Context.CurrentFrame];

    // Reset the fence for use on the next frame
    VK_CHECK(vkResetFences(Context.Device.LogicalDevice, 1, &Context.InFlightFences[Context.CurrentFrame]));

    VkSubmitInfo SubmitInfo = {0};
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    SubmitInfo.commandBufferCount = 1;
    SubmitInfo.pCommandBuffers = &CommandBuffer->Handle;

    SubmitInfo.signalSemaphoreCount = 1;
    SubmitInfo.pSignalSemaphores = &Context.QueueCompleteSemaphores[Context.ImageIndex];

    SubmitInfo.waitSemaphoreCount = 1;
    SubmitInfo.pWaitSemaphores = &Context.ImageAvailableSemaphores[Context.CurrentFrame];

    VkPipelineStageFlags Flags[1] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    SubmitInfo.pWaitDstStageMask = Flags;

    VkResult Result = vkQueueSubmit(
        Context.Device.GraphicsQueue,
        1,
        &SubmitInfo,
        Context.InFlightFences[Context.CurrentFrame]);
        
    if (Result != VK_SUCCESS) {
        FLERROR("vkQueueSubmit failed with Result: %s", VulkanResultString(Result, true));
        return false;
    }

    VulkanCommandBufferUpdateSubmitted(CommandBuffer);

    VulkanSwapchainPresent(
        &Context,
        &Context.Swapchain,
        Context.Device.PresentQueue,
        Context.QueueCompleteSemaphores[Context.ImageIndex],
        Context.ImageIndex);

    return true;
}

void VulkanRendererViewportSet(Vec4 Rectangle) {
    // Dynamic state
    VkViewport Viewport;
    Viewport.x = Rectangle.x;
    Viewport.y = Rectangle.y;
    Viewport.width = Rectangle.z;
    Viewport.height = Rectangle.w;
    Viewport.minDepth = 0.0f;
    Viewport.maxDepth = 1.0f;

    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];

    vkCmdSetViewport(CommandBuffer->Handle, 0, 1, &Viewport);
}

void VulkanRendererViewportReset() {
    // Just set the current viewport rect.
    VulkanRendererViewportSet(Context.ViewportRectangle);
}

void VulkanRendererScissorSet(Vec4 Rectangle) {
    VkRect2D Scissor;
    Scissor.offset.x = Rectangle.x;
    Scissor.offset.y = Rectangle.y;
    Scissor.extent.width = Rectangle.z;
    Scissor.extent.height = Rectangle.w;

    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];

    vkCmdSetScissor(CommandBuffer->Handle, 0, 1, &Scissor);
}

void VulkanRendererScissorReset() {
    // Just set the current scissor rect.
    VulkanRendererScissorSet(Context.ScissorRectangle);
}

Bool8 VulkanRendererRenderpassBegin(Renderpass* Renderpass, RenderTarget* Target)
{
    (void)Target;
    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];
    VulkanRenderpass* InternalData = Renderpass->InternalData;

    VkRenderPassBeginInfo BeginInfo = {0};
    BeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    BeginInfo.renderPass = InternalData->Handle;
    BeginInfo.framebuffer = Target->InternalFramebuffer;
    BeginInfo.renderArea.offset.x = Renderpass->RenderArea.x;
    BeginInfo.renderArea.offset.y = Renderpass->RenderArea.y;
    BeginInfo.renderArea.extent.width = Renderpass->RenderArea.z;
    BeginInfo.renderArea.extent.height = Renderpass->RenderArea.w;

    BeginInfo.clearValueCount = 0;
    BeginInfo.pClearValues = 0;

    VkClearValue ClearValues[2];
    FMZeroMemory(ClearValues, sizeof(VkClearValue) * 2);
    Bool8 DoClearColor = (Renderpass->ClearFlags & RENDERPASS_CLEAR_COLOR_BUFFER_FLAG) != 0;
    if (DoClearColor)
    {
        FMCopyMemory(ClearValues[BeginInfo.clearValueCount].color.float32, Renderpass->ClearColor.Elements, sizeof(Float32) * 4);
        BeginInfo.clearValueCount++;
    } else {
        // Still add it anyway, but don't bother copying data since it will be ignored.
        BeginInfo.clearValueCount++;
    }

    Bool8 DoClearDepth = (Renderpass->ClearFlags & RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG) != 0;
    if (DoClearDepth)
    {
        ClearValues[BeginInfo.clearValueCount].depthStencil.depth = InternalData->Depth;

        Bool8 DoClearStencil = (Renderpass->ClearFlags & RENDERPASS_CLEAR_STENCIL_BUFFER_FLAG) != 0;
        ClearValues[BeginInfo.clearValueCount].depthStencil.stencil = DoClearStencil ? InternalData->Stencil : 0;
        BeginInfo.clearValueCount++;
    } else {
        for (UInt32 i = 0; i < Target->AttachmentCount; ++i) {
            if (Target->Attachments[i].Type == RENDER_TARGET_ATTACHMENT_TYPE_DEPTH) {
                // If there is a depth attachment, make sure to add the clear count, but don't bother copying the data.
                BeginInfo.clearValueCount++;
            }
        }
    }

    BeginInfo.pClearValues = BeginInfo.clearValueCount > 0 ? ClearValues : 0;

    vkCmdBeginRenderPass(CommandBuffer->Handle, &BeginInfo, VK_SUBPASS_CONTENTS_INLINE);
    CommandBuffer->State = VULKAN_COMMAND_BUFFER_STATE_IN_RENDER_PASS; 

    return true;
}

Bool8 VulkanRendererRenderpassEnd(Renderpass* Renderpass)
{
    (void)Renderpass;
    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];

    vkCmdEndRenderPass(CommandBuffer->Handle);
    CommandBuffer->State = VULKAN_COMMAND_BUFFER_STATE_RECORDING;
    return true;
}

VKAPI_ATTR VkBool32 VKAPI_CALL VkDebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT MessageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT MessageTypes,
    const VkDebugUtilsMessengerCallbackDataEXT* CallbackData,
    void* UserData) {
    (void)MessageTypes;
    (void)UserData;
    switch (MessageSeverity) {
        default:
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
            FLERROR("%s", CallbackData->pMessage);
            break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
            FLWARN("%s", CallbackData->pMessage);
            break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
            FLINFO("%s", CallbackData->pMessage);
            break;
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
            FLTRACE("%s", CallbackData->pMessage);
            break;
    }
    return VK_FALSE;
}

Int32 FindMemoryIndex(UInt32 TypeFilter, UInt32 PropertyFlags)
{
    VkPhysicalDeviceMemoryProperties MemoryProperties = {0};
    vkGetPhysicalDeviceMemoryProperties(Context.Device.PhysicalDevice, &MemoryProperties);

    for (UInt32 i = 0; i < MemoryProperties.memoryTypeCount; ++i)
    {
        if (TypeFilter & (1 << i) && (MemoryProperties.memoryTypes[i].propertyFlags & PropertyFlags) == PropertyFlags)
        {
            return i;
        }
    }

    FLWARN("Unable to find sutiable memory type!");
    return -1;
}

void CreateCommandBuffers(CrystalBackend* Backend)
{
    (void)Backend;

    if (!Context.GraphicsCommandBuffers) {
        Context.GraphicsCommandBuffers = VectorReserve(VulkanCommandBuffer, Context.Swapchain.ImageCount);
        for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i)
        {
            FMZeroMemory(&Context.GraphicsCommandBuffers[i], sizeof(VulkanCommandBuffer));
        }
    }

    for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i) {
        if (Context.GraphicsCommandBuffers[i].Handle) {
            VulkanCommandBufferFree(
                &Context,
                Context.Device.GraphicsCommandPool,
                &Context.GraphicsCommandBuffers[i]);
        }
        
        VulkanCommandBufferAllocate(
            &Context,
            Context.Device.GraphicsCommandPool,
            true,
            &Context.GraphicsCommandBuffers[i]);
    }

    FLDEBUG("Vulkan command buffers created successfully.");
}

Bool8 RecreateSwapchain(CrystalBackend* Backend)
{
    // If already being recreated, do not try again.
    if (Context.RecreateSwapchain) {
        FLDEBUG("RecreateSwapchain called when already rebuilding. Booting.");
        return false;
    }

    if (Context.FramebufferWidth == 0 || Context.FramebufferHeight == 0) {
        FLDEBUG("RecreateSwapchain called with zero dimensions. Booting.");
        return false;
    }

    // Detect if the window is too small to be drawn to
    if (Context.FramebufferWidth == 0 || Context.FramebufferHeight == 0) {
        FLDEBUG("RecreateSwapchain called with zero dimensions. Booting.");
        return false;
    }

    // Mark as recreating if the dimensions are valid.
    Context.RecreateSwapchain = true;

    vkDeviceWaitIdle(Context.Device.LogicalDevice);

    for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i) {
        Context.ImagesInFlight[i] = 0;
    }

    VulkanDeviceQuerySwapchainSupport(
        Context.Device.PhysicalDevice,
        Context.Surface,
        &Context.Device.SwapchainSupport);

    VulkanDeviceDetectDepthFormat(&Context.Device);

    // Recreate the swapchain layout properties
    VulkanSwapchainRecreate(
        &Context,
        Context.FramebufferWidth,
        Context.FramebufferHeight,
        &Context.Swapchain);


    // Free command buffers using the explicit configuration
    for (UInt32 i = 0; i < Context.Swapchain.ImageCount; ++i) {
        VulkanCommandBufferFree(&Context, Context.Device.GraphicsCommandPool, &Context.GraphicsCommandBuffers[i]);
    }

    // Indicate to listeners that a render target refresh is required.
    EventContext EventContext = {0};
    EventFire(EVENT_DEFAULT_RENDERTARGET_REFRESH_REQUIRED, 0, EventContext);

    CreateCommandBuffers(Backend);

    // Clear the tracking states
    Context.FramebufferLastGeneration = Context.FramebufferCurrentGeneration; 
    Context.RecreateSwapchain = false;

    return true;
}

void VulkanRendererTextureCreate(const UInt8* Pixels, Texture* Texture)
{
    // TODO: Allocator for this bro
    Texture->InternalData = (VulkanImage*)FMAllocate(sizeof(VulkanImage), MEMORY_TAG_TEXTURE);
    VulkanImage* Image = (VulkanImage*)Texture->InternalData;
    VkDeviceSize ImageSize = Texture->Width * Texture->Height * Texture->ChannelCount * (Texture->Type == TEXTURE_TYPE_CUBE ? 6 : 1); // Multiply by 6 for cube maps

    // NOTE: assumes 8 bits per channel
    VkFormat ImageFormat = VK_FORMAT_R8G8B8A8_UNORM;

    // NOTE: Lots of assumptions here, different texture types will require
    // different options here
    VulkanImageCreate(
        &Context,
        Texture->Type,
        Texture->Width,
        Texture->Height,
        ImageFormat,
        VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
        true,
        VK_IMAGE_ASPECT_COLOR_BIT,
        Image);

    VulkanRendererTextureWriteData(Texture, 0, ImageSize, Pixels);

    Texture->Generation++;
}

void VulkanRendererTextureDestroy(Texture* Texture)
{
    vkDeviceWaitIdle(Context.Device.LogicalDevice);

    VulkanImage* Image = (VulkanImage*)Texture->InternalData;

    if (Image)
    {
        VulkanImageDestroy(&Context, Image);
        FMZeroMemory(Image, sizeof(VulkanImage));
        
        FMFree(Texture->InternalData, sizeof(VulkanImage), MEMORY_TAG_TEXTURE);
    }

    FMZeroMemory(Texture, sizeof(struct Texture));
}

VkFormat ChannelCountToFormat(UInt8 ChannelCount, VkFormat DefaultFormat) {
    switch (ChannelCount) {
        case 1:
            return VK_FORMAT_R8_UNORM;
        case 2:
            return VK_FORMAT_R8G8_UNORM;
        case 3:
            return VK_FORMAT_R8G8B8_UNORM;
        case 4:
            return VK_FORMAT_R8G8B8A8_UNORM;
        default:
            return DefaultFormat;
    }
}

void VulkanRendererTextureCreateWriteable(Texture* Texture) {
    // Internal data creation.
    Texture->InternalData = (VulkanImage*)FMAllocate(sizeof(VulkanImage), MEMORY_TAG_TEXTURE);
    VulkanImage* Image = (VulkanImage*)Texture->InternalData;

    VkImageUsageFlagBits Usage;
    VkImageAspectFlagBits Aspect;
    VkFormat ImageFormat;
    if (Texture->Flags & TEXTURE_FLAG_DEPTH) {
        Usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        Aspect = VK_IMAGE_ASPECT_DEPTH_BIT;
        ImageFormat = Context.Device.DepthFormat;
    } else {
        Usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        Aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        ImageFormat = ChannelCountToFormat(Texture->ChannelCount, VK_FORMAT_R8G8B8A8_UNORM);
    }

    VulkanImageCreate(&Context, Texture->Type, Texture->Width, Texture->Height, ImageFormat, VK_IMAGE_TILING_OPTIMAL, Usage,
                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, true, Aspect, Image);

    Texture->Generation++;
}

void VulkanRendererTextureResize(Texture* Texture, UInt32 Width, UInt32 Height) {
    if (Texture && Texture->InternalData) {
        // Resizing is really just destroying the old image and creating a new one.
        // Data is not preserved because there's no reliable way to map the old data to the new
        // since the amount of data differs.
        VulkanImage* Image = (VulkanImage*)Texture->InternalData;
        VulkanImageDestroy(&Context, Image);

        VkFormat ImageFormat = ChannelCountToFormat(Texture->ChannelCount, VK_FORMAT_R8G8B8A8_UNORM);

        // TODO: Lots of assumptions here, different texture types will require
        // different options here.
        VulkanImageCreate(
            &Context,
            Texture->Type,
            Width,
            Height,
            ImageFormat,
            VK_IMAGE_TILING_OPTIMAL,
            VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            true,
            VK_IMAGE_ASPECT_COLOR_BIT,
            Image);

        Texture->Generation++;
    }
}

void VulkanRendererTextureWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, const UInt8* Pixels) {
    (void)Offset;
    VulkanImage* Image = (VulkanImage*)Texture->InternalData;

    VkFormat ImageFormat = ChannelCountToFormat(Texture->ChannelCount, VK_FORMAT_R8G8B8A8_UNORM);

    Renderbuffer Staging;
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_STAGING, Size, false, &Staging)) {
        FLERROR("Failed to create staging buffer for texture write.");
        return;
    }
    CrystalRenderbufferBind(&Staging, 0);

    VulkanBufferLoadRange(&Staging, 0, Size, Pixels);

    VulkanCommandBuffer TemporaryBuffer;
    VkCommandPool Pool = Context.Device.GraphicsCommandPool;
    VkQueue Queue = Context.Device.GraphicsQueue;
    VulkanCommandBufferAllocateAndBeginSingleUse(&Context, Pool, &TemporaryBuffer);

    // Transition the layout from whatever it is currently to optimal for recieving data.
    VulkanImageTransitionLayout(
        &Context,
        Texture->Type,
        &TemporaryBuffer,
        Image,
        ImageFormat,
        VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    // Copy the data from the buffer.
    VulkanImageCopyFromBuffer(&Context, Texture->Type, Image, ((VulkanBuffer*)Staging.InternalData)->Handle, &TemporaryBuffer);

    // Transition from optimal for data reciept to shader-read-only optimal layout.
    VulkanImageTransitionLayout(
        &Context,
        Texture->Type,
        &TemporaryBuffer,
        Image,
        ImageFormat,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    VulkanCommandBufferEndSingleUse(&Context, Pool, &TemporaryBuffer, Queue);

    CrystalRenderbufferUnbind(&Staging);
    CrystalRenderbufferDestroy(&Staging);

    Texture->Generation++;
}

void VulkanRendererTextureReadData(Texture* Texture, UInt32 Offset, UInt32 Size, void** OutMemory) {
    VulkanImage* Image = (VulkanImage*)Texture->InternalData;

    VkFormat ImageFormat = ChannelCountToFormat(Texture->ChannelCount, VK_FORMAT_R8G8B8A8_UNORM);

    // Create a staging buffer and load data into it.
    Renderbuffer Staging;
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_READ, Size, false, &Staging)) {
        FLERROR("Failed to create staging buffer for texture read.");
        return;
    }
    CrystalRenderbufferBind(&Staging, 0);

    VulkanCommandBuffer TemporaryBuffer;
    VkCommandPool Pool = Context.Device.GraphicsCommandPool;
    VkQueue Queue = Context.Device.GraphicsQueue;
    VulkanCommandBufferAllocateAndBeginSingleUse(&Context, Pool, &TemporaryBuffer);

    // NOTE: transition to VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
    // Transition the layout from whatever it is currently to optimal for handing out data.
    VulkanImageTransitionLayout(
        &Context,
        Texture->Type,
        &TemporaryBuffer,
        Image,
        ImageFormat,
        VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

    // Copy the data to the buffer.
    VulkanImageCopyToBuffer(&Context, Texture->Type, Image, ((VulkanBuffer*)Staging.InternalData)->Handle, &TemporaryBuffer);

    // Transition from optimal for data reading to shader-read-only optimal layout.
    VulkanImageTransitionLayout(
        &Context,
        Texture->Type,
        &TemporaryBuffer,
        Image,
        ImageFormat,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    VulkanCommandBufferEndSingleUse(&Context, Pool, &TemporaryBuffer, Queue);

    if (!VulkanBufferRead(&Staging, Offset, Size, OutMemory)) {
        FLERROR("VulkanBufferRead failed.");
    }

    CrystalRenderbufferUnbind(&Staging);
    CrystalRenderbufferDestroy(&Staging);
}

void VulkanRendererTextureReadPixel(Texture* Texture, UInt32 x, UInt32 y, UInt8** OutRGBA) {
    VulkanImage* Image = (VulkanImage*)Texture->InternalData;

    VkFormat ImageFormat = ChannelCountToFormat(Texture->ChannelCount, VK_FORMAT_R8G8B8A8_UNORM);

    // TODO: creating a buffer every time isn't great. Could optimize this by creating a buffer once
    // and just reusing it.

    // Create a staging buffer and load data into it.
    Renderbuffer Staging;
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_READ, sizeof(UInt8) * 4, false, &Staging)) {
        FLERROR("Failed to create staging buffer for texture read.");
        return;
    }
    CrystalRenderbufferBind(&Staging, 0);

    VulkanCommandBuffer TemporaryBuffer;
    VkCommandPool Pool = Context.Device.GraphicsCommandPool;
    VkQueue Queue = Context.Device.GraphicsQueue;
    VulkanCommandBufferAllocateAndBeginSingleUse(&Context, Pool, &TemporaryBuffer);

    // NOTE: transition to VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL
    // Transition the layout from whatever it is currently to optimal for handing out data.
    VulkanImageTransitionLayout(
        &Context,
        Texture->Type,
        &TemporaryBuffer,
        Image,
        ImageFormat,
        VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

    // Copy the data to the buffer.
    // VulkanImageCopyToBuffer(&Context, Texture->Type, Image, ((VulkanBuffer*)Staging.InternalData)->Handle, &TemporaryBuffer);
    VulkanImageCopyPixelToBuffer(&Context, Texture->Type, Image, ((VulkanBuffer*)Staging.InternalData)->Handle, x, y, &TemporaryBuffer);

    // Transition from optimal for data reading to shader-read-only optimal layout.
    VulkanImageTransitionLayout(
        &Context,
        Texture->Type,
        &TemporaryBuffer,
        Image,
        ImageFormat,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    VulkanCommandBufferEndSingleUse(&Context, Pool, &TemporaryBuffer, Queue);

    if (!VulkanBufferRead(&Staging, 0, sizeof(UInt8) * 4, (void**)OutRGBA)) {
        FLERROR("VulkanBufferRead failed.");
    }

    CrystalRenderbufferUnbind(&Staging);
    CrystalRenderbufferDestroy(&Staging);
}

Bool8 VulkanRendererCreateGeometry(struct Geometry* Geometry, UInt32 VertexSize, UInt32 VertexCount, const void* Vertices, UInt32 IndexSize, UInt32 IndexCount, const void* Indices)
{
    if (!VertexCount || !Vertices)
    {
        FLERROR("VulkanRendererCreateGeometry requires vertex data, none was supplied. VertexCount = %d, Vertices = %p", VertexCount, Vertices);
        return false;
    }

    Bool8 IsReupload = Geometry->InternalID != InvalidID;
    VulkanGeometryData OldRange;

    VulkanGeometryData* InternalData = 0;
    if (IsReupload) {
        InternalData = &Context.Geometries[Geometry->InternalID];

        // Take a copy of the old range
        OldRange.IndexBufferOffset = InternalData->IndexBufferOffset;
        OldRange.IndexCount = InternalData->IndexCount;
        OldRange.IndexElementSize = InternalData->IndexElementSize;
        OldRange.VertexBufferOffset = InternalData->VertexBufferOffset;
        OldRange.VertexCount = InternalData->VertexCount;
        OldRange.VertexElementSize = InternalData->VertexElementSize;
    } else {
        for (UInt32 i = 0; i < VulkanMaxGeometryCount; ++i)
        {
            if (Context.Geometries[i].ID == InvalidID)
            {
                Geometry->InternalID = i;
                Context.Geometries[i].ID = i;
                InternalData = &Context.Geometries[i];
                break;
            }
        }
    }

    if (!InternalData)
    {
        FLFATAL("VulkanRendererCreateGeometry failed to find a free index, adjust config for more");
        return false;
    }


    InternalData->VertexCount = VertexCount;
    InternalData->VertexElementSize = VertexSize;
    UInt32 VertexTotalSize = VertexCount * VertexSize;
    // Allocate space in the buffer.
    if (!CrystalRenderbufferAllocate(&Context.ObjectVertexBuffer, VertexTotalSize, &InternalData->VertexBufferOffset)) {
        FLERROR("VulkanRendererCreateGeometry failed to allocate from the vertex buffer!");
        return false;
    }

    // Load the data.
    if (!CrystalRenderbufferLoadRange(&Context.ObjectVertexBuffer, InternalData->VertexBufferOffset, VertexTotalSize, Vertices)) {
        FLERROR("VulkanRendererCreateGeometry failed to upload to the vertex buffer!");
        return false;
    }

    if (IndexCount && Indices)
    {
        InternalData->IndexCount = IndexCount;
        InternalData->IndexElementSize = IndexSize;
        UInt32 IndexTotalSize = IndexCount * IndexSize;
        if (!CrystalRenderbufferAllocate(&Context.ObjectIndexBuffer, IndexTotalSize, &InternalData->IndexBufferOffset)) {
            FLERROR("VulkanRendererCreateGeometry failed to allocate from the index buffer!");
            return false;
        }

        if (!CrystalRenderbufferLoadRange(&Context.ObjectIndexBuffer, InternalData->IndexBufferOffset, IndexTotalSize, Indices)) {
            FLERROR("VulkanRendererCreateGeometry failed to upload to the index buffer!");
            return false;
        }
    }

    if (InternalData->Generation == InvalidID) {
        InternalData->Generation = 0;
    } else {
        InternalData->Generation++;
    }

    if (IsReupload) {
        // Free vertex data
        if (!CrystalRenderbufferFree(&Context.ObjectVertexBuffer, OldRange.VertexElementSize * OldRange.VertexCount, OldRange.VertexBufferOffset)) {
            FLERROR("VulkanRendererCreateGeometry free operation failed during reupload of vertex data.");
            return false;
        }

        // Free index data, if applicable
        if (OldRange.IndexElementSize > 0) {
            if (!CrystalRenderbufferFree(&Context.ObjectIndexBuffer, OldRange.IndexElementSize * OldRange.IndexCount, OldRange.IndexBufferOffset)) {
                FLERROR("VulkanRendererCreateGeometry free operation failed during reupload of index data.");
                return false;
            }
        }
    }

    return true;
}

void VulkanRendererDestroyGeometry(struct Geometry* Geometry)
{
    if (Geometry && Geometry->InternalID != InvalidID)
    {
        vkDeviceWaitIdle(Context.Device.LogicalDevice);
        VulkanGeometryData* InternalData = &Context.Geometries[Geometry->InternalID];

        // Free Vertex Data
        if (!CrystalRenderbufferFree(&Context.ObjectVertexBuffer, InternalData->VertexElementSize * InternalData->VertexCount, InternalData->VertexBufferOffset)) {
            FLERROR("VulkanRendererDestroyGeometry failed to free vertex buffer range.");
        }

        // Free Index Data if any
        if (InternalData->IndexElementSize > 0)
        {
            if (!CrystalRenderbufferFree(&Context.ObjectIndexBuffer, InternalData->IndexElementSize * InternalData->IndexCount, InternalData->IndexBufferOffset)) {
                FLERROR("VulkanRendererDestroyGeometry failed to free index buffer range.");
            }
        }

        FMZeroMemory(InternalData, sizeof(VulkanGeometryData));
        InternalData->ID = InvalidID;
        InternalData->Generation = InvalidID;
    }
}

void VulkanRendererDrawGeometry(GeometryRenderData* Data)
{
    if (Data->Geometry && Data->Geometry->InternalID == InvalidID) return;

    VulkanGeometryData* BufferData = &Context.Geometries[Data->Geometry->InternalID];
    
    Bool8 IncludesIndexData = BufferData->IndexCount > 0;
    if (!VulkanBufferDraw(&Context.ObjectVertexBuffer, BufferData->VertexBufferOffset, BufferData->VertexCount, IncludesIndexData)) {
        FLERROR("VulkanRendererDrawGeometry failed to draw vertex buffer;");
        return;
    }

     if (IncludesIndexData) {
        if (!VulkanBufferDraw(&Context.ObjectIndexBuffer, BufferData->IndexBufferOffset, BufferData->IndexCount, !IncludesIndexData)) {
            FLERROR("VulkanRendererDrawGeometry failed to draw index buffer;");
            return;
        }
    }

}

// The index of the global descriptor set.
const UInt32 DescriptorSetIndexGlobal = 0;
// The index of the instance descriptor set.
const UInt32 DescriptorSetIndexInstance = 1;

// The index of the UBO binding.
const UInt32 BindingIndexUBO = 0;

// The index of the image sampler binding.
const UInt32 BindingIndexSampler = 1;

Bool8 VulkanRendererShaderCreate(Shader* Shader, const ShaderConfig* Config, Renderpass* Renderpass, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages)
{
    Shader->InternalData = FMAllocate(sizeof(VulkanShader), MEMORY_TAG_RENDERER);

    // Translate stages
    VkShaderStageFlags VkStages[VulkanShaderMaxStages];
    for (UInt8 i = 0; i < StageCount; ++i) {
        switch (Stages[i]) {
            case SHADER_STAGE_FRAGMENT:
                VkStages[i] = VK_SHADER_STAGE_FRAGMENT_BIT;
                break;
            case SHADER_STAGE_VERTEX:
                VkStages[i] = VK_SHADER_STAGE_VERTEX_BIT;
                break;
            case SHADER_STAGE_GEOMETRY:
                FLWARN("VulkanRendererShaderCreate: VK_SHADER_STAGE_GEOMETRY_BIT is set but not yet supported.");
                VkStages[i] = VK_SHADER_STAGE_GEOMETRY_BIT;
                break;
            case SHADER_STAGE_COMPUTE:
                FLWARN("VulkanRendererShaderCreate: SHADER_STAGE_COMPUTE is set but not yet supported.");
                VkStages[i] = VK_SHADER_STAGE_COMPUTE_BIT;
                break;
            default:
                FLERROR("Unsupported stage type: %d", Stages[i]);
                break;
        }
    }

    // TODO: configurable max descriptor allocate count.
    UInt32 MaxDescriptorAllocateCount = 1024;

    VulkanShader* ShaderData = (VulkanShader*)Shader->InternalData;
    ShaderData->Renderpass = Renderpass->InternalData;
    ShaderData->Config.MaxDescriptorSetCount = MaxDescriptorAllocateCount;

    // Shader stages. Parse out the flags.
    FMZeroMemory(ShaderData->Config.Stages, sizeof(VulkanShaderStageConfig) * VulkanShaderMaxStages);
    ShaderData->Config.StageCount = 0;
   // Iterate provided stages.
    for (UInt32 i = 0; i < StageCount; i++) {
        // Make sure there is room enough to add the stage.
        if (ShaderData->Config.StageCount + 1 > VulkanShaderMaxStages) {
            FLERROR("Shaders may have a maximum of %d stages", VulkanShaderMaxStages);
            return false;
        }

        // Make sure the stage is a supported one.
        VkShaderStageFlagBits StageFlag;
        switch (Stages[i]) {
            case SHADER_STAGE_VERTEX:
                StageFlag = VK_SHADER_STAGE_VERTEX_BIT;
                break;
            case SHADER_STAGE_FRAGMENT:
                StageFlag = VK_SHADER_STAGE_FRAGMENT_BIT;
                break;
            default:
                // Go to the next type.
                FLERROR("VulkanShaderCreate: Unsupported shader stage flagged: %d. Stage ignored.", Stages[i]);
                continue;
        }

        // Set the stage and bump the counter.
        ShaderData->Config.Stages[ShaderData->Config.StageCount].Stage = StageFlag;
        StringNcopy(ShaderData->Config.Stages[ShaderData->Config.StageCount].FileName, StageFilenames[i], 255);
        ShaderData->Config.StageCount++;
    }

    // Zero out arrays and counts.
    FMZeroMemory(ShaderData->Config.DescriptorSets, sizeof(VulkanDescriptorSetConfig) * 2);
    ShaderData->Config.DescriptorSets[0].SamplerBindingIndex = InvalidIDUInt8;
    ShaderData->Config.DescriptorSets[1].SamplerBindingIndex = InvalidIDUInt8;

    // Attributes array.
    FMZeroMemory(ShaderData->Config.Attributes, sizeof(VkVertexInputAttributeDescription) * VulkanShaderMaxAttributes);

    // Get the uniform counts.
    ShaderData->GlobalUniformCount = 0;
    ShaderData->GlobalUniformSamplerCount = 0;
    ShaderData->InstanceUniformCount = 0;
    ShaderData->InstanceUniformSamplerCount = 0;
    ShaderData->LocalUniformCount = 0;
    UInt32 TotalCount = VectorSize(Config->Uniforms);
    for (UInt32 i = 0; i < TotalCount; ++i) {
        switch (Config->Uniforms[i].Scope) {
            case SHADER_SCOPE_GLOBAL:
                if (Config->Uniforms[i].Type == SHADER_UNIFORM_TYPE_SAMPLER) {
                    ShaderData->GlobalUniformSamplerCount++;
                } else {
                    ShaderData->GlobalUniformCount++;
                }
                break;
            case SHADER_SCOPE_INSTANCE:
                if (Config->Uniforms[i].Type == SHADER_UNIFORM_TYPE_SAMPLER) {
                    ShaderData->InstanceUniformSamplerCount++;
                } else {
                    ShaderData->InstanceUniformCount++;
                }
                break;
            case SHADER_SCOPE_LOCAL:
                ShaderData->LocalUniformCount++;
                break;
        }
    }

    // For now, shaders will only ever have these 2 types of descriptor pools.
    ShaderData->Config.PoolSizes[0] = (VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1024};          // HACK: max number of ubo descriptor sets.
    ShaderData->Config.PoolSizes[1] = (VkDescriptorPoolSize){VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4096};  // HACK: max number of image sampler descriptor sets.

    // Global UBO binding is first, if present.
    if (ShaderData->GlobalUniformCount > 0 || ShaderData->GlobalUniformSamplerCount > 0) {
        VulkanDescriptorSetConfig* SetConfig =  &ShaderData->Config.DescriptorSets[ShaderData->Config.DescriptorSetCount];
        
        // Global UBO binding is first, if present.
        if (ShaderData->GlobalUniformCount > 0) {
            UInt8 BindingIndex = SetConfig->BindingCount;
            SetConfig->Bindings[BindingIndex].binding = BindingIndex;
            SetConfig->Bindings[BindingIndex].descriptorCount = 1;
            SetConfig->Bindings[BindingIndex].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            SetConfig->Bindings[BindingIndex].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            SetConfig->BindingCount++;
        }

        // Add a binding for Samplers if used.
        if (ShaderData->GlobalUniformSamplerCount > 0) {
            UInt8 BindingIndex = SetConfig->BindingCount;
            SetConfig->Bindings[BindingIndex].binding = BindingIndex;
            SetConfig->Bindings[BindingIndex].descriptorCount = ShaderData->GlobalUniformSamplerCount;  // One descriptor per sampler.
            SetConfig->Bindings[BindingIndex].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            SetConfig->Bindings[BindingIndex].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            SetConfig->SamplerBindingIndex = BindingIndex;
            SetConfig->BindingCount++;
        }

        // Increment the set counter.
        ShaderData->Config.DescriptorSetCount++;
    }

    // If using instance uniforms, add a UBO descriptor set.
    if (ShaderData->InstanceUniformCount > 0 || ShaderData->InstanceUniformSamplerCount > 0) {
        // In that set, add a binding for UBO if used.
        VulkanDescriptorSetConfig* SetConfig = &ShaderData->Config.DescriptorSets[ShaderData->Config.DescriptorSetCount];

        if (ShaderData->InstanceUniformCount > 0) {
            UInt8 BindingIndex = SetConfig->BindingCount;
            SetConfig->Bindings[BindingIndex].binding = BindingIndex;
            SetConfig->Bindings[BindingIndex].descriptorCount = 1;
            SetConfig->Bindings[BindingIndex].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            SetConfig->Bindings[BindingIndex].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            SetConfig->BindingCount++;
        }

        // Add a binding for Samplers if used.
        if (ShaderData->InstanceUniformSamplerCount > 0) {
            UInt8 BindingIndex = SetConfig->BindingCount;
            SetConfig->Bindings[BindingIndex].binding = BindingIndex;
            SetConfig->Bindings[BindingIndex].descriptorCount = ShaderData->InstanceUniformSamplerCount;  // One descriptor per sampler.
            SetConfig->Bindings[BindingIndex].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            SetConfig->Bindings[BindingIndex].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
            SetConfig->SamplerBindingIndex = BindingIndex;
            SetConfig->BindingCount++;
        }

        // Increment the set counter.
        ShaderData->Config.DescriptorSetCount++;
    }

        // Invalidate all instance states.
        // TODO: dynamic
        for (UInt32 i = 0; i < 1024; ++i) {
            ShaderData->InstanceStates[i].ID = InvalidID;
        }

    // Keep a copy of the cull mode.
    ShaderData->Config.CullMode = Config->CullMode;

    return true;

}

void VulkanRendererShaderDestroy(Shader* Shader)
{
     if (Shader && Shader->InternalData) {
        VulkanShader* ShaderData = Shader->InternalData;
        if (!Shader) {
            FLERROR("VulkanRendererShaderDestroy requires a valid pointer to a shader.");
            return;
        }

        VkDevice LogicalDevice = Context.Device.LogicalDevice;
        VkAllocationCallbacks* VkAllocator = Context.Allocator;

        // Descriptor set layouts.
        for (UInt32 i = 0; i < ShaderData->Config.DescriptorSetCount; ++i) {
            if (ShaderData->DescriptorSetLayouts[i]) {
                vkDestroyDescriptorSetLayout(LogicalDevice, ShaderData->DescriptorSetLayouts[i], VkAllocator);
                ShaderData->DescriptorSetLayouts[i] = 0;
            }
        }

        // Descriptor pool
        if (ShaderData->DescriptorPool) {
            vkDestroyDescriptorPool(LogicalDevice, ShaderData->DescriptorPool, VkAllocator);
        }

        // Uniform buffer.
        VulkanBufferUnmapMemory(&ShaderData->UniformBuffer, 0, VK_WHOLE_SIZE);
        ShaderData->MappedUniformBufferBlock = 0;
        CrystalRenderbufferDestroy(&ShaderData->UniformBuffer);

        // Pipeline
        VulkanPipelineDestroy(&Context, &ShaderData->Pipeline);

        // Shader modules
        for (UInt32 i = 0; i < ShaderData->Config.StageCount; ++i) {
            vkDestroyShaderModule(Context.Device.LogicalDevice, ShaderData->Stages[i].Handle, Context.Allocator);
        }

        // Destroy the configuration.
        FMZeroMemory(&ShaderData->Config, sizeof(VulkanShaderConfig));

        // Free the ShaderData data memory.
        FMFree(Shader->InternalData, sizeof(VulkanShader), MEMORY_TAG_RENDERER);
        Shader->InternalData = 0;
    }
}

Bool8 VulkanRendererShaderInitialize(Shader* Shader) {
    VkDevice LogicalDevice = Context.Device.LogicalDevice;
    VkAllocationCallbacks* VkAllocator = Context.Allocator;
    VulkanShader* ShaderData = (VulkanShader*)Shader->InternalData;

    // Create a module for each stage.
    FMZeroMemory(ShaderData->Stages, sizeof(VulkanShaderStage) * VulkanShaderMaxStages);
    for (UInt32 i = 0; i < ShaderData->Config.StageCount; ++i) {
        if (!CreateModule(ShaderData, ShaderData->Config.Stages[i], &ShaderData->Stages[i])) {
            FLERROR("Unable to create %s shader module for '%s'. Shader will be destroyed.", ShaderData->Config.Stages[i].FileName, Shader->Name);
            return false;
        }
    }

    // Static lookup table for our types->Vulkan ones.
    static VkFormat* Types = 0;
    static VkFormat T[11];
    if (!Types) {
        T[SHADER_ATTRIBUTE_TYPE_FLOAT32] = VK_FORMAT_R32_SFLOAT;
        T[SHADER_ATTRIBUTE_TYPE_FLOAT32_2] = VK_FORMAT_R32G32_SFLOAT;
        T[SHADER_ATTRIBUTE_TYPE_FLOAT32_3] = VK_FORMAT_R32G32B32_SFLOAT;
        T[SHADER_ATTRIBUTE_TYPE_FLOAT32_4] = VK_FORMAT_R32G32B32A32_SFLOAT;
        T[SHADER_ATTRIBUTE_TYPE_INT8] = VK_FORMAT_R8_SINT;
        T[SHADER_ATTRIBUTE_TYPE_UINT8] = VK_FORMAT_R8_UINT;
        T[SHADER_ATTRIBUTE_TYPE_INT16] = VK_FORMAT_R16_SINT;
        T[SHADER_ATTRIBUTE_TYPE_UINT16] = VK_FORMAT_R16_UINT;
        T[SHADER_ATTRIBUTE_TYPE_INT32] = VK_FORMAT_R32_SINT;
        T[SHADER_ATTRIBUTE_TYPE_UINT32] = VK_FORMAT_R32_UINT;
        Types = T;
    }

    // Process attributes
    UInt32 AttributeCount = VectorSize(Shader->Attributes);
    UInt32 Offset = 0;
    for (UInt32 i = 0; i < AttributeCount; ++i) {
        // Setup the new attribute.
        VkVertexInputAttributeDescription Attribute;
        Attribute.location = i;
        Attribute.binding = 0;
        Attribute.offset = Offset;
        Attribute.format = Types[Shader->Attributes[i].Type];

        // Push into the config'ShaderData attribute collection and add to the stride.
        ShaderData->Config.Attributes[i] = Attribute;

        Offset += Shader->Attributes[i].Size;
    }

    // Descriptor pool.
    VkDescriptorPoolCreateInfo PoolInfo = {0};
    PoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    PoolInfo.poolSizeCount = 2;
    PoolInfo.pPoolSizes = ShaderData->Config.PoolSizes;
    PoolInfo.maxSets = ShaderData->Config.MaxDescriptorSetCount;
    PoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;

    // Create descriptor pool.
    VkResult Result = vkCreateDescriptorPool(LogicalDevice, &PoolInfo, VkAllocator, &ShaderData->DescriptorPool);
    if (!VulkanResultIsSuccess(Result)) {
        FLERROR("VulkanShaderInitialize failed creating descriptor pool: '%s'", VulkanResultString(Result, true));
        return false;
    }

    // Create descriptor set layouts.
    FMZeroMemory(ShaderData->DescriptorSetLayouts, sizeof(VkDescriptorSetLayout) * ShaderData->Config.DescriptorSetCount);
    for (UInt32 i = 0; i < ShaderData->Config.DescriptorSetCount; ++i) {
        VkDescriptorSetLayoutCreateInfo LayoutInfo = {0};
        LayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        LayoutInfo.bindingCount = ShaderData->Config.DescriptorSets[i].BindingCount;
        LayoutInfo.pBindings = ShaderData->Config.DescriptorSets[i].Bindings;
        Result = vkCreateDescriptorSetLayout(LogicalDevice, &LayoutInfo, VkAllocator, &ShaderData->DescriptorSetLayouts[i]);
        if (!VulkanResultIsSuccess(Result)) {
            FLERROR("VulkanShaderInitialize failed creating descriptor pool: '%s'", VulkanResultString(Result, true));
            return false;
        }
    }

    // TODO: This feels wrong to have these here, at least in this fashion. Should probably
    // Be configured to pull from someplace instead.
    // Viewport.
    VkViewport Viewport;
    Viewport.x = 0.0f;
    Viewport.y = (Float32)Context.FramebufferHeight;
    Viewport.width = (Float32)Context.FramebufferWidth;
    Viewport.height = -(Float32)Context.FramebufferHeight;
    Viewport.minDepth = 0.0f;
    Viewport.maxDepth = 1.0f;

    // Scissor
    VkRect2D Scissor;
    Scissor.offset.x = Scissor.offset.y = 0;
    Scissor.extent.width = Context.FramebufferWidth;
    Scissor.extent.height = Context.FramebufferHeight;

    VkPipelineShaderStageCreateInfo StageCreateInfos[VulkanShaderMaxStages];
    FMZeroMemory(StageCreateInfos, sizeof(VkPipelineShaderStageCreateInfo) * VulkanShaderMaxStages);
    for (UInt32 i = 0; i < ShaderData->Config.StageCount; ++i) {
        StageCreateInfos[i] = ShaderData->Stages[i].ShaderStageCreateInfo;
    }

    VulkanPipelineConfig PipelineConfig = {0};
    PipelineConfig.Renderpass = ShaderData->Renderpass;
    PipelineConfig.Stride =Shader->AttributeStride;
    PipelineConfig.AttributeCount = VectorSize(Shader->Attributes);
    PipelineConfig.Attributes = ShaderData->Config.Attributes;  // Shader->Attributes,
    PipelineConfig.DescriptorSetLayoutCount = ShaderData->Config.DescriptorSetCount;
    PipelineConfig.DescriptorSetLayouts = ShaderData->DescriptorSetLayouts;
    PipelineConfig.StageCount = ShaderData->Config.StageCount;
    PipelineConfig.Stages = StageCreateInfos;
    PipelineConfig.Viewport = Viewport;
    PipelineConfig.Scissor = Scissor;
    PipelineConfig.CullMode = ShaderData->Config.CullMode;
    PipelineConfig.IsWireframe = false;
    PipelineConfig.ShaderFlags = Shader->Flags;
    PipelineConfig.PushConstantRangeCount = Shader->PushConstantRangeCount;
    PipelineConfig.PushConstantRanges = Shader->PushConstantRanges;

    Bool8 PipelineResult = VulkanGraphicsPipelineCreate(&Context, &PipelineConfig, &ShaderData->Pipeline);

    if (!PipelineResult) {
        FLERROR("Failed to load graphics pipeline for object shader.");
        return false;
    }

    // Grab the UBO alignment requirement from the device.
    Shader->RequiredUBOAlignment = Context.Device.Properties.limits.minUniformBufferOffsetAlignment;

    // Make sure the UBO is aligned according to device requirements.
    Shader->GlobalUBOStride = GetAligned(Shader->GlobalUBOSize, Shader->RequiredUBOAlignment);
    Shader->UBOStride = GetAligned(Shader->UBOSize, Shader->RequiredUBOAlignment);

    // Uniform  buffer.
    // TODO: max count should be configurable, or perhaps long term support of buffer resizing.
    UInt64 TotalBufferSize = Shader->GlobalUBOStride + (Shader->UBOStride * VulkanMaxMaterialCount);  // global + (locals)
    if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_UNIFORM, TotalBufferSize, true, &ShaderData->UniformBuffer)) {
        FLERROR("Vulkan buffer creation failed for object shader.");
        return false;
    }

    CrystalRenderbufferBind(&ShaderData->UniformBuffer, 0);

    // Allocate space for the global UBO, whcih should occupy the _stride_ space, _not_ the actual size used.
    if (!CrystalRenderbufferAllocate(&ShaderData->UniformBuffer, Shader->GlobalUBOStride, &Shader->GlobalUBOOffset)) {
        FLERROR("Failed to allocate space for the uniform buffer!");
        return false;
    }

    // Map the entire buffer's memory.
    ShaderData->MappedUniformBufferBlock = VulkanBufferMapMemory(&ShaderData->UniformBuffer, 0, VK_WHOLE_SIZE);

    // Allocate global descriptor sets, one per frame. Global is always the first set.
    VkDescriptorSetLayout GlobalLayouts[3] = {
        ShaderData->DescriptorSetLayouts[DescriptorSetIndexGlobal],
        ShaderData->DescriptorSetLayouts[DescriptorSetIndexGlobal],
        ShaderData->DescriptorSetLayouts[DescriptorSetIndexGlobal]};

    VkDescriptorSetAllocateInfo AllocateInfo = {0};
    AllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    AllocateInfo.descriptorPool = ShaderData->DescriptorPool;
    AllocateInfo.descriptorSetCount = 3;
    AllocateInfo.pSetLayouts = GlobalLayouts;
    VK_CHECK(vkAllocateDescriptorSets(Context.Device.LogicalDevice, &AllocateInfo, ShaderData->GlobalDescriptorSets));

    return true;
}

Bool8 VulkanRendererShaderUse(Shader* Shader) {
    VulkanShader* ShaderData = Shader->InternalData;
    VulkanPipelineBind(&Context.GraphicsCommandBuffers[Context.ImageIndex], VK_PIPELINE_BIND_POINT_GRAPHICS, &ShaderData->Pipeline);
    return true;
}

Bool8 VulkanRendererShaderBindGlobals(Shader* Shader) {
    if (!Shader) {
        return false;
    }

    // Global UBO is always at the beginning, but use this anyway.
    Shader->BoundUBOOffset = Shader->GlobalUBOOffset;
    return true;
}

Bool8 VulkanRendererShaderBindInstance(Shader* Shader, UInt32 InstanceID) {
    if (!Shader) {
        FLERROR("VulkanRendererShaderBindInstance requires a valid pointer to a shader.");
        return false;
    }
    VulkanShader* ShaderData = Shader->InternalData;

    Shader->BoundInstanceID = InstanceID;
    VulkanShaderInstanceState* ObjectState = &ShaderData->InstanceStates[InstanceID];
    Shader->BoundUBOOffset = ObjectState->Offset;
    return true;
}

Bool8 VulkanRendererShaderApplyGlobals(Shader* Shader) {
    UInt32 ImageIndex = Context.ImageIndex;
    VulkanShader* ShaderData = Shader->InternalData;
    VkCommandBuffer CommandBuffer = Context.GraphicsCommandBuffers[ImageIndex].Handle;
    VkDescriptorSet GlobalDescriptor = ShaderData->GlobalDescriptorSets[ImageIndex];

    // Apply UBO first
    VkDescriptorBufferInfo BufferInfo = {0};
    BufferInfo.buffer = ((VulkanBuffer*)ShaderData->UniformBuffer.InternalData)->Handle;
    BufferInfo.offset = Shader->GlobalUBOOffset;
    BufferInfo.range = Shader->GlobalUBOStride;

    // Update descriptor sets.
    VkWriteDescriptorSet UBOWrite = {0};
    UBOWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    UBOWrite.dstSet = ShaderData->GlobalDescriptorSets[ImageIndex];
    UBOWrite.dstBinding = 0;
    UBOWrite.dstArrayElement = 0;
    UBOWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    UBOWrite.descriptorCount = 1;
    UBOWrite.pBufferInfo = &BufferInfo;

    VkWriteDescriptorSet DescriptorWrites[2] = {0};
    DescriptorWrites[0] = UBOWrite;

    UInt32 GlobalSetBindingCount = ShaderData->Config.DescriptorSets[DescriptorSetIndexGlobal].BindingCount;
    if (GlobalSetBindingCount > 1) {
        // TODO: There are samplers to be written. Support this.
        GlobalSetBindingCount = 1;
        FLERROR("Global image samplers are not yet supported.");

        // VkWriteDescriptorSet SamplerWrite = {0};
        // SamplerWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        // DescriptorWrites[1] = ...
    }

    vkUpdateDescriptorSets(Context.Device.LogicalDevice, GlobalSetBindingCount, DescriptorWrites, 0, 0);

    // Bind the global descriptor set to be updated.
    vkCmdBindDescriptorSets(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, ShaderData->Pipeline.PipelineLayout, 0, 1, &GlobalDescriptor, 0, 0);
    return true;
}

Bool8 VulkanRendererShaderApplyInstance(Shader* Shader, Bool8 NeedsUpdate) {
    VulkanShader* ShaderData = Shader->InternalData;
    if (ShaderData->InstanceUniformCount < 1 && ShaderData->InstanceUniformSamplerCount < 1) {
        FLERROR("This shader does not use instances.");
        return false;
    }
    UInt32 ImageIndex = Context.ImageIndex;
    VkCommandBuffer CommandBuffer = Context.GraphicsCommandBuffers[ImageIndex].Handle;

    // Obtain instance data.
    VulkanShaderInstanceState* ObjectState = &ShaderData->InstanceStates[Shader->BoundInstanceID];
    VkDescriptorSet ObjectDescriptorState = ObjectState->DescriptorSetState.DescriptorSets[ImageIndex];

    if (NeedsUpdate) {
        VkWriteDescriptorSet DescriptorWrites[2];  // Always a max of 2 descriptor sets.
        FMZeroMemory(DescriptorWrites, sizeof(VkWriteDescriptorSet) * 2);
        UInt32 DescriptorCount = 0;
        UInt32 DescriptorIndex = 0;

        VkDescriptorBufferInfo BufferInfo;

        // Descriptor 0 - Uniform buffer
        if (ShaderData->InstanceUniformCount > 0) {
            // Only do this if the descriptor has not yet been updated.
            UInt8* InstanceUBOGeneration = &(ObjectState->DescriptorSetState.DescriptorStates[DescriptorIndex].Generations[ImageIndex]);
            // TODO: determine if update is required.
            if (*InstanceUBOGeneration == InvalidIDUInt8 /*|| *global_ubo_generation != material->generation*/) {

                BufferInfo.buffer = ((VulkanBuffer*)ShaderData->UniformBuffer.InternalData)->Handle;
                BufferInfo.offset = ObjectState->Offset;
                BufferInfo.range = Shader->UBOStride;

                VkWriteDescriptorSet UBODescriptor = {0};
                UBODescriptor.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                UBODescriptor.dstSet = ObjectDescriptorState;
                UBODescriptor.dstBinding = DescriptorIndex;
                UBODescriptor.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                UBODescriptor.descriptorCount = 1;
                UBODescriptor.pBufferInfo = &BufferInfo;

                DescriptorWrites[DescriptorCount] = UBODescriptor;
                DescriptorCount++;

                // Update the frame generation. In this case it is only needed once since this is a buffer.
                *InstanceUBOGeneration = 1;  // material->generation; TODO: some generation from... somewhere
            }
            DescriptorIndex++;
        }

        // Iterate samplers.
        if (ShaderData->InstanceUniformSamplerCount > 0) {
            UInt8 SamplerBindingIndex = ShaderData->Config.DescriptorSets[DescriptorSetIndexInstance].SamplerBindingIndex;
            UInt32 TotalSamplerCount = ShaderData->Config.DescriptorSets[DescriptorSetIndexInstance].Bindings[SamplerBindingIndex].descriptorCount;
            UInt32 UpdateSamplerCount = 0;
            VkDescriptorImageInfo ImageInfos[VulkanShaderMaxGlobalTextures];
            for (UInt32 i = 0; i < TotalSamplerCount; ++i) {
                // TODO: only update in the list if actually needing an update.
                TextureMap* Map = ShaderData->InstanceStates[Shader->BoundInstanceID].InstanceTextureMaps[i];
                Texture* Textures = Map->Texture;

                // Ensure the texture is valid.
                if (Textures->Generation == InvalidID) {
                    switch (Map->Use) {
                        case TEXTURE_USE_MAP_DIFFUSE:
                            Textures = TextureSystemGetDefaultDiffuse();
                            break;
                        case TEXTURE_USE_MAP_SPECULAR:
                            Textures = TextureSystemGetDefaultSpecular();
                            break;
                        case TEXTURE_USE_MAP_NORMAL:
                            Textures = TextureSystemGetDefaultNormal();
                            break;
                        default:
                            FLWARN("Undefined texture use %d", Map->Use);
                            Textures = TextureSystemGetDefault();
                            break;
                    }
                }

                VulkanImage* Image = (VulkanImage*)Textures->InternalData;
                ImageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                ImageInfos[i].imageView = Image->View;
                ImageInfos[i].sampler = (VkSampler)Map->InternalData;

                // TODO: change up descriptor state to handle this properly.
                // Sync frame generation if not using a default texture.
                // if (Textures->generation != InvalidID) {
                //     *descriptor_generation = Textures->generation;
                //     *descriptor_id = Textures->id;
                // }

                UpdateSamplerCount++;
            }

            VkWriteDescriptorSet SamplerDescriptor = {0};
            SamplerDescriptor.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            SamplerDescriptor.dstSet = ObjectDescriptorState;
            SamplerDescriptor.dstBinding = DescriptorIndex;
            SamplerDescriptor.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            SamplerDescriptor.descriptorCount = UpdateSamplerCount;
            SamplerDescriptor.pImageInfo = ImageInfos;

            DescriptorWrites[DescriptorCount] = SamplerDescriptor;
            DescriptorCount++;
        }

        if (DescriptorCount > 0) {
            vkUpdateDescriptorSets(Context.Device.LogicalDevice, DescriptorCount, DescriptorWrites, 0, 0);
        }
    }

    // Bind the descriptor set to be updated, or in case the shader changed.
    vkCmdBindDescriptorSets(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, ShaderData->Pipeline.PipelineLayout, 1, 1, &ObjectDescriptorState, 0, 0);
    return true;
}

VkSamplerAddressMode ConvertRepeatType(const char* Axis, TextureRepeat Repeat) {
    switch (Repeat) {
        case TEXTURE_REPEAT_REPEAT:
            return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case TEXTURE_REPEAT_MIRRORED_REPEAT:
            return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case TEXTURE_REPEAT_CLAMP_TO_EDGE:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case TEXTURE_REPEAT_CLAMP_TO_BORDER:
            return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        default:
            FLWARN("ConvertRepeatType(Axis='%s') Type '%x' not supported, defaulting to repeat.", Axis, Repeat);
            return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

VkFilter ConvertFilterType(const char* Operator, TextureFilter Filter) {
    switch (Filter) {
        case TEXTURE_FILTER_MODE_NEAREST:
            return VK_FILTER_NEAREST;
        case TEXTURE_FILTER_MODE_LINEAR:
            return VK_FILTER_LINEAR;
        default:
            FLWARN("convert_filter_type(op='%s'): Unsupported filter type '%x', defaulting to linear.", Operator, Filter);
            return VK_FILTER_LINEAR;
    }
}

Bool8 VulkanRendererTextureMapAcquireResources(TextureMap* Map) {
    // Create a sampler for the texture
    VkSamplerCreateInfo SamplerInfo = {0};
    SamplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;

    SamplerInfo.minFilter = ConvertFilterType("Min", Map->FilterMinify);
    SamplerInfo.magFilter = ConvertFilterType("Mag", Map->FilterMagnify);

    SamplerInfo.addressModeU = ConvertRepeatType("U", Map->RepeatU);
    SamplerInfo.addressModeV = ConvertRepeatType("V", Map->RepeatV);
    SamplerInfo.addressModeW = ConvertRepeatType("W", Map->RepeatW);

    // TODO: Configurable
    SamplerInfo.anisotropyEnable = VK_TRUE;
    SamplerInfo.maxAnisotropy = 16;
    SamplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    SamplerInfo.unnormalizedCoordinates = VK_FALSE;
    SamplerInfo.compareEnable = VK_FALSE;
    SamplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    SamplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    SamplerInfo.mipLodBias = 0.0f;
    SamplerInfo.minLod = 0.0f;
    SamplerInfo.maxLod = 0.0f;

    VkResult Result = vkCreateSampler(Context.Device.LogicalDevice, &SamplerInfo, Context.Allocator, (VkSampler*)&Map->InternalData);
    if (!VulkanResultIsSuccess(Result)) {
        FLERROR("Error creating texture sampler: %s", VulkanResultString(Result, true));
        return false;
    }

    return true;
}

void VulkanRendererTextureMapReleaseResources(TextureMap* Map) {
    if (Map && (VkSampler)Map->InternalData != VK_NULL_HANDLE) {
        // Make sure there's no way this is in use.
        vkDeviceWaitIdle(Context.Device.LogicalDevice);
        vkDestroySampler(Context.Device.LogicalDevice, (VkSampler)Map->InternalData, Context.Allocator);
        Map->InternalData = 0;
    }
}

Bool8 VulkanRendererShaderAcquireInstanceResources(Shader* Shader, TextureMap** Maps, UInt32* InstanceID) {
    VulkanShader* ShaderData = Shader->InternalData;
    // TODO: dynamic
    *InstanceID = InvalidID;
    for (UInt32 i = 0; i < 1024; ++i) {
        if (ShaderData->InstanceStates[i].ID == InvalidID) {
            ShaderData->InstanceStates[i].ID = i;
            *InstanceID = i;
            break;
        }
    }
    if (*InstanceID == InvalidID) {
        FLERROR("VulkanRendererShaderAcquireInstanceResources failed to acquire new id");
        return false;
    }

    VulkanShaderInstanceState* InstanceStates = &ShaderData->InstanceStates[*InstanceID];
    UInt8 SamplerBindingIndex = ShaderData->Config.DescriptorSets[DescriptorSetIndexInstance].SamplerBindingIndex;
    UInt32 InstanceTextureCount = ShaderData->Config.DescriptorSets[DescriptorSetIndexInstance].Bindings[SamplerBindingIndex].descriptorCount;
    // Only setup if the shader actually requires it.
    if (Shader->InstanceTextureCount > 0) {
        // Wipe out the memory for the entire array, even if it isn't all used.
        InstanceStates->InstanceTextureMaps = FMAllocate(sizeof(TextureMap*) * Shader->InstanceTextureCount, MEMORY_TAG_ARRAY);
        Texture* DefaultTexture = TextureSystemGetDefault();
        FMCopyMemory(InstanceStates->InstanceTextureMaps, Maps, sizeof(TextureMap*) * Shader->InstanceTextureCount);
        // Set unassigned texture pointers to default until assigned.
        for (UInt32 i = 0; i < InstanceTextureCount; ++i) {
            if (!Maps[i]->Texture) {
                InstanceStates->InstanceTextureMaps[i]->Texture = DefaultTexture;
            }
        }
    }

    // Allocate some space in the UBO - by the stride, not the size.
    UInt64 Size = Shader->UBOStride;
    if (Size > 0) {
        if (!CrystalRenderbufferAllocate(&ShaderData->UniformBuffer, Size, &InstanceStates->Offset)) {
            FLERROR("VulkanRendererShaderAcquireResources failed to acquire ubo space");
            return false;
        }
    }

    VulkanShaderDescriptorSetState* SetState = &InstanceStates->DescriptorSetState;

    // Each descriptor binding in the set
    UInt32 BindingCount = ShaderData->Config.DescriptorSets[DescriptorSetIndexInstance].BindingCount;
    FMZeroMemory(SetState->DescriptorStates, sizeof(VulkanDescriptorState) * VulkanShaderMaxBindings);
    for (UInt32 i = 0; i < BindingCount; ++i) {
        for (UInt32 j = 0; j < 3; ++j) {
            SetState->DescriptorStates[i].Generations[j] = InvalidIDUInt8;
            SetState->DescriptorStates[i].IDs[j] = InvalidID;
        }
    }

    // Allocate 3 descriptor sets (one per frame).
    VkDescriptorSetLayout Layouts[3] = {
        ShaderData->DescriptorSetLayouts[DescriptorSetIndexInstance],
        ShaderData->DescriptorSetLayouts[DescriptorSetIndexInstance],
        ShaderData->DescriptorSetLayouts[DescriptorSetIndexInstance]};

    VkDescriptorSetAllocateInfo AllocateInfo = {0};
    AllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    AllocateInfo.descriptorPool = ShaderData->DescriptorPool;
    AllocateInfo.descriptorSetCount = 3;
    AllocateInfo.pSetLayouts = Layouts;
    VkResult Result = vkAllocateDescriptorSets(
        Context.Device.LogicalDevice,
        &AllocateInfo,
        InstanceStates->DescriptorSetState.DescriptorSets);
    if (Result != VK_SUCCESS) {
        FLERROR("Error allocating instance descriptor sets in shader: '%s'.", VulkanResultString(Result, true));
        return false;
    }

    return true;
}

Bool8 VulkanRendererShaderReleaseInstanceResources(Shader* Shader, UInt32 InstanceID) {
    VulkanShader* ShaderData = Shader->InternalData;
    VulkanShaderInstanceState* InstanceState = &ShaderData->InstanceStates[InstanceID];

    // Wait for any pending operations using the descriptor set to finish.
    vkDeviceWaitIdle(Context.Device.LogicalDevice);

    // Free 3 descriptor sets (one per frame)
    VkResult Result = vkFreeDescriptorSets(
        Context.Device.LogicalDevice,
        ShaderData->DescriptorPool,
        3,
        InstanceState->DescriptorSetState.DescriptorSets);
    if (Result != VK_SUCCESS) {
        FLERROR("Error freeing object shader descriptor sets!");
    }

    // Destroy descriptor states.
    FMZeroMemory(InstanceState->DescriptorSetState.DescriptorStates, sizeof(VulkanDescriptorState) * VulkanShaderMaxBindings);

    if (InstanceState->InstanceTextureMaps) {
        FMFree(InstanceState->InstanceTextureMaps, sizeof(TextureMap*) * Shader->InstanceTextureCount, MEMORY_TAG_ARRAY);
        InstanceState->InstanceTextureMaps = 0;
    }

    CrystalRenderbufferFree(&ShaderData->UniformBuffer, Shader->UBOStride, InstanceState->Offset);
    InstanceState->Offset = InvalidID;
    InstanceState->ID = InvalidID;

    return true;
}

Bool8 VulkanRendererSetUniform(Shader* Shader, ShaderUniform* Uniform, const void* Value) {
    VulkanShader* ShaderData = Shader->InternalData;

    if (Uniform->Type == SHADER_UNIFORM_TYPE_SAMPLER) {
        if (Uniform->Scope == SHADER_SCOPE_GLOBAL) {
            Shader->GlobalTextureMaps[Uniform->Location] = (TextureMap*)Value;
        } else {
            ShaderData->InstanceStates[Shader->BoundInstanceID].InstanceTextureMaps[Uniform->Location] = (TextureMap*)Value;
        }
    } else {
        if (Uniform->Scope == SHADER_SCOPE_LOCAL) {
            // Is local, using push constants. Do this immediately.
            VkCommandBuffer CommandBuffer = Context.GraphicsCommandBuffers[Context.ImageIndex].Handle;
            vkCmdPushConstants(CommandBuffer, ShaderData->Pipeline.PipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, Uniform->Offset, Uniform->Size, Value);
            return true;
        } else {
            // Map the appropriate memory location and copy the data over.
            UInt64 Address = (UInt64)ShaderData->MappedUniformBufferBlock;
            Address += Shader->BoundUBOOffset + Uniform->Offset;
            FMCopyMemory((void*)Address, Value, Uniform->Size);
            if (Address) {
            }
        }
    }

    return true;
}

Bool8 CreateModule(VulkanShader* Shader, VulkanShaderStageConfig Config, VulkanShaderStage* ShaderStage)
{
    (void)Shader;
    Resource BinaryResource;
    if (!ResourceSystemLoad(Config.FileName, RESOURCE_TYPE_BINARY, nullptr, &BinaryResource))
    {
        FLERROR("Unable to read shader module: '%s'", Config.FileName);
        return false;
    }

    FMZeroMemory(&ShaderStage->CreateInfo, sizeof(VkShaderModuleCreateInfo));
    ShaderStage->CreateInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;

    ShaderStage->CreateInfo.codeSize = BinaryResource.DataSize;
    ShaderStage->CreateInfo.pCode    = (UInt32*)BinaryResource.Data;

    VK_CHECK(vkCreateShaderModule(
        Context.Device.LogicalDevice,
        &ShaderStage->CreateInfo,
        Context.Allocator,
        &ShaderStage->Handle));

    ResourceSystemUnload(&BinaryResource);

    // Shader stage info
    FMZeroMemory(&ShaderStage->ShaderStageCreateInfo, sizeof(VkPipelineShaderStageCreateInfo));
    ShaderStage->ShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    ShaderStage->ShaderStageCreateInfo.stage = Config.Stage;
    ShaderStage->ShaderStageCreateInfo.module = ShaderStage->Handle;
    ShaderStage->ShaderStageCreateInfo.pName = "main";

    return true;
}

Bool8 VulkanRenderpassCreate(const RenderpassConfig* Config, Renderpass* OutRenderpass) {
    OutRenderpass->InternalData = FMAllocate(sizeof(VulkanRenderpass), MEMORY_TAG_RENDERER);
    VulkanRenderpass* InternalData = (VulkanRenderpass*)OutRenderpass->InternalData;

    InternalData->Depth = Config->Depth;
    InternalData->Stencil = Config->Stencil;

    // Main subpass.
    VkSubpassDescription Subpass = {0};
    Subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;

    // Attachments.
    VkAttachmentDescription* AttachmentDescriptions = VectorCreate(VkAttachmentDescription);
    VkAttachmentDescription* ColorAttachmentDescs = VectorCreate(VkAttachmentDescription);
    VkAttachmentDescription* DepthAttachmentDescs = VectorCreate(VkAttachmentDescription);

    // Can always just look at the first target since they are all the same (one per frame).
    // RenderTarget* Target = &OutRenderpass->Targets[0];
    for (UInt32 i = 0; i < Config->Target.AttachmentCount; ++i) {
        RenderTargetAttachmentConfig* AttachmentConfig = &Config->Target.Attachments[i];

        VkAttachmentDescription AttachmentDesc = {0};
        if (AttachmentConfig->Type == RENDER_TARGET_ATTACHMENT_TYPE_COLOR) {
            // Color attachment.
            Bool8 DoClearColor = (OutRenderpass->ClearFlags & RENDERPASS_CLEAR_COLOR_BUFFER_FLAG) != 0;

            if (AttachmentConfig->Source == RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT) {
                AttachmentDesc.format = Context.Swapchain.ImageFormat.format;
            } else {
                // TODO: configurable format?
                AttachmentDesc.format = VK_FORMAT_R8G8B8A8_UNORM;
            }

            AttachmentDesc.samples = VK_SAMPLE_COUNT_1_BIT;
            // AttachmentDesc.loadOp = DoClearColor ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;

            // Determine which load operation to use.
            if (AttachmentConfig->LoadOperation == RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE) {
                // If we don't care, the only other thing that needs checking is if the attachment is being cleared.
                AttachmentDesc.loadOp = DoClearColor ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            } else {
                // If we are loading, check if we are also clearing. This combination doesn't make sense, and should be warned about.
                if (AttachmentConfig->LoadOperation == RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD) {
                    if (DoClearColor) {
                        FLWARN("Color attachment load operation set to load, but is also set to clear. This combination is invalid, and will err toward clearing. Verify attachment configuration.");
                        AttachmentDesc.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
                    } else {
                        AttachmentDesc.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
                    }
                } else {
                    FLFATAL("Invalid and unsupported combination of load operation (0x%x) and clear flags (0x%x) for color attachment.", AttachmentDesc.loadOp, OutRenderpass->ClearFlags);
                    return false;
                }
            }

            // Determine which store operation to use.
            if (AttachmentConfig->StoreOperation == RENDER_TARGET_ATTACHMENT_STORE_OPERATION_DONT_CARE) {
                AttachmentDesc.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            } else if (AttachmentConfig->StoreOperation == RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE) {
                AttachmentDesc.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            } else {
                FLFATAL("Invalid store operation (0x%x) set for color attachment. Check configuration.", AttachmentConfig->StoreOperation);
                return false;
            }

            // NOTE: these will never be used on a color attachment.
            AttachmentDesc.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            AttachmentDesc.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            // If loading, that means coming from another pass, meaning the format should be VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL. Otherwise it is undefined.
            AttachmentDesc.initialLayout = AttachmentConfig->LoadOperation == RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;

            // If this is the last pass writing to this attachment, present after should be set to true.
            AttachmentDesc.finalLayout = AttachmentConfig->PresentAfter ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;  // Transitioned to after the render pass.
            AttachmentDesc.flags = 0;

            // Push to color attachments array.
            VectorAppend(ColorAttachmentDescs, AttachmentDesc);
        } else if (AttachmentConfig->Type == RENDER_TARGET_ATTACHMENT_TYPE_DEPTH) {
            // Depth attachment.
            Bool8 DoClearDepth = (OutRenderpass->ClearFlags & RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG) != 0;

            if (AttachmentConfig->Source == RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT) {
                AttachmentDesc.format = Context.Device.DepthFormat;
            } else {
                // TODO: There may be a more optimal format to use when not the default depth target.
                AttachmentDesc.format = Context.Device.DepthFormat;
            }

            AttachmentDesc.samples = VK_SAMPLE_COUNT_1_BIT;
            // Determine which load operation to use.
            if (AttachmentConfig->LoadOperation == RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE) {
                // If we don't care, the only other thing that needs checking is if the attachment is being cleared.
                AttachmentDesc.loadOp = DoClearDepth ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            } else {
                // If we are loading, check if we are also clearing. This combination doesn't make sense, and should be warned about.
                if (AttachmentConfig->LoadOperation == RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD) {
                    if (DoClearDepth) {
                        FLWARN("Depth attachment load operation set to load, but is also set to clear. This combination is invalid, and will err toward clearing. Verify attachment configuration.");
                        AttachmentDesc.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
                    } else {
                        AttachmentDesc.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
                    }
                } else {
                    FLFATAL("Invalid and unsupported combination of load operation (0x%x) and clear flags (0x%x) for depth attachment.", AttachmentDesc.loadOp, OutRenderpass->ClearFlags);
                    return false;
                }
            }

            // Determine which store operation to use.
            if (AttachmentConfig->StoreOperation == RENDER_TARGET_ATTACHMENT_STORE_OPERATION_DONT_CARE) {
                AttachmentDesc.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            } else if (AttachmentConfig->StoreOperation == RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE) {
                AttachmentDesc.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            } else {
                FLFATAL("Invalid store operation (0x%x) set for depth attachment. Check configuration.", AttachmentConfig->StoreOperation);
                return false;
            }

            // TODO: Configurability for stencil attachments.
            AttachmentDesc.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            AttachmentDesc.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            // If coming from a previous pass, should already be VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL. Otherwise undefined.
            AttachmentDesc.initialLayout = AttachmentConfig->LoadOperation == RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
            // Final layout for depth stencil attachments is always this.
            AttachmentDesc.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            // Push to depth attachments array.
            VectorAppend(DepthAttachmentDescs, AttachmentDesc);
        }

        // Push to general array.
        VectorAppend(AttachmentDescriptions, AttachmentDesc);
    }

    // Setup the attachment references.
    UInt32 AttachmentsAdded = 0;

    // Color attachment reference.
    VkAttachmentReference* ColorAttachmentReferences = 0;
    UInt32 ColorAttachmentCount = VectorSize(ColorAttachmentDescs);
    if (ColorAttachmentCount > 0) {
        ColorAttachmentReferences = FMAllocate(sizeof(VkAttachmentReference) * ColorAttachmentCount, MEMORY_TAG_ARRAY);
        for (UInt32 i = 0; i < ColorAttachmentCount; ++i) {
            ColorAttachmentReferences[i].attachment = AttachmentsAdded;  // Attachment description array index.
            ColorAttachmentReferences[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            AttachmentsAdded++;
        }

        Subpass.colorAttachmentCount = ColorAttachmentCount;
        Subpass.pColorAttachments = ColorAttachmentReferences;
    } else {
        Subpass.colorAttachmentCount = 0;
        Subpass.pColorAttachments = 0;
    }

    // Depth attachment reference.
    VkAttachmentReference* DepthAttachmentReferences = 0;
    UInt32 DepthAttachmentCount = VectorSize(DepthAttachmentDescs);
    if (DepthAttachmentCount > 0) {
        FASSERT_MSG(DepthAttachmentCount == 1, "Multiple depth attachments not supported.");
        DepthAttachmentReferences = FMAllocate(sizeof(VkAttachmentReference) * DepthAttachmentCount, MEMORY_TAG_ARRAY);
        for (UInt32 i = 0; i < DepthAttachmentCount; ++i) {
            DepthAttachmentReferences[i].attachment = AttachmentsAdded;  // Attachment description array index.
            DepthAttachmentReferences[i].layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            AttachmentsAdded++;
        }

        // Depth stencil data.
        Subpass.pDepthStencilAttachment = DepthAttachmentReferences;
    } else {
        Subpass.pDepthStencilAttachment = 0;
    }

    // Input from a shader.
    Subpass.inputAttachmentCount = 0;
    Subpass.pInputAttachments = 0;

    // Attachments used for multisampling color attachments.
    Subpass.pResolveAttachments = 0;

    // Attachments not used in this subpass, but must be preserved for the next.
    Subpass.preserveAttachmentCount = 0;
    Subpass.pPreserveAttachments = 0;

    // Render pass dependencies. TODO: make this configurable.
    VkSubpassDependency Dependency = {0};
    Dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    Dependency.dstSubpass = 0;
    Dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    Dependency.srcAccessMask = 0;
    Dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    Dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    Dependency.dependencyFlags = 0;

    // Render pass create.
    VkRenderPassCreateInfo RenderpassCreateInfo = {0};
    RenderpassCreateInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    RenderpassCreateInfo.attachmentCount = VectorSize(AttachmentDescriptions);
    RenderpassCreateInfo.pAttachments = AttachmentDescriptions;
    RenderpassCreateInfo.subpassCount = 1;
    RenderpassCreateInfo.pSubpasses = &Subpass;
    RenderpassCreateInfo.dependencyCount = 1;
    RenderpassCreateInfo.pDependencies = &Dependency;
    RenderpassCreateInfo.pNext = 0;
    RenderpassCreateInfo.flags = 0;

    VK_CHECK(vkCreateRenderPass(
        Context.Device.LogicalDevice,
        &RenderpassCreateInfo,
        Context.Allocator,
        &InternalData->Handle));

    // Cleanup
    if (AttachmentDescriptions) {
        VectorDestroy(AttachmentDescriptions);
    }

    if (ColorAttachmentDescs) {
        VectorDestroy(ColorAttachmentDescs);
    }
    if (ColorAttachmentReferences) {
        FMFree(ColorAttachmentReferences, sizeof(VkAttachmentReference) * ColorAttachmentCount, MEMORY_TAG_ARRAY);
    }

    if (DepthAttachmentDescs) {
        VectorDestroy(DepthAttachmentDescs);
    }
    if (DepthAttachmentReferences) {
        FMFree(DepthAttachmentReferences, sizeof(VkAttachmentReference) * DepthAttachmentCount, MEMORY_TAG_ARRAY);
    }

    return true;
}

void VulkanRenderpassDestroy(Renderpass* Renderpass) {
    if (Renderpass && Renderpass->InternalData) {
        VulkanRenderpass* InternalData = Renderpass->InternalData;
        vkDestroyRenderPass(Context.Device.LogicalDevice, InternalData->Handle, Context.Allocator);
        InternalData->Handle = 0;
        FMFree(InternalData, sizeof(VulkanRenderpass), MEMORY_TAG_RENDERER);
        Renderpass->InternalData = 0;
    }
}

Bool8 VulkanRendererRenderTargetCreate(UInt8 AttachmentCount, RenderTargetAttachment* Attachments, Renderpass* Renderpass, UInt32 Width, UInt32 Height, RenderTarget* Target) {
    VkImageView AttachmentViews[32];
    for (UInt32 i = 0; i < AttachmentCount; ++i) {
        AttachmentViews[i] = ((VulkanImage*)Attachments[i].Texture->InternalData)->View;
    }

    FMCopyMemory(Target->Attachments, Attachments, sizeof(RenderTargetAttachment) * AttachmentCount);

    VkFramebufferCreateInfo FramebufferCreateInfo = {0};
    FramebufferCreateInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    FramebufferCreateInfo.renderPass = ((VulkanRenderpass*)Renderpass->InternalData)->Handle;
    FramebufferCreateInfo.attachmentCount = AttachmentCount;
    FramebufferCreateInfo.pAttachments = AttachmentViews;
    FramebufferCreateInfo.width = Width;
    FramebufferCreateInfo.height = Height;
    FramebufferCreateInfo.layers = 1;

    VK_CHECK(vkCreateFramebuffer(Context.Device.LogicalDevice, &FramebufferCreateInfo, Context.Allocator, (VkFramebuffer*)&Target->InternalFramebuffer));
    return true;
}

void VulkanRendererRenderTargetDestroy(RenderTarget* Target, Bool8 FreeInternalMemory) {
    if (Target && Target->InternalFramebuffer) {
        vkDestroyFramebuffer(Context.Device.LogicalDevice, (VkFramebuffer)Target->InternalFramebuffer, Context.Allocator);
        Target->InternalFramebuffer = 0;
        if (FreeInternalMemory) {
            FMFree(Target->Attachments, sizeof(RenderTargetAttachment) * Target->AttachmentCount, MEMORY_TAG_ARRAY);
            Target->Attachments = 0;
            Target->AttachmentCount = 0;
        }
    }
}

Texture* VulkanRendererWindowAttachmentGet(UInt8 Index) {
    if (Index >= Context.Swapchain.ImageCount) {
        FLFATAL("Attempting to get color attachment index out of range: %d. Attachment count: %d", Index, Context.Swapchain.ImageCount);
        return nullptr;
    }

    return &Context.Swapchain.RenderTextures[Index];
}
Texture* VulkanRendererDepthAttachmentGet(UInt8 Index) {
    if (Index >= Context.Swapchain.ImageCount) {
        FLFATAL("Attempting to get depth attachment index out of range: %d. Attachment count: %d", Index, Context.Swapchain.ImageCount);
        return 0;
    }

    return &Context.Swapchain.DepthTextures[Index];
}
UInt8 VulkanRendererWindowAttachmentIndexGet() {
    return (UInt8)Context.ImageIndex;
}

UInt8 VulkanRendererWindowAttachmentCountGet() {
    return (UInt8)Context.Swapchain.ImageCount;
}

Bool8 VulkanRendererIsMultithreaded() {
    return Context.MultithreadingEnabled;
}

Bool8 VulkanRendererFlagEnabled(CrystalConfigFlags Flag) {
    return (Context.Swapchain.Flags & Flag);
}

void VulkanRendererFlagSetEnabled(CrystalConfigFlags Flag, Bool8 Enabled) {
    Context.Swapchain.Flags = (Enabled ? (Context.Swapchain.Flags | Flag) : (Context.Swapchain.Flags & ~Flag));
    Context.RenderFlagChanged = true;
}

// NOTE: Begin vulkan buffer.

// Indicates if the provided buffer has device-local memory.
Bool8 VulkanBufferIsDeviceLocal(VulkanBuffer* Buffer) {
    return (Buffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
}

// Indicates if the provided buffer has host-visible memory.
Bool8 VulkanBufferIsHostVisible(VulkanBuffer* Buffer) {
    return (Buffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
}

// Indicates if the provided buffer has host-coherent memory.
Bool8 VulkanBufferIsHostCoherent(VulkanBuffer* Buffer) {
    return (Buffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
}

Bool8 VulkanBufferCreateInternal(Renderbuffer* Buffer) {
    if (!Buffer) {
        FLERROR("VulkanBufferCreateInternal requires a valid pointer to a buffer.");
        return false;
    }

    VulkanBuffer InternalBuffer;

    switch (Buffer->Type) {
        case RENDERBUFFER_TYPE_VERTEX:
            InternalBuffer.Usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            InternalBuffer.MemoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            break;
        case RENDERBUFFER_TYPE_INDEX:
            InternalBuffer.Usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            InternalBuffer.MemoryPropertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            break;
        case RENDERBUFFER_TYPE_UNIFORM: {
            UInt32 DeviceLocalBits = Context.Device.SupportsDeviceLocalHostVisible ? VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT : 0;
            InternalBuffer.Usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
            InternalBuffer.MemoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | DeviceLocalBits;
        } break;
        case RENDERBUFFER_TYPE_STAGING:
            InternalBuffer.Usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            InternalBuffer.MemoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            break;
        case RENDERBUFFER_TYPE_READ:
            InternalBuffer.Usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
            InternalBuffer.MemoryPropertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            break;
        case RENDERBUFFER_TYPE_STORAGE:
            FLERROR("Storage buffer not yet supported.");
            return false;
        default:
            FLERROR("Unsupported buffer type: %i", Buffer->Type);
            return false;
    }

    VkBufferCreateInfo BufferInfo = {0};
    BufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    BufferInfo.size = Buffer->TotalSize;
    BufferInfo.usage = InternalBuffer.Usage;
    BufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;  // NOTE: Only used in one queue.

    VK_CHECK(vkCreateBuffer(Context.Device.LogicalDevice, &BufferInfo, Context.Allocator, &InternalBuffer.Handle));

    // Gather memory requirements.
    vkGetBufferMemoryRequirements(Context.Device.LogicalDevice, InternalBuffer.Handle, &InternalBuffer.MemoryRequirements);
    InternalBuffer.MemoryIndex = Context.FindMemoryIndex(InternalBuffer.MemoryRequirements.memoryTypeBits, InternalBuffer.MemoryPropertyFlags);
    if (InternalBuffer.MemoryIndex == -1) {
        FLERROR("Unable to create vulkan buffer because the required memory type index was not found.");
        return false;
    }

    // Allocate memory info
    VkMemoryAllocateInfo AllocateInfo = {0};
    AllocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    AllocateInfo.allocationSize = InternalBuffer.MemoryRequirements.size;
    AllocateInfo.memoryTypeIndex = (UInt32)InternalBuffer.MemoryIndex;

    // Allocate the memory.
    VkResult Result = vkAllocateMemory(Context.Device.LogicalDevice, &AllocateInfo, Context.Allocator, &InternalBuffer.Memory);

    // Determine if memory is on a device heap.
    Bool8 IsDeviceMemory = (InternalBuffer.MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

    // Report memory as in-use.
    FMAllocateReport(InternalBuffer.MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);

    if (Result != VK_SUCCESS) {
        FLERROR("Unable to create vulkan buffer because the required memory allocation failed. Error: %i", Result);
        return false;
    }

    // Allocate the internal state block of memory at the end once we are sure everything was created successfully.
    Buffer->InternalData = FMAllocate(sizeof(VulkanBuffer), MEMORY_TAG_VULKAN);
    *((VulkanBuffer*)Buffer->InternalData) = InternalBuffer;

    return true;
}

void VulkanBufferDestroyInternal(Renderbuffer* Buffer) {
    if (Buffer) {
        VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
        if (InternalBuffer) {
            if (InternalBuffer->Memory) {
                vkFreeMemory(Context.Device.LogicalDevice, InternalBuffer->Memory, Context.Allocator);
                InternalBuffer->Memory = 0;
            }
            if (InternalBuffer->Handle) {
                vkDestroyBuffer(Context.Device.LogicalDevice, InternalBuffer->Handle, Context.Allocator);
                InternalBuffer->Handle = 0;
            }

            // Report the free memory.
            Bool8 IsDeviceMemory = (InternalBuffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            FMFreeReport(InternalBuffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);
            FMZeroMemory(&InternalBuffer->MemoryRequirements, sizeof(VkMemoryRequirements));

            InternalBuffer->Usage = 0;
            InternalBuffer->IsLocked = false;

            // Free up the internal buffer.
            FMFree(Buffer->InternalData, sizeof(VulkanBuffer), MEMORY_TAG_VULKAN);
            Buffer->InternalData = 0;
        }
    }
}

Bool8 VulkanBufferResize(Renderbuffer* Buffer, UInt64 NewSize) {
    if (!Buffer || !Buffer->InternalData) {
        return false;
    }

    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;

    // Create new buffer.
    VkBufferCreateInfo BufferInfo = {0};
    BufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    BufferInfo.size = NewSize;
    BufferInfo.usage = InternalBuffer->Usage;
    BufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;  // NOTE: Only used in one queue.

    VkBuffer NewBuffer;
    VK_CHECK(vkCreateBuffer(Context.Device.LogicalDevice, &BufferInfo, Context.Allocator, &NewBuffer));

    // Gather memory requirements.
    VkMemoryRequirements Requirements;
    vkGetBufferMemoryRequirements(Context.Device.LogicalDevice, NewBuffer, &Requirements);

    // Allocate memory info
    VkMemoryAllocateInfo AllocateInfo = {};
    AllocateInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    AllocateInfo.allocationSize = Requirements.size;
    AllocateInfo.memoryTypeIndex = (UInt32)InternalBuffer->MemoryIndex;

    // Allocate the memory.
    VkDeviceMemory NewMemory;
    VkResult Result = vkAllocateMemory(Context.Device.LogicalDevice, &AllocateInfo, Context.Allocator, &NewMemory);
    if (Result != VK_SUCCESS) {
        FLERROR("Unable to resize vulkan buffer because the required memory allocation failed. Error: %i", Result);
        return false;
    }

    // Bind the new buffer's memory
    VK_CHECK(vkBindBufferMemory(Context.Device.LogicalDevice, NewBuffer, NewMemory, 0));

    // Copy over the data.
    VulkanBufferCopyRangeInternal(InternalBuffer->Handle, 0, NewBuffer, 0, Buffer->TotalSize);

    // Make sure anything potentially using these is finished.
    // NOTE: We could use vkQueueWaitIdle here if we knew what queue this buffer would be used with...
    vkDeviceWaitIdle(Context.Device.LogicalDevice);

    // Destroy the old
    if (InternalBuffer->Memory) {
        vkFreeMemory(Context.Device.LogicalDevice, InternalBuffer->Memory, Context.Allocator);
        InternalBuffer->Memory = 0;
    }
    if (InternalBuffer->Handle) {
        vkDestroyBuffer(Context.Device.LogicalDevice, InternalBuffer->Handle, Context.Allocator);
        InternalBuffer->Handle = 0;
    }

    // Report free of the old, allocate of the new.
    Bool8 IsDeviceMemory = (InternalBuffer->MemoryPropertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

    FMFreeReport(InternalBuffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);
    InternalBuffer->MemoryRequirements = Requirements;
    FMAllocateReport(InternalBuffer->MemoryRequirements.size, IsDeviceMemory ? MEMORY_TAG_GPU_LOCAL : MEMORY_TAG_VULKAN);

    // Set new properties
    InternalBuffer->Memory = NewMemory;
    InternalBuffer->Handle = NewBuffer;

    return true;
}

Bool8 VulkanBufferBind(Renderbuffer* Buffer, UInt64 Offset) {
    if (!Buffer || !Buffer->InternalData) {
        FLERROR("VulkanBufferBind requires valid pointer to a buffer.");
        return false;
    }
    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
    VK_CHECK(vkBindBufferMemory(Context.Device.LogicalDevice, InternalBuffer->Handle, InternalBuffer->Memory, Offset));
    return true;
}

Bool8 VulkanBufferUnbind(Renderbuffer* Buffer) {
    if (!Buffer || !Buffer->InternalData) {
        FLERROR("VulkanBufferUnbind requires valid pointer to a buffer.");
        return false;
    }

    // NOTE: Does nothing, for now.
    return true;
}

void* VulkanBufferMapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size) {
    if (!Buffer || !Buffer->InternalData) {
        FLERROR("VulkanBufferMapMemory requires a valid pointer to a buffer.");
        return 0;
    }
    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
    void* Data;
    VK_CHECK(vkMapMemory(Context.Device.LogicalDevice, InternalBuffer->Memory, Offset, Size, 0, &Data));
    return Data;
}

void VulkanBufferUnmapMemory(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size) {
    (void)Offset;
    (void)Size;
    if (!Buffer || !Buffer->InternalData) {
        FLERROR("VulkanBufferUnmapMemory requires a valid pointer to a buffer.");
        return;
    }
    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
    vkUnmapMemory(Context.Device.LogicalDevice, InternalBuffer->Memory);
}

Bool8 VulkanBufferFlush(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size) {
    if (!Buffer || !Buffer->InternalData) {
        FLERROR("VulkanBufferFlush requires a valid pointer to a buffer.");
        return false;
    }
    // NOTE: If not host-coherent, flush the mapped memory range.
    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
    if (!VulkanBufferIsHostCoherent(InternalBuffer)) {
        VkMappedMemoryRange Range = {};
        Range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        Range.memory = InternalBuffer->Memory;
        Range.offset = Offset;
        Range.size = Size;
        VK_CHECK(vkFlushMappedMemoryRanges(Context.Device.LogicalDevice, 1, &Range));
    }

    return true;
}

Bool8 VulkanBufferRead(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, void** OutMemory) {
    if (!Buffer || !Buffer->InternalData || !OutMemory) {
        FLERROR("VulkanBufferRead requires a valid pointer to a buffer and OutMemory, and the size must be nonzero.");
        return false;
    }

    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
    if (VulkanBufferIsDeviceLocal(InternalBuffer) && !VulkanBufferIsHostVisible(InternalBuffer)) {
        // NOTE: If a read buffer is needed (i.e.) the target buffer's memory is not host visible but is device-local,
        // create the read buffer, copy data to it, then read from that buffer.

        // Create a host-visible staging buffer to copy to. Mark it as the destination of the transfer.
        Renderbuffer Read;
        if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_READ, Size, false, &Read)) {
            FLERROR("VulkanBufferRead() - Failed to create read buffer.");
            return false;
        }
        CrystalRenderbufferBind(&Read, 0);
        VulkanBuffer* ReadInternal = (VulkanBuffer*)Read.InternalData;

        // Perform the copy from device local to the read buffer.
        VulkanBufferCopyRange(Buffer, Offset, &Read, 0, Size);

        // Map/copy/unmap
        void* MappedData;
        VK_CHECK(vkMapMemory(Context.Device.LogicalDevice, ReadInternal->Memory, 0, Size, 0, &MappedData));
        FMCopyMemory(*OutMemory, MappedData, Size);
        vkUnmapMemory(Context.Device.LogicalDevice, ReadInternal->Memory);

        // Clean up the read buffer.
        CrystalRenderbufferUnbind(&Read);
        CrystalRenderbufferDestroy(&Read);
    } else {
        // If no staging buffer is needed, map/copy/unmap.
        void* DataPtr;
        VK_CHECK(vkMapMemory(Context.Device.LogicalDevice, InternalBuffer->Memory, Offset, Size, 0, &DataPtr));
        FMCopyMemory(*OutMemory, DataPtr, Size);
        vkUnmapMemory(Context.Device.LogicalDevice, InternalBuffer->Memory);
    }

    return true;
}

Bool8 VulkanBufferLoadRange(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, const void* Data) {
    if (!Buffer || !Buffer->InternalData || !Size || !Data) {
        FLERROR("VulkanBufferLoadRange requires a valid pointer to a buffer, a nonzero size and a valid pointer to Data.");
        return false;
    }

    VulkanBuffer* InternalBuffer = (VulkanBuffer*)Buffer->InternalData;
    if (VulkanBufferIsDeviceLocal(InternalBuffer) && !VulkanBufferIsHostVisible(InternalBuffer)) {
        // NOTE: If a staging buffer is needed (i.e.) the target buffer's memory is not host visible but is device-local,
        // create a staging buffer to load the data into first. Then copy from it to the target buffer.

        // Create a host-visible staging buffer to upload to. Mark it as the source of the transfer.
        Renderbuffer Staging;
        if (!CrystalRenderbufferCreate(RENDERBUFFER_TYPE_STAGING, Size, false, &Staging)) {
            FLERROR("VulkanBufferLoadRange() - Failed to create staging buffer.");
            return false;
        }
        CrystalRenderbufferBind(&Staging, 0);

        // Load the data into the staging buffer.
        VulkanBufferLoadRange(&Staging, 0, Size, Data);

        // Perform the copy from staging to the device local buffer.
        VulkanBufferCopyRange(&Staging, 0, Buffer, Offset, Size);

        // Clean up the staging buffer.
        CrystalRenderbufferUnbind(&Staging);
        CrystalRenderbufferDestroy(&Staging);
    } else {
        // If no staging buffer is needed, map/copy/unmap.
        void* DataPtr;
        VK_CHECK(vkMapMemory(Context.Device.LogicalDevice, InternalBuffer->Memory, Offset, Size, 0, &DataPtr));
        FMCopyMemory(DataPtr, Data, Size);
        vkUnmapMemory(Context.Device.LogicalDevice, InternalBuffer->Memory);
    }

    return true;
}

Bool8 VulkanBufferCopyRangeInternal(VkBuffer Source, UInt64 SourceOffset, VkBuffer Dest, UInt64 DestOffset, UInt64 Size) {
    // TODO: Assuming queue and pool usage here. Might want dedicated queue.
    VkQueue Queue = Context.Device.GraphicsQueue;
    vkQueueWaitIdle(Queue);
    // Create a one-time-use command buffer.
    VulkanCommandBuffer TempCommandBuffer;
    VulkanCommandBufferAllocateAndBeginSingleUse(&Context, Context.Device.GraphicsCommandPool, &TempCommandBuffer);

    // Prepare the copy command and add it to the command buffer.
    VkBufferCopy CopyRegion;
    CopyRegion.srcOffset = SourceOffset;
    CopyRegion.dstOffset = DestOffset;
    CopyRegion.size = Size;
    vkCmdCopyBuffer(TempCommandBuffer.Handle, Source, Dest, 1, &CopyRegion);

    // Submit the buffer for execution and wait for it to complete.
    VulkanCommandBufferEndSingleUse(&Context, Context.Device.GraphicsCommandPool, &TempCommandBuffer, Queue);

    return true;
}

Bool8 VulkanBufferCopyRange(Renderbuffer* Source, UInt64 SourceOffset, Renderbuffer* Dest, UInt64 DestOffset, UInt64 Size) {
    if (!Source || !Source->InternalData || !Dest || !Dest->InternalData || !Size) {
        FLERROR("VulkanBufferCopyRange requires a valid pointers to source and destination buffers as well as a nonzero size.");
        return false;
    }

    return VulkanBufferCopyRangeInternal(
        ((VulkanBuffer*)Source->InternalData)->Handle,
        SourceOffset,
        ((VulkanBuffer*)Dest->InternalData)->Handle,
        DestOffset,
        Size);
}

Bool8 VulkanBufferDraw(Renderbuffer* Buffer, UInt64 Offset, UInt32 ElementCount, Bool8 BindOnly) {
    VulkanCommandBuffer* CommandBuffer = &Context.GraphicsCommandBuffers[Context.ImageIndex];

    if (Buffer->Type == RENDERBUFFER_TYPE_VERTEX) {
        // Bind vertex buffer at offset.
        VkDeviceSize Offsets[1] = {Offset};
        vkCmdBindVertexBuffers(CommandBuffer->Handle, 0, 1, &((VulkanBuffer*)Buffer->InternalData)->Handle, Offsets);
        if (!BindOnly) {
            vkCmdDraw(CommandBuffer->Handle, ElementCount, 1, 0, 0);
        }
        return true;
    } else if (Buffer->Type == RENDERBUFFER_TYPE_INDEX) {
        // Bind index buffer at offset.
        vkCmdBindIndexBuffer(CommandBuffer->Handle, ((VulkanBuffer*)Buffer->InternalData)->Handle, Offset, VK_INDEX_TYPE_UINT32);
        if (!BindOnly) {
            vkCmdDrawIndexed(CommandBuffer->Handle, ElementCount, 1, 0, 0, 0);
        }
        return true;
    } else {
        FLERROR("Cannot draw buffer of type: %i", Buffer->Type);
        return false;
    }
}