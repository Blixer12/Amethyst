#include "ShaderSystem.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Containers/Vector.h"
#include "Renderer/CrystalFrontend.h"

#include "Resources/ResourceDef.h"
#include "Systems/TextureSystem.h"

typedef struct ShaderSystemState {
    ShaderSystemConfig Config;
    // Shader name->id
    Hashtable Lookup;
    void* LookupMemory;
    UInt32 CurrentShaderID;

    /** @brief The maximum number of shaders. */
    UInt32 MaxShaderCount;
    /** @brief A collection of created shaders. */
    Shader* Shaders;
} ShaderSystemState;

static ShaderSystemState* StatePtr = 0;

Bool8 AddAttribute(Shader* Shader, const ShaderAttributeConfig* Config);
Bool8 AddSampler(Shader* Shader, ShaderUniformConfig* Config);
Bool8 AddUniform(Shader* shader, ShaderUniformConfig* Config);
UInt32 GetShaderID(const char* ShaderName);
UInt32 NewShaderID();
Bool8 UniformAdd(Shader* Shader, const char* UniformName, UInt32 Size, ShaderUniformType Type, ShaderScope Scope, UInt32 SetLocation, Bool8 IsSampler);
Bool8 UniformNameValid(Shader* Shader, const char* UniformName);
Bool8 ShaderUniformAddStateValid(Shader* Shader);
void ShaderDestroy(Shader* Shader);

Bool8 ShaderSystemInitialize(UInt64* MemoryRequirement, void* Memory, ShaderSystemConfig Config) {
    // Verify configuration.
    if (Config.MaxShaderCount < 512) {
        if (Config.MaxShaderCount == 0) {
            FLERROR("ShaderSystemInitialize - Config.MaxShaderCount must be greater than 0");
            return false;
        } else {
            // This is to help avoid hashtable collisions.
            FLWARN("ShaderSystemInitialize - Config.MaxShaderCount is recommended to be at least 512.");
        }
    }

    // Figure out how large of a hashtable is needed.
    // Block of Memory will contain state structure then the block for the hashtable.
    UInt64 StructRequirement = sizeof(ShaderSystemState);
    UInt64 HashtableRequirement = sizeof(UInt32) * Config.MaxShaderCount;
    UInt64 ShaderArrayRequirement = sizeof(Shader) * Config.MaxShaderCount;
    *MemoryRequirement = StructRequirement + HashtableRequirement + ShaderArrayRequirement;

    if (!Memory) {
        return true;
    }

    // Setup the state pointer, memory block, and shader array, then create the hashtable.
    StatePtr = Memory;
    UInt64 Address = (UInt64)Memory;
    StatePtr->LookupMemory = (void*)(Address + StructRequirement);
    StatePtr->Shaders = (void*)((UInt64)StatePtr->LookupMemory + HashtableRequirement);
    StatePtr->Config = Config;
    StatePtr->CurrentShaderID = InvalidID;
    HashtableCreate(sizeof(UInt32), Config.MaxShaderCount, StatePtr->LookupMemory, false, &StatePtr->Lookup);

    // Invalidate all shader ids.
    for (UInt32 i = 0; i < Config.MaxShaderCount; ++i) {
        StatePtr->Shaders[i].ID = InvalidID;
        StatePtr->Shaders[i].RenderFrameNumber = InvalidIDUInt64;
    }

    // Fill the table with invalid ids.
    UInt32 InvalidFillID = InvalidID;
    if (!HashtableFill(&StatePtr->Lookup, &InvalidFillID)) {
        FLERROR("HashtableFill failed.");
        return false;
    }

    for (UInt32 i = 0; i < StatePtr->Config.MaxShaderCount; ++i) {
        StatePtr->Shaders[i].ID = InvalidID;
    }

    return true;
}

