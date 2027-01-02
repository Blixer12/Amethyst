/**
 * @file VulkanDef.inl
 * @author Blixer12
 * @brief This file contains a collection of Vulkan-specific types used
 * for the Vulkan backend.
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Defines.h"

#include "Renderer/CrystalDef.inl"

#include "Core/Logger.h"
#include "Core/Asserts.h"
#include "Containers/Freelist.h"
#include "Containers/Hashtable.h"

#include <vulkan/vulkan.h>

#define Gigabytes(value) ((value) * 1024ULL * 1024ULL * 1024ULL - 1)
#define Megabytes(value) ((value) * 1024ULL * 1024ULL)

/**
 * @brief Checks the given expression's return value against VK_SUCCESS.
 * @param expr The expression whose result should be checked.
 */
#define VK_CHECK(expr)                                                                                          \
do {                                                                                                            \
        VkResult _Result = (expr);                                                                              \
        if ((_Result) < VK_SUCCESS) {                                                                           \
            FLERROR("Vulkan Error %i executing: %s (File: %s, Line: %d)", _Result, #expr, __FILE__, __LINE__);  \
            FASSERT_MSG(false, "Vulkan runtime crash!");                                                        \
        }                                                                                                       \
        else if (_Result == VK_INCOMPLETE ||                                                                    \
                 _Result == VK_PIPELINE_BINARY_MISSING_KHR ||                                                   \
                 _Result == VK_INCOMPATIBLE_SHADER_BINARY_EXT) {                                                \
            FLDEBUG("Vulkan Cache/Query Status %i executing: %s", _Result, #expr);                              \
        }                                                                                                       \
        else if (_Result != VK_SUCCESS && _Result != VK_NOT_READY && _Result != VK_TIMEOUT) {                   \
            FLDEBUG("Vulkan Status Flag %i executing: %s", _Result, #expr);                                     \
        }                                                                                                       \
   } while(0)                                                                                                   \

struct VulkanContext;

typedef struct VulkanPhysicalDevicePreferences {
    // --- DEVICE TYPE & MEMORY ---
    Bool8 DiscreteGPU;
    UInt64 MinimumPreferredVRAM;

    // --- MODERN PIPELINE EXTENSIONS ---      
    Bool8 ShaderObjects;          // (VK_EXT_shader_object)
    Bool8 GraphicsPipelineLibrary;// (VK_EXT_graphics_pipeline_library)
    Bool8 DescriptorIndexing;

    // --- NEXT-GEN GEOMETRY & COMPUTE ---
    Bool8 RayTracing;             // Hardware acceleration structures & pipelines
    Bool8 MeshShaders;            // Task/Mesh shader support (bypasses vertex stage)
    Bool8 CooperativeMatrix;      // AI/Matrix core hardware access

    // --- HARDWARE FEATURES ---
    Bool8 GeometryShader;
    Bool8 WireframeMode;          // fillModeNonSolid
    Bool8 TimelineSemaphores;     // Modern CPU/GPU synchronization
    Bool8 BufferDeviceAddress;    // Direct memory pointers in shaders;

    // --- PRESENTATION & SWAPCHAIN ---
    Bool8 PresentModeFifoLatestReady; // (VK_KHR_present_mode_fifo_latest_ready)

    // Push Constant Limits
    UInt32 MinPushConstantsSize;
} VulkanPhysicalDevicePreferences;

/** @brief Contains swapchain support information and capabilities. */
typedef struct VulkanSwapchainSupportInfo {
    /** @brief The surface capabilities. */
    VkSurfaceCapabilitiesKHR Capabilities;
    /** @brief The number of available surface formats. */
    UInt32 FormatCount;
    /** @brief An array of the available surface formats. */
    VkSurfaceFormatKHR* Formats;
    /** @brief The number of available presentation modes. */
    UInt32 PresentModeCount;
    /** @brief An array of available presentation modes. */
    VkPresentModeKHR* PresentModes;
} VulkanSwapchainSupportInfo;

/**
 * @brief Represents a Vulkan-specific buffer.
 * Used to load data onto the GPU.
 */
typedef struct VulkanBuffer {
    /** @brief The handle to the internal buffer. */
    VkBuffer Handle;
    /** @brief The usage flags. */
    VkBufferUsageFlagBits Usage;
    /** @brief Indicates if the buffer's memory is currently locked. */
    Bool8 IsLocked;
    /** @brief The memory used by the buffer. */
    VkDeviceMemory Memory;
    /** @brief The memory requirements for this buffer. */
    VkMemoryRequirements MemoryRequirements;
    /** @brief The index of the memory used by the buffer. */
    Int32 MemoryIndex;
    /** @brief The property flags for the memory used by the buffer. */
    UInt32 MemoryPropertyFlags;
} VulkanBuffer;

/**
 * @brief A representation of both the physical and logical
 * Vulkan devices. Also contains handles to queues, command pools,
 * and various properties of the devices.
 */
typedef struct VulkanDevice {
    /** @brief The physical device. This is a representation of the GPU itself. */
    VkPhysicalDevice PhysicalDevice;
    /** @brief The logical device. This is the application's view of the device, used for most Vulkan operations. */
    VkDevice LogicalDevice;
    /** @brief The swapchain support info. */
    VulkanSwapchainSupportInfo SwapchainSupport;

    /** @brief The index of the graphics queue. */
    Int32 GraphicsQueueIndex;
    /** @brief The index of the present queue. */
    Int32 PresentQueueIndex;
    /** @brief The index of the transfer queue. */
    Int32 TransferQueueIndex;
    Int32 ComputeQueueIndex;

    /** @brief Indicates if the device supports a memory type that is both host visible and device local. */
    Bool8 SupportsDeviceLocalHostVisible;

    /** @brief A handle to a graphics queue. */
    VkQueue GraphicsQueue;
    /** @brief A handle to a present queue. */
    VkQueue PresentQueue;
    /** @brief A handle to a transfer queue. */
    VkQueue TransferQueue;
    VkQueue ComputeQueue;

    /** @brief A handle to a command pool for graphics operations. */
    VkCommandPool GraphicsCommandPool;

    /** @brief The physical device properties. */
    VkPhysicalDeviceProperties Properties;
    /** @brief The physical device features. */
    VkPhysicalDeviceFeatures Features;
    /** @brief The physical device memory properties. */
    VkPhysicalDeviceMemoryProperties Memory;

    /** @brief The chosen supported depth format. */
    VkFormat DepthFormat;
    /** @brief The chosen depth format's number of channels.*/
    UInt8 DepthChannelCount;
} VulkanDevice;

/**
 * @brief A representation of a Vulkan image. This can be thought
 * of as a texture. Also contains the view and memory used by
 * the internal image.
 */
typedef struct VulkanImage {
    /** @brief The handle to the internal image object. */
    VkImage Handle;
    /** @brief The memory used by the image. */
    VkDeviceMemory Memory;
    /** @brief The GPU memory requirements for this image. */
    VkMemoryRequirements MemoryRequirements;
    /** @brief Memory property flags */
    VkMemoryPropertyFlags MemoryFlags;
    /** @brief The view for the image, which is used to access the image. */
    VkImageView View;
    /** @brief The image width. */
    UInt32 Width;
    /** @brief The image height. */
    UInt32 Height;
} VulkanImage;

/** @brief Represents the possible states of a renderpass. */
typedef enum VulkanRenderPassState {
    /** @brief The renderpass is ready to begin. */
    VULKAN_RENDER_PASS_STATE_READY,
    /** @brief The renderpass is currently being recorded to. */
    VULKAN_RENDER_PASS_STATE_RECORDING,
    /** @brief The renderpass is currently active. */
    VULKAN_RENDER_PASS_STATE_IN_RENDER_PASS,
    /** @brief The renderpass has ended recording. */
    VULKAN_RENDER_PASS_STATE_RECORDING_ENDED,
    /** @brief The renderpass has been submitted to the queue. */
    VULKAN_RENDER_PASS_STATE_SUBMITTED,
    /** @brief The renderpass is not allocated. */
    VULKAN_RENDER_PASS_STATE_NOT_ALLOCATED
} VulkanRenderPassState;

// Should be unused since this engine is Vulkan 1.3+, however i don't feel like going off course
// from the kohi game engine series, i am trying to get this to work
// Also framebuffers...
/**
 * @brief A representation of the Vulkan renderpass.
 */
typedef struct VulkanRenderpass {
    /** @brief The internal renderpass handle. */
    VkRenderPass Handle;

    /** @brief The depth clear value. */
    Float32 Depth;
    /** @brief The stencil clear value. */
    UInt32 Stencil;

    /** @brief Indicates renderpass state. */
    VulkanRenderPassState State;
} VulkanRenderpass;

/**
 * @brief Representation of the Vulkan swapchain.
 */
typedef struct VulkanSwapchain {
    /** @brief The swapchain image format. */
    VkSurfaceFormatKHR ImageFormat;
    /** @brief CHecks if the provided format is UNORM */
    Bool8 IsFormatUnorm;
    /** 
     * @brief The maximum number of "images in flight" (images simultaneously being rendered to).
     * Typically one less than the total number of images available.
     */
    UInt8 MaxFramesInFlight;

    /** @brief Indicates various flags used for swapchain instantiation. */
    CrystalConfigFlags Flags;

    /** @brief The swapchain internal handle. */
    VkSwapchainKHR Handle;
    /** @brief The number of swapchain images. */
    UInt32 ImageCount;
    /** @brief An array of render targets, which contain swapchain images. */
    Texture* RenderTextures;

    /** @brief An array of depth textures. one per frame */
    Texture* DepthTextures;

    /** 
     * @brief Render targets used for on-screen rendering, one per frame. 
     * The images contained in these are created and owned by the swapchain.
     * Should be a vector? along with the other hardcoded arrays for swapchain? 
     * because i have an issue with my mesa drivers on linux
     * */
    RenderTarget RenderTargets[3];
} VulkanSwapchain;

/**
 * @brief Represents all of the available states that
 * a command buffer can be in.
 */
typedef enum VulkanCommandBufferState {
    /** @brief The command buffer is ready to begin. */
    VULKAN_COMMAND_BUFFER_STATE_READY,
    /** @brief The command buffer is currently being recorded to. */
    VULKAN_COMMAND_BUFFER_STATE_RECORDING,
    /** @brief The command buffer is currently active. */
    VULKAN_COMMAND_BUFFER_STATE_IN_RENDER_PASS,
    /** @brief The command buffer has ended recording. */
    VULKAN_COMMAND_BUFFER_STATE_RECORDING_ENDED,
    /** @brief The command buffer has been submitted to the queue. */
    VULKAN_COMMAND_BUFFER_STATE_SUBMITTED,
    /** @brief The command buffer is not allocated. */
    VULKAN_COMMAND_BUFFER_STATE_NOT_ALLOCATED
} VulkanCommandBufferState;

/**
 * @brief Represents a Vulkan-specific command buffer, which
 * holds a list of commands and is submitted to a queue
 * for execution.
 */
typedef struct VulkanCommandBuffer {
    /** @brief The internal command buffer handle. */
    VkCommandBuffer Handle;

    /** @brief Command buffer state. */
    VulkanCommandBufferState State;
} VulkanCommandBuffer;

/**
 * @brief A configuration structure for Vulkan pipelines.
 */
typedef struct VulkanPipelineConfig {
    /** @brief A pointer to the renderpass to associate with the pipeline. */
    VulkanRenderpass* Renderpass;
    /** @brief The stride of the vertex data to be used (ex: sizeof(vertex_3d)) */
    UInt32 Stride;
    /** @brief The number of attributes. */
    UInt32 AttributeCount;
    /** @brief An array of attributes. */
    VkVertexInputAttributeDescription* Attributes;
    /** @brief The number of descriptor set layouts. */
    UInt32 DescriptorSetLayoutCount;
    /** @brief An array of descriptor set layouts. */
    VkDescriptorSetLayout* DescriptorSetLayouts;
    /** @brief The number of stages (vertex, fragment, etc). */
    UInt32 StageCount;
    /** @brief An array of stages. */
    VkPipelineShaderStageCreateInfo* Stages;
    /** @brief The initial viewport configuration. */
    VkViewport Viewport;
    /** @brief The initial scissor configuration. */
    VkRect2D Scissor;
    /** @brief The face cull mode. */
    FaceCullMode CullMode;
    /** @brief Indicates if this pipeline should use wireframe mode. */
    Bool8 IsWireframe;
    /** @brief The shader flags used for creating the pipeline. */
    UInt32 ShaderFlags;
    /** @brief The number of push constant data ranges. */
    UInt32 PushConstantRangeCount;
    /** @brief An array of push constant data ranges. */
    Range* PushConstantRanges;
} VulkanPipelineConfig;

/**
 * @brief Represents a single shader stage.
 */
typedef struct VulkanShaderStage {
    /** @brief The shader module creation info. */
    VkShaderModuleCreateInfo CreateInfo;
    /** @brief The internal shader module handle. */
    VkShaderModule Handle;
    /** @brief The pipeline shader stage creation info. */
    VkPipelineShaderStageCreateInfo ShaderStageCreateInfo;
} VulkanShaderStage;

/**
 * @brief Holds a Vulkan pipeline and its layout.
 */
typedef struct VulkanPipeline {
    /** @brief The internal pipeline handle. */
    VkPipeline Handle;
    /** @brief The pipeline layout. */
    VkPipelineLayout PipelineLayout;
} VulkanPipeline;

/** 
 * @brief Max number of material instances 
 * @todo TODO: make configurable
 */
constexpr UInt32 VulkanMaxMaterialCount = 1024;

/** 
 * @brief Max number of simultaneously uploaded geometries 
 * @todo TODO: make configurable
 */
constexpr UInt32 VulkanMaxGeometryCount = 4096;

/**
 * @brief Internal buffer data for geometry. This data gets loaded
 * directly into a buffer.
 */
typedef struct VulkanGeometryData {
    /** @brief The unique geometry identifier. */
    UInt32 ID;
    /** @brief The geometry generation. Incremented every time the geometry data changes. */
    UInt32 Generation;
    /** @brief The vertex count. */
    UInt32 VertexCount;
    /** @brief The size of each vertex. */
    UInt32 VertexElementSize;
    /** @brief The offset in bytes in the vertex buffer. */
    UInt64 VertexBufferOffset;
    /** @brief The index count. */
    UInt32 IndexCount;
    /** @brief The size of each index. */
    UInt32 IndexElementSize;
    /** @brief The offset in bytes in the index buffer. */
    UInt64 IndexBufferOffset;
} VulkanGeometryData;

/** 
 * @brief Max number of UI control instances 
 * @todo TODO: make configurable
 */
constexpr UInt32 VulkanMaxUICount = 1024;

/**
 * @brief Put some hard limits in place for the count of supported textures,
 * attributes, uniforms, etc. This is to maintain memory locality and avoid
 * dynamic allocations.
 */

 /** @brief The maximum number of stages (such as vertex, fragment, compute, etc.) allowed. */
constexpr UInt32 VulkanShaderMaxStages = 8;
/** @brief The maximum number of textures allowed at the global level. */
constexpr UInt32 VulkanShaderMaxGlobalTextures = 31;
/** @brief The maximum number of textures allowed at the instance level. */
constexpr UInt32 VulkanShaderMaxInstanceTextures = 31;
/** @brief The maximum number of vertex input attributes allowed. */
constexpr UInt32 VulkanShaderMaxAttributes = 16;
/** 
 * @brief The maximum number of uniforms and samplers allowed at the
 * global, instance and local levels combined. It's probably more than
 * will ever be needed.
 */
constexpr UInt32 VulkanShaderMaxUniforms = 128;

/** @brief The maximum number of bindings per descriptor set. */
constexpr UInt32 VulkanShaderMaxBindings = 8;
/** @brief The maximum number of push constant ranges for a shader. */
constexpr UInt32 VulkanShaderMaxPushConstantRanges = 32;

/**
 * @brief Configuration for a shader stage, such as vertex or fragment.
 */
typedef struct VulkanShaderStageConfig {
    /** @brief The shader stage bit flag. */
    VkShaderStageFlagBits Stage;
    /** @brief The Shader File Name */
    char FileName[256];
} VulkanShaderStageConfig;

/**
 * @brief The configuration for a descriptor set.
 */
typedef struct VulkanDescriptorSetConfig {
    /** @brief The number of bindings in this set. */
    UInt8 BindingCount;
    /** @brief An array of binding layouts for this set. */
    VkDescriptorSetLayoutBinding Bindings[VulkanShaderMaxBindings];
    /** @brief The index of the sampler binding. */
    UInt8 SamplerBindingIndex;
} VulkanDescriptorSetConfig;

/** @brief Internal shader configuration generated by VulkanShaderCreate(). */
typedef struct VulkanShaderConfig {
    /** @brief The number of shader stages in this shader. */
    UInt8 StageCount;
    /** @brief  The configuration for every stage of this shader. */
    VulkanShaderStageConfig Stages[VulkanShaderMaxStages];
    /** @brief An array of descriptor pool sizes. */
    VkDescriptorPoolSize PoolSizes[2];
     /** 
     * @brief The max number of descriptor sets that can be allocated from this shader.
     * Should typically be a decently high number.
     */
    UInt32 MaxDescriptorSetCount;
    
     /** 
     * @brief The total number of descriptor sets configured for this shader.
     * Is 1 if only using global uniforms/samplers; otherwise 2.
     */
    UInt8 DescriptorSetCount;
    /** @brief Descriptor sets, max of 2. Index 0=global, 1=instance */
    VulkanDescriptorSetConfig DescriptorSets[2];

    /** @brief An array of attribute descriptions for this shader. */
    VkVertexInputAttributeDescription Attributes[VulkanShaderMaxAttributes];

    /** @brief Face culling mode, provided by the front end. */
    FaceCullMode CullMode;

} VulkanShaderConfig;

/** 
 * @brief Represents a state for a given descriptor. This is used 
 * to determine when a descriptor needs updating. There is a state
 * per frame (with a max of 3).
 */
typedef struct VulkanDescriptorState {
    /** @brief The descriptor generation, per frame. */
    UInt8 Generations[3];
    /** @brief The identifier, per frame. Typically used for texture ids. */
    UInt32 IDs[3];
} VulkanDescriptorState;

/**
 * @brief Represents the state for a descriptor set. This is used to track
 * generations and updates, potentially for optimization via skipping
 * sets which do not need updating.
 */
typedef struct VulkanShaderDescriptorSetState {
    /** @brief The descriptor sets for this instance, one per frame. */
    VkDescriptorSet DescriptorSets[3];

     /** @brief A descriptor state per descriptor, which in turn handles frames. Count is managed in shader config. */
    VulkanDescriptorState DescriptorStates[VulkanShaderMaxBindings];
} VulkanShaderDescriptorSetState;

/**
 * @brief The instance-level state for a shader.
 */
typedef struct VulkanShaderInstanceState {
    /** @brief The instance id. InvalidID if not used. */
    UInt32 ID;
    /** @brief The offset in bytes in the instance uniform buffer. */
    UInt64 Offset;

     /** @brief  A state for the descriptor set. */
    VulkanShaderDescriptorSetState DescriptorSetState;

    /** 
     * @brief Instance texture map pointers, which are used during rendering. These
     * are set by calls to SetSampler.
     */
    struct TextureMap** InstanceTextureMaps;
} VulkanShaderInstanceState;

/**
 * @brief Represents a generic Vulkan shader. This uses a set of inputs
 * and parameters, as well as the shader programs contained in SPIR-V 
 * files to construct a shader for use in rendering.
 */
typedef struct VulkanShader {

    /** @brief The block of memory mapped to the uniform buffer. */
    void* MappedUniformBufferBlock;

    /** @brief The shader identifier. */
    UInt32 ID;

    /** @brief The configuration of the shader generated by VulkanCreateShader(). */
    VulkanShaderConfig Config;

    /** @brief A pointer to the renderpass to be used with this shader. */
    VulkanRenderpass* Renderpass;
    
    /** @brief An array of stages (such as vertex and fragment) for this shader. Count is located in config.*/
    VulkanShaderStage Stages[VulkanShaderMaxStages];

    /** @brief The descriptor pool used for this shader. */
    VkDescriptorPool DescriptorPool;

    /** @brief Descriptor set layouts, max of 2. Index 0=global, 1=instance. */
    VkDescriptorSetLayout DescriptorSetLayouts[2];
    /** @brief Global descriptor sets, one per frame. */
    VkDescriptorSet GlobalDescriptorSets[3];
    /** @brief The uniform buffer used by this shader. */
    Renderbuffer UniformBuffer;

    /** @brief The pipeline associated with this Shader. */
    VulkanPipeline Pipeline;

    /** @brief The instance states for all instances. @todo TODO: make dynamic */
    UInt32 InstanceCount;
    VulkanShaderInstanceState InstanceStates[VulkanMaxMaterialCount];

    /** @brief The number of global non-sampler uniforms. */
    UInt8 GlobalUniformCount;
    /** @brief The number of global sampler uniforms. */
    UInt8 GlobalUniformSamplerCount;
    /** @brief The number of instance non-sampler uniforms. */
    UInt8 InstanceUniformCount;
    /** @brief The number of instance sampler uniforms. */
    UInt8 InstanceUniformSamplerCount;
    /** @brief The number of local non-sampler uniforms. */
    UInt8 LocalUniformCount;

} VulkanShader;

/**
 * @brief The overall Vulkan context for the backend. Holds and maintains
 * global renderer backend state, Vulkan instance, etc.
 */
typedef struct VulkanContext {
    /** @brief The time in seconds since the last frame. */
    Float32 FrameDeltaTime;

    /** @brief The handle to the internal Vulkan instance. */
    VkInstance Instance;
    /** @brief The internal Vulkan allocator. */
    VkAllocationCallbacks* Allocator;
    /** @brief The internal Vulkan surface for the window to be drawn to. */
    VkSurfaceKHR Surface;
    /** @brief The Vulkan device. */
    VulkanDevice Device;
    VulkanPhysicalDevicePreferences Preferences;

    /** @brief The swapchain. */
    VulkanSwapchain Swapchain;

    /** @brief The object vertex buffer. */
    Renderbuffer ObjectVertexBuffer;
    /** @brief The object index buffer. */
    Renderbuffer ObjectIndexBuffer;

    /** @brief The graphics command buffers, one per frame. */
    VulkanCommandBuffer* GraphicsCommandBuffers;

    /** @brief The semaphores used to indicate image availability, one per frame. */
    VkSemaphore* ImageAvailableSemaphores;

    /** @brief The semaphores used to indicate queue availability, one per frame. */
    VkSemaphore* QueueCompleteSemaphores;

    /** @brief The current number of in-flight fences. */
    UInt32 InFlightFenceCount;
    /** @brief The in-flight fences. */
    VkFence InFlightFences[2];

    /** @brief Holds pointers to fences which exist and are owned elsewhere, one per frame. */
    VkFence ImagesInFlight[3];

    /** @brief The current image index. */
    UInt32 ImageIndex;
    /** @brief The current frame. */
    UInt32 CurrentFrame;

    /** @brief Indicates if the swapchain is currently being recreated. */
    Bool8 RecreateSwapchain;

    Bool8 RenderFlagChanged;

    /** @brief The framebuffer's current width. */
    UInt32 FramebufferWidth;
    /** @brief The framebuffer's current height. */
    UInt32 FramebufferHeight;

    UInt32 FramebufferCurrentGeneration;
    UInt32 FramebufferLastGeneration;

    /** @brief The viewport rectangle. */
    Vec4 ViewportRectangle;

    /** @brief The scissor rectangle. */
    Vec4 ScissorRectangle;

    /** @brief A collection of loaded geometries. */
    VulkanGeometryData Geometries[VulkanMaxGeometryCount];

    /** @brief Render targets used for world rendering. @note One per frame. */
    RenderTarget WorldRenderTargets[3];

    /** @brief Indicates if multi-threading is supported by this device. */
    Bool8 MultithreadingEnabled;

    /** 
     * @brief A function pointer to find a memory index of the given type and with the given properties.
     * @param TypeFilter The types of memory to search for.
     * @param PropertyFlags The required properties which must be present.
     * @returns The index of the found memory type. Returns -1 if not found.
     */
    Int32 (*FindMemoryIndex)(UInt32 TypeFilter, UInt32 PropertyFlags);

#if defined(_DEBUG)
    /** @brief The debug messenger, if active. */
    VkDebugUtilsMessengerEXT DebugMessenger;
#endif
} VulkanContext;

// static inline Bool8 VulkanFormatHasStencil(VkFormat Format)
// {
//     return Format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
//            Format == VK_FORMAT_D24_UNORM_S8_UINT   ||
//            Format == VK_FORMAT_D16_UNORM_S8_UINT;
// }