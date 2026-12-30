#include "TextureSystem.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/FMutex.h"
#include "Core/Memory.h"
#include "Containers/Hashtable.h"

#include "Renderer/CrystalFrontend.h"

#include "Systems/ResourceSystem.h"
#include "Systems/JobSystem.h"

typedef struct TextureSystemState {
    TextureSystemConfig Config;
    // FMutex StateMutex;

    Texture DefaultTexture;
    Texture DefaultDiffuseTexture;
    Texture DefaultSpecularTexture;
    Texture DefaultNormalTexture;

    // Array of registered textures.
    Texture* RegisteredTextures;

    // Hashtable for texture lookups.
    Hashtable RegisteredTextureTable;
} TextureSystemState;

typedef struct TextureReference {
    UInt64 ReferenceCount;
    UInt32 Handle;
    Bool8 AutoRelease;
} TextureReference;

// Also used as ResultData from job.
typedef struct TextureLoadParams {
    char* ResourceName;
    Texture* OutTexture;
    Texture TempTexture;
    UInt32 CurrentGeneration;
    Resource ImageResource;
} TextureLoadParams;

static TextureSystemState* StatePtr = 0;

Bool8 CreateDefaultTextures(TextureSystemState* State);
void DestroyDefaultTextures(TextureSystemState* State);
Bool8 LoadTexture(const char* TextureName, Texture* T);
Bool8 LoadCubeTextures(const char* Name, const char TextureNames[6][TextureNameMaxLength], Texture* T);
void DestroyTexture(Texture* T);
Bool8 ProcessTextureReference(const char* Name, TextureType Type, Int8 ReferenceDifference, Bool8 AutoRelease, Bool8 SkipLoad, UInt32* TextureID);

Bool8 TextureSystemInitialize(UInt64* MemoryRequirement, void* State, TextureSystemConfig Config)
{
    if (Config.MaxTextureCount == 0) {
        FLFATAL("TextureSystemInitialize - Config.MaxTextureCount must be > 0.");
        return false;
    }

    // Block of memory will contain state structure, then block for array, then block for hashtable.
    UInt64 StructRequirement = sizeof(TextureSystemState);
    UInt64 ArrayRequirement = sizeof(Texture) * Config.MaxTextureCount;
    UInt64 HashtableRequirement = sizeof(TextureReference) * Config.MaxTextureCount;
    *MemoryRequirement = StructRequirement + ArrayRequirement + HashtableRequirement;

    if (!State) {
        return true;
    }

    StatePtr = State;
    StatePtr->Config = Config;

    // The array block is after the state. Already allocated, so just set the pointer.
    void* ArrayBlock = State + StructRequirement;
    StatePtr->RegisteredTextures = ArrayBlock;

    // Hashtable block is after array.
    void* HashtableBlock = ArrayBlock + ArrayRequirement;

    // Create a hashtable for texture lookups.
    HashtableCreate(sizeof(TextureReference), Config.MaxTextureCount, HashtableBlock, false, &StatePtr->RegisteredTextureTable);

    // Fill the hashtable with invalid references to use as a default.
    TextureReference InvalidReference;
    InvalidReference.AutoRelease = false;
    InvalidReference.Handle = InvalidID;  // Primary reason for needing default values.
    InvalidReference.ReferenceCount = 0;
    HashtableFill(&StatePtr->RegisteredTextureTable, &InvalidReference);

    // Invalidate all textures in the array.
    UInt32 Count = StatePtr->Config.MaxTextureCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->RegisteredTextures[i].ID = InvalidID;
        StatePtr->RegisteredTextures[i].Generation = InvalidID;
    }

    // Create default textures for use in the system.
    if (!CreateDefaultTextures(StatePtr))
    {
        FLFATAL("Failed to create default textures, Application cannot run!");
        return false;
    }

    return true;
}

void TextureSystemShutdown(void* State)
{
    (void)State;
    if (StatePtr) {
        // Destroy all loaded textures.
        for (UInt32 i = 0; i < StatePtr->Config.MaxTextureCount; ++i) {
            Texture* T = &StatePtr->RegisteredTextures[i];
            if (T->Generation != InvalidID) {
                CrystalTextureDestroy(T);
            }
        }

        DestroyDefaultTextures(StatePtr);
    }

    StatePtr = 0;
}

