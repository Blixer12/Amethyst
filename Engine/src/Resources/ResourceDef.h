/**
 * @file ResourceDef.h
 * @author Blixer12
 * @brief This file contains the types for common resources the engine uses.
 * 
 * @version 1.0
 * @date 2026-10-11
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Defines.h"
#include "Math/MathDef.h"

/** @brief Pre-defined resource types. */
typedef enum ResourceType {
    /** @brief Text resource type. */
    RESOURCE_TYPE_TEXT,
    /** @brief Binary resource type. */
    RESOURCE_TYPE_BINARY,
    /** @brief Image resource type. */
    RESOURCE_TYPE_IMAGE,
    /** @brief Material resource type. */
    RESOURCE_TYPE_MATERIAL,
    /** @brief Shader resource type (or more accurately shader config). */
    RESOURCE_TYPE_SHADER,
    /** @brief Static Mesh resource type. */
    RESOURCE_TYPE_MESH,
    /** @brief Bitmap font resource type. */
    RESOURCE_TYPE_BITMAP_FONT,
    /** @brief System font resource type. */
    RESOURCE_TYPE_SYSTEM_FONT,
     /** @brief Custom resource type. Used by loaders outside the core engine. (e.g plugin data) */
    RESOURCE_TYPE_CUSTOM
} ResourceType;

/** @brief A magic number indicating the file as a Amethyst binary file. */
#define RESOURCE_MAGIC 0xdecafbad // WE hate decaf

/**
 * @brief The header data for binary resource types.
 */
typedef struct ResourceHeader {
    /** @brief A magic number indicating the file as a Amethyst binary file. */
    UInt32 MagicNumber;
    /** @brief The resource type. Maps to the enum ResourceType. */
    UInt8 ResourceType;
    /** @brief The format version this resource uses. */
    UInt8 Version;
    /** @brief Reserved for future header data.. */
    UInt64 Reserved;
} ResourceHeader;

/**
 * @brief A generic structure for a resource. All resource loaders
 * load data into these.
 */
typedef struct Resource {
    /** @brief The identifier of the loader which handles this resource */
    UInt32 LoaderID;
    /** @brief The name of the resource. */
    const char* Name;
    /** @brief The full file path of the resource. */
    char* FullPath;
    /** @brief The size of the resource data in bytes. */
    UInt64 DataSize;
    /** @brief The resource data. */
    void* Data;
} Resource;

//-----------
// Textures
//-----------

/**
 * @brief The maximum length of a texture name.
 */
constexpr UInt32 TextureNameMaxLength = 256;

typedef enum TextureFlag {
    /** @brief Indicates if the texture has transparency. */
    TEXTURE_FLAG_HAS_TRANSPARENCY = 0x1,
    /** @brief Indicates if the texture can be written (rendered) to. */
    TEXTURE_FLAG_IS_WRITEABLE = 0x2,
    /** @brief Indicates if the texture was created via wrapping vs traditional creation. */
    TEXTURE_FLAG_IS_WRAPPED = 0x4,
    /** @brief Indicates the texture is a depth texture. */
    TEXTURE_FLAG_DEPTH = 0x8
} TextureFlag;

/** @brief Holds bit flags for textures.. */
typedef UInt8 TextureFlagBits;

/**
 * @brief Represents various types of textures.
 */
typedef enum TextureType {
    /** @brief A standard two-dimensional texture. */
    TEXTURE_TYPE_2D,
    /** @brief A cube texture, used for cubemaps. */
    TEXTURE_TYPE_CUBE
} TextureType;

/**
 * @brief A structure to hold image resource data. 
 */
typedef struct ImageResourceData {
    /** @brief The number of channels. (Like RGBA) */
    UInt8 ChannelCount;
    /** @brief The width of the image. */
    UInt32 Width;
    /** @brief The height of the image. */
    UInt32 Height;
    /** @brief The pixel data of the image. */
    UInt8* Pixels;
} ImageResourceData;

/** @brief Parameters used when loading an image. */
typedef struct ImageResourceParams {
    /** @brief Indicates if the image should be flipped on the y-axis when loaded. */
    Bool8 FlipY;
} ImageResourceParams;

/** @brief Determines face culling mode during rendering. */
typedef enum FaceCullMode {
    /** @brief No faces are culled. */
    FACE_CULL_MODE_NONE = 0x0,
    /** @brief Only front faces are culled. */
    FACE_CULL_MODE_FRONT = 0x1,
    /** @brief Only back faces are culled. */
    FACE_CULL_MODE_BACK = 0x2,
    /** @brief Both front and back faces are culled. */
    FACE_CULL_MODE_FRONT_AND_BACK = 0x3
} FaceCullMode;