void ShaderSystemShutdown(void* State) {
    if (State) {
        // Destroy any shaders still in existence.
        ShaderSystemState* ShaderState = (ShaderSystemState*)State;
        for (UInt32 i = 0; i < ShaderState->Config.MaxShaderCount; ++i) {
            Shader* Shader = &ShaderState->Shaders[i];
            if (Shader->ID != InvalidID) {
                ShaderDestroy(Shader);
            }
        }
        HashtableDestroy(&ShaderState->Lookup);
        FMZeroMemory(ShaderState, sizeof(ShaderSystemState));
    }

    StatePtr = 0;
}

Bool8 ShaderSystemCreate(const ShaderConfig* Config) {
    UInt32 ID = NewShaderID();
    Shader* ShaderPtr = &StatePtr->Shaders[ID];
    FMZeroMemory(ShaderPtr, sizeof(Shader));
    ShaderPtr->ID = ID;
    if (ShaderPtr->ID == InvalidID) {
        FLERROR("Unable to find free slot to create new shader. Aborting.");
        return false;
    }
    ShaderPtr->State = SHADER_STATE_NOT_CREATED;
    ShaderPtr->Name = StringDuplicate(Config->Name);
    ShaderPtr->UseInstances = Config->UseInstances;
    ShaderPtr->UseLocals = Config->UseLocal;
    ShaderPtr->PushConstantRangeCount = 0;
    FMZeroMemory(ShaderPtr->PushConstantRanges, sizeof(Range) * 32);
    ShaderPtr->BoundInstanceID = InvalidID;
    ShaderPtr->AttributeStride = 0;

    // Setup arrays
    ShaderPtr->GlobalTextureMaps = VectorCreate(TextureMap*);
    ShaderPtr->Uniforms = VectorCreate(ShaderUniform);
    ShaderPtr->Attributes = VectorCreate(ShaderAttribute);

    // Create a hashtable to store uniform array indexes. This provides a direct index into the
    // 'uniforms' array stored in the shader for quick lookups by name.
    UInt64 ElementSize = sizeof(UInt16);  // Indexes are stored as UInt16s.
    UInt64 ElementCount = 1024;        // This is more uniforms than we will ever need, but a bigger table reduces collision chance.
    ShaderPtr->HashtableBlock = FMAllocate(ElementSize * ElementCount, MEMORY_TAG_HASHTABLE);
    HashtableCreate(ElementSize, ElementCount, ShaderPtr->HashtableBlock, false, &ShaderPtr->UniformLookup);

    // Invalidate all spots in the hashtable.
    UInt32 Invalid = InvalidID;
    HashtableFill(&ShaderPtr->UniformLookup, &Invalid);

    // A running total of the actual global uniform buffer object size.
    ShaderPtr->GlobalUBOSize = 0;
    // A running total of the actual instance uniform buffer object size.
    ShaderPtr->UBOSize = 0;

    // NOTE: UBO alignment requirement set in renderer backend.

    // This is hard-coded because the Vulkan spec only guarantees that a _minimum_ 128 bytes of space are available,
    // and it's up to the driver to determine how much is available. Therefore, to avoid complexity, only the
    // lowest common denominator of 128B will be used.
    ShaderPtr->PushConstantStride = 128;
    ShaderPtr->PushConstantSize = 0;

    Renderpass* Renderpass = CrystalRenderpassGet(Config->RenderpassName);
    if (!Renderpass) {
        FLERROR("Unable to find renderpass '%s'", Config->RenderpassName);
        return false;
    }

    if (!CrystalShaderCreate(ShaderPtr, Renderpass, Config->StageCount, (const char**)Config->StageFilenames, Config->Stages)) {
        FLERROR("Error creating shader.");
        return false;
    }

    // Ready to be initialized.
    ShaderPtr->State = SHADER_STATE_UNINITIALIZED;

    // Process attributes
    for (UInt32 i = 0; i < Config->AttributeCount; ++i) {
        AddAttribute(ShaderPtr, &Config->Attributes[i]);
    }

    // Process uniforms
    for (UInt32 i = 0; i < Config->UniformCount; ++i) {
        if (Config->Uniforms[i].Type == SHADER_UNIFORM_TYPE_SAMPLER) {
            AddSampler(ShaderPtr, &Config->Uniforms[i]);
        } else {
            AddUniform(ShaderPtr, &Config->Uniforms[i]);
        }
    }

    // Initialize the shader.
    if (!CrystalShaderInitialize(ShaderPtr)) {
        FLERROR("ShaderSystemCreate: initialization failed for shader '%s'.", Config->Name);
        // NOTE: initialize automatically destroys the shader if it fails.
        return false;
    }

    // At this point, creation is successful, so store the shader id in the hashtable
    // so this can be looked up by name later.
    if (!HashtableSet(&StatePtr->Lookup, Config->Name, &ShaderPtr->ID)) {
        // Dangit, we got so far... welp, nuke the shader and boot.
        ShaderDestroy(ShaderPtr);
        return false;
    }

    return true;
}

