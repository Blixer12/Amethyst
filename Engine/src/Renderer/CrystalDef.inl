#pragma once

#include "Defines.h"
#include "Math/MathDef.h"
#include "Resources/ResourceDef.h"
#include "Containers/Freelist.h"

struct Shader;
struct ShaderUniform;

typedef enum CrystalBackendType {
    // Modern APIs
    CRYSTAL_BACKEND_TYPE_VULKAN,
    CRYSTAL_BACKEND_TYPE_DIRECTX12,
    CRYSTAL_BACKEND_TYPE_METAL,

    // Legacy APIs
    CRYSTAL_BACKEND_TYPE_OPENGL,
    CRYSTAL_BACKEND_TYPE_DIRECTX11
} CrystalBackendType;

typedef struct GeometryRenderData {
    Mat4 Model;
    Geometry* Geometry;
    UInt32 UniqueID;
} GeometryRenderData;

typedef enum RendererDebugViewMode {
    RENDERER_VIEW_MODE_DEFAULT = 0,
    RENDERER_VIEW_MODE_LIGHTING = 1,
    RENDERER_VIEW_MODE_NORMALS = 2
} RendererDebugViewMode;

typedef enum RenderTargetAttachmentType {
    RENDER_TARGET_ATTACHMENT_TYPE_COLOR = 0x1,
    RENDER_TARGET_ATTACHMENT_TYPE_DEPTH = 0x2,
    RENDER_TARGET_ATTACHMENT_TYPE_STENCIL = 0x4
} RenderTargetAttachmentType;

typedef enum RenderTargetAttachmentSource {
    RENDER_TARGET_ATTACHMENT_SOURCE_DEFAULT = 0x1,
    RENDER_TARGET_ATTACHMENT_SOURCE_VIEW = 0x2
} RenderTargetAttachmentSource;

typedef enum RenderTargetAttachmentLoadOperation {
    RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_DONT_CARE = 0x0,
    RENDER_TARGET_ATTACHMENT_LOAD_OPERATION_LOAD = 0x1
} RenderTargetAttachmentLoadOperation;

typedef enum RenderTargetAttachmentStoreOperation {
    RENDER_TARGET_ATTACHMENT_STORE_OPERATION_DONT_CARE = 0x0,
    RENDER_TARGET_ATTACHMENT_STORE_OPERATION_STORE = 0x1
} RenderTargetAttachmentStoreOperation;

typedef struct RenderTargetAttachmentConfig {
    RenderTargetAttachmentType Type;
    RenderTargetAttachmentSource Source;
    RenderTargetAttachmentLoadOperation LoadOperation;
    RenderTargetAttachmentStoreOperation StoreOperation;
    Bool8 PresentAfter;
} RenderTargetAttachmentConfig;

typedef struct RenderTargetConfig {
    UInt8 AttachmentCount;
    RenderTargetAttachmentConfig* Attachments;
} RenderTargetConfig;

typedef struct RenderTargetAttachment {
    RenderTargetAttachmentType Type;
    RenderTargetAttachmentSource Source;
    RenderTargetAttachmentLoadOperation LoadOperation;
    RenderTargetAttachmentStoreOperation StoreOperation;
    Bool8 PresentAfter;
    struct Texture* Texture;
} RenderTargetAttachment;

/** @brief Represents a render target, which is used for rendering to a texture or set of textures. */
typedef struct RenderTarget {
    /** @brief The number of attachments */
    UInt8 AttachmentCount;
    /** @brief An array of attachments. */
    struct RenderTargetAttachment* Attachments;
    /** @brief The renderer API internal framebuffer object. */
    void* InternalFramebuffer;
} RenderTarget;

/**
 * @brief The types of clearing to be done on a renderpass.
 * Can be combined together for multiple clearing functions.
 */
typedef enum RenderpassClearFlag {
    /** @brief No clearing should be done. */
    RENDERPASS_CLEAR_NONE_FLAG = 0x0,
    /** @brief Clear the color buffer. */
    RENDERPASS_CLEAR_COLOR_BUFFER_FLAG = 0x1,
    /** @brief Clear the depth buffer. */
    RENDERPASS_CLEAR_DEPTH_BUFFER_FLAG = 0x2,
    /** @brief Clear the stencil buffer. */
    RENDERPASS_CLEAR_STENCIL_BUFFER_FLAG = 0x4
} RenderpassClearFlag;

