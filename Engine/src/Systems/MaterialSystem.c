#include "MaterialSystem.h"

#include "Core/Logger.h"
#include "Core/FString.h"

#include "Containers/Hashtable.h"


#include "Math/FMath.h"

#include "Renderer/CrystalFrontend.h"

#include "Systems/TextureSystem.h"

#include "Systems/ResourceSystem.h"
#include "Systems/ShaderSystem.h"

typedef struct MaterialShaderUniformLocations {
    UInt16 Projection;
    UInt16 View;
    UInt16 AmbientColor;
    UInt16 ViewPosition;
    UInt16 DiffuseColor;
    UInt16 DiffuseTexture;
    UInt16 SpecularTexture;
    UInt16 NormalTexture;
    UInt16 Shininess;
    UInt16 Model;
    UInt16 RenderMode;
} MaterialShaderUniformLocations;

typedef struct UIShaderUniformLocations {
    UInt16 Projection;
    UInt16 View;
    UInt16 DiffuseColor;
    UInt16 DiffuseTexture;
    UInt16 Model;
} UIShaderUniformLocations;

typedef struct MaterialSystemState {
    MaterialSystemConfig Config;
    Material DefaultMaterial;

    // Array of registered materials.
    Material* RegisteredMaterials;

    // Hashtable for material lookups.
    Hashtable RegisteredMaterialTable;

    // Known locations for the material shader.
    MaterialShaderUniformLocations MaterialLocations;
    UInt32 MaterialShaderID;

    // Known locations for the UI shader.
    UIShaderUniformLocations UILocations;
    UInt32 UIShaderID;
} MaterialSystemState;

typedef struct MaterialReference {
    UInt64 ReferenceCount;
    UInt32 Handle;
    Bool8 AutoRelease;
} MaterialReference;

static MaterialSystemState* StatePtr = 0;

Bool8 CreateDefaultMaterial(MaterialSystemState* State);
Bool8 LoadMaterial(MaterialConfig Config, Material* M);
void DestroyMaterial(Material* M);
void CacheBuiltinShaderLocations(MaterialSystemState* State, const char* ShaderName, Shader* ShaderPtr);

Bool8 MaterialSystemInitialize(UInt64* MemoryRequirement, void* State, MaterialSystemConfig Config)
{
    if (Config.MaxMaterialCount == 0) {
        FLFATAL("MaterialSystemInitialize - Config.MaxMaterialCount must be > 0.");
        return false;
    }

    // Block of memory will contain state structure, then block for array, then block for hashtable.
    UInt64 StructRequirement = sizeof(MaterialSystemState);
    UInt64 ArrayRequirement = sizeof(Material) * Config.MaxMaterialCount;
    UInt64 HashtableRequirement = sizeof(MaterialReference) * Config.MaxMaterialCount;
    *MemoryRequirement = StructRequirement + ArrayRequirement + HashtableRequirement;

    if (!State) {
        return true;
    }

    StatePtr = State;
    StatePtr->Config = Config;

    StatePtr->MaterialShaderID = InvalidID;
    StatePtr->MaterialLocations.View = InvalidIDUInt16;
    StatePtr->MaterialLocations.Projection = InvalidIDUInt16;
    StatePtr->MaterialLocations.DiffuseColor = InvalidIDUInt16;
    StatePtr->MaterialLocations.DiffuseTexture = InvalidIDUInt16;
    StatePtr->MaterialLocations.SpecularTexture = InvalidIDUInt16;
    StatePtr->MaterialLocations.NormalTexture = InvalidIDUInt16;
    StatePtr->MaterialLocations.AmbientColor = InvalidIDUInt16;
    StatePtr->MaterialLocations.Shininess = InvalidIDUInt16;
    StatePtr->MaterialLocations.Model = InvalidIDUInt16;
    StatePtr->MaterialLocations.RenderMode = InvalidIDUInt16;

    StatePtr->UIShaderID = InvalidID;
    StatePtr->UILocations.DiffuseColor = InvalidIDUInt16;
    StatePtr->UILocations.DiffuseTexture = InvalidIDUInt16;
    StatePtr->UILocations.View = InvalidIDUInt16;
    StatePtr->UILocations.Projection = InvalidIDUInt16;
    StatePtr->UILocations.Model = InvalidIDUInt16;

    // The array block is after the state. Already allocated, so just set the pointer.
    void* ArrayBlock = State + StructRequirement;
    StatePtr->RegisteredMaterials = ArrayBlock;

    // Hashtable block is after array.
    void* HashtableBlock = ArrayBlock + ArrayRequirement;

    // Create a hashtable for material lookups.
    HashtableCreate(sizeof(MaterialReference), Config.MaxMaterialCount, HashtableBlock, false, &StatePtr->RegisteredMaterialTable);

    // Fill the hashtable with invalid references to use as a default.
    MaterialReference InvalidReference;
    InvalidReference.AutoRelease = false;
    InvalidReference.Handle = InvalidID;  // Primary reason for needing default values.
    InvalidReference.ReferenceCount = 0;
    HashtableFill(&StatePtr->RegisteredMaterialTable, &InvalidReference);


    // Invalidate all materials in the array.
    UInt32 Count = StatePtr->Config.MaxMaterialCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->RegisteredMaterials[i].ID = InvalidID;
        StatePtr->RegisteredMaterials[i].InternalID = InvalidID;
        StatePtr->RegisteredMaterials[i].Generation = InvalidID;
        StatePtr->RegisteredMaterials[i].RenderFrameNumber = InvalidID;
    }

    // Create default material for use in the system.
    if (!CreateDefaultMaterial(StatePtr))
    {
        FLFATAL("Failed to create default material, Application cannot run!");
        return false;
    }

    Shader* MaterialShader = ShaderSystemGet("Shader.Builtin.Material");
    if (MaterialShader) {
        CacheBuiltinShaderLocations(StatePtr, "Shader.Builtin.Material", MaterialShader);
    }

    Shader* UIShader = ShaderSystemGet("Shader.Builtin.UI");
    if (UIShader) {
        CacheBuiltinShaderLocations(StatePtr, "Shader.Builtin.UI", UIShader);
    }

    return true;
}