Texture* TextureSystemAcquire(const char* Name, Bool8 AutoRelease)
{
    if (StringsEqualI(Name, DefaultTextureName)) {
        FLWARN("TextureSystemAcquire called for default texture. Use TextureSystemGetDefault for texture 'Default'.");
        return &StatePtr->DefaultTexture;
    }

    UInt32 ID = InvalidID;
    // NOTE: Increments reference count, or creates new entry.
    if (!ProcessTextureReference(Name, TEXTURE_TYPE_2D, 1, AutoRelease, false, &ID)) {
        FLERROR("TextureSystemAcquire failed to obtain a new texture id.");
        return nullptr;
    }

    return &StatePtr->RegisteredTextures[ID];
}

Texture* TextureSystemAcquireCube(const char* Name, Bool8 AutoRelease) {
    // Return default texture, but warn about it since this should be returned via GetDefaultTexture();
    // TODO: Check against other default texture names?
    if (StringsEqualI(Name, DefaultTextureName)) {
        FLWARN("TextureSystemAcquireCube called for default texture. Use TextureSystemGetDefault for texture 'Default'.");
        return &StatePtr->DefaultTexture;
    }

    UInt32 ID = InvalidID;
    // NOTE: Increments reference count, or creates new entry.
    if (!ProcessTextureReference(Name, TEXTURE_TYPE_CUBE, 1, AutoRelease, false, &ID)) {
        FLERROR("TextureSystemAcquireCube failed to obtain a new texture id.");
        return nullptr;
    }

    return &StatePtr->RegisteredTextures[ID];
}

Texture* TextureSystemAcquireWriteable(const char* Name, UInt32 Width, UInt32 Height, UInt8 ChannelCount, Bool8 HasTransparency) {
    UInt32 ID = InvalidID;
    // NOTE: Wrapped textures are never auto-released because it means that thier
    // resources are created and managed somewhere within the renderer internals.
    if (!ProcessTextureReference(Name, TEXTURE_TYPE_2D, 1, false, true, &ID)) {
        FLERROR("TextureSystemAcquireWriteable failed to obtain a new texture id.");
        return nullptr;
    }
    Texture* Texture = &StatePtr->RegisteredTextures[ID];
    Texture->ID = ID;
    StringNcopy(Texture->Name, Name, TextureNameMaxLength);
    Texture->Width = Width;
    Texture->Height = Height;
    Texture->ChannelCount = ChannelCount;
    Texture->Generation = InvalidID;
    Texture->Flags |= HasTransparency ? TEXTURE_FLAG_HAS_TRANSPARENCY : 0;
    Texture->Flags |= TEXTURE_FLAG_IS_WRITEABLE;
    Texture->InternalData = 0;
    CrystalTextureCreateWriteable(Texture);
    return Texture;
}

void TextureSystemRelease(const char* Name)
{
    // Ignore release requests for the default texture.
    if (StringsEqualI(Name, DefaultTextureName) || StringsEqualI(Name, DefaultSpecularTextureName) || StringsEqualI(Name, DefaultNormalTextureName) || StringsEqualI(Name, DefaultDiffuseTextureName)) {
        return;
    }

    UInt32 ID = InvalidID;
    // NOTE: Decrement the reference count.
    if (!ProcessTextureReference(Name, TEXTURE_TYPE_2D, -1, false, false, &ID)) {
        FLERROR("TextureSystemRelease failed to release texture '%s' properly.", Name);
    }
}

