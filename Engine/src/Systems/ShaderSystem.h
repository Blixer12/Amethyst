/**
 * @file ShaderSystem.h
 * @author Blixer12
 * @brief A system to manage shaders. Respondible for working with the
 * renderer to create, destroy, bind/unbind and set shader properties
 * such as uniforms.
 * @version 1.0
 * @date 2022-03-09
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026-2026
 * 
 */

#pragma once

#include "Defines.h"
#include "Renderer/CrystalDef.inl"
#include "Containers/Hashtable.h"

/** @brief Configuration for the shader system. */
typedef struct ShaderSystemConfig {
    /** @brief The maximum number of shaders held in the system. NOTE: Should be at least 512. */
    UInt16 MaxShaderCount;
    /** @brief The maximum number of uniforms allowed in a single shader. */
    UInt8 MaxUniformCount;
    /** @brief The maximum number of global-scope textures allowed in a single shader. */
    UInt8 MaxGlobalTextures;
    /** @brief The maximum number of instance-scope textures allowed in a single shader. */
    UInt8 MaxInstanceTextures;
} ShaderSystemConfig;

/**
 * @brief Represents the current state of a given shader.
 */
typedef enum ShaderState {
    /** @brief The shader has not yet gone through the creation process, and is unusable.*/
    SHADER_STATE_NOT_CREATED,
    /** @brief The shader has gone through the creation process, but not initialization. It is unusable.*/
    SHADER_STATE_UNINITIALIZED,
    /** @brief The shader is created and initialized, and is ready for use.*/
    SHADER_STATE_INITIALIZED,
} ShaderState;

/**
 * @brief Represents a single entry in the internal uniform array.
 *
 */
typedef struct ShaderUniform {
    /** @brief The offset in bytes from the beginning of the uniform set (global/instance/local) */
    UInt64 Offset;
    /**
     * @brief The location to be used as a lookup. Typically the same as the index except for samplers,
     * which is used to lookup texture index within the internal array at the given scope (global/instance).
     */
    UInt16 Location;
    /** @brief Index into the internal uniform array. */
    UInt16 Index;
    /** @brief The size of the uniform, or 0 for samplers. */
    UInt16 Size;
    /** @brief The index of the descriptor set the uniform belongs to (0=global, 1=instance, InvalidID=local). */
    UInt8 SetIndex;
    /** @brief The scope of the uniform. */
    ShaderScope Scope;
    /** @brief The type of uniform. */
    ShaderUniformType Type;
} ShaderUniform;

/**
 * @brief Represents a single shader vertex attribute.
 */
typedef struct ShaderAttribute {
    /** @brief The attribute name. */
    char* Name;
    /** @brief The attribute type. */
    ShaderAttributeType Type;
    /** @brief The attribute size in bytes. */
    UInt32 Size;
} ShaderAttribute;

typedef enum ShaderFlags {
    SHADER_FLAG_NONE = 0x0,
    SHADER_FLAG_DEPTH_TEST = 0x1,
    SHADER_FLAG_DEPTH_WRITE = 0x2
} ShaderFlags;

typedef UInt32 ShaderFlagBits;

/**
 * @brief Represents a shader on the frontend.
 */
typedef struct Shader {
    /** @brief The shader identifier */
    UInt32 ID;

    char* Name;

    ShaderFlagBits Flags;

    /**
     * @brief The amount of bytes that are required for UBO alignment.
     *
     * This is used along with the UBO size to determine the ultimate
     * stride, which is how much the UBOs are spaced out in the buffer.
     * For example, a required alignment of 256 means that the stride
     * must be a multiple of 256 (true for some nVidia cards).
     */
    UInt64 RequiredUBOAlignment;

    /** @brief The actual size of the global uniform buffer object. */
    UInt64 GlobalUBOSize;
    /** @brief The stride of the global uniform buffer object. */
    UInt64 GlobalUBOStride;
    /**
     * @brief The offset in bytes for the global UBO from the beginning
     * of the uniform buffer.
     */
    UInt64 GlobalUBOOffset;

    /** @brief The actual size of the instance uniform buffer object. */
    UInt64 UBOSize;

    /** @brief The stride of the instance uniform buffer object. */
    UInt64 UBOStride;

    /** @brief The total size of all push constant ranges combined. */
    UInt64 PushConstantSize;
    /** @brief The push constant stride, aligned to 4 bytes as required by Vulkan. */
    UInt64 PushConstantStride;

    /** @brief An array of global texture map pointers. Darray */
    TextureMap** GlobalTextureMaps;

    /** @brief The number of instance textures. */
    UInt8 InstanceTextureCount;

    ShaderScope BoundScope;

    /** @brief The identifier of the currently bound instance. */
    UInt32 BoundInstanceID;
    /** @brief The currently bound instance's ubo offset. */
    UInt32 BoundUBOOffset;

    /** @brief The block of memory used by the uniform hashtable. */
    void* HashtableBlock;
    /** @brief A hashtable to store uniform index/locations by name. */
    Hashtable UniformLookup;

    /** @brief An array of uniforms in this shader. Darray. */
    ShaderUniform* Uniforms;

    /** @brief An array of attributes. Darray. */
    ShaderAttribute* Attributes;

    /** @brief The internal state of the shader. */
    ShaderState State;

    /** @brief The number of push constant ranges. */
    UInt8 PushConstantRangeCount;
    /** @brief An array of push constant ranges. */
    Range PushConstantRanges[32];
    /** @brief The size of all attributes combined, a.k.a. the size of a vertex. */
    UInt16 AttributeStride;

    /** @brief Used to ensure the shader's globals are only updated once per frame. */
    UInt64 RenderFrameNumber;

    /** @brief An opaque pointer to hold renderer API specific data. Renderer is responsible for creation and destruction of this.  */
    void* InternalData;
} Shader;

