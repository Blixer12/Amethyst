#include "ImageLoader.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"

#include "Resources/ResourceDef.h"

#include "Systems/ResourceSystem.h"

#include "Platform/Filesystem.h"

#include "LoaderUtils.h"

#define STB_IMAGE_IMPLEMENTATION
#include "Vendor/StbImage.h"

Bool8 ImageLoaderLoad(struct ResourceLoader* Self, const char* Name, Resource* Resource)
{
    if (!Self || !Name || !Resource)
    {
        return false;
    }

    char* FormatString = "%s/%s/%s%s";  // No subfolders still...
    const Int32 RequiredChannelCount = 4; // Standard RGBA, practically used everywhere!
    stbi_set_flip_vertically_on_load(true); // The memory of a image is fliped in memory by default (idk why, but it is a fun fact!)
    char FullFilePath[4096]; // Probably wont overflow (unless you SERIOUSLY use a BUNCH of subfolders!)

    // Try different extensions.
    #define ImageExtensionCount 4
        Bool8 Found = false;
        char* Extensions[ImageExtensionCount] = {".tga", ".png", ".jpg", ".bmp"};
        for (UInt32 i = 0; i < ImageExtensionCount; ++i) {
            StringFormat(FullFilePath, FormatString, ResourceSystemBasePath(), Self->TypePath, Name, Extensions[i]);
            if (FilesystemExists(FullFilePath)) {
                Found = true;
                break;
            }
        }

        if (!Found) {
            FLERROR("Image resource loader failed find file '%s' or with any supported extension", FullFilePath);
            return false;
        }

    Int32 Width;
    Int32 Height;
    Int32 ChannelCount;

    // Extend this!
    UInt8* Data = stbi_load(
        FullFilePath,
        &Width,
        &Height,
        &ChannelCount,
        RequiredChannelCount);

    // // Check for a failure reason. If there is one, abort, clear memory if allocated, return false.
    //const char* FailReason = stbi_failure_reason();
    //if (FailReason)
    //{
    //   FLERROR("Image resource loader failed to load file '%s': %s", FullFilePath, FailReason);
    //   stbi__err(0, 0);
    //
    //   if (Data) stbi_image_free(Data);
    //
    //   return false;
    //}

    if (!Data)
    {
        FLERROR("Image resource loader failed to load file '%s'", FullFilePath);
        return false;
    }

    // Allocator probably here
    Resource->FullPath = StringDuplicate(FullFilePath);

    ImageResourceData* ResourceData = FMAllocate(sizeof(ImageResourceData), MEMORY_TAG_TEXTURE);
    ResourceData->Pixels = Data;
    ResourceData->Width = Width;
    ResourceData->Height = Height;
    ResourceData->ChannelCount = RequiredChannelCount;

    Resource->Data = ResourceData;
    Resource->DataSize = sizeof(ImageResourceData);
    Resource->Name = Name;

    return true;
}

void ImageLoaderUnload(struct ResourceLoader* Self, Resource* Resource)
{
    if (!ResourceUnload(Self, Resource, MEMORY_TAG_TEXTURE))
    {
        FLWARN("ImageLoaderUnload called w/ nullptr for self or resource");
    }
}

ResourceLoader ImageResourceLoaderCreate()
{
    ResourceLoader Loader;
    Loader.Type = RESOURCE_TYPE_IMAGE;
    Loader.CustomType = 0;
    Loader.Load = ImageLoaderLoad;
    Loader.Unload = ImageLoaderUnload;
    Loader.TypePath = "Textures";

    return Loader;
}