void TextureSystemWrapInternal(const char* Name, UInt32 Width, UInt32 Height, UInt8 ChannelCount, Bool8 HasTransparency, Bool8 IsWriteable, Bool8 RegisterTexture, void* InternalData, Texture* OutTexture) {
    UInt32 ID = InvalidID;
    Texture* TexturePtr = 0;
    if (RegisterTexture) {
        // NOTE: Wrapped textures are never auto-released because it means that thier
        // resources are created and managed somewhere within the renderer internals.
        if (!ProcessTextureReference(Name, TEXTURE_TYPE_2D, 1, false, true, &ID)) {
            FLERROR("TextureSystemWrapInternal failed to obtain a new texture id.");
            return;
        }
        TexturePtr = &StatePtr->RegisteredTextures[ID];
    } else {
         if (OutTexture) {
            TexturePtr = OutTexture;
        } else {
            TexturePtr = FMAllocate(sizeof(Texture), MEMORY_TAG_TEXTURE);
            // KTRACE("texture_system_wrap_internal created texture '%s', but not registering, resulting in an allocation. It is up to the caller to free this memory.", name);
        }
    }

    TexturePtr->ID = ID;
    StringNcopy(TexturePtr->Name, Name, TextureNameMaxLength);
    TexturePtr->Width = Width;
    TexturePtr->Height = Height;
    TexturePtr->ChannelCount = ChannelCount;
    TexturePtr->Generation = InvalidID;
    TexturePtr->Flags |= HasTransparency ? TEXTURE_FLAG_HAS_TRANSPARENCY : 0;
    TexturePtr->Flags |= IsWriteable ? TEXTURE_FLAG_IS_WRITEABLE : 0;
    TexturePtr->Flags |= TEXTURE_FLAG_IS_WRAPPED;
    TexturePtr->InternalData = InternalData;
}

Bool8 TextureSystemSetInternal(Texture* Texture, void* InternalData) {
    if (Texture) {
        Texture->InternalData = InternalData;
        Texture->Generation++;
        return true;
    }
    return false;
}

Bool8 TextureSystemResize(Texture* Texture, UInt32 Width, UInt32 Height, Bool8 RegenerateInternalData) {
    if (Texture) {
        if (!(Texture->Flags & TEXTURE_FLAG_IS_WRITEABLE)) {
            FLWARN("TextureSystemResize should not be called on textures that are not writeable.");
            return false;
        }
        Texture->Width = Width;
        Texture->Height = Height;
        // Only allow this for writeable textures that are not wrapped.
        // Wrapped textures can call texture_system_set_internal then call
        // this function to get the above parameter updates and a generation
        // update.
        if (!(Texture->Flags & TEXTURE_FLAG_IS_WRAPPED) && RegenerateInternalData) {
            // Regenerate internals for the new size.
            CrystalTextureResize(Texture, Width, Height);
            return false;
        }
        Texture->Generation++;
        return true;
    }
    return false;
}

Bool8 TextureSystemWriteData(Texture* Texture, UInt32 Offset, UInt32 Size, void* Data) {
    if (Texture) {
        CrystalTextureWriteData(Texture, Offset, Size, Data);
        return true;
    }

    return false;
}

#define ReturnTexturePtrOrNullptr(Texture, FunctionName)                                             \
    if (StatePtr) {                                                                                  \
        return &Texture;                                                                             \
    }                                                                                                \
    FLERROR("%s called before texture system initialization! Null pointer returned.", FunctionName); \
    return nullptr;

Texture* TextureSystemGetDefault() 
{
    ReturnTexturePtrOrNullptr(StatePtr->DefaultTexture, "TextureSystemGetDefault");
}

Texture* TextureSystemGetDefaultDiffuse() 
{
    ReturnTexturePtrOrNullptr(StatePtr->DefaultDiffuseTexture, "TextureSystemGetDefaultDiffuse");
}

Texture* TextureSystemGetDefaultSpecular() 
{
    ReturnTexturePtrOrNullptr(StatePtr->DefaultSpecularTexture, "TextureSystemGetDefaultSpecular");
}

Texture* TextureSystemGetDefaultNormal() 
{
    ReturnTexturePtrOrNullptr(StatePtr->DefaultNormalTexture, "TextureSystemGetDefaultNormal");
}