UInt32 ShaderSystemGetID(const char* ShaderName) {
    return GetShaderID(ShaderName);
}

Shader* ShaderSystemGetByID(UInt32 ShaderID) {
    if (ShaderID >= StatePtr->Config.MaxShaderCount || StatePtr->Shaders[ShaderID].ID == InvalidID) {
        return nullptr;
    }
    return &StatePtr->Shaders[ShaderID];
}

Shader* ShaderSystemGet(const char* ShaderName) {
    UInt32 ShaderID = GetShaderID(ShaderName);
    if (ShaderID != InvalidID) {
        return ShaderSystemGetByID(ShaderID);
    }
    return nullptr;
}

void ShaderDestroy(Shader* Shader) {
    CrystalShaderDestroy(Shader);

    // Set it to be unusable right away.
    Shader->State = SHADER_STATE_NOT_CREATED;

    UInt32 SamplerCount = VectorSize(Shader->GlobalTextureMaps);
    for (UInt32 i = 0; i < SamplerCount; ++i) {
        FMFree(Shader->GlobalTextureMaps[i], sizeof(TextureMap), MEMORY_TAG_RENDERER);
    }
    VectorDestroy(Shader->GlobalTextureMaps);

    // Free the name.
    if (Shader->Name) {
        UInt32 Length = StringLength(Shader->Name);
        FMFree(Shader->Name, Length + 1, MEMORY_TAG_STRING);
    }
    Shader->Name = 0;
}

void ShaderSystemDestroy(const char* ShaderName) {
    UInt32 ShaderID = GetShaderID(ShaderName);
    if (ShaderID == InvalidID) {
        return;
    }

    Shader* Shader = &StatePtr->Shaders[ShaderID];

    ShaderDestroy(Shader);
}

Bool8 ShaderSystemUse(const char* ShaderName) {
    UInt32 NextShaderID = GetShaderID(ShaderName);
    if (NextShaderID == InvalidID) {
        return false;
    }

    return ShaderSystemUseByID(NextShaderID);
}

Bool8 ShaderSystemUseByID(UInt32 ShaderID) {

    // Only perform the use if the shader id is different.
    if (StatePtr->CurrentShaderID != ShaderID) {
        Shader* NextShader = ShaderSystemGetByID(ShaderID);
        StatePtr->CurrentShaderID = ShaderID;

        if (!CrystalShaderUse(NextShader)) {
            FLERROR("Failed to use shader '%s'.", NextShader->Name);
            return false;
        }
        if (!CrystalShaderBindGlobals(NextShader)) {
            FLERROR("Failed to bind globals for shader '%s'.", NextShader->Name);
            return false;
        }
    }

    return true;
}

UInt16 ShaderSystemUniformIndex(Shader* ShaderPtr, const char* UniformName) {
    if (!ShaderPtr || ShaderPtr->ID == InvalidID) {
        FLERROR("ShaderSystemUniformIndex called without a shader in use.");
        return InvalidIDUInt16;
    }
    UInt16 Index = InvalidIDUInt16;
    if (!HashtableGet(&ShaderPtr->UniformLookup, UniformName, &Index) || Index == InvalidIDUInt16) {
        FLERROR("Shader '%s' does not have a registered uniform named '%s'", ShaderPtr->Name, UniformName);
        return InvalidIDUInt16;
    }
    return ShaderPtr->Uniforms[Index].Index;
}