/**
 * @brief Represents a texture.
 */
typedef struct Texture {
    /** @brief The unique texture identifier. */
    UInt32 ID;
    /** @brief The texture type. */
    TextureType Type;
    /** @brief The texture width. */
    UInt32 Width;
    /** @brief The texture height. */
    UInt32 Height;
    /** @brief The number of channels in the texture. */
    UInt8 ChannelCount;
    /** @brief Holds various flags for this texture. */
    TextureFlagBits Flags;
    /** @brief The texture generation. Incremented every time the data is reloaded. */
    UInt32 Generation;
    /** @brief The texture name. */
    char Name[TextureNameMaxLength];
    /** @brief The raw texture data (pixels). */
    void* InternalData;
} Texture;

/** @brief A collection of texture uses identified by the Enumeration */
typedef enum TextureUse {
    /** @brief An unknown use. This is default, but should never actually be used. */
    TEXTURE_USE_UNKNOWN = 0x00,
    /** @brief The texture is used as a diffuse map. */
    TEXTURE_USE_MAP_DIFFUSE = 0x01,
    /** @brief The texture is used as a specular map. */
    TEXTURE_USE_MAP_SPECULAR = 0x02,
    /** @brief The texture is used as a normal map. */
    TEXTURE_USE_MAP_NORMAL = 0x03,
    /** @brief The texture is used as a cube map. */
    TEXTURE_USE_MAP_CUBEMAP = 0x04,
} TextureUse;

/** @brief Represents supported texture filtering modes. */
typedef enum TextureFilter {
    /** @brief Nearest-neighbor filtering. */
    TEXTURE_FILTER_MODE_NEAREST = 0x0,
    /** @brief Linear (i.e. bilinear) filtering.*/
    TEXTURE_FILTER_MODE_LINEAR = 0x1
} TextureFilter;

typedef enum TextureRepeat {
    TEXTURE_REPEAT_REPEAT = 0x1,
    TEXTURE_REPEAT_MIRRORED_REPEAT = 0x2,
    TEXTURE_REPEAT_CLAMP_TO_EDGE = 0x3,
    TEXTURE_REPEAT_CLAMP_TO_BORDER = 0x4
} TextureRepeat;

/**
 * @brief A structure which maps a texture, use and
 * other properties.
 */
typedef struct TextureMap {
    /** @brief A pointer to a texture. */
    Texture* Texture;
    /** @brief The use of the texture */
    TextureUse Use;
    /** @brief Texture filtering mode for minification. */
    TextureFilter FilterMinify;
    /** @brief Texture filtering mode for magnification. */
    TextureFilter FilterMagnify;
    /** @brief The repeat mode on the U axis (or X, or S) */
    TextureRepeat RepeatU;
    /** @brief The repeat mode on the V axis (or Y, or T) */
    TextureRepeat RepeatV;
    /** @brief The repeat mode on the W axis (or Z, or U) */
    TextureRepeat RepeatW;
    /** @brief A pointer to internal, render API-specific data. Typically the internal sampler. */
    void* InternalData;
} TextureMap;

typedef struct FontGlyph {
    Int32 Codepoint;
    UInt16 X;
    UInt16 Y;
    UInt16 Width;
    UInt16 Height;
    Int16 XOffset;
    Int16 YOffset;
    Int16 XAdvance;
    UInt8 PageID;
} FontGlyph;

typedef struct FontKerning {
    Int32 Codepoint0;
    Int32 Codepoint1;
    Int16 Amount;
} FontKerning;

typedef enum FontType {
    FONT_TYPE_BITMAP,
    FONT_TYPE_SYSTEM
} FontType;

typedef struct FontData {
    FontType Type;
    char Face[256];
    UInt32 Size;
    Int32 LineHeight;
    Int32 Baseline;
    Int32 AtlasSizeX;
    Int32 AtlasSizeY;
    TextureMap Atlas;
    UInt32 GlyphCount;
    FontGlyph* Glyphs;
    UInt32 KerningCount;
    FontKerning* Kernings;
    Float32 TabXAdvance;
    UInt32 InternalDataSize;
    void* InternalData;
} FontData;

typedef struct BitmapFontPage {
    Int8 ID;
    char File[256];
} BitmapFontPage;

typedef struct BitmapFontResourceData {
    FontData Font;
    UInt32 PageCount;
    BitmapFontPage* Pages;
} BitmapFontResourceData;