Bool8 CreateDefaultTextures(TextureSystemState* State)
{
    (void)State;
    // NOTE: Creates a default texture, 256x256 checkerboard on the fly!
    // Eliminates Asset Dependency! (Stored IN-MEMORY!! not on disc!!)

    // FLTRACE("Creating Default Texture");
    constexpr UInt32 TextureDimensions = 256;
    constexpr UInt32 Channels = 4;
    constexpr UInt32 PixelCount = TextureDimensions * TextureDimensions;
    UInt8 Pixels[PixelCount * Channels];

    FMSetMemory(Pixels, 255, sizeof(UInt8) * PixelCount * Channels);


    for (UInt64 Row = 0; Row < TextureDimensions; Row++)
    {
        for (UInt64 Column = 0; Column < TextureDimensions; Column++)
        {
            UInt64 Index = (Row * TextureDimensions) + Column;
            UInt64 IndexChannels = Index * Channels;
            if (Row % 4) {
                if (Column % 4) {
                    Pixels[IndexChannels + 0] = 128;
                    Pixels[IndexChannels + 1] = 0;
                    Pixels[IndexChannels + 2] = 255;
                }
            } else {
                if (!(Column % 4)) {
                    Pixels[IndexChannels + 0] = 128;
                    Pixels[IndexChannels + 1] = 0;
                    Pixels[IndexChannels + 2] = 255;
                }
            }
        } 
    }
    
    StringNcopy(State->DefaultTexture.Name, DefaultTextureName, TextureNameMaxLength);
    State->DefaultTexture.Width = TextureDimensions;
    State->DefaultTexture.Height = TextureDimensions;
    State->DefaultTexture.ChannelCount = Channels;
    State->DefaultTexture.Generation = InvalidID;
    State->DefaultTexture.Flags = 0;
    State->DefaultTexture.Type = TEXTURE_TYPE_2D;

    CrystalTextureCreate(Pixels, &StatePtr->DefaultTexture);

    StatePtr->DefaultTexture.Generation = InvalidID;

    // Diffuse texture.
    // FLTRACE("Creating default diffuse texture...");
    UInt8 DiffusePixels[16 * 16 * 4];
    // Default diffuse map is all white.
    FMSetMemory(DiffusePixels, 255, sizeof(UInt8) * 16 * 16 * 4);
    StringNcopy(State->DefaultDiffuseTexture.Name, DefaultDiffuseTextureName, TextureNameMaxLength);
    State->DefaultDiffuseTexture.Width = 16;
    State->DefaultDiffuseTexture.Height = 16;
    State->DefaultDiffuseTexture.ChannelCount = 4;
    State->DefaultDiffuseTexture.Generation = InvalidID;
    State->DefaultDiffuseTexture.Flags = 0;
    State->DefaultDiffuseTexture.Type = TEXTURE_TYPE_2D;
    CrystalTextureCreate(DiffusePixels, &State->DefaultDiffuseTexture);
    // Manually set the texture generation to invalid since this is a default texture.
    State->DefaultDiffuseTexture.Generation = InvalidID;

    // Specular texture.
    // FLTRACE("Creating default specular texture...");
    UInt8 SpecularPixels[16 * 16 * 4];
    // Default spec map is black (no specular)
    FMSetMemory(SpecularPixels, 0, sizeof(UInt8) * 16 * 16 * 4);
    StringNcopy(State->DefaultSpecularTexture.Name, DefaultSpecularTextureName, TextureNameMaxLength);
    State->DefaultSpecularTexture.Width = 16;
    State->DefaultSpecularTexture.Height = 16;
    State->DefaultSpecularTexture.ChannelCount = 4;
    State->DefaultSpecularTexture.Generation = InvalidID;
    State->DefaultSpecularTexture.Flags = 0;
    State->DefaultSpecularTexture.Type = TEXTURE_TYPE_2D;
    CrystalTextureCreate(SpecularPixels, &State->DefaultSpecularTexture);
    // Manually set the texture generation to invalid since this is a default texture.
    State->DefaultSpecularTexture.Generation = InvalidID;

    // Normal texture.
    // FLTRACE("Creating default normal texture...");
    UInt8 NormalPixels[16 * 16 * 4];  // w * h * channels
    FMSetMemory(NormalPixels, 0, sizeof(UInt8) * 16 * 16 * 4);

    // Each pixel.
    for (UInt64 Row = 0; Row < 16; ++Row) {
        for (UInt64 Column = 0; Column < 16; ++Column) {
            UInt64 Index = (Row * 16) + Column;
            UInt64 IndexBPP = Index * Channels;
            // Set blue, z-axis by default and alpha.
            NormalPixels[IndexBPP + 0] = 128; // X = 0.0
            NormalPixels[IndexBPP + 1] = 128; // Y = 0.0
            NormalPixels[IndexBPP + 2] = 255; // Z = +1.0
            NormalPixels[IndexBPP + 3] = 255; // A
        }
    }

    StringNcopy(State->DefaultNormalTexture.Name, DefaultNormalTextureName, TextureNameMaxLength);
    State->DefaultNormalTexture.Width = 16;
    State->DefaultNormalTexture.Height = 16;
    State->DefaultNormalTexture.ChannelCount = 4;
    State->DefaultNormalTexture.Generation = InvalidID;
    State->DefaultNormalTexture.Flags = 0;
    State->DefaultNormalTexture.Type = TEXTURE_TYPE_2D;
    CrystalTextureCreate(NormalPixels, &State->DefaultNormalTexture);
    // Manually set the texture generation to invalid since this is a default texture.
    State->DefaultNormalTexture.Generation = InvalidID;

    return true;
}