typedef struct RenderpassConfig {
    /** @brief The name of this renderpass. */
    const char* Name;
    Float32 Depth;
    UInt32 Stencil;

    /** @brief The current render area of the renderpass. */
    Vec4 RenderArea;
    /** @brief The clear color used for this renderpass. */
    Vec4 ClearColor;

    /** @brief The clear flags for this renderpass. */
    UInt8 ClearFlags;

    /** @brief The number of render targets created according to the render target config. */
    UInt8 RenderTargetCount;
    /** @brief The render target configuration. */
    RenderTargetConfig Target;
} RenderpassConfig;

/**
 * @brief Represents a generic renderpass.
 */
typedef struct Renderpass {
    /** @brief The id of the renderpass */
    UInt16 ID;

    /** @brief The current render area of the renderpass. */
    Vec4 RenderArea;
    /** @brief The clear color used for this renderpass. */
    Vec4 ClearColor;

    /** @brief The clear flags for this renderpass. */
    UInt8 ClearFlags;
    /** @brief The number of render targets for this renderpass. */
    UInt8 RenderTargetCount;
    /** @brief An array of render targets used by this renderpass. */
    RenderTarget* Targets;

    /** @brief Internal renderpass data */
    void* InternalData;
} Renderpass;

typedef enum RenderbufferType {
    /** @brief Buffer is use is unknown. Default, but usually invalid. */
    RENDERBUFFER_TYPE_UNKNOWN,
    /** @brief Buffer is used for vertex data. */
    RENDERBUFFER_TYPE_VERTEX,
    /** @brief Buffer is used for index data. */
    RENDERBUFFER_TYPE_INDEX,
    /** @brief Buffer is used for uniform data. */
    RENDERBUFFER_TYPE_UNIFORM,
    /** @brief Buffer is used for staging purposes (i.e. from host-visible to device-local memory) */
    RENDERBUFFER_TYPE_STAGING,
    /** @brief Buffer is used for reading purposes (i.e copy to from device local, then read) */
    RENDERBUFFER_TYPE_READ,
    /** @brief Buffer is used for data storage. */
    RENDERBUFFER_TYPE_STORAGE
} RenderbufferType;

typedef struct Renderbuffer {
    /** @brief The type of buffer, which typically determines its use. */
    RenderbufferType Type;
    /** @brief The total size of the buffer in bytes. */
    UInt64 TotalSize;
    /** @brief The amount of memory required to store the freelist. 0 if not used. */
    UInt64 FreelistMemoryRequirement;
    /** @brief The buffer freelist, if used. */
    Freelist BufferFreelist;
    /** @brief The freelist memory block, if needed. */
    void* FreelistBlock;
    /** @brief Contains internal data for the renderer-API-specific buffer. */
    void* InternalData;
} Renderbuffer;


typedef enum CrystalConfigFlagBits {
    /** @brief Indicates that vsync should be enabled. */
    CRYSTAL_CONFIG_FLAG_VSYNC_ENABLED_BIT = 0x1,
    /** @brief Configures the Crystal backend in a way that conserves power where possible. */
    CRYSTAL_CONFIG_FLAG_POWER_SAVING_BIT = 0x2,
} CrystalConfigFlagBits;

typedef UInt32 CrystalConfigFlags;

/** @brief The generic configuration for the crystal backend. */
typedef struct CrystalBackendConfig {
    /** @brief The name of the application */
    const char* ApplicationName;
    /** @brief Various configuration flags for crystal backend setup. */
    CrystalConfigFlags Flags;
} CrystalBackendConfig;

/**
 * @brief A generic "interface" for the backend. the Crystal backend
 * is what is responsible for making calls to the graphics API such as
 * Vulkan, OpenGL, or DirectX. Each of these should implement this interface.
 * The frontend only interacts via this structure and has no knowledge of
 * the way things actually work on the backend.
 */