void MaterialSystemShutdown(void* State)
{
    MaterialSystemState* S = (MaterialSystemState*)State;
    if (S) 
    {
        // Invalidate all materials in the array.
        UInt32 Count = S->Config.MaxMaterialCount;
        for (UInt32 i = 0; i < Count; ++i) {
            if (S->RegisteredMaterials[i].ID != InvalidID) {
                DestroyMaterial(&S->RegisteredMaterials[i]);
            }
        }

        // Destroy the default material.
        DestroyMaterial(&S->DefaultMaterial);
    }

    StatePtr = 0;
}

Material* MaterialSystemAcquire(const char* Name)
{
    Resource MaterialResource;
    if (!ResourceSystemLoad(Name, RESOURCE_TYPE_MATERIAL, nullptr, &MaterialResource))
    {
        FLERROR("Failed to load material resource, returning nullptr");
        return nullptr;
    }

    Material* M = 0;
    if (MaterialResource.Data)
    {
        M = MaterialSystemAcquireFromConfig(*(MaterialConfig*)MaterialResource.Data);
    }

    ResourceSystemUnload(&MaterialResource);

    if (!M)
    {
        FLERROR("Failed to load material resource, returning nullptr");
        return nullptr;
    }

    return M;
}

Material* MaterialSystemAcquireFromConfig(MaterialConfig Config)
{
    if (StringsEqualI(Config.Name, DefaultMaterialName)) {
        return &StatePtr->DefaultMaterial;
    }

    MaterialReference Reference;
    if (StatePtr && HashtableGet(&StatePtr->RegisteredMaterialTable, Config.Name, &Reference)) {
        // This can only be changed the first time a texture is loaded.
        if (Reference.ReferenceCount == 0) {
            Reference.AutoRelease = Config.AutoRelease;
        }

        Reference.ReferenceCount++;
        if (Reference.Handle == InvalidID) {
            // This means no texture exists here. Find a free index first.
            UInt32 Count = StatePtr->Config.MaxMaterialCount;
            Material* M = 0;
            for (UInt32 i = 0; i < Count; ++i) {
                if (StatePtr->RegisteredMaterials[i].ID == InvalidID) {
                    // A free slot has been found. Use its index as the handle.
                    Reference.Handle = i;
                    M = &StatePtr->RegisteredMaterials[i];
                    break;
                }
            }

            // Make sure an empty slot was actually found.
            if (!M || Reference.Handle == InvalidID) {
                FLFATAL("MaterialSystemAcquire - Texture system cannot hold anymore textures. Adjust configuration to allow more.");
                return nullptr;
            }

            // Create new texture.
            if (!LoadMaterial(Config, M)) {
                FLERROR("Failed to load material '%s'.", Config.Name);
                return nullptr;
            }

            // Get the uniform indices.
            CacheBuiltinShaderLocations(StatePtr, Config.ShaderName, ShaderSystemGetByID(M->ShaderID));

            if (M->Generation == InvalidID) {
                M->Generation = 0;
            } else {
                M->Generation++;
            }

            // Also use the handle as the texture id.
            M->ID = Reference.Handle;
            // FLTRACE("Material '%s' does not yet exist. Created, and ReferenceCount is now %i.", Config.Name, Reference.ReferenceCount);
        } else {
            // FLTRACE("Material '%s' already exists, ReferenceCount increased to %i.", Config.Name, Reference.ReferenceCount);
        }

        // Update the entry.
        HashtableSet(&StatePtr->RegisteredMaterialTable, Config.Name, &Reference);
        return &StatePtr->RegisteredMaterials[Reference.Handle];
    }

    // NOTE: This would only happen in the event something went wrong with the state.
    FLERROR("MaterialSystemAcquire failed to acquire material '%s'. Null pointer will be returned.", Config.Name);
    return nullptr;
}