void DestroyDefaultTextures(TextureSystemState* State) {
    if (State) {
        DestroyTexture(&State->DefaultTexture);
        DestroyTexture(&State->DefaultDiffuseTexture);
        DestroyTexture(&State->DefaultSpecularTexture);
        DestroyTexture(&State->DefaultNormalTexture);
    }
}

void TextureCreate(Texture* T)
{
    FMZeroMemory(T, sizeof(Texture));
    T->Generation = InvalidID;
}

void TextureLoadJobSuccess(void* Parameters) {
    TextureLoadParams* TextureParams = (TextureLoadParams*)Parameters;
    if (!TextureParams) {
        return;
    }

    // This also handles the GPU upload. Can't be jobified until the renderer is multithreaded.
    ImageResourceData* ResourceData = (ImageResourceData*)TextureParams->ImageResource.Data;
    Texture* OutTexture = TextureParams->OutTexture;

    if (!ResourceData || !ResourceData->Pixels || !OutTexture) {
        FLERROR("TextureLoadJobSuccess - Invalid for '%s' (Data=%p, Pixels=%p, OutTex=%p).",
                TextureParams->ResourceName ? TextureParams->ResourceName : "<unknown>",
                (void*)ResourceData,
                ResourceData ? (void*)ResourceData->Pixels : 0,
                (void*)OutTexture);
        ResourceSystemUnload(&TextureParams->ImageResource);
        if (TextureParams->ResourceName) {
            UInt32 Length = StringLength(TextureParams->ResourceName);
            FMFree(TextureParams->ResourceName, sizeof(char) * Length + 1, MEMORY_TAG_STRING);
            TextureParams->ResourceName = 0;
        }
        return;
    }

    // Acquire internal texture resources and upload to GPU. Can't be jobified until the renderer is multithreaded.
    CrystalTextureCreate(ResourceData->Pixels, &TextureParams->TempTexture);

    // Take a copy of the old texture.
    Texture Old = *OutTexture;
    UInt32 AssignedID = OutTexture->ID;

    // Assign the temp texture to the pointer.
    *OutTexture = TextureParams->TempTexture;
    OutTexture->ID = AssignedID;

    // Destroy the old texture.
    if (Old.InternalData) {
        CrystalTextureDestroy(&Old);
    }
    FMZeroMemory(&Old, sizeof(Texture));

    if (TextureParams->CurrentGeneration == InvalidID) {
        OutTexture->Generation = 0;
    } else {
        OutTexture->Generation = TextureParams->CurrentGeneration + 1;
    }

    FLTRACE("Successfully loaded texture '%s'.", TextureParams->ResourceName);

    // Clean up data.
    ResourceSystemUnload(&TextureParams->ImageResource);
    if (TextureParams->ResourceName) {
        UInt32 length = StringLength(TextureParams->ResourceName);
        FMFree(TextureParams->ResourceName, sizeof(char) * length + 1, MEMORY_TAG_STRING);
        TextureParams->ResourceName = 0;
    }
}