typedef struct CrystalBackend {
    UInt64 FrameNumber;

    /**
     * @brief Initializes the backend.
     * 
     * @param Backend A pointer to the generic backend interface.
     * @param Config A pointer to configuration to be used when initializing the backend.
     * @param WindowRenderTargetCount A pointer to hold how many render targets are needed for renderpasses targeting the window.
     * @return True if initialized successfully; otherwise false.
     */
    Bool8 (*Initialize)(struct CrystalBackend* Backend, const CrystalBackendConfig* Config, UInt8* WindowRenderTargetCount);

    /**
     * @brief Shuts Crystal backend down.
     * 
     * @param Backend A pointer to the generic backend interface.
     */
    void (*Shutdown)(struct CrystalBackend* Backend);

    /**
     * @brief Handles window resizes.
     * 
     * @param Backend A pointer to the generic backend interface.
     * @param Width The new window width.
     * @param Height The new window height.
     */
    void (*Resized)(struct CrystalBackend* Backend, UInt16 Width, UInt16 Height);

    /**
     * @brief Performs setup routines required at the start of a frame.
     * @note A false result does not necessarily indicate failure. It can also specify that
     * the backend is simply not in a state capable of drawing a frame at the moment, and 
     * that it should be attempted again on the next loop. End frame does not need to (and
     * should not) be called if this is the case.
     * @param Backend A pointer to the generic backend interface.
     * @param DeltaTime The time in seconds since the last frame.
     * @return True if successful; otherwise false. 
     */
    Bool8 (*BeginFrame)(struct CrystalBackend* Backend, Float32 DeltaTime);

    /**
     * @brief Performs routines required to draw a frame, such as presentation. Should only be called
     * after a successful return of begin_frame.
     * 
     * @param Backend A pointer to the generic backend interface.
     * @param DeltaTime The time in seconds since the last frame.
     * @return True on success; otherwise false.
     */
    Bool8 (*EndFrame)(struct CrystalBackend* Backend, Float32 DeltaTime);

    /**
     * @brief Sets the renderer viewport to the given rectangle. Must be done within a renderpass.
     *
     * @param Rectangle The viewport rectangle to be set.
     */
    void (*ViewportSet)(Vec4 Rectangle);

    /**
     * @brief Resets the viewport to the default, which matches the application window.
     * Must be done within a renderpass.
     */
    void (*ViewportReset)();

    /**
     * @brief Sets the renderer scissor to the given rectangle. Must be done within a renderpass.
     *
     * @param Rectangle The scissor rectangle to be set.
     */
    void (*ScissorSet)(Vec4 Rectangle);

    /**
     * @brief Resets the scissor to the default, which matches the application window.
     * Must be done within a renderpass.
     */
    void (*ScissorReset)();

    /**
     * @brief Begins a renderpass with the given id.
     * 
     * @param Renderpass A pointer to the renderpass to begin.
     * @param Target A pointer to the render target to be used.
     * @return True on success; otherwise false.
     */
    Bool8 (*RenderpassBegin)(Renderpass* Renderpass, RenderTarget* Target);

    /**
     * @brief Ends a renderpass with the given id.
     * 
     * @param Renderpass A pointer to the renderpass to end.
     * @return True on success; otherwise false.
     */
    Bool8 (*RenderpassEnd)(Renderpass* Renderpass);

    /**
     * @brief Draws the given geometry. Should only be called inside a renderpass, within a frame.
     * 
     * @param Data A pointer to the render data of the geometry to be drawn.
     */
    void (*DrawGeometry)(GeometryRenderData* Data);

    /**
     * @brief Creates a Vulkan-specific texture, acquiring internal resources as needed.
     * 
     * @param Pixels The raw image data used for the texture.
     * @param Texture A pointer to the texture to hold the resources.
     */
    void (*TextureCreate)(const UInt8* Pixels, Texture* Texture);

    /**
     * @brief Destroys the given texture, releasing internal resources.
     * 
     * @param Texture A pointer to the texture to be destroyed.
     */
    void (*TextureDestroy)(struct Texture* Texture);

    /**
     * @brief Creates a new writeable texture with no data written to it.
     *
     * @param Texture A pointer to the texture to hold the resources.
     */
    void (*TextureCreateWriteable)(Texture* Texture);

    /**
     * @brief Resizes a texture. There is no check at this level to see if the
     * texture is writeable. Internal resources are destroyed and re-created at
     * the new resolution. Data is lost and would need to be reloaded.
     *
     * @param Texture A pointer to the texture to be resized.
     * @param Width The new width in pixels.
     * @param Height The new height in pixels.
     */
    void (*TextureResize)(Texture* Texture, UInt32 Width, UInt32 Height);

    /**
     * @brief Writes the given data to the provided texture.
     * NOTE: At this level, this can either be a writeable or non-writeable texture because
     * this also handles the initial texture load. The texture system itself should be
     * responsible for blocking write requests to non-writeable textures.
     *
     * @param Texture A pointer to the texture to be written to.
     * @param Offset The offset in bytes from the beginning of the data to be written.
     * @param Size The number of bytes to be written.
     * @param Pixels The raw image data to be written.
     */
    void (*TextureWriteData)(Texture* Texture, UInt32 Offset, UInt32 Size, const UInt8* Pixels);

    /**
     * @brief Reads the given data from the provided texture.
     *
     * @param Texture A pointer to the texture to be read from.
     * @param Offset The offset in bytes from the beginning of the data to be read.
     * @param Size The number of bytes to be read.
     * @param OutMemory A pointer to a block of memory to write the read data to.
     */
    void (*TextureReadData)(Texture* Texture, UInt32 Offset, UInt32 Size, void** OutMemory);

    /**
     * @brief Reads a pixel from the provided texture at the given x/y coordinate.
     *
     * @param Texture A pointer to the texture to be read from.
     * @param x The pixel x-coordinate.
     * @param y The pixel y-coordinate.
     * @param OutRGBA A pointer to an array of u8s to hold the pixel data (should be sizeof(UInt8) * 4)
     */
    void (*TextureReadPixel)(Texture* Texture, UInt32 x, UInt32 y, UInt8** OutRGBA);

    /**
     * @brief Creates Vulkan-specific internal resources for the given geometry using
     * the data provided.
     * 
     * @param Geometry A pointer to the geometry to be created.
     * @param VertexSize The size of a single vertex.
     * @param VertexCount The total number of vertices.
     * @param Vertices An array of vertices.
     * @param IndexSize The size of an individual index.
     * @param IndexCount The total number of indices.
     * @param Indices An array of indices.
     * @return True on success; otherwise false.
     */
    Bool8 (*CreateGeometry)(struct Geometry* Geometry, UInt32 VertexSize, UInt32 VertexCount, const void* Vertices, UInt32 IndexSize, UInt32 IndexCount, const void* Indices);

    /**
     * @brief Destroys the given geometry, releasing internal resources.
     * 
     * @param Geometry A pointer to the geometry to be destroyed.
     */
    void (*DestroyGeometry)(struct Geometry* Geometry);

   /**
     * @brief Creates internal shader resources using the provided parameters.
     * 
     * @param Shader A pointer to the shader.
     * @param Config A constant pointer to the shader config.
     * @param Renderpass A pointer to the renderpass to be associated with the shader.
     * @param StageCount The total number of stages.
     * @param StageFilenames An array of shader stage filenames to be loaded. Should align with stages array.
     * @param Stages A array of ShaderStages indicating what render stages (vertex, fragment, etc.) used in this shader.
     * @returns True on success; otherwise false.
     */
    Bool8 (*ShaderCreate)(struct Shader* Shader, const ShaderConfig* Config, Renderpass* Renderpass, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages);

    /**
     * @brief Destroys the given shader and releases any resources held by it.
     * @param ShaderID A pointer to the shader to be destroyed.
     */
    void (*ShaderDestroy)(struct Shader* Shader);

    /**
     * @brief Initializes a configured shader. Will be automatically destroyed if this step fails.
     * Must be done after CrystalShaderCreate().
     *
     * @param Shader A pointer to the shader to be initialized.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderInitialize)(struct Shader* Shader);

    /**
     * @brief Uses the given shader, activating it for updates to attributes, uniforms and such,
     * and for use in draw calls.
     *
     * @param Shader A pointer to the shader to be used.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderUse)(struct Shader* Shader);

    /**
     * @brief Binds global resources for use and updating.
     *
     * @param Shader A pointer to the shader whose globals are to be bound.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderBindGlobals)(struct Shader* Shader);

    /**
     * @brief Binds instance resources for use and updating.
     *
     * @param Shader A pointer to the shader whose instance resources are to be bound.
     * @param InstanceID The identifier of the instance to be bound.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderBindInstance)(struct Shader* Shader, UInt32 InstanceID);

    /**
     * @brief Applies global data to the uniform buffer.
     *
     * @param Shader A pointer to the shader to apply the global data for.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderApplyGlobals)(struct Shader* Shader);

    /**
     * @brief Applies data for the currently bound instance.
     *
     * @param Shader A pointer to the shader to apply the instance data for.
     * @param NeedsUpdate Indicates Indicates if the shader uniforms need to be updated or just bound.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderApplyInstance)(struct Shader* Shader, Bool8 NeedsUpdate);

    /**
     * @brief Acquires internal instance-level resources and provides an instance id.
     *
     * @param Shader A pointer to the shader to acquire resources from.
     * @param InstanceID A pointer to hold the new instance identifier.
     * @param Maps An array of pointers to texture maps. Must be one map per instance texture.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderAcquireInstanceResources)(struct Shader* Shader, TextureMap** Maps, UInt32* InstanceID);

    /**
     * @brief Releases internal instance-level resources for the given instance id.
     *
     * @param Shader A pointer to the shader to release resources from.
     * @param InstanceID The instance identifier whose resources are to be released.
     * @return True on success; otherwise false.
     */
    Bool8 (*ShaderReleaseInstanceResources)(struct Shader* Shader, UInt32 InstanceID);
    Bool8 (*ShaderSetSampler)(struct Shader* Shader, UInt32 Location, Texture* Texture);

    /**
     * @brief Sets the uniform of the given shader to the provided value.
     * 
     * @param Shader A pointer to the shader.
     * @param Uniform A constant pointer to the uniform.
     * @param Value A pointer to the value to be set.
     * @return Bool8 True on success; otherwise false.
     */
    Bool8 (*ShaderSetUniform)(struct Shader* Shader, struct ShaderUniform* Uniform, const void* Value);

    /**
     * @brief Acquires internal resources for the given texture map.
     * 
     * @param Map A pointer to the texture map to obtain resources for.
     * @return True on success; otherwise false.
     */
    Bool8 (*TextureMapAcquireResources)(struct TextureMap* Map);

    /**
     * @brief Releases internal resources for the given texture map.
     * 
     * @param Map A pointer to the texture map to release resources from.
     */
    void (*TextureMapReleaseResources)(struct TextureMap* Map);

    /**
     * @brief Creates a new render target using the provided data.
     *
     * @param AttachmentCount The number of attachments.
     * @param Attachments An array of attachments.
     * @param Renderpass A pointer to the renderpass the render target is associated with.
     * @param Width The width of the render target in pixels.
     * @param Height The height of the render target in pixels.
     * @param Target A pointer to hold the newly created render target.
     */
    Bool8 (*RenderTargetCreate)(UInt8 AttachmentCount, RenderTargetAttachment* Attachments, Renderpass* Renderpass, UInt32 Width, UInt32 Height, RenderTarget* Target);

    /**
     * @brief Destroys the provided render target.
     *
     * @param Target A pointer to the render target to be destroyed.
     * @param FreeInternalMemory Indicates if internal memory should be freed.
     */
    void (*RenderTargetDestroy)(RenderTarget* Target, Bool8 FreeInternalMemory);

    /**
     * @brief Creates a new renderpass.
     *
     * @param Config A constant pointer to the configuration to be used when creating the renderpass.
     * @param Renderpass A pointer to the generic renderpass.
     */
    Bool8 (*RenderpassCreate)(const RenderpassConfig* Config, Renderpass* Renderpass);

    /**
     * @brief Destroys the given renderpass.
     *
     * @param Renderpass A pointer to the renderpass to be destroyed.
     */
    void (*RenderpassDestroy)(Renderpass* Renderpass);

    /**
     * @brief Attempts to get the window render target at the given index.
     *
     * @param Index The index of the attachment to get. Must be within the range of window render target count.
     * @return A pointer to a texture attachment if successful; otherwise 0.
     */
    Texture* (*WindowAttachmentGet)(UInt8 Index);

    /**
     * @brief Returns a pointer to the main depth texture target.
     * @param Index The index of the attachment to get. Must be within the range of window render target count.
     * @return A pointer to a texture attachment if successful; otherwise 0.
     */
    Texture* (*DepthAttachmentGet)(UInt8 Index);

    /**
     * @brief Returns the current window attachment index.
     */
    UInt8 (*WindowAttachmentIndexGet)();

    /**
     * @brief Returns the number of attachments required for window-based render targets.
     */
    UInt8 (*WindowAttachmentCountGet)();

    /**
     * @brief Indicates if Crystal is capable of multi-threading.
     */
    Bool8 (*IsMultithreaded)();

    /**
     * @brief Indicates if the provided flag is enabled. If multiple
     * flags are passed, all must be set for this to return true.
     *
     * @param Flag The flag to be checked.
     * @return True if the flag(s) set; otherwise false.
     */
    Bool8 (*FlagEnabled)(CrystalConfigFlags Flag);

    /**
     * @brief Sets whether the included flag(s) are enabled or not. If multiple flags
     * are passed, multiple are set at once.
     *
     * @param Flag The flag to be checked.
     * @param Enabled Indicates whether or not to enable the flag(s).
     */
    void (*FlagSetEnabled)(CrystalConfigFlags Flag, Bool8 Enabled);

    /**
     * @brief Creates and assigns the renderer-backend-specific buffer.
     *
     * @param Buffer A pointer to create the internal buffer for.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferCreateInternal)(Renderbuffer* Buffer);

    /**
     * @brief Destroys the given buffer.
     *
     * @param Buffer A pointer to the buffer to be destroyed.
     */
    void (*RenderbufferDestroyInternal)(Renderbuffer* Buffer);

    /**
     * @brief Binds the given buffer at the provided offset.
     *
     * @param Buffer A pointer to the buffer to bind.
     * @param Offset The offset in bytes from the beginning of the buffer.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferBind)(Renderbuffer* Buffer, UInt64 Offset);

    /**
     * @brief Unbinds the given buffer.
     *
     * @param Buffer A pointer to the buffer to be unbound.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferUnbind)(Renderbuffer* Buffer);

    /**
     * @brief Maps memory from the given buffer in the provided range to a block of memory and returns it.
     * This memory should be considered invalid once unmapped.
     * @param Buffer A pointer to the buffer to map.
     * @param Offset The number of bytes from the beginning of the buffer to map.
     * @param Size The amount of memory in the buffer to map.
     * @returns A mapped block of memory. Freed and invalid once unmapped.
     */
    void* (*RenderbufferMapMemory)(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);

    /**
     * @brief Unmaps memory from the given buffer in the provided range to a block of memory.
     * This memory should be considered invalid once unmapped.
     * @param Buffer A pointer to the buffer to unmap.
     * @param Offset The number of bytes from the beginning of the buffer to unmap.
     * @param Size The amount of memory in the buffer to unmap.
     */
    void (*RenderbufferUnmapMemory)(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);

    /**
     * @brief Flushes buffer memory at the given range. Should be done after a write.
     * @param Buffer A pointer to the buffer to unmap.
     * @param Offset The number of bytes from the beginning of the buffer to flush.
     * @param Size The amount of memory in the buffer to flush.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferFlush)(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size);

    /**
     * @brief Reads memory from the provided buffer at the given range to the output variable.
     * @param Buffer A pointer to the buffer to read from.
     * @param Offset The number of bytes from the beginning of the buffer to read.
     * @param Size The amount of memory in the buffer to read.
     * @param OutMemory A pointer to a block of memory to read to. Must be of appropriate size.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferRead)(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, void** OutMemory);

    /**
     * @brief Resizes the given buffer to NewTotalSize. NewTotalSize must be
     * greater than the current buffer size. Data from the old internal buffer is copied
     * over.
     *
     * @param Buffer A pointer to the buffer to be resized.
     * @param NewTotalSize The new size in bytes. Must be larger than the current size.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferResize)(Renderbuffer* Buffer, UInt64 NewTotalSize);

    /**
     * @brief Loads provided data into the specified rage of the given buffer.
     *
     * @param Buffer A pointer to the buffer to load data into.
     * @param Offset The offset in bytes from the beginning of the buffer.
     * @param Size The size of the data in bytes to be loaded.
     * @param Data The data to be loaded.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferLoadRange)(Renderbuffer* Buffer, UInt64 Offset, UInt64 Size, const void* Data);

    /**
     * @brief Copies data in the specified rage fron the source to the destination buffer.
     *
     * @param Source A pointer to the source buffer to copy data from.
     * @param SourceOffset The offset in bytes from the beginning of the source buffer.
     * @param Dest A pointer to the destination buffer to copy data to.
     * @param DestOffset The offset in bytes from the beginning of the destination buffer.
     * @param Size The size of the data in bytes to be copied.
     * @returns True on success; otherwise false.
     */
    Bool8 (*RenderbufferCopyRange)(Renderbuffer* Source, UInt64 SourceOffset, Renderbuffer* Dest, UInt64 DestOffset, UInt64 Size);

    /**
     * @brief Attempts to draw the contents of the provided buffer at the given offset
     * and element count. Only meant for use with vertex and index buffers.
     *
     * @param Buffer A pointer to the buffer to be drawn.
     * @param Offset The offset in bytes from the beginning of the buffer.
     * @param ElementCount The number of elements to be drawn.
     * @param BindOnly Only binds the buffer, but does not call draw.
     * @return True on success; otherwise false.
     */
    Bool8 (*RenderbufferDraw)(Renderbuffer* Buffer, UInt64 Offset, UInt32 ElementCount, Bool8 BindOnly);

} CrystalBackend;