Bool8 ShaderSystemUniformSet(const char* UniformName, const void* Value) {
    if (StatePtr->CurrentShaderID == InvalidID) {
        FLERROR("ShaderSystemUniformSet called without a shader in use.");
        return false;
    }

    Shader* ShaderPtr = &StatePtr->Shaders[StatePtr->CurrentShaderID];
    UInt16 Index = ShaderSystemUniformIndex(ShaderPtr, UniformName);
    return ShaderSystemUniformSetByIndex(Index, Value);
}

Bool8 ShaderSystemSamplerSet(const char* SamplerName, const Texture* Texture) {
    return ShaderSystemUniformSet(SamplerName, Texture);
}

Bool8 ShaderSystemUniformSetByIndex(UInt16 Index, const void* Value) {
    Shader* Shader = &StatePtr->Shaders[StatePtr->CurrentShaderID];
    ShaderUniform* Uniform = &Shader->Uniforms[Index];
    if (Shader->BoundScope != Uniform->Scope) {
        if (Uniform->Scope == SHADER_SCOPE_GLOBAL) {
            CrystalShaderBindGlobals(Shader);
        } else if (Uniform->Scope == SHADER_SCOPE_INSTANCE) {
            CrystalShaderBindInstance(Shader, Shader->BoundInstanceID);
        } else {
            // NOTE: Nothing to do here for locals, just set the uniform.
        }
        Shader->BoundScope = Uniform->Scope;
    }
    return CrystalSetUniform(Shader, Uniform, Value);
}
Bool8 ShaderSystemSamplerSetByIndex(UInt16 Index, const Texture* Texture) {
    return ShaderSystemUniformSetByIndex(Index, Texture);
}

Bool8 ShaderSystemApplyGlobal() {
    return CrystalShaderApplyGlobals(&StatePtr->Shaders[StatePtr->CurrentShaderID]);
}
Bool8 ShaderSystemApplyInstance(Bool8 NeedsUpdate) {
    return CrystalShaderApplyInstance(&StatePtr->Shaders[StatePtr->CurrentShaderID], NeedsUpdate);
}

Bool8 ShaderSystemBindInstance(UInt32 InstanceID) {
    if (StatePtr->CurrentShaderID == InvalidID) {
        FLERROR("ShaderSystemBindInstance called without a shader in use.");
        return false;
    }
    Shader* ShaderPtr = &StatePtr->Shaders[StatePtr->CurrentShaderID];
    ShaderPtr->BoundInstanceID = InstanceID;
    return CrystalShaderBindInstance(ShaderPtr, InstanceID);
}

Bool8 AddAttribute(Shader* Shader, const ShaderAttributeConfig* Config) {
    UInt32 Size = 0;
    switch (Config->Type) {
        case SHADER_ATTRIBUTE_TYPE_INT8:
        case SHADER_ATTRIBUTE_TYPE_UINT8:
            Size = 1;
            break;
        case SHADER_ATTRIBUTE_TYPE_INT16:
        case SHADER_ATTRIBUTE_TYPE_UINT16:
            Size = 2;
            break;
        case SHADER_ATTRIBUTE_TYPE_FLOAT32:
        case SHADER_ATTRIBUTE_TYPE_INT32:
        case SHADER_ATTRIBUTE_TYPE_UINT32:
            Size = 4;
            break;
        case SHADER_ATTRIBUTE_TYPE_FLOAT32_2:
            Size = 8;
            break;
        case SHADER_ATTRIBUTE_TYPE_FLOAT32_3:
            Size = 12;
            break;
        case SHADER_ATTRIBUTE_TYPE_FLOAT32_4:
            Size = 16;
            break;
        default:
            FLERROR("Unrecognized type %d, defaulting to size of 4. This probably is not what is desired.");
            Size = 4;
            break;
    }

    Shader->AttributeStride += Size;

    // Create/push the attribute.
    ShaderAttribute Attribute = {0};
    Attribute.Name = StringDuplicate(Config->Name);
    Attribute.Size = Size;
    Attribute.Type = Config->Type;
    VectorAppend(Shader->Attributes, Attribute);

    return true;
}

