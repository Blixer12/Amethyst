#include "ShaderLoader.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Resources/ResourceDef.h"
#include "Systems/ResourceSystem.h"
#include "Math/FMath.h"
#include "LoaderUtils.h"
#include "Containers/Vector.h"

#include "Platform/Filesystem.h"

Bool8 ShaderLoaderLoad(struct ResourceLoader* Self, const char* Name, void* Parameters, Resource* Resource) {
    (void)Parameters;
    if (!Self || !Name || !Resource) {
        return false;
    }

    char* FormatString = "%s/%s/%s%s";
    char FullFilePath[4096];
    StringFormat(FullFilePath, FormatString, ResourceSystemBasePath(), Self->TypePath, Name, ".shadercfg");

    FileHandle File;
    if (!FilesystemOpen(FullFilePath, FILE_MODE_READ, false, &File)) {
        FLERROR("ShaderLoaderLoad - unable to open shader file for reading: '%s'.", FullFilePath);
        return false;
    }

    Resource->FullPath = StringDuplicate(FullFilePath);

    ShaderConfig* ResourceData = FMAllocate(sizeof(ShaderConfig), MEMORY_TAG_RESOURCE);
    // Set some defaults, create arrays.
    ResourceData->AttributeCount = 0;
    ResourceData->Attributes = VectorCreate(ShaderAttributeConfig);
    ResourceData->UniformCount = 0;
    ResourceData->Uniforms = VectorCreate(ShaderUniformConfig);
    ResourceData->StageCount = 0;
    ResourceData->Stages = VectorCreate(ShaderStage);
    ResourceData->CullMode = FACE_CULL_MODE_BACK;
    ResourceData->StageCount = 0;
    ResourceData->StageNames = VectorCreate(char*);
    
    ResourceData->Name = 0;

    // Track the current INI section
    typedef enum ShaderSection {
        SHADER_SECTION_UNKNOWN = 0,
        SHADER_SECTION_INFO,
        SHADER_SECTION_ATTRIBUTES,
        SHADER_SECTION_UNIFORMS
    } ShaderSection;

    ShaderSection CurrentSection = SHADER_SECTION_UNKNOWN;

    // Read each line of the file.
    char LineBuffer[1538] = "";
    char* P = &LineBuffer[0];
    UInt64 LineLength = 0;
    UInt32 LineNumber = 1;
    while (FilesystemReadLine(&File, 1537, &P, &LineLength)) {
        // Trim the string.
        char* Trimmed = StringTrim(LineBuffer);

        // Get the trimmed length.
        LineLength = StringLength(Trimmed);

        // Skip blank lines and comments.
        if (LineLength < 1 || Trimmed[0] == '#') {
            LineNumber++;
            continue;
        }

        if (Trimmed[0] == '[' && Trimmed[LineLength - 1] == ']')
        {
            char SectionName[256];
            FMZeroMemory(SectionName, sizeof(SectionName));
            StringMid(SectionName, Trimmed, 1, LineLength - 2);
            char* TrimmedSection = StringTrim(SectionName);

            if (StringsEqualI(TrimmedSection, "Info")) {
                CurrentSection = SHADER_SECTION_INFO;
            } else if (StringsEqualI(TrimmedSection, "Attributes")) {
                CurrentSection = SHADER_SECTION_ATTRIBUTES;
            } else if (StringsEqualI(TrimmedSection, "Uniforms")) {
                CurrentSection = SHADER_SECTION_UNIFORMS;
            } else {
                CurrentSection = SHADER_SECTION_UNKNOWN;
                FLWARN("Unknown section '[%s]' in file '%s' at line %ui", TrimmedSection, FullFilePath, LineNumber);
            }

            LineNumber++;
            continue;
        }

        // Split into var/value
        Int32 EqualIndex = StringIndexOf(Trimmed, '=');
        if (EqualIndex == -1) {
            FLWARN("Potential formatting issue found in file '%s': '=' token not found. Skipping line %ui.", FullFilePath, LineNumber);
            LineNumber++;
            continue;
        }

        // Assume a max of 512 characters for the variable name.
        char RawVariableName[512];
        FMZeroMemory(RawVariableName, sizeof(char) * 512);
        StringMid(RawVariableName, Trimmed, 0, EqualIndex);
        char* TrimmedVariableName = StringTrim(RawVariableName);

        // Assume a max of 511-65 (446) for the max length of the value to account for the variable name and the '='.
        char RawValue[1024];
        FMZeroMemory(RawValue, sizeof(char) * 1024);
        StringMid(RawValue, Trimmed, EqualIndex + 1, -1);  // Read the rest of the line
        char* TrimmedValue = StringTrim(RawValue);

        // Process the variable.
        if (StringsEqualI(TrimmedVariableName, "Version")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'Version' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            // TODO: version
         } else if (StringsEqualI(TrimmedVariableName, "Name")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'Name' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            ResourceData->Name = StringDuplicate(TrimmedValue);
        } else if (StringsEqualI(TrimmedVariableName, "Renderpass")) {
            // if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
            //     FLWARN("Property 'Renderpass' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            // }
            // ResourceData->RenderpassName = StringDuplicate(TrimmedValue);
            // Ignore this now
        } else if (StringsEqualI(TrimmedVariableName, "DepthTest")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'DepthTest' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            StringToBool(TrimmedValue, &ResourceData->DepthTest);
        } else if (StringsEqualI(TrimmedVariableName, "DepthWrite")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'DepthWrite' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            StringToBool(TrimmedValue, &ResourceData->DepthWrite); 
        } else if (StringsEqualI(TrimmedVariableName, "Stages")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'Stages' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            // Parse the stages
            char** StageNames = VectorCreate(char*);
            UInt32 Count = StringSplit(TrimmedValue, ',', &StageNames, true, true);
            ResourceData->StageNames = StageNames;
            // Ensure stage name and stage file name Count are the same, as they should align.
            if (ResourceData->StageCount == 0) {
                ResourceData->StageCount = Count;
            } else if (ResourceData->StageCount != Count) {
                FLERROR("ShaderLoaderLoad: Invalid file layout. Count mismatch between stage names and stage filenames.");
            }
            // Parse each stage and add the right type to the array.
            for (UInt8 i = 0; i < ResourceData->StageCount; ++i) {
                if (StringsEqualI(StageNames[i], "frag") || StringsEqualI(StageNames[i], "fragment")) {
                    VectorAppend(ResourceData->Stages, SHADER_STAGE_FRAGMENT);
                } else if (StringsEqualI(StageNames[i], "vert") || StringsEqualI(StageNames[i], "vertex")) {
                    VectorAppend(ResourceData->Stages, SHADER_STAGE_VERTEX);
                } else if (StringsEqualI(StageNames[i], "geom") || StringsEqualI(StageNames[i], "geometry")) {
                    VectorAppend(ResourceData->Stages, SHADER_STAGE_GEOMETRY);
                } else if (StringsEqualI(StageNames[i], "comp") || StringsEqualI(StageNames[i], "compute")) {
                    VectorAppend(ResourceData->Stages, SHADER_STAGE_COMPUTE);
                } else {
                    FLERROR("ShaderLoaderLoad: Invalid file layout. Unrecognized stage '%s'", StageNames[i]);
                }
            }
        } else if (StringsEqualI(TrimmedVariableName, "StageFiles")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'StageFiles' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            // Parse the stage file names
            ResourceData->StageFilenames = VectorCreate(char*);
            UInt32 Count = StringSplit(TrimmedValue, ',', &ResourceData->StageFilenames, true, true);
            // Ensure stage name and stage file name count are the same, as they should align.
            if (ResourceData->StageCount == 0) {
                ResourceData->StageCount = Count;
            } else if (ResourceData->StageCount != Count) {
                FLERROR("ShaderLoaderLoad: Invalid file layout. Count mismatch between stage names and stage filenames.");
            }
        } else if (StringsEqualI(TrimmedVariableName, "CullMode")) {
            if (CurrentSection != SHADER_SECTION_INFO && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("Property 'CullMode' is outside the [Info] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }

            // technically not needed since any other value will use the default of BACK, including Back, but just for explicity
            if (StringsEqualI(TrimmedValue, "Back")) {
                ResourceData->CullMode = FACE_CULL_MODE_BACK;
            } else if (StringsEqualI(TrimmedValue, "Front")) {
                ResourceData->CullMode = FACE_CULL_MODE_FRONT;
            } else if (StringsEqualI(TrimmedValue, "FrontAndBack")) {
                ResourceData->CullMode = FACE_CULL_MODE_FRONT_AND_BACK;
            } else if (StringsEqualI(TrimmedValue, "None")) {
                ResourceData->CullMode = FACE_CULL_MODE_NONE;
            }
        } else if (StringsEqualI(TrimmedVariableName, "Attribute")) {
            if (CurrentSection != SHADER_SECTION_ATTRIBUTES && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("An Attribute Property is outside the [Attributes] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            // Parse Attribute.
            char** Fields = VectorCreate(char*);
            UInt32 FieldCount = StringSplit(TrimmedValue, ',', &Fields, true, true);
            if (FieldCount != 2) {
                FLERROR("ShaderLoaderLoad: Invalid file layout. Attribute Fields must be 'Type, Name'. Skipping.");
            } else {
                ShaderAttributeConfig Attribute;
                // Parse field type
                if (StringsEqualI(Fields[0], "Float32")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_FLOAT32;
                    Attribute.Size = 4;
                } else if (StringsEqualI(Fields[0], "Vec2")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_FLOAT32_2;
                    Attribute.Size = 8;
                } else if (StringsEqualI(Fields[0], "Vec3")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_FLOAT32_3;
                    Attribute.Size = 12;
                } else if (StringsEqualI(Fields[0], "Vec4")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_FLOAT32_4;
                    Attribute.Size = 16;
                } else if (StringsEqualI(Fields[0], "UInt8")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_UINT8;
                    Attribute.Size = 1;
                } else if (StringsEqualI(Fields[0], "UInt16")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_UINT16;
                    Attribute.Size = 2;
                } else if (StringsEqualI(Fields[0], "UInt32")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_UINT32;
                    Attribute.Size = 4;
                } else if (StringsEqualI(Fields[0], "Int8")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_INT8;
                    Attribute.Size = 1;
                } else if (StringsEqualI(Fields[0], "Int16")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_INT16;
                    Attribute.Size = 2;
                } else if (StringsEqualI(Fields[0], "Int32")) {
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_INT32;
                    Attribute.Size = 4;
                } else {
                    FLERROR("ShaderLoaderLoad: Invalid file layout. Attribute type must be Float32, Vec2, Vec3, Vec4, Int8, Int16, Int32, UInt8, UInt16, or UInt32.");
                    FLWARN("Defaulting to Float32.");
                    Attribute.Type = SHADER_ATTRIBUTE_TYPE_FLOAT32;
                    Attribute.Size = 4;
                }

                // Take a copy of the Attribute name.
                Attribute.NameLength = StringLength(Fields[1]);
                Attribute.Name = StringDuplicate(Fields[1]);

                // Add the Attribute.
                VectorAppend(ResourceData->Attributes, Attribute);
                ResourceData->AttributeCount++;
            }

            StringCleanupSplitArray(Fields);
            VectorDestroy(Fields);
        } else if (StringsEqualI(TrimmedVariableName, "Uniform")) {
            if (CurrentSection != SHADER_SECTION_UNIFORMS && CurrentSection != SHADER_SECTION_UNKNOWN) {
                FLWARN("A Uniform Property is outside the [Uniforms] section in file '%s' at line %ui", FullFilePath, LineNumber);
            }
            // Parse Uniform.
            char** Fields = VectorCreate(char*);
            UInt32 FieldCount = StringSplit(TrimmedValue, ',', &Fields, true, true);
            if (FieldCount != 3) {
                FLERROR("ShaderLoaderLoad: Invalid file layout. Uniform Fields must be 'Type, Scope, Name'. Skipping.");
            } else {
                ShaderUniformConfig Uniform;
                // Parse field type
                if (StringsEqualI(Fields[0], "Float32")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_FLOAT32;
                    Uniform.Size = 4;
                } else if (StringsEqualI(Fields[0], "Vec2")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_FLOAT32_2;
                    Uniform.Size = 8;
                } else if (StringsEqualI(Fields[0], "Vec3")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_FLOAT32_3;
                    Uniform.Size = 12;
                } else if (StringsEqualI(Fields[0], "Vec4")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_FLOAT32_4;
                    Uniform.Size = 16;
                } else if (StringsEqualI(Fields[0], "UInt8")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_UINT8;
                    Uniform.Size = 1;
                } else if (StringsEqualI(Fields[0], "UInt16")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_UINT16;
                    Uniform.Size = 2;
                } else if (StringsEqualI(Fields[0], "UInt32")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_UINT32;
                    Uniform.Size = 4;
                } else if (StringsEqualI(Fields[0], "Int8")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_INT8;
                    Uniform.Size = 1;
                } else if (StringsEqualI(Fields[0], "Int16")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_INT16;
                    Uniform.Size = 2;
                } else if (StringsEqualI(Fields[0], "Int32")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_INT32;
                    Uniform.Size = 4;
                } else if (StringsEqualI(Fields[0], "Mat4")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_MATRIX_4;
                    Uniform.Size = 64;
                } else if (StringsEqualI(Fields[0], "Samp") || StringsEqualI(Fields[0], "Sampler")) {
                    Uniform.Type = SHADER_UNIFORM_TYPE_SAMPLER;
                    Uniform.Size = 0;
                } else {
                    FLERROR("ShaderLoaderLoad: Invalid file layout. Uniform type must be Float32, Vec2, Vec3, Vec4, Int8, Int16, Int32, UInt8, UInt16, UInt32, or Mat4.");
                    FLWARN("Defaulting to Float32.");
                    Uniform.Type = SHADER_UNIFORM_TYPE_FLOAT32;
                    Uniform.Size = 4;
                }

                // Parse the scope
                if (StringsEqual(Fields[1], "0")) {
                    Uniform.Scope = SHADER_SCOPE_GLOBAL;
                } else if (StringsEqual(Fields[1], "1")) {
                    Uniform.Scope = SHADER_SCOPE_INSTANCE;
                } else if (StringsEqual(Fields[1], "2")) {
                    Uniform.Scope = SHADER_SCOPE_LOCAL;
                } else {
                    FLERROR("ShaderLoaderLoad: Invalid file layout: Uniform scope must be 0 for global, 1 for instance or 2 for local.");
                    FLWARN("Defaulting to global.");
                    Uniform.Scope = SHADER_SCOPE_GLOBAL;
                }

                // Take a copy of the Attribute name.
                Uniform.NameLength = StringLength(Fields[2]);
                Uniform.Name = StringDuplicate(Fields[2]);

                // Add the Attribute.
                VectorAppend(ResourceData->Uniforms, Uniform);
                ResourceData->UniformCount++;
            }

            StringCleanupSplitArray(Fields);
            VectorDestroy(Fields);
        }

        // TODO: more Fields.

        // Clear the line buffer.
        FMZeroMemory(LineBuffer, sizeof(char) * 1538);
        LineNumber++;
    }

    FilesystemClose(&File);

    Resource->Data = ResourceData;
    Resource->DataSize = sizeof(ShaderConfig);

    return true;
}

void ShaderLoaderUnload(struct ResourceLoader* Self, Resource* Resource) {
    ShaderConfig* Data = (ShaderConfig*)Resource->Data;

    StringCleanupSplitArray(Data->StageFilenames);
    VectorDestroy(Data->StageFilenames);

    StringCleanupSplitArray(Data->StageNames);
    VectorDestroy(Data->StageNames);

    VectorDestroy(Data->Stages);

    // Clean up attributes.
    UInt32 Count = VectorSize(Data->Attributes);
    for (UInt32 i = 0; i < Count; ++i) {
        UInt32 Length = StringLength(Data->Attributes[i].Name);
        FMFree(Data->Attributes[i].Name, sizeof(char) * (Length + 1), MEMORY_TAG_STRING);
    }
    VectorDestroy(Data->Attributes);

    // Clean up uniforms.
    Count = VectorSize(Data->Uniforms);
    for (UInt32 i = 0; i < Count; ++i) {
        UInt32 Length = StringLength(Data->Uniforms[i].Name);
        FMFree(Data->Uniforms[i].Name, sizeof(char) * (Length + 1), MEMORY_TAG_STRING);
    }
    VectorDestroy(Data->Uniforms);

    FMFree(Data->Name, sizeof(char) * (StringLength(Data->Name) + 1), MEMORY_TAG_STRING);

    FMZeroMemory(Data, sizeof(ShaderConfig));

    if (!ResourceUnload(Self, Resource, MEMORY_TAG_RESOURCE)) {
        FLWARN("ShaderLoaderUnload called with nullptr for Self or Resource.");
    }
}

ResourceLoader ShaderResourceLoaderCreate() {
    ResourceLoader Loader;
    Loader.Type = RESOURCE_TYPE_SHADER;
    Loader.CustomType = 0;
    Loader.Load = ShaderLoaderLoad;
    Loader.Unload = ShaderLoaderUnload;
    Loader.TypePath = "Shaders";

    return Loader;
}