/** @brief Known render view types, which have logic associated with them. */
typedef enum RenderViewKnownType {
    /** @brief A view which only renders objects with *no* transparency. */
    RENDERER_VIEW_KNOWN_TYPE_WORLD = 0x01,
    /** @brief A view which only renders UI objects. */
    RENDERER_VIEW_KNOWN_TYPE_UI = 0x02,
    /** @brief A view which only renders UI objects. */
    RENDERER_VIEW_KNOWN_TYPE_SKYBOX = 0x03,
    /** @brief A view which only renders UI and World objects to be picked. */
    RENDERER_VIEW_KNOWN_TYPE_PICK = 0x04
} RenderViewKnownType;

/** @brief Known view matrix sources. */
typedef enum RenderViewViewMatrixSource {
    RENDER_VIEW_VIEW_MATRIX_SOURCE_SCENE_CAMERA = 0x01,
    RENDER_VIEW_VIEW_MATRIX_SOURCE_UI_CAMERA = 0x02,
    RENDER_VIEW_VIEW_MATRIX_SOURCE_LIGHT_CAMERA = 0x03,
} RenderViewViewMatrixSource;

/** @brief Known projection matrix sources. */
typedef enum RenderViewProjectionMatrixSource {
    RENDER_VIEW_PROJECTION_MATRIX_SOURCE_DEFAULT_PERSPECTIVE = 0x01,
    RENDER_VIEW_PROJECTION_MATRIX_SOURCE_DEFAULT_ORTHOGRAPHIC = 0x02,
} RenderViewProjectionMatrixSource;