/**
 * @brief Initializes the shader system using the supplied configuration.
 * NOTE: Call this twice, once to obtain memory requirement (memory = 0) and a second time
 * including allocated memory.
 * 
 * @param MemoryRequirement A pointer to hold the memory requirement of this system in bytes.
 * @param Memory A memory block to be used to hold the state of this system. Pass 0 on the first call to get memory requirement.
 * @param Config The configuration to be used when initializing the system.
 * @return Bool8 True on success; otherwise false.
 */
Bool8 ShaderSystemInitialize(UInt64* MemoryRequirement, void* Memory, ShaderSystemConfig Config);

/**
 * @brief Shuts down the shader system.
 * 
 * @param State A pointer to the system state.
 */
void ShaderSystemShutdown(void* State);

/**
 * @brief Creates a new shader with the given config.
 * 
 * @param Renderpass A pointer to the renderpass to be used with this shader.
 * @param Config The configuration to be used when creating the shader.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemCreate(Renderpass* Renderpass, const ShaderConfig* Config);

/**
 * @brief Gets the identifier of a shader by name.
 * 
 * @param ShaderName The name of the shader.
 * @return The shader id, if found; otherwise InvalidID.
 */
FAPI UInt32 ShaderSystemGetID(const char* ShaderName);

/**
 * @brief Returns a pointer to a shader with the given identifier.
 * 
 * @param ShaderID The shader identifier.
 * @return A pointer to a shader, if found; otherwise nullptr.
 */
FAPI Shader* ShaderSystemGetByID(UInt32 ShaderID);


/**
 * @brief Returns a pointer to a shader with the given name.
 * 
 * @param ShaderName The name to search for. Case sensitive.
 * @return A pointer to a shader, if found; otherwise nullptr.
 */
FAPI Shader* ShaderSystemGet(const char* ShaderName);

/**
 * @brief Uses the shader with the given name.
 * 
 * @param ShaderName The name of the shader to use. Case sensitive.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemUse(const char* ShaderName);

/**
 * @brief Uses the shader with the given identifier.
 * 
 * @param ShaderID The identifier of the shader to be used.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemUseByID(UInt32 ShaderID);

/**
 * @brief Returns the uniform index for a uniform with the given name, if found.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param ShaderPtr A pointer to the shader to obtain the index from.
 * @param UniformName The name of the uniform to search for.
 * @return The uniform index, if found; otherwise InvalidIDUInt16.
 */
FAPI UInt16 ShaderSystemUniformIndex(Shader* ShaderPtr, const char* UniformName);

/**
 * @brief Sets the value of a uniform with the given name to the supplied value.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param UniformName The name of the uniform to be set.
 * @param Value The value to be set.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemUniformSet(const char* UniformName, const void* Value);

/**
 * @brief Sets the texture of a sampler with the given name to the supplied texture.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param UniformName The name of the uniform to be set.
 * @param Texture A pointer to the texture to be set.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemSamplerSet(const char* SamplerName, const Texture* Texture);

/**
 * @brief Sets a uniform value by index.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param Index The index of the uniform.
 * @param Value The value of the uniform.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemUniformSetByIndex(UInt16 Location, const void* Value);

/**
 * @brief Sets a sampler value by index.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param Index The index of the uniform.
 * @param Value A pointer to the texture to be set.
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemSamplerSetByIndex(UInt16 Location, const struct Texture* Texture);

/**
 * @brief Applies global-scoped uniforms.
 * NOTE: Operates against the currently-used shader.
 * 
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemApplyGlobal();

/**
 * @brief Applies instance-scoped uniforms.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param NeedsUpdate Indicates if shader internals need to be updated, or just to be bound.
 * 
 * @return True on success; otherwise false.
 */
FAPI Bool8 ShaderSystemApplyInstance(Bool8 NeedsUpdate);

/**
 * @brief Binds the instance with the given id for use. Must be done before setting
 * instance-scoped uniforms.
 * NOTE: Operates against the currently-used shader.
 * 
 * @param InstanceID The identifier of the instance to bind.
 * @return True on success; otherwise false. 
 */
FAPI Bool8 ShaderSystemBindInstance(UInt32 InstanceID);