typedef struct SystemFontFace {
    char Name[256];
} SystemFontFace;

typedef struct SystemFontResourceData {
    // Vector
    SystemFontFace* Fonts;
    UInt64 BinarySize;
    void* FontBinary;
} SystemFontResourceData;

//-----------
// Materials
//-----------

/** @brief The maximum length of a material name. */
constexpr UInt32 MaterialNameMaxLength = 256;

/**
 * @brief Material configuration typically loaded from
 * a file or created in code to load a material from.
 */
typedef struct MaterialConfig {
    /** @brief The name of the material. */
    char Name[MaterialNameMaxLength];
    /** @brief The material type. */
    char* ShaderName;
    /** @brief Indicates if the material should be automatically released when no references to it remain. */
    Bool8 AutoRelease;
    /** @brief The Base color of the material. */
    Vec4 BaseColor;
    /** @brief The shininess of the material */
    Float32 Shininess;
    /** @brief The Base color map name. */
    char BaseColorMapName[TextureNameMaxLength];
    /** @brief The Specular map name */
    char SpecularMapName[TextureNameMaxLength];
    /** @brief The normal map name */
    char NormalMapName[TextureNameMaxLength];
} MaterialConfig;

/**
 * @brief A material, which represents various properties
 * of a surface in the world such as texture, color,
 * bumpiness, shininess and more.
 */
typedef struct Material {
    /** @brief The material id. */
    UInt32 ID;
    /** @brief The internal material id. Used by the renderer backend to map to internal resources. */
    UInt32 InternalID;
    /** @brief The material generation. Incremented every time the material is changed. */
    UInt32 Generation;
    /** @brief The material name. */
    char Name[MaterialNameMaxLength];
    /** @brief The Base color */
    Vec4 BaseColor;
    /** @brief The material shininess, determines how concetrated the specular lighting is. */
    Float32 Shininess;

    /** @brief The Base color texture map */
    TextureMap BaseColorMap;
    /** @brief The specular texture map */
    TextureMap SpecularMap;
    /** @brief The normal texture map */
    TextureMap NormalMap;

    /** @brief The material shader. */
    UInt32 ShaderID;

    /** @brief Synced to the renderer's current frame number when the material has been applied that frame. */
    UInt32 RenderFrameNumber;
} Material;

//-----------
// Geometry
//-----------

/** @brief The maximum length of a geometry name. */
constexpr UInt32 GeometryNameMaxLength = 256;

/**
 * @brief Represents actual geometry in the world
 * typically (but not always, depending on use) paired with a material
 */
typedef struct Geometry {
    /** @brief The geometry identifier. */
    UInt32 ID;
    /** @brief The internal geometry identifier, used by the renderer backend to map to internal resources. */
    UInt32 InternalID;
    /** @brief The geometry generation. Incremented every time the geometry changes. */
    UInt16 Generation;
    /** @brief The center of the geometry in local coordinates. */
    Vec3 Center;
    /** @brief The extents of the geometry in local coordinates. */
    Extents3D Extents;
    /** @brief The geometry name. */
    char Name[GeometryNameMaxLength];
    /** @brief A pointer to the material associated with this geometry.. */
    Material* Material;
} Geometry;

typedef struct Mesh {
    UInt32 UniqueID;
    UInt8 Generation;
    UInt16 GeometryCount;
    Geometry** Geometries;
    Transform Transform;
} Mesh;

typedef struct Skybox {
    TextureMap CubeMap;
    Geometry* Geometry;
    UInt32 InstanceID;
    /** @brief Synced to the renderer's current frame number when the material has been applied that frame. */
    UInt64 RenderFrameNumber;
} Skybox;

// --------
//  Shader
// --------

/** @brief Shader stages available in the system. */
typedef enum ShaderStage {
    SHADER_STAGE_VERTEX = 0x00000001,
    SHADER_STAGE_GEOMETRY = 0x00000002,
    SHADER_STAGE_FRAGMENT = 0x00000004,
    SHADER_STAGE_COMPUTE = 0x0000008
} ShaderStage;