/**
 * @brief The configuration of a render view.
 * Used as a serialization target.
 */
typedef struct RenderViewConfig {
    /** @brief The name of the view. */
    const char* Name;

    /**
     * @brief The name of a custom shader to be used
     * instead of the view's default. Must be 0 if
     * not used.
     */
    const char* CustomShaderName;
    /** @brief The width of the view. Set to 0 for 100% width. */
    UInt16 Width;
    /** @brief The height of the view. Set to 0 for 100% height. */
    UInt16 Height;
    /** @brief The known type of the view. Used to associate with view logic. */
    RenderViewKnownType Type;
    /** @brief The source of the view matrix. */
    RenderViewViewMatrixSource ViewMatrixSource;
    /** @brief The source of the projection matrix. */
    RenderViewProjectionMatrixSource ProjectionMatrixSource;
    /** @brief The number of renderpasses used in this view. */
    UInt8 RenderpassCount;
    /** @brief The configuration of renderpasses used in this view. */
    RenderpassConfig* Renderpasses;
} RenderViewConfig;

struct RenderViewPacket;
struct LinearAllocator;

/**
 * @brief A render view instance, responsible for the generation
 * of view packets based on internal logic and given config.
 */
typedef struct RenderView {
    /** @brief The unique identifier of this view. */
    UInt16 ID;
    /** @brief The name of the view. */
    const char* Name;
    /** @brief The current width of this view. */
    UInt16 Width;
    /** @brief The current height of this view. */
    UInt16 Height;
    /** @brief The known type of this view. */
    RenderViewKnownType Type;

    /** @brief The number of renderpasses used by this view. */
    UInt8 RenderpassCount;
    /** @brief An array of renderpasses used by this view. */
    Renderpass* Renderpasses;

    /** @brief The name of the custom shader used by this view, if there is one. */
    const char* CustomShaderName;
    /** @brief The internal, view-specific data for this view. */
    void* InternalData;

    /**
     * @brief A pointer to a function to be called when this view is created.
     *
     * @param Self A pointer to the view being created.
     * @return True on success; otherwise false.
     */
    Bool8 (*OnCreate)(struct RenderView* Self);
    /**
     * @brief A pointer to a function to be called when this view is destroyed.
     *
     * @param Self A pointer to the view being destroyed.
     */
    void (*OnDestroy)(struct RenderView* Self);

    /**
     * @brief A pointer to a function to be called when the owner of this view (such
     * as the window) is resized.
     *
     * @param Self A pointer to the view being resized.
     * @param Width The new width in pixels.
     * @param Height The new height in pixels.
     */
    void (*OnResize)(struct RenderView* Self, UInt32 Width, UInt32 Height);

    /**
     * @brief Builds a render view packet using the provided view and meshes.
     *
     * @param Self A pointer to the view to use.
     * @param FrameAllocator A frame allocator used this frame when building the packet.
     * @param Data Freeform data used to build the packet.
     * @param Packet A pointer to hold the generated packet.
     * @return True on success; otherwise false.
     */
    Bool8 (*OnBuildPacket)(const struct RenderView* Self, struct LinearAllocator* FrameAllocator, void* Data, struct RenderViewPacket* OutPacket);

    /**
     * @brief Destroys the provided render view packet.
     * @param Self A pointer to the view to use.
     * @param Packet A pointer to the packet to be destroyed.
     */
    void (*OnDestroyPacket)(const struct RenderView* Self, struct RenderViewPacket* Packet);

    /**
     * @brief Uses the given view and packet to render the contents therein.
     *
     * @param Self A pointer to the view to use.
     * @param Packet A pointer to the packet whose data is to be rendered.
     * @param FrameNumber The current renderer frame number, typically used for data synchronization.
     * @param RenderTargetIndex The current render target index for renderers that use multiple render targets at once (i.e. Vulkan).
     * @return True on success; otherwise false.
     */
    Bool8 (*OnRender)(const struct RenderView* Self, const struct RenderViewPacket* Packet, UInt64 FrameNumber, UInt64 RenderTargetIndex);

    /**
     * @brief Regenerates the resources for the given attachment at the provided renderpass index.
     * 
     * @param Self A pointer to the view to use.
     * @param RenderpassIndex The index of the renderpass to generate for.
     * @param Attachment A pointer to the attachment whose resources are to be regenerated.
     * @return True on success; otherwise false.
     */
    Bool8 (*RegenerateAttachmentTarget)(struct RenderView* Self, UInt32 RenderpassIndex, struct RenderTargetAttachment* Attachment);
} RenderView;