Bool8 AddSampler(Shader* Shader, ShaderUniformConfig* Config) {
    if (Config->Scope == SHADER_SCOPE_INSTANCE && !Shader->UseInstances) {
        FLERROR("AddSampler cannot add an instance sampler for a shader that does not use instances.");
        return false;
    }

    // Samples can't be used for push constants.
    if (Config->Scope == SHADER_SCOPE_LOCAL) {
        FLERROR("AddSampler cannot add a sampler at local scope.");
        return false;
    }

    // Verify the name is valid and unique.
    if (!UniformNameValid(Shader, Config->Name) || !ShaderUniformAddStateValid(Shader)) {
        return false;
    }

    // If global, push into the global list.
    UInt32 Location = 0;
    if (Config->Scope == SHADER_SCOPE_GLOBAL) {
        UInt32 GlobalTextureCount = VectorSize(Shader->GlobalTextureMaps);
        if (GlobalTextureCount + 1 > StatePtr->Config.MaxGlobalTextures) {
            FLERROR("Shader global texture count %i exceeds max of %i", GlobalTextureCount, StatePtr->Config.MaxGlobalTextures);
            return false;
        }
        Location = GlobalTextureCount;
        // NOTE: creating a default texture map to be used here. Can always be updated later.
        TextureMap DefaultMap = {0};
        DefaultMap.FilterMagnify = TEXTURE_FILTER_MODE_LINEAR;
        DefaultMap.FilterMinify = TEXTURE_FILTER_MODE_LINEAR;
        DefaultMap.RepeatU = DefaultMap.RepeatV = DefaultMap.RepeatW = TEXTURE_REPEAT_REPEAT;
        DefaultMap.Use = TEXTURE_USE_UNKNOWN;
        if (!CrystalTextureMapAcquireResources(&DefaultMap)) {
            FLERROR("Failed to acquire resources for global texture map during shader creation.");
            return false;
        }

        // Allocate a pointer assign the texture, and push into global texture maps.
        // NOTE: This allocation is only done for global texture maps.
        TextureMap* Map = FMAllocate(sizeof(TextureMap), MEMORY_TAG_RENDERER);
        *Map = DefaultMap;
        Map->Texture = TextureSystemGetDefault();
        VectorAppend(Shader->GlobalTextureMaps, Map);
    } else {
        // Otherwise, it's instance-level, so keep count of how many need to be added during the resource acquisition.
        if (Shader->InstanceTextureCount + 1 > StatePtr->Config.MaxInstanceTextures) {
            FLERROR("Shader instance texture count %i exceeds max of %i", Shader->InstanceTextureCount, StatePtr->Config.MaxInstanceTextures);
            return false;
        }
        Location = Shader->InstanceTextureCount;
        Shader->InstanceTextureCount++;
    }

    // Treat it like a uniform. NOTE: In the case of samplers, out_location is used to determine the
    // hashtable entry's 'location' field value directly, and is then set to the index of the uniform array.
    // This allows location lookups for samplers as if they were uniforms as well (since technically they are).
    // TODO: might need to store this elsewhere
    if (!UniformAdd(Shader, Config->Name, 0, Config->Type, Config->Scope, Location, true)) {
        FLERROR("Unable to add sampler uniform.");
        return false;
    }

    return true;
}

Bool8 AddUniform(Shader* Shader, ShaderUniformConfig* Config) {
    if (!ShaderUniformAddStateValid(Shader) || !UniformNameValid(Shader, Config->Name)) {
        return false;
    }
    return UniformAdd(Shader, Config->Name, Config->Size, Config->Type, Config->Scope, 0, false);
}