void TextureLoadJobFail(void* Parameters) {
    TextureLoadParams* TextureParams = (TextureLoadParams*)Parameters;
    if (!TextureParams) {
        return;
    }

    FLERROR("Failed to load texture '%s'.", TextureParams->ResourceName);

    ResourceSystemUnload(&TextureParams->ImageResource);
    if (TextureParams->ResourceName) {
        UInt32 Length = StringLength(TextureParams->ResourceName);
        FMFree(TextureParams->ResourceName, sizeof(char) * Length + 1, MEMORY_TAG_STRING);
        TextureParams->ResourceName = 0;
    }
}

Bool8 TextureLoadJobStart(void* Parameters, void* ResultData) {
    TextureLoadParams* LoadParams = (TextureLoadParams*)Parameters;
    if (!LoadParams || !LoadParams->OutTexture || !ResultData) {
        return false;
    }

    LoadParams->CurrentGeneration = LoadParams->OutTexture->Generation;
    FMZeroMemory(&LoadParams->TempTexture, sizeof(Texture));

    ImageResourceParams ResourceParams;
    ResourceParams.FlipY = true;

    Bool8 Result = ResourceSystemLoad(LoadParams->ResourceName, RESOURCE_TYPE_IMAGE, &ResourceParams, &LoadParams->ImageResource);
    ImageResourceData* ResourceData = (ImageResourceData*)LoadParams->ImageResource.Data;

    if (!Result || !ResourceData || !ResourceData->Pixels ||
        ResourceData->Width == 0 || ResourceData->Height == 0 || ResourceData->ChannelCount == 0) {
        FMZeroMemory(ResultData, sizeof(TextureLoadParams));
        FMCopyMemory(ResultData, LoadParams, sizeof(TextureLoadParams));
        return false;
    }

    // Use a temporary texture to load into.
    LoadParams->TempTexture.Type = LoadParams->OutTexture->Type;
    LoadParams->TempTexture.ID = LoadParams->OutTexture->ID;
    LoadParams->TempTexture.Width = ResourceData->Width;
    LoadParams->TempTexture.Height = ResourceData->Height;
    LoadParams->TempTexture.ChannelCount = ResourceData->ChannelCount;

    UInt64 TotalSize = (UInt64)LoadParams->TempTexture.Width * LoadParams->TempTexture.Height * LoadParams->TempTexture.ChannelCount;
    // Check for transparency
    Bool8 HasTransparency = false;
    if (LoadParams->TempTexture.ChannelCount == 4) {
        for (UInt64 i = 0; i < TotalSize; i += 4) {
            UInt8 a = ResourceData->Pixels[i + 3];
            if (a < 255) {
                HasTransparency = true;
                break;
            }
        }
    }

    // Take a copy of the name.
    StringNcopy(LoadParams->TempTexture.Name, LoadParams->ResourceName, TextureNameMaxLength);
    LoadParams->TempTexture.Generation = InvalidID;
    LoadParams->TempTexture.Flags |= HasTransparency ? TEXTURE_FLAG_HAS_TRANSPARENCY : 0;

    // NOTE: TextureLoadParams is copied into ResultData for the main-thread completion callback.
    FMZeroMemory(ResultData, sizeof(TextureLoadParams));
    FMCopyMemory(ResultData, LoadParams, sizeof(TextureLoadParams));
    return true;
}

Bool8 LoadTexture(const char* TextureName, Texture* T) {
    // Kick off a texture loading job. Only handles loading from disk
    // to CPU. GPU upload is handled after completion of this job.
    TextureLoadParams Params;
    Params.ResourceName = StringDuplicate(TextureName);
    Params.OutTexture = T;
    Params.ImageResource = (Resource){};
    Params.CurrentGeneration = T->Generation;
    Params.TempTexture = (Texture){};

    JobInfo Job = JobCreate(TextureLoadJobStart, TextureLoadJobSuccess, TextureLoadJobFail, &Params, sizeof(TextureLoadParams), sizeof(TextureLoadParams));
    JobSystemSubmit(Job);
    return true;
}