void MaterialSystemRelease(const char* Name)
{
    // Ignore release requests for the default texture.
    if (StringsEqualI(Name, DefaultMaterialName)) {
        return;
    }
    MaterialReference Reference;
    if (StatePtr && HashtableGet(&StatePtr->RegisteredMaterialTable, Name, &Reference)) {
        if (Reference.ReferenceCount == 0) {
            FLWARN("Tried to release non-existent material: '%s'", Name);
            return;
        }

        char NameCopy[TextureNameMaxLength];
        StringNcopy(NameCopy, Name, TextureNameMaxLength);

        Reference.ReferenceCount--;
        if (Reference.ReferenceCount == 0 && Reference.AutoRelease) {
            Material* M = &StatePtr->RegisteredMaterials[Reference.Handle];

            // Destroy/Reset texture
            DestroyMaterial(M);

            // Reset the reference.
            Reference.Handle = InvalidID;
            Reference.AutoRelease = false;
            // FLTRACE("Released material '%s'., Material unloaded because reference count=0 and AutoRelease=true.", NameCopy);
        } else {
            // FLTRACE("Released material '%s', now has a reference count of '%i' (AutoRelease=%s).", NameCopy, Reference.ReferenceCount, Reference.AutoRelease ? "true" : "false");
        }

        // Update the entry.
        HashtableSet(&StatePtr->RegisteredMaterialTable, NameCopy, &Reference);
    } else {
        FLERROR("MaterialSystemRelease failed to release material '%s'.", Name);
    }
}

#define MaterialApplyOrFail(Expression)                  \
    if (!Expression) {                                      \
        FLERROR("Failed to apply material: %s", Expression); \
        return false;                                 \
    }

Bool8 MaterialSystemApplyGlobal(UInt32 ShaderID, UInt64 RendererFrameNumber, const Mat4* Projection, const Mat4* View, const Vec4* AmbientColor, const Vec3* ViewPosition, const UInt32 RenderMode) {
    Shader* ShaderPtr = ShaderSystemGetByID(ShaderID);
    if (!ShaderPtr) {
        return false;
    }
    if (ShaderPtr->RenderFrameNumber == RendererFrameNumber) {
        return true;
    }

    if (ShaderID == StatePtr->MaterialShaderID) {
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.Projection, Projection));
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.View, View));
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.AmbientColor, AmbientColor));
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.ViewPosition, ViewPosition));
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.RenderMode, &RenderMode));
    } else if (ShaderID == StatePtr->UIShaderID) {
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->UILocations.Projection, Projection));
        MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->UILocations.View, View));
    } else {
        FLERROR("MaterialSystemApplyGlobal(): Unrecognized shader id '%d' ", ShaderID);
        return false;
    }
    MaterialApplyOrFail(ShaderSystemApplyGlobal());

    ShaderPtr->RenderFrameNumber = RendererFrameNumber;
    return true;
}

