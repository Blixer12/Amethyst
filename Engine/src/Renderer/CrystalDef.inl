#pragma once

#include "Defines.h"
#include "Math/MathDef.h"
#include "Resources/ResourceDef.h"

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

typedef enum BuiltinRenderpass {
    BUILTIN_RENDERPASS_WORLD = 0x01,
    BUILTIN_RENDERPASS_UI = 0x02
} BuiltinRenderpass; 

typedef enum RendererDebugViewMode {
    RENDERER_VIEW_MODE_DEFAULT = 0,
    RENDERER_VIEW_MODE_LIGHTING = 1,
    RENDERER_VIEW_MODE_NORMALS = 2
} RendererDebugViewMode;

/**
 * @brief A generic "interface" for the backend. Crystal backend
 * is what is responsible for making calls to the graphics API such as
 * Vulkan, OpenGL or DirectX. Each of these should implement this interface.
 * The frontend only interacts via this structure and has no knowledge of
 * the way things actually work on the backend.
 */
typedef struct CrystalBackend {
    UInt32 FrameNumber;

    /**
     * @brief Initializes the backend.
     * 
     * @param Backend A pointer to the generic backend interface.
     * @param AppName The name of the application.
     * @return True if initialized successfully; otherwise false.
     */
    Bool8 (*Initialize)(struct CrystalBackend* Backend, const char* AppName);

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
     * @param Backend A pointer to the generic backend interface.
     * @param RenderpassID The identifier of the renderpass to begin.
     * @return True on success; otherwise false.
     */
    Bool8 (*BeginRenderpass)(struct CrystalBackend* Backend, UInt8 RenderpassID);

    /**
     * @brief Ends a renderpass with the given id.
     * 
     * @param Backend A pointer to the generic backend interface.
     * @param RenderpassID The identifier of the renderpass to end.
     * @return True on success; otherwise false.
     */
    Bool8 (*EndRenderpass)(struct CrystalBackend* Backend, UInt8 RenderpassID);


    /**
     * @brief Draws the given geometry. Should only be called inside a renderpass, within a frame.
     * 
     * @param Data The render data of the geometry to be drawn.
     */
    void (*DrawGeometry)(GeometryRenderData Data);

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
     * @param RenderpassID The identifier of the renderpass to be associated with the shader.
     * @param StageCount The total number of stages.
     * @param StageFilenames An array of shader stage filenames to be loaded. Should align with stages array.
     * @param Stages A array of ShaderStages indicating what render stages (vertex, fragment, etc.) used in this shader.
     * @returns True on success; otherwise false.
     */
    Bool8 (*ShaderCreate)(struct Shader* Shader, UInt8 RenderpassID, UInt8 StageCount, const char** StageFilenames, ShaderStage* Stages);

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
     * @param Shader A ponter to the shader.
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
} CrystalBackend;

typedef struct RenderPacket {
    Float32 DeltaTime;

    UInt32 GeometryCount;
    GeometryRenderData* Geometries;

    UInt32 UIGeometryCount;
    GeometryRenderData* UIGeometries;
} RenderPacket;