Bool8 LoadCubeTextures(const char* Name, const char TextureNames[6][TextureNameMaxLength], Texture* T) {
    UInt8* Pixels = 0;
    UInt64 ImageSize = 0;
    for (UInt8 i = 0; i < 6; ++i) {
        ImageResourceParams Params;
        Params.FlipY = false;

        Resource ImageResource;
        if (!ResourceSystemLoad(TextureNames[i], RESOURCE_TYPE_IMAGE, &Params, &ImageResource)) {
            FLERROR("LoadCubeTextures() - Failed to load image resource for texture '%s'", TextureNames[i]);
            return false;
        }

        ImageResourceData* ResourceData = ImageResource.Data;
        if (!Pixels) {
            T->Width = ResourceData->Width;
            T->Height = ResourceData->Height;
            T->ChannelCount = ResourceData->ChannelCount;
            T->Flags = 0;
            T->Generation = 0;
            // Take a copy of the name.
            StringNcopy(T->Name, Name, TextureNameMaxLength);

            ImageSize = T->Width * T->Height * T->ChannelCount;
            // NOTE: no need for transparency in cube maps, so not checking for it.

            Pixels = FMAllocate(sizeof(UInt8) * ImageSize * 6, MEMORY_TAG_ARRAY);
        } else {
            // Verify all textures are the same size.
            if (T->Width != ResourceData->Width || T->Height != ResourceData->Height || T->ChannelCount != ResourceData->ChannelCount) {
                FLERROR("LoadCubeTextures - All textures must be the same resolution and bit depth.");
                FMFree(Pixels, sizeof(UInt8) * ImageSize * 6, MEMORY_TAG_ARRAY);
                Pixels = 0;
                return false;
            }
        }

        // Copy to the relevant portion of the array.
        FMCopyMemory(Pixels + ImageSize * i, ResourceData->Pixels, ImageSize);

        // Clean up data.
        ResourceSystemUnload(&ImageResource);
    }

    // Acquire internal texture resources and upload to GPU.
    CrystalTextureCreate(Pixels, T);

    FMFree(Pixels, sizeof(UInt8) * ImageSize * 6, MEMORY_TAG_ARRAY);
    Pixels = 0;

    return true;
}

void DestroyTexture(Texture* T)
{
    CrystalTextureDestroy(T);

    FMZeroMemory(T->Name, sizeof(char) * TextureNameMaxLength);
    FMZeroMemory(T, sizeof(Texture));
    T->ID = InvalidID;
    T->Generation = InvalidID;
}