Bool8 MaterialSystemApplyInstance(Material* MaterialPtr, Bool8 NeedsUpdate) {
    // Apply instance-level uniforms.
    MaterialApplyOrFail(ShaderSystemBindInstance(MaterialPtr->InternalID));
    if (NeedsUpdate) {
        if (MaterialPtr->ShaderID == StatePtr->MaterialShaderID) {
            // Material shader
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.DiffuseColor, &MaterialPtr->BaseColor));
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.Shininess, &MaterialPtr->Shininess));
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.DiffuseTexture, &MaterialPtr->BaseColorMap));
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.SpecularTexture, &MaterialPtr->SpecularMap));
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.NormalTexture, &MaterialPtr->NormalMap));
        } else if (MaterialPtr->ShaderID == StatePtr->UIShaderID) {
            // UI shader
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->UILocations.DiffuseColor, &MaterialPtr->BaseColor));
            MaterialApplyOrFail(ShaderSystemUniformSetByIndex(StatePtr->UILocations.DiffuseTexture, &MaterialPtr->BaseColorMap));
        } else {
            FLERROR("MaterialSystemApplyInstance(): Unrecognized shader id '%d' on shader '%s'.", MaterialPtr->ShaderID, MaterialPtr->Name);
            return false;
        }
    }
    
    MaterialApplyOrFail(ShaderSystemApplyInstance(NeedsUpdate));

    return true;
}

Bool8 MaterialSystemApplyLocal(Material* MaterialPtr, const Mat4* Model) {
    if (MaterialPtr->ShaderID == StatePtr->MaterialShaderID) {
        return ShaderSystemUniformSetByIndex(StatePtr->MaterialLocations.Model, Model);
    } else if (MaterialPtr->ShaderID == StatePtr->UIShaderID) {
        return ShaderSystemUniformSetByIndex(StatePtr->UILocations.Model, Model);
    }

    FLERROR("Unrecognized shader id '%d'", MaterialPtr->ShaderID);
    return false;
}

Material* MaterialSystemGetDefault()
{
    if (StatePtr)
    {
        return &StatePtr->DefaultMaterial;
    }

    FLFATAL("MaterialSystemGetDefault called before system init!");
    return nullptr;
}