/** @brief Available attribute types. */
typedef enum ShaderAttributeType {
    SHADER_ATTRIBUTE_TYPE_FLOAT32 = 0U,
    SHADER_ATTRIBUTE_TYPE_FLOAT32_2 = 1U,
    SHADER_ATTRIBUTE_TYPE_FLOAT32_3 = 2U,
    SHADER_ATTRIBUTE_TYPE_FLOAT32_4 = 3U,
    SHADER_ATTRIBUTE_TYPE_MATRIX_4 = 4U,
    SHADER_ATTRIBUTE_TYPE_INT8 = 5U,
    SHADER_ATTRIBUTE_TYPE_UINT8 = 6U,
    SHADER_ATTRIBUTE_TYPE_INT16 = 7U,
    SHADER_ATTRIBUTE_TYPE_UINT16 = 8U,
    SHADER_ATTRIBUTE_TYPE_INT32 = 9U,
    SHADER_ATTRIBUTE_TYPE_UINT32 = 10U,
} ShaderAttributeType;

/** @brief Available uniform types. */
typedef enum ShaderUniformType {
    SHADER_UNIFORM_TYPE_FLOAT32 = 0U,
    SHADER_UNIFORM_TYPE_FLOAT32_2 = 1U,
    SHADER_UNIFORM_TYPE_FLOAT32_3 = 2U,
    SHADER_UNIFORM_TYPE_FLOAT32_4 = 3U,
    SHADER_UNIFORM_TYPE_INT8 = 4U,
    SHADER_UNIFORM_TYPE_UINT8 = 5U,
    SHADER_UNIFORM_TYPE_INT16 = 6U,
    SHADER_UNIFORM_TYPE_UINT16 = 7U,
    SHADER_UNIFORM_TYPE_INT32 = 8U,
    SHADER_UNIFORM_TYPE_UINT32 = 9U,
    SHADER_UNIFORM_TYPE_MATRIX_4 = 10U,
    SHADER_UNIFORM_TYPE_SAMPLER = 11U,
    SHADER_UNIFORM_TYPE_CUSTOM = 255U
} ShaderUniformType;

/**
 * @brief Defines shader scope, which indicates how
 * often it gets updated.
 */
typedef enum ShaderScope {
    /** @brief Global shader scope, generally updated once per frame. */
    SHADER_SCOPE_GLOBAL = 0,
    /** @brief Instance shader scope, generally updated "per-instance" of the shader. */
    SHADER_SCOPE_INSTANCE = 1,
    /** @brief Local shader scope, generally updated per-object */
    SHADER_SCOPE_LOCAL = 2
} ShaderScope;

/** @brief Configuration for an attribute. */
typedef struct ShaderAttributeConfig {
    /** @brief The length of the name. */
    UInt8 NameLength;
    /** @brief The name of the attribute. */
    char* Name;
    /** @brief The size of the attribute. */
    UInt8 Size;
    /** @brief The type of the attribute. */
    ShaderAttributeType Type;
} ShaderAttributeConfig;

/** @brief Configuration for a uniform. */
typedef struct ShaderUniformConfig {
    /** @brief The length of the name. */
    UInt8 NameLength;
    /** @brief The name of the uniform. */
    char* Name;
    /** @brief The size of the uniform. */
    UInt8 Size;
    /** @brief The location of the uniform. */
    UInt32 Location;
    /** @brief The type of the uniform. */
    ShaderUniformType Type;
    /** @brief The scope of the uniform. */
    ShaderScope Scope;
} ShaderUniformConfig;

/**
 * @brief Configuration for a shader. Typically created and
 * destroyed by the shader resource loader, and set to the
 * properties found in a .shadercfg resource file.
 */
typedef struct ShaderConfig {
    /** @brief The name of the shader to be created. */
    char* Name;
    
    /** @brief The face cull mode to be used. Default is BACK if not supplied. */
    FaceCullMode CullMode;

    /** @brief The count of attributes. */
    UInt8 AttributeCount;
    /** @brief The collection of attributes. Vector. */
    ShaderAttributeConfig* Attributes;

    /** @brief The count of uniforms. */
    UInt8 UniformCount;
    /** @brief The collection of uniforms. Vector. */
    ShaderUniformConfig* Uniforms;

    /** @brief The number of stages present in the shader. */
    UInt8 StageCount;
    /** @brief The collection of stages. Vector. */
    ShaderStage* Stages;
    /** @brief The collection of stage names. Must align with stages array. Vector. */
    char** StageNames;
    /** @brief The collection of stage file names to be loaded (one per stage). Must align with stages array. Vector. */
    char** StageFilenames;

    // TODO: Convert these bools to flags.
    /** @brief Indicates if depth testing should be done. */
    Bool8 DepthTest;
    /**
     * @brief Indicates if the results of depth testing should be written to the depth buffer.
     * NOTE: This is ignored if DepthTest is false.
     */
    Bool8 DepthWrite;
} ShaderConfig;