Bool8 ProcessTextureReference(const char* Name, TextureType Type, Int8 ReferenceDifference, Bool8 AutoRelease, Bool8 SkipLoad, UInt32* TextureID)
{
    *TextureID = InvalidID;
    if (StatePtr) {
        TextureReference Reference;
        if (HashtableGet(&StatePtr->RegisteredTextureTable, Name, &Reference)) {
            // If the reference count starts off at zero, one of two things can be
            // true. If incrementing references, this means the entry is new. If
            // decrementing, then the texture doesn't exist _if_ not auto-releasing.
            if (Reference.ReferenceCount == 0 && ReferenceDifference > 0) {
                if (ReferenceDifference > 0) {
                    // This can only be changed the first time a texture is loaded.
                    Reference.AutoRelease = AutoRelease;
                } else {
                    if (Reference.AutoRelease) {
                        FLWARN("Tried to release non-existent texture: '%s'", Name);
                        return false;
                    } else {
                        FLWARN("Tried to release a texture where autorelease=false, but references was already 0.");
                        // Still count this as a success, but warn about it.
                        return true;
                    }
                }
            }

            Reference.ReferenceCount += ReferenceDifference;

            // Take a copy of the name since it would be wiped out if destroyed,
            // (as passed in name is generally a pointer to the actual texture's name).
            char NameCopy[TextureNameMaxLength];
            StringNcopy(NameCopy, Name, TextureNameMaxLength);

            // If decrementing, this means a release.
            if (ReferenceDifference < 0) {
                // Check if the reference count has reached 0. If it has, and the reference
                // is set to auto-release, destroy the texture.
                if (Reference.ReferenceCount == 0 && Reference.AutoRelease) {
                    Texture* Texture = &StatePtr->RegisteredTextures[Reference.Handle];

                    // Destroy/reset texture.
                    DestroyTexture(Texture);

                    // Reset the reference.
                    Reference.Handle = InvalidID;
                    Reference.AutoRelease = false;
                    // FLTRACE("Released texture '%s'., Texture unloaded because reference count = 0 and AutoRelease=true.", NameCopy);
                } else {
                    // FLTRACE("Released texture '%s', now has a reference count of '%i' (AutoRelease = %s).", NameCopy, Reference.ReferenceCount, Reference.AutoRelease ? "true" : "false");
                }

            } else {
                // Incrementing. Check if the handle is new or not.
                if (Reference.Handle == InvalidID) {
                    // This means no texture exists here. Find a free index first.
                    UInt32 Count = StatePtr->Config.MaxTextureCount;

                    for (UInt32 i = 0; i < Count; ++i) {
                        if (StatePtr->RegisteredTextures[i].ID == InvalidID) {
                            // A free slot has been found. Use its index as the handle.
                            Reference.Handle = i;
                            *TextureID = i;
                            break;
                        }
                    }

                    // An empty slot was not found, bleat about it and boot out.
                    if (*TextureID == InvalidID) {
                        FLFATAL("ProcessTextureReference - Texture system cannot hold anymore textures. Adjust configuration to allow more.");
                        return false;
                    } else {
                        Texture* Texture = &StatePtr->RegisteredTextures[Reference.Handle];
                        Texture->Type = Type;
                        // Create new texture.
                        if (SkipLoad) {
                            // FLTRACE("Load skipped for texture '%s'. This is expected behaviour.");
                        } else {
                            if (Type == TEXTURE_TYPE_CUBE) {
                                char TextureNames[6][TextureNameMaxLength];

                                // +X,-X,+Y,-Y,+Z,-Z in _cubemap_ space, which is LH y-down
                                StringFormat(TextureNames[0], "%s_+X", Name);  // Right texture
                                StringFormat(TextureNames[1], "%s_-X", Name);  // Left texture
                                StringFormat(TextureNames[2], "%s_+Y", Name);  // Up texture
                                StringFormat(TextureNames[3], "%s_-Y", Name);  // Down texture
                                StringFormat(TextureNames[4], "%s_+Z", Name);  // Front texture
                                StringFormat(TextureNames[5], "%s_-Z", Name);  // Back texture

                                if (!LoadCubeTextures(Name, TextureNames, Texture)) {
                                    *TextureID = InvalidID;
                                    FLERROR("Failed to load cube texture '%s'.", Name);
                                    return false;
                                }
                            } else {
                                if (!LoadTexture(Name, Texture)) {
                                    *TextureID = InvalidID;
                                    FLERROR("Failed to load texture '%s'.", Name);
                                    return false;
                                }
                            }
                            Texture->ID = Reference.Handle;
                        }
                        // FLTRACE("Texture '%s' does not yet exist. Created, and ReferenceCount is now %i.", Name, Reference.ReferenceCount);
                    }
                } else {
                    *TextureID = Reference.Handle;
                    // FLTRACE("Texture '%s' already exists, ReferenceCount increased to %i.", Name, Reference.ReferenceCount);
                }
            }

            // Either way, update the entry.
            HashtableSet(&StatePtr->RegisteredTextureTable, NameCopy, &Reference);
            return true;
        }

        // NOTE: This would only happen in the event something went wrong with the state.
        FLERROR("ProcessTextureReference failed to acquire ID for name '%s'. InvalidID returned.", Name);
        return false;
    }

    FLERROR("ProcessTextureReference called before texture system is initialized.");
    return false;
}