Bool8 LoadMaterial(MaterialConfig Config, Material* M)
{
    FMZeroMemory(M, sizeof(Material));

    // Name
    StringNcopy(M->Name, Config.Name, MaterialNameMaxLength);

    // Type
    M->ShaderID = ShaderSystemGetID(Config.ShaderName);

    // Base color
    M->BaseColor = Config.BaseColor;

    // Shininess
    M->Shininess = Config.Shininess;

    // Base Color Map
    // TODO: Make this configurable.
    // TODO: DRY
    M->BaseColorMap.FilterMinify = M->BaseColorMap.FilterMagnify = TEXTURE_FILTER_MODE_LINEAR;
    M->BaseColorMap.RepeatU = M->BaseColorMap.RepeatV = M->BaseColorMap.RepeatW = TEXTURE_REPEAT_REPEAT;
    if (!CrystalTextureMapAcquireResources(&M->BaseColorMap)) {
        FLERROR("Unable to acquire resources for diffuse texture map.");
        return false;
    }
    if (StringLength(Config.BaseColorMapName) > 0)
    {
        M->BaseColorMap.Use = TEXTURE_USE_MAP_DIFFUSE;
        M->BaseColorMap.Texture = TextureSystemAcquire(Config.BaseColorMapName, true);
        if (!M->BaseColorMap.Texture)
        {
            FLWARN("Unable to load texture '%s' for material '%s', using default", Config.BaseColorMapName, M->Name);
            M->BaseColorMap.Texture = TextureSystemGetDefaultDiffuse();
        }
    } else {
        // This is done when a texture is not configured, as opposed to when it is configured and not found (above).
        M->BaseColorMap.Use = TEXTURE_USE_MAP_DIFFUSE;
        M->BaseColorMap.Texture = TextureSystemGetDefaultDiffuse();
    }

    // Specular Map
    // TODO: Make this configurable.
    M->SpecularMap.FilterMinify = M->SpecularMap.FilterMagnify = TEXTURE_FILTER_MODE_LINEAR;
    M->SpecularMap.RepeatU = M->SpecularMap.RepeatV = M->SpecularMap.RepeatW = TEXTURE_REPEAT_REPEAT;
    if (!CrystalTextureMapAcquireResources(&M->SpecularMap)) {
        FLERROR("Unable to acquire resources for specular texture map.");
        return false;
    }
    if (StringLength(Config.SpecularMapName) > 0)
    {
        M->SpecularMap.Use = TEXTURE_USE_MAP_SPECULAR;
        M->SpecularMap.Texture = TextureSystemAcquire(Config.SpecularMapName, true);
        if (!M->SpecularMap.Texture)
        {
            FLWARN("Unable to load specular texture '%s' for material '%s', using default", Config.SpecularMapName, M->Name);
            M->SpecularMap.Texture = TextureSystemGetDefaultSpecular();
        }
    } else {
        // This is done when a texture is not configured, as opposed to when it is configured and not found (above).
        M->SpecularMap.Use = TEXTURE_USE_MAP_SPECULAR;
        M->SpecularMap.Texture = TextureSystemGetDefaultSpecular();
    }

    // Normal Map
    // TODO: Make this configurable.
    M->NormalMap.FilterMinify = M->NormalMap.FilterMagnify = TEXTURE_FILTER_MODE_LINEAR;
    M->NormalMap.RepeatU = M->NormalMap.RepeatV = M->NormalMap.RepeatW = TEXTURE_REPEAT_REPEAT;
    if (!CrystalTextureMapAcquireResources(&M->NormalMap)) {
        FLERROR("Unable to acquire resources for normal texture map.");
        return false;
    }
    if (StringLength(Config.NormalMapName) > 0)
    {
        M->NormalMap.Use = TEXTURE_USE_MAP_NORMAL;
        M->NormalMap.Texture = TextureSystemAcquire(Config.NormalMapName, true);
        if (!M->NormalMap.Texture)
        {
            FLWARN("Unable to load normal texture '%s' for material '%s', using default", Config.NormalMapName, M->Name);
            M->NormalMap.Texture = TextureSystemGetDefaultNormal();
        }
    } else {
        // This is done when a texture is not configured, as opposed to when it is configured and not found (above).
        M->NormalMap.Use = TEXTURE_USE_MAP_NORMAL;
        M->NormalMap.Texture = TextureSystemGetDefaultNormal();
    }

    // TODO: Other maps like normals

    // Send it to renderer to acquire resources
    Shader* Shader = ShaderSystemGet(Config.ShaderName);
    if (!Shader) {
        FLERROR("Unable to load material because its shader was not found: '%s'. This is likely a problem with the material asset.", Config.ShaderName);
        return false;
    }

    // Gather a list of pointers to texture maps;
    TextureMap* Maps[3] = {&M->BaseColorMap, &M->SpecularMap, &M->NormalMap};
    if (!CrystalShaderAcquireInstanceResources(Shader, Maps, &M->InternalID))
    {
        FLERROR("Failed to acquire crystal's resources for material '%s'", M->Name);
        return false;
    }

    return true;
}

void DestroyMaterial(Material* M)
{
    // FLTRACE("Destroying material '%s'...", M->Name);

    if (M->BaseColorMap.Texture)
    {
        TextureSystemRelease(M->BaseColorMap.Texture->Name);
    }

    if (M->SpecularMap.Texture)
    {
        TextureSystemRelease(M->SpecularMap.Texture->Name);
    }

    if (M->NormalMap.Texture)
    {
        TextureSystemRelease(M->NormalMap.Texture->Name);
    }

    if (M->ShaderID != InvalidID && M->InternalID != InvalidID) {
        CrystalShaderReleaseInstanceResources(ShaderSystemGetByID(M->ShaderID), M->InternalID);
        M->ShaderID = InvalidID;
        M->InternalID = InvalidID;
    }

    // Release texture map resources.
    CrystalTextureMapReleaseResources(&M->BaseColorMap);
    CrystalTextureMapReleaseResources(&M->SpecularMap);
    CrystalTextureMapReleaseResources(&M->NormalMap);

    FMZeroMemory(M, sizeof(Material));
    M->ID = InvalidID;
    M->InternalID = InvalidID;
    M->Generation = InvalidID;
    M->RenderFrameNumber = InvalidID;
}

