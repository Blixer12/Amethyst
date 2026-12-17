#include "MaterialLoader.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"

#include "Resources/ResourceDef.h"

#include "Systems/ResourceSystem.h"

#include "LoaderUtils.h"

#include "Math/FMath.h"

#include "Platform/Filesystem.h"

Bool8 MaterialLoaderLoad(struct ResourceLoader* Self, const char* Name, void* Parameters, Resource* Resource)
{
    (void)Parameters;
    if (!Self || !Name || !Resource)
    {
        return false;
    }

    // TODO: should be located anywhere (once again, no organization)
    char* FormatString = "%s/%s/%s%s";
    char FullFilePath[4096];

    StringFormat(FullFilePath, FormatString, ResourceSystemBasePath(), Self->TypePath, Name, ".fmt");

    FileHandle File;
    if (!FilesystemOpen(FullFilePath, FILE_MODE_READ, false, &File))
    {
        FLERROR("MaterialLoaderLoad - unable to open material file for reading: '%s'", FullFilePath);
        return false;
    }

    Resource->FullPath = StringDuplicate(FullFilePath);

    MaterialConfig* ResourceData = FMAllocate(sizeof(MaterialConfig), MEMORY_TAG_MATERIAL_INSTANCE);
    ResourceData->ShaderName = "Builtin.Material";
    ResourceData->AutoRelease = true;
    ResourceData->BaseColor = Vec4One();
    ResourceData->BaseColorMapName[0] = 0;
    StringNcopy(ResourceData->Name, Name, MaterialNameMaxLength);

    // Track the current INI section
    typedef enum MaterialSection {
        MATERIAL_SECTION_UNKNOWN = 0,
        MATERIAL_SECTION_INFO,
        MATERIAL_SECTION_PROPERTIES,
        MATERIAL_SECTION_TEXTURES
    } MaterialSection;

    MaterialSection CurrentSection = MATERIAL_SECTION_UNKNOWN;

    char LineBuffer[1538] = "";
    char* Pointer = &LineBuffer[0];
    UInt64 LineLength = 0;
    UInt32 LineNumber = 1;
    while (FilesystemReadLine(&File, 1537, &Pointer, &LineLength))
    {
        char* Trimmed = StringTrim(LineBuffer);
        LineLength = StringLength(Trimmed);

        if (LineLength < 1 || Trimmed[0] == '#')
        {
            LineNumber++;
            continue;
        }

        // Check for section header [SectionName]
        if (Trimmed[0] == '[' && Trimmed[LineLength - 1] == ']')
        {
            char SectionName[256];
            FMZeroMemory(SectionName, sizeof(SectionName));
            StringMid(SectionName, Trimmed, 1, LineLength - 2);
            char* TrimmedSection = StringTrim(SectionName);

            if (StringsEqualI(TrimmedSection, "Info")) {
                CurrentSection = MATERIAL_SECTION_INFO;
            } else if (StringsEqualI(TrimmedSection, "Properties")) {
                CurrentSection = MATERIAL_SECTION_PROPERTIES;
            } else if (StringsEqualI(TrimmedSection, "Textures")) {
                CurrentSection = MATERIAL_SECTION_TEXTURES;
            } else {
                CurrentSection = MATERIAL_SECTION_UNKNOWN;
                FLWARN("Unknown section '[%s]' in file '%s' at line %ui", TrimmedSection, FullFilePath, LineNumber);
            }

            LineNumber++;
            continue;
        }

        Int32 EqualIndex = StringIndexOf(Trimmed, '=');
        if (EqualIndex == -1)
        {
            FLWARN("Potential formattinmg issue in file '%s': '=' token not found, skipping line %ui.", FullFilePath, LineNumber);
            LineNumber++;
            continue;
        }

        char RawVariableName[512];
        FMZeroMemory(RawVariableName, sizeof(char) * 512);
        StringMid(RawVariableName, Trimmed, 0, EqualIndex);
        char* TrimmedVariableName = StringTrim(RawVariableName);

        char RawValue[1024];
        FMZeroMemory(RawValue, sizeof(char) * 1024);
        StringMid(RawValue, Trimmed, EqualIndex + 1, -1);
        char* TrimmedValue = StringTrim(RawValue);

        if (StringsEqualI(TrimmedVariableName, "Version")) {
            if (CurrentSection != MATERIAL_SECTION_INFO && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property 'Version' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            // TODO: Version handling
        } else if (StringsEqualI(TrimmedVariableName, "Name")) {
            if (CurrentSection != MATERIAL_SECTION_INFO && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property 'Name' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            StringNcopy(ResourceData->Name, TrimmedValue, MaterialNameMaxLength);
        } else if (StringsEqualI(TrimmedVariableName, "Shader")) {
            if (CurrentSection != MATERIAL_SECTION_INFO && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property 'Shader' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            ResourceData->ShaderName = StringDuplicate(TrimmedValue);
        } else if (StringsEqualI(TrimmedVariableName, "AutoRelease")) {
            if (CurrentSection != MATERIAL_SECTION_INFO && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property 'AutoRelease' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            ResourceData->AutoRelease = StringToBool(TrimmedValue, &ResourceData->AutoRelease);
        } else if (StringsEqualI(TrimmedVariableName, "BaseColor") || StringsEqualI(TrimmedVariableName, "DiffuseColor")) {
            if (CurrentSection != MATERIAL_SECTION_PROPERTIES && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property 'BaseColor' is outside the [Properties] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            if (!StringToVec4(TrimmedValue, &ResourceData->BaseColor)) {
                FLWARN("Error parsing BaseColor in file '%s'. Using default of white instead.", FullFilePath);
            }
        } else if (StringsEqualI(TrimmedVariableName, "BaseColorMapName") || StringsEqualI(TrimmedVariableName, "DiffuseMap")) {
            if (CurrentSection != MATERIAL_SECTION_TEXTURES && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property '%s' is outside the [Textures] section in file '%s' at line %ui", TrimmedVariableName, FullFilePath, LineNumber);
            }
            StringNcopy(ResourceData->BaseColorMapName, TrimmedValue, TextureNameMaxLength);
        } else if (StringsEqualI(TrimmedVariableName, "Shininess")) {
            if (CurrentSection != MATERIAL_SECTION_PROPERTIES && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property 'Shininess' is outside the [Properties] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            if (!StringToFloat32(TrimmedValue, &ResourceData->Shininess)) {
                FLWARN("Error parsing Shininess in file '%s'. Using default of 32.0f.", FullFilePath);
                ResourceData->Shininess = 32.0f;
            }
        } else if (StringsEqualI(TrimmedVariableName, "SpecularMapName")) {
            if (CurrentSection != MATERIAL_SECTION_TEXTURES && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property '%s' is outside the [Textures] section in file '%s' at line %ui", TrimmedVariableName, FullFilePath, LineNumber);
            }
            StringNcopy(ResourceData->SpecularMapName, TrimmedValue, TextureNameMaxLength);
        } else if (StringsEqualI(TrimmedVariableName, "NormalMapName")) {
            if (CurrentSection != MATERIAL_SECTION_TEXTURES && CurrentSection != MATERIAL_SECTION_UNKNOWN) {
                FLWARN("Property '%s' is outside the [Textures] section in file '%s' at line %ui", TrimmedVariableName, FullFilePath, LineNumber);
            }
            StringNcopy(ResourceData->NormalMapName, TrimmedValue, TextureNameMaxLength);
        } else {
            FLWARN("Unrecognized property '%s' in file '%s' at line %ui", TrimmedVariableName, FullFilePath, LineNumber);
        }

        // More fields

        FMZeroMemory(LineBuffer, sizeof(char) * 1538);
        LineNumber++;
    }

    FilesystemClose(&File);

    Resource->Data = ResourceData;
    Resource->DataSize = sizeof(MaterialConfig);
    Resource->Name = Name;

    return true;

}

void MaterialLoaderUnload(struct ResourceLoader* Self, Resource* Resource)
{
    if (!ResourceUnload(Self, Resource, MEMORY_TAG_MATERIAL_INSTANCE))
    {
        FLWARN("MaterialLoaderUnload called w/ nullptr for self or resource");
    }
}

ResourceLoader MaterialResourceLoaderCreate()
{
    ResourceLoader Loader;
    Loader.Type = RESOURCE_TYPE_MATERIAL;
    Loader.CustomType = 0;
    Loader.Load = MaterialLoaderLoad;
    Loader.Unload = MaterialLoaderUnload;
    Loader.TypePath = "Materials";

    return Loader;
}