/**
 * @brief A packet for and generated by a render view, which contains
 * data about what is to be rendered.
 */
typedef struct RenderViewPacket {
    /** @brief A constant pointer to the view this packet is associated with. */
    const RenderView* View;
    /** @brief The current view matrix. */
    Mat4 ViewMatrix;
    /** @brief The current projection matrix. */
    Mat4 ProjectionMatrix;
    /** @brief The current view position, if applicable. */
    Vec3 ViewPosition;
    /** @brief The current scene ambient color, if applicable. */
    Vec4 AmbientColor;
    /** @brief The number of geometries to be drawn. */
    UInt32 GeometryCount;
    /** @brief The geometries to be drawn. */
    GeometryRenderData* Geometries;
    /** @brief The name of the custom shader to use, if applicable. Otherwise 0. */
    const char* CustomShaderName;
    /** @brief Holds a pointer to freeform data, typically understood both by the object and consuming view. */
    void* ExtendedData;
} RenderViewPacket;

typedef struct MeshPacketData {
    UInt32 MeshCount;
    Mesh** Meshes;
} MeshPacketData;

struct UIText;
typedef struct UIPacketData {
    MeshPacketData MeshData;
    // TODO: temp
    UInt32 TextCount;
    struct UIText** Texts;
} UIPacketData;

typedef struct PickPacketData {
    // Copy of frame data vector ptr
    GeometryRenderData* WorldGeometryData;
    MeshPacketData UIMeshData;
    UInt32 UIGeometryCount;
    // TODO: temp
    UInt32 TextCount;
    struct UIText** Texts;
} PickPacketData;

struct Skybox;

typedef struct SkyboxPacketData {
    struct Skybox* Skybox;
} SkyboxPacketData;

/**
 * @brief A structure which is generated by the application and sent once
 * to the renderer to render a given frame. Consists of any data required,
 * such as delta time and a collection of views to be rendered.
 */
typedef struct RenderPacket {
    Float32 DeltaTime;

    /** The number of views to be rendered. */
    UInt16 ViewCount;
    /** An array of views to be rendered. */
    RenderViewPacket* Views;
} RenderPacket;