UInt32 GetShaderID(const char* ShaderName) {
    UInt32 ShaderID = InvalidID;
    if (!HashtableGet(&StatePtr->Lookup, ShaderName, &ShaderID)) {
        FLERROR("There is no shader registered named '%s'.", ShaderName);
        return InvalidID;
    }
    return ShaderID;
}

UInt32 NewShaderID() {
    for (UInt32 i = 0; i < StatePtr->Config.MaxShaderCount; ++i) {
        if (StatePtr->Shaders[i].ID == InvalidID) {
            return i;
        }
    }
    return InvalidID;
}

Bool8 UniformAdd(Shader* Shader, const char* UniformName, UInt32 Size, ShaderUniformType Type, ShaderScope Scope, UInt32 SetLocation, Bool8 IsSampler) {
    UInt32 UniformCount = VectorSize(Shader->Uniforms);
    if (UniformCount + 1 > StatePtr->Config.MaxUniformCount) {
        FLERROR("A shader can only accept a combined maximum of %d uniforms and samplers at global, instance and local scopes.", StatePtr->Config.MaxUniformCount);
        return false;
    }
    ShaderUniform Entry;
    Entry.Index = UniformCount;  // Index is saved to the hashtable for lookups.
    Entry.Scope = Scope;
    Entry.Type = Type;
    Bool8 IsGlobal = (Scope == SHADER_SCOPE_GLOBAL);
    if (IsSampler) {
        // Just use the passed in location
        Entry.Location = SetLocation;
    } else {
        Entry.Location = Entry.Index;
    }

    if (Scope != SHADER_SCOPE_LOCAL) {
        Entry.SetIndex = (UInt32)Scope;
        Entry.Offset = IsSampler ? 0 : IsGlobal ? Shader->GlobalUBOSize
                                                  : Shader->UBOSize;
        Entry.Size = IsSampler ? 0 : Size;
    } else {
        if (Entry.Scope == SHADER_SCOPE_LOCAL && !Shader->UseLocals) {
            FLERROR("Cannot add a locally-scoped uniform for a shader that does not support locals.");
            return false;
        }
        // Push a new aligned range (align to 4, as required by Vulkan spec)
        Entry.SetIndex = InvalidIDUInt8;
        Range Range = GetAlignedRange(Shader->PushConstantSize, Size, 4);
        // utilize the aligned offset/range
        Entry.Offset = Range.Offset;
        Entry.Size = Range.Size;

        // Track in configuration for use in initialization.
        Shader->PushConstantRanges[Shader->PushConstantRangeCount] = Range;
        Shader->PushConstantRangeCount++;

        // Increase the push constant's size by the total value.
        Shader->PushConstantSize += Range.Size;
    }

    if (!HashtableSet(&Shader->UniformLookup, UniformName, &Entry.Index)) {
        FLERROR("Failed to add uniform.");
        return false;
    }
    VectorAppend(Shader->Uniforms, Entry);

    if (!IsSampler) {
        if (Entry.Scope == SHADER_SCOPE_GLOBAL) {
            Shader->GlobalUBOSize += Entry.Size;
        } else if (Entry.Scope == SHADER_SCOPE_INSTANCE) {
            Shader->UBOSize += Entry.Size;
        }
    }

    return true;
}

Bool8 UniformNameValid(Shader* Shader, const char* UniformName) {
    if (!UniformName || !StringLength(UniformName)) {
        FLERROR("Uniform name must exist.");
        return false;
    }
    UInt16 Location;
    if (HashtableGet(&Shader->UniformLookup, UniformName, &Location) && Location != InvalidIDUInt16) {
        FLERROR("A uniform by the name '%s' already exists on shader '%s'.", UniformName, Shader->Name);
        return false;
    }
    return true;
}

Bool8 ShaderUniformAddStateValid(Shader* Shader) {
    if (Shader->State != SHADER_STATE_UNINITIALIZED) {
        FLERROR("Uniforms may only be added to shaders before initialization.");
        return false;
    }
    return true;
}