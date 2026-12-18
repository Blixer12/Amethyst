#include "ImageLoader.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"

#include "Resources/ResourceDef.h"

#include "Systems/ResourceSystem.h"

#include "Platform/Filesystem.h"

#include "LoaderUtils.h"

#define STB_IMAGE_IMPLEMENTATION
// Use the alr provided file system
#define STBI_NO_STDIO
#include "Vendor/StbImage.h"

Bool8 ImageLoaderLoad(struct ResourceLoader* Self, const char* Name, void* Parameters, Resource* Resource)
{
    if (!Self || !Name || !Resource)
    {
        return false;
    }

    Bool8 FlipY = true;
    if (Parameters) {
        ImageResourceParams* TypedParams = (ImageResourceParams*)Parameters;
        FlipY = TypedParams->FlipY;
    }

    char* FormatString = "%s/%s/%s%s";  // No subfolders still...
    const Int32 RequiredChannelCount = 4; // Standard RGBA, practically used everywhere!
    stbi_set_flip_vertically_on_load_thread(FlipY); // The memory of a image is fliped in memory by default (idk why, but it is a fun fact!)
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

    // Take a copy of the resource full path and name first.
    Resource->FullPath = StringDuplicate(FullFilePath);
    Resource->Name = Name;

    if (!Found) {
        FLERROR("Image resource loader failed find file '%s' or with any supported extension", FullFilePath);
        return false;
    }

    FileHandle File;
    if (!FilesystemOpen(FullFilePath, FILE_MODE_READ, true, &File)) {
        FLERROR("Unable to read file: %s.", FullFilePath);
        FilesystemClose(&File);
        return false;
    }

    UInt64 FileSize = 0;
    if (!FilesystemSize(&File, &FileSize)) {
        FLERROR("Unable to get size of file: %s.", FullFilePath);
        FilesystemClose(&File);
        return false;
    }

    Int32 Width = 0;
    Int32 Height = 0;
    Int32 ChannelCount = 0;

    UInt8* RawData = FMAllocate(FileSize, MEMORY_TAG_TEXTURE);
    if (!RawData) {
        FLERROR("Unable to allocate memory for file: %s.", FullFilePath);
        FilesystemClose(&File);
        return false;
    }

    UInt64 BytesRead = 0;
    Bool8 ReadResult = FilesystemReadAllBytes(&File, RawData, &BytesRead);
    FilesystemClose(&File);

    if (!ReadResult) {
        FLERROR("Unable to read file: '%s'", FullFilePath);
        FMFree(RawData, FileSize, MEMORY_TAG_TEXTURE);
        return false;
    }

    if (BytesRead != FileSize) {
        FLERROR("File size if %llu does not match expected: %llu", BytesRead, FileSize);
        FMFree(RawData, FileSize, MEMORY_TAG_TEXTURE);
        return false;
    }

    UInt8* Data = stbi_load_from_memory(RawData, FileSize, &Width, &Height, &ChannelCount, RequiredChannelCount);
    FMFree(RawData, FileSize, MEMORY_TAG_TEXTURE);
    RawData = 0;
    if (!Data)
    {
        FLERROR("Image resource loader failed to load file '%s'", FullFilePath);
        if (Data) {
            stbi_image_free(Data);
        }
        return false;
    }

    Resource->FullPath = StringDuplicate(FullFilePath);

    ImageResourceData* ResourceData = FMAllocate(sizeof(ImageResourceData), MEMORY_TAG_TEXTURE);
    ResourceData->Pixels = Data;
    ResourceData->Width = Width;
    ResourceData->Height = Height;
    ResourceData->ChannelCount = RequiredChannelCount;

    Resource->Data = ResourceData;
    Resource->DataSize = sizeof(ImageResourceData);

    return true;
}

void ImageLoaderUnload(struct ResourceLoader* Self, Resource* Resource)
{
    (void)Self;
    if (Resource && Resource->Data) {
        ImageResourceData* ResourceData = (ImageResourceData*)Resource->Data;
        if (ResourceData->Pixels) {
            stbi_image_free(ResourceData->Pixels);
            ResourceData->Pixels = 0;
        }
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