Bool8 CreateDefaultMaterial(MaterialSystemState* State)
{
    FMZeroMemory(&State->DefaultMaterial, sizeof(Material));
    State->DefaultMaterial.ID = InvalidID;
    State->DefaultMaterial.Generation = InvalidID;
    StringNcopy(State->DefaultMaterial.Name, DefaultMaterialName, MaterialNameMaxLength);
    State->DefaultMaterial.BaseColor = Vec4One(); // White
    State->DefaultMaterial.BaseColorMap.Use = TEXTURE_USE_MAP_DIFFUSE;
    State->DefaultMaterial.BaseColorMap.Texture = TextureSystemGetDefaultDiffuse();

    State->DefaultMaterial.Shininess = 0.0f;
    State->DefaultMaterial.SpecularMap.Use = TEXTURE_USE_MAP_SPECULAR;
    State->DefaultMaterial.SpecularMap.Texture = TextureSystemGetDefaultSpecular();

    State->DefaultMaterial.NormalMap.Use = TEXTURE_USE_MAP_NORMAL;
    State->DefaultMaterial.NormalMap.Texture = TextureSystemGetDefaultNormal();

    TextureMap* Maps[3] = {&State->DefaultMaterial.BaseColorMap, &State->DefaultMaterial.SpecularMap, &State->DefaultMaterial.NormalMap};
    Shader* Shader = ShaderSystemGet("Shader.Builtin.Material");
    if (!CrystalShaderAcquireInstanceResources(Shader, Maps, &State->DefaultMaterial.InternalID))
    {
        FLFATAL("Failed to acquire crystal's resources for default material. Application cannot continue");
        return false;
    }

    State->DefaultMaterial.ShaderID = Shader->ID;

    return true;
}

void CacheBuiltinShaderLocations(MaterialSystemState* State, const char* ShaderName, Shader* ShaderPtr) {
    if (!State || !ShaderPtr || ShaderPtr->ID == InvalidID) {
        return;
    }

    if (State->MaterialShaderID == InvalidID && StringsEqual(ShaderName, "Shader.Builtin.Material")) {
        State->MaterialShaderID = ShaderPtr->ID;
        State->MaterialLocations.Projection = ShaderSystemUniformIndex(ShaderPtr, "Projection");
        State->MaterialLocations.View = ShaderSystemUniformIndex(ShaderPtr, "View");
        State->MaterialLocations.AmbientColor = ShaderSystemUniformIndex(ShaderPtr, "AmbientColor");
        State->MaterialLocations.ViewPosition = ShaderSystemUniformIndex(ShaderPtr, "ViewPosition");
        State->MaterialLocations.DiffuseColor = ShaderSystemUniformIndex(ShaderPtr, "DiffuseColor");
        State->MaterialLocations.DiffuseTexture = ShaderSystemUniformIndex(ShaderPtr, "DiffuseTexture");
        State->MaterialLocations.SpecularTexture = ShaderSystemUniformIndex(ShaderPtr, "SpecularTexture");
        State->MaterialLocations.NormalTexture = ShaderSystemUniformIndex(ShaderPtr, "NormalTexture");
        State->MaterialLocations.Shininess = ShaderSystemUniformIndex(ShaderPtr, "Shininess");
        State->MaterialLocations.Model = ShaderSystemUniformIndex(ShaderPtr, "Model");
        State->MaterialLocations.RenderMode = ShaderSystemUniformIndex(ShaderPtr, "RenderMode");
    } else if (State->UIShaderID == InvalidID && StringsEqual(ShaderName, "Shader.Builtin.UI")) {
        State->UIShaderID = ShaderPtr->ID;
        State->UILocations.Projection = ShaderSystemUniformIndex(ShaderPtr, "Projection");
        State->UILocations.View = ShaderSystemUniformIndex(ShaderPtr, "View");
        State->UILocations.DiffuseColor = ShaderSystemUniformIndex(ShaderPtr, "DiffuseColor");
        State->UILocations.DiffuseTexture = ShaderSystemUniformIndex(ShaderPtr, "DiffuseTexture");
        State->UILocations.Model = ShaderSystemUniformIndex(ShaderPtr, "Model");
    }
}