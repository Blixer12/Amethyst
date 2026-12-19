#pragma once

#include "Defines.h"
#include "Math/MathDef.h"
#include "Resources/ResourceDef.h"

constexpr char BuiltinShaderNameSkybox[] = "Shader.Builtin.Skybox";
constexpr char BuiltinShaderNameMaterial[] = "Shader.Builtin.Material";
constexpr char BuiltinShaderNameUI[] = "Shader.Builtin.UI";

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
} GeometryRenderData;

typedef enum RendererDebugViewMode {
    RENDERER_VIEW_MODE_DEFAULT = 0,
    RENDERER_VIEW_MODE_LIGHTING = 1,
    RENDERER_VIEW_MODE_NORMALS = 2
} RendererDebugViewMode;

/** @brief Represents a render target, which is used for rendering to a texture or set of textures. */
typedef struct RenderTarget {
    /** @brief Indicates if this render target should be updated on window resize. */
    Bool8 SyncToWindowSize;
    /** @brief The number of attachments */
    UInt8 AttachmentCount;
    /** @brief An array of attachments (pointers to textures). */
    struct Texture** Attachments;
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
    /** @brief The name of the previous renderpass. */
    const char* PreviousName;
    /** @brief The name of the next renderpass. */
    const char* NextName;
    /** @brief The current render area of the renderpass. */
    Vec4 RenderArea;
    /** @brief The clear color used for this renderpass. */
    Vec4 ClearColor;

    /** @brief The clear flags for this renderpass. */
    UInt8 ClearFlags;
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

/** @brief The generic configuration for a renderer backend. */
typedef struct RendererBackendConfig {
    /** @brief The name of the application */
    const char* ApplicationName;
    /** @brief The number of pointers to renderpasses. */
    UInt16 RenderpassCount;
    /** @brief An array configurations for renderpasses. Will be initialized on the backend automatically. */
    RenderpassConfig* RenderpassConfigs;
    /** @brief A callback that will be made when the backend requires a refresh/regeneration of the render targets. */
    void (*OnRenderTargetRefreshRequired)();
} RendererBackendConfig;

/**
 * @brief A generic "interface" for the backend. the Crystal backend
 * is what is responsible for making calls to the graphics API such as
 * Vulkan, OpenGL or DirectX. Each of these should implement this interface.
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
    Bool8 (*Initialize)(struct CrystalBackend* Backend, const RendererBackendConfig* Config, UInt8* WindowRenderTargetCount);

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
     * @brief Obtains a pointer to a renderpass using the provided name.
     *
     * @param Name The renderpass name.
     * @return A pointer to a renderpass, if found; otherwise 0.
     */
    Renderpass* (*RenderpassGet)(const char* Name);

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
     * @return b8 True on success; otherwise false.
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
     * @param AttachmentCount The number of attachments (texture pointers).
     * @param Attachments An array of attachments (texture pointers).
     * @param Renderpass A pointer to the renderpass the render target is associated with.
     * @param Width The width of the render target in pixels.
     * @param Height The height of the render target in pixels.
     * @param Target A pointer to hold the newly created render target.
     */
    void (*RenderTargetCreate)(UInt8 AttachmentCount, Texture** Attachments, Renderpass* Renderpass, UInt32 Width, UInt32 Height, RenderTarget* Target);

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
     * @param Renderpass A pointer to the generic renderpass.
     * @param Depth The depth clear amount.
     * @param Stencil The stencil clear value.
     * @param ClearFlags The combined clear flags indicating what kind of clear should take place.
     * @param HasPreviousPass Indicates if there is a previous renderpass.
     * @param HasNextPass Indicates if there is a next renderpass.
     */
    void (*RenderpassCreate)(Renderpass* Renderpass, Float32 Depth, UInt32 Stencil, Bool8 HasPreviousPass, Bool8 HasNextPass);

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
     */
    Texture* (*DepthAttachmentGet)();

    /**
     * @brief Returns the current window attachment index.
     */
    UInt8 (*WindowAttachmentIndexGet)();

    /**
     * @brief Indicates if the renderer is capable of multi-threading.
     */
    Bool8 (*IsMultithreaded)();

} CrystalBackend;

/** @brief Known render view types, which have logic associated with them. */
typedef enum RenderViewKnownType {
    /** @brief A view which only renders objects with *no* transparency. */
    RENDERER_VIEW_KNOWN_TYPE_WORLD = 0x01,
    /** @brief A view which only renders UI objects. */
    RENDERER_VIEW_KNOWN_TYPE_UI = 0x02,
    /** @brief A view which only renders UI objects. */
    RENDERER_VIEW_KNOWN_TYPE_SKYBOX = 0x03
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

/** @brief configuration for a renderpass to be associated with a view */
typedef struct RenderViewPassConfig {
    const char* Name;
} RenderViewPassConfig;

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
    RenderViewPassConfig* Renderpasses;
} RenderViewConfig;

struct RenderViewPacket;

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
    /** @brief An array of pointers to renderpasses used by this view. */
    Renderpass** Renderpasses;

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
     * @param Data Freeform data used to build the packet.
     * @param Packet A pointer to hold the generated packet.
     * @return True on success; otherwise false.
     */
    Bool8 (*OnBuildPacket)(const struct RenderView* Self, void* Data, struct RenderViewPacket* Packet);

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

typedef struct SkyboxPacketData {
    Skybox* Skybox;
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