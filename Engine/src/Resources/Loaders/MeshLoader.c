#include "MeshLoader.h"

#include "Core/Logger.h"
#include "Core/Memory.h"
#include "Core/FString.h"
#include "Containers/Vector.h"
#include "Resources/ResourceDef.h"
#include "Systems/ResourceSystem.h"
#include "Systems/GeometrySystem.h"
#include "Math/FMath.h"
#include "Math/GeometryUtils.h"
#include "LoaderUtils.h"

#include "Platform/Filesystem.h"

#include <stdio.h>  // sscanf

typedef enum MeshFileType {
    MESH_FILE_TYPE_NOT_FOUND,
    MESH_FILE_TYPE_FSM,
    MESH_FILE_TYPE_OBJ
} MeshFileType;

typedef struct SupportedMeshFiletype {
    char* Extension;
    MeshFileType Type;
    Bool8 IsBinary;
} SupportedMeshFiletype;

typedef struct MeshVertexIndexData {
    UInt32 PositionIndex;
    UInt32 NormalIndex;
    UInt32 TextureCoordinatesIndex;
} MeshVertexIndexData;

typedef struct MeshFaceData {
    MeshVertexIndexData Vertices[3];
} MeshFaceData;

typedef struct MeshGroupData {
    // Vector
    MeshFaceData* Faces;
} MeshGroupData;

Bool8 ImportObjFile(FileHandle* ObjFile, const char* OutFsmFilename, GeometryConfig** OutGeometriesVector);
void ProcessSubobject(Vec3* Positions, Vec3* Normals, Vec2* TexCoords, MeshFaceData* Faces, GeometryConfig* OutData);
Bool8 ImportObjMaterialLibraryFile(const char* MaterialFilePah);

Bool8 LoadFsmFile(FileHandle* FsmFile, GeometryConfig** OutGeometriesVector);
Bool8 WriteFsmFile(const char* Path, const char* Name, UInt32 GeometryCount, GeometryConfig* Geometries);
Bool8 WriteFmtFile(const char* MaterialFilePah, MaterialConfig* Config);

Bool8 MeshLoaderLoad(struct ResourceLoader* Self, const char* Name, void* Parameters, Resource* OutResource) {
    (void)Parameters;
    if (!Self || !Name || !OutResource) {
        return false;
    }

    const char* FormatStr = "%s/%s/%s%s";
    FileHandle File;
    // Supported extensions. Note that these are in order of priority when looked up.
    // This is to prioritize the loading of a binary version of the mesh, followed by
    // importing various types of meshes to binary types, which would be loaded on the
    // next run.
    // TODO: Might be good to be able to specify an override to always import (i.e. skip
    // binary versions) for debug purposes.
    #define SupportedFiletypeCount 2
    SupportedMeshFiletype SupportedFiletypes[SupportedFiletypeCount];
    SupportedFiletypes[0] = (SupportedMeshFiletype){.Extension = ".fsm", .Type = MESH_FILE_TYPE_FSM, .IsBinary = true};
    SupportedFiletypes[1] = (SupportedMeshFiletype){.Extension = ".obj", .Type = MESH_FILE_TYPE_OBJ, .IsBinary = false};

    char FullFilePath[4096];
    MeshFileType Type = MESH_FILE_TYPE_NOT_FOUND;
    // Try each supported extension.
    for (UInt32 i = 0; i < SupportedFiletypeCount; ++i) {
        StringFormat(FullFilePath, FormatStr, ResourceSystemBasePath(), Self->TypePath, Name, SupportedFiletypes[i].Extension);
        // If the file exists, open it and stop looking.
        if (FilesystemExists(FullFilePath)) {
            if (FilesystemOpen(FullFilePath, FILE_MODE_READ, SupportedFiletypes[i].IsBinary, &File)) {
                Type = SupportedFiletypes[i].Type;
                break;
            }
        }
    }

    if (Type == MESH_FILE_TYPE_NOT_FOUND) {
        FLERROR("Unable to find mesh of supported type called '%s'.", Name);
        return false;
    }

    OutResource->FullPath = StringDuplicate(FullFilePath);

    // The resource data is just an array of configs.
    GeometryConfig* ResourceData = VectorCreate(GeometryConfig);

    Bool8 Result = false;
    switch (Type) {
        case MESH_FILE_TYPE_OBJ: {
            // Generate the fsm filename.
            char FsmFileName[512];
            StringFormat(FsmFileName, "%s/%s/%s%s", ResourceSystemBasePath(), Self->TypePath, Name, ".fsm");
            Result = ImportObjFile(&File, FsmFileName, &ResourceData);
            break;
        }
        case MESH_FILE_TYPE_FSM:
            Result = LoadFsmFile(&File, &ResourceData);
            break;
        case MESH_FILE_TYPE_NOT_FOUND:
            FLERROR("Unable to find mesh of supported type called '%s'.", Name);
            Result = false;
            break;
    }

    FilesystemClose(&File);

    if (!Result) {
        FLERROR("Failed to process mesh file '%s'.", FullFilePath);
        VectorDestroy(ResourceData);
        OutResource->Data = nullptr;
        OutResource->DataSize = 0;
        return false;
    }

    OutResource->Data = ResourceData;
    // Use the data size as a count.
    OutResource->DataSize = VectorSize(ResourceData);

    return true;
}

void MeshLoaderUnload(struct ResourceLoader* Self, Resource* ResourcePtr) {
    (void)Self;
    UInt32 Count = VectorSize(ResourcePtr->Data);
    for (UInt32 i = 0; i < Count; ++i) {
        GeometryConfig* Config = &((GeometryConfig*)ResourcePtr->Data)[i];
        GeometrySystemConfigDispose(Config);
    }
    VectorDestroy(ResourcePtr->Data);
    ResourcePtr->Data = nullptr;
    ResourcePtr->DataSize = 0;
}

Bool8 LoadFsmFile(FileHandle* FsmFile, GeometryConfig** OutGeometriesVector) {
    // Version
    UInt64 BytesRead = 0;
    UInt16 Version = 0;
    FilesystemRead(FsmFile, sizeof(UInt16), &Version, &BytesRead);

    // Name length
    UInt32 NameLength = 0;
    FilesystemRead(FsmFile, sizeof(UInt32), &NameLength, &BytesRead);
    // Name + terminator
    char Name[256];
    FilesystemRead(FsmFile, sizeof(char) * NameLength, Name, &BytesRead);

    // Geometry count
    UInt32 GeometryCount = 0;
    FilesystemRead(FsmFile, sizeof(UInt32), &GeometryCount, &BytesRead);

    // Each geometry
    for (UInt32 i = 0; i < GeometryCount; ++i) {
        GeometryConfig GConfig = {0};

        // Vertices (size/count/array)
        FilesystemRead(FsmFile, sizeof(UInt32), &GConfig.VertexSize, &BytesRead);
        FilesystemRead(FsmFile, sizeof(UInt32), &GConfig.VertexCount, &BytesRead);
        GConfig.Vertices = FMAllocate(GConfig.VertexSize * GConfig.VertexCount, MEMORY_TAG_ARRAY);
        FilesystemRead(FsmFile, GConfig.VertexSize * GConfig.VertexCount, GConfig.Vertices, &BytesRead);

        // Indices (size/count/array)
        FilesystemRead(FsmFile, sizeof(UInt32), &GConfig.IndexSize, &BytesRead);
        FilesystemRead(FsmFile, sizeof(UInt32), &GConfig.IndexCount, &BytesRead);
        GConfig.Indices = FMAllocate(GConfig.IndexSize * GConfig.IndexCount, MEMORY_TAG_ARRAY);
        FilesystemRead(FsmFile, GConfig.IndexSize * GConfig.IndexCount, GConfig.Indices, &BytesRead);

        // Name
        UInt32 GeometryNameLength = 0;
        FilesystemRead(FsmFile, sizeof(UInt32), &GeometryNameLength, &BytesRead);
        FilesystemRead(FsmFile, sizeof(char) * GeometryNameLength, GConfig.Name, &BytesRead);

        // Material Name
        UInt32 MaterialNameLength = 0;
        FilesystemRead(FsmFile, sizeof(UInt32), &MaterialNameLength, &BytesRead);
        FilesystemRead(FsmFile, sizeof(char) * MaterialNameLength, GConfig.MaterialName, &BytesRead);

        // Center
        FilesystemRead(FsmFile, sizeof(Vertex3D), &GConfig.Center, &BytesRead);

        // Extents (min/max)
        FilesystemRead(FsmFile, sizeof(Vertex3D), &GConfig.MinExtents, &BytesRead);
        FilesystemRead(FsmFile, sizeof(Vertex3D), &GConfig.MaxExtents, &BytesRead);

        // Add to the output array.
        VectorAppend(*OutGeometriesVector, GConfig);
    }

    FilesystemClose(FsmFile);

    return true;
}

Bool8 WriteFsmFile(const char* Path, const char* Name, UInt32 GeometryCount, GeometryConfig* Geometries) {
    if (!Path || !Name || (GeometryCount > 0 && !Geometries)) {
        return false;
    }

    if (FilesystemExists(Path)) {
        FLINFO("File '%s' already exists and will be overwritten.", Path);
    }

    FileHandle File = {0};
    if (!FilesystemOpen(Path, FILE_MODE_WRITE, true, &File)) {
        FLERROR("Unable to open file '%s' for writing. FSM write failed.", Path);
        return false;
    }

    // Version
    UInt64 BytesWritten = 0;
    UInt16 Version = 0x0001U;
    FilesystemWrite(&File, sizeof(UInt16), &Version, &BytesWritten);

    // Name length
    UInt32 NameLength = (UInt32)StringLength(Name) + 1;
    FilesystemWrite(&File, sizeof(UInt32), &NameLength, &BytesWritten);
    // Name + terminator
    FilesystemWrite(&File, sizeof(char) * NameLength, Name, &BytesWritten);

    // Geometry count
    FilesystemWrite(&File, sizeof(UInt32), &GeometryCount, &BytesWritten);

    // Each geometry
    for (UInt32 i = 0; i < GeometryCount; ++i) {
        GeometryConfig* GConfig = &Geometries[i];

        // Vertices (size/count/array)
        FilesystemWrite(&File, sizeof(UInt32), &GConfig->VertexSize, &BytesWritten);
        FilesystemWrite(&File, sizeof(UInt32), &GConfig->VertexCount, &BytesWritten);
        FilesystemWrite(&File, (UInt64)GConfig->VertexSize * (UInt64)GConfig->VertexCount, GConfig->Vertices, &BytesWritten);

        // Indices (size/count/array)
        FilesystemWrite(&File, sizeof(UInt32), &GConfig->IndexSize, &BytesWritten);
        FilesystemWrite(&File, sizeof(UInt32), &GConfig->IndexCount, &BytesWritten);
        FilesystemWrite(&File, (UInt64)GConfig->IndexSize * (UInt64)GConfig->IndexCount, GConfig->Indices, &BytesWritten);

        // Name
        UInt32 GeometryNameLength = (UInt32)StringLength(GConfig->Name) + 1;
        FilesystemWrite(&File, sizeof(UInt32), &GeometryNameLength, &BytesWritten);
        FilesystemWrite(&File, sizeof(char) * GeometryNameLength, GConfig->Name, &BytesWritten);

        // Material Name
        UInt32 MaterialNameLength = (UInt32)StringLength(GConfig->MaterialName) + 1;
        FilesystemWrite(&File, sizeof(UInt32), &MaterialNameLength, &BytesWritten);
        FilesystemWrite(&File, sizeof(char) * MaterialNameLength, GConfig->MaterialName, &BytesWritten);

        // Center
        FilesystemWrite(&File, sizeof(Vertex3D), &GConfig->Center, &BytesWritten);

        // Extents (min/max)
        FilesystemWrite(&File, sizeof(Vertex3D), &GConfig->MinExtents, &BytesWritten);
        FilesystemWrite(&File, sizeof(Vertex3D), &GConfig->MaxExtents, &BytesWritten);
    }

    FilesystemClose(&File);

    return true;
}

/**
 * @brief Imports an obj file. This reads the obj, creates geometry configs, then calls logic to write
 * those geometries out to a binary ksm file. That file can be used on the next load.
 *
 * @param ObjFile A pointer to the obj file handle to be read.
 * @param OutFsmFilename The path to the fsm file to be written to.
 * @param OutGeometriesVector A vector of geometries parsed from the file.
 * @return True on success; otherwise false.
 */
Bool8 ImportObjFile(FileHandle* ObjFile, const char* OutFsmFilename, GeometryConfig** OutGeometriesVector) {
    // Positions
    Vec3* Positions = VectorReserve(Vec3, 16384);

    // Normals
    Vec3* Normals = VectorReserve(Vec3, 16384);

    // Normals
    Vec2* TextureCoordinates = VectorReserve(Vec2, 16384);

    // Faces
    MeshGroupData* Groups = VectorReserve(MeshGroupData, 4);

    char MaterialFileName[512] = "";
    // Bool8 hit_name = false;

    char Name[512];
    FMZeroMemory(Name, sizeof(char) * 512);
    UInt8 CurrentMaterialNameCount = 0;
    char MaterialNames[32][64];

    char LineBuffer[512] = "";
    char* Pointer = &LineBuffer[0];
    UInt64 LineLength = 0;

    // index 0 is previous, 1 is previous before that.
    char PreviousFirstChars[2] = {0, 0};
    while (true) {
        if (!FilesystemReadLine(ObjFile, 511, &Pointer, &LineLength)) {
            break;
        }

        // Skip blank lines.
        if (LineLength < 1) {
            continue;
        }

        char FirstChar = LineBuffer[0];

        switch (FirstChar) {
            case '#':
                // Skip comments
                continue;
            case 'v': {
                char SecondChar = LineBuffer[1];
                switch (SecondChar) {
                    case ' ': {
                        // Vertex position
                        Vec3 Position;
                        char Token[64];
                        sscanf(
                            LineBuffer,
                            "%s %f %f %f",
                            Token,
                            &Position.x,
                            &Position.y,
                            &Position.z);

                        VectorAppend(Positions, Position);
                    } break;
                    case 'n': {
                        // Vertex normal
                        Vec3 Normal;
                        char Token[64];
                        sscanf(
                            LineBuffer,
                            "%s %f %f %f",
                            Token,
                            &Normal.x,
                            &Normal.y,
                            &Normal.z);

                        VectorAppend(Normals, Normal);
                    } break;
                    case 't': {
                        // Vertex texture coords.
                        Vec2 TextureCoordinate;
                        char Token[64];

                        // NOTE: Ignoring Z if present.
                        sscanf(
                            LineBuffer,
                            "%s %f %f",
                            Token,
                            &TextureCoordinate.x,
                            &TextureCoordinate.y);

                        VectorAppend(TextureCoordinates, TextureCoordinate);
                    } break;
                }
            } break;
            // case 'g':
            case 's': {
            } break;
            case 'f': {
                // Face
                // f 1/1/1 2/2/2 3/3/3  = Position/tex/Normal Position/tex/Normal Position/tex/Normal
                MeshFaceData Face;
                char Token[64];

                UInt64 NormalCount = VectorSize(Normals);
                UInt64 TextureCoordinatesCount = VectorSize(TextureCoordinates);

                if (NormalCount == 0 || TextureCoordinatesCount == 0) {
                    sscanf(
                        LineBuffer,
                        "%s %d %d %d",
                        Token,
                        &Face.Vertices[0].PositionIndex,
                        &Face.Vertices[1].PositionIndex,
                        &Face.Vertices[2].PositionIndex);
                } else {
                    sscanf(
                        LineBuffer,
                        "%s %d/%d/%d %d/%d/%d %d/%d/%d",
                        Token,
                        &Face.Vertices[0].PositionIndex,
                        &Face.Vertices[0].TextureCoordinatesIndex,
                        &Face.Vertices[0].NormalIndex,

                        &Face.Vertices[1].PositionIndex,
                        &Face.Vertices[1].TextureCoordinatesIndex,
                        &Face.Vertices[1].NormalIndex,

                        &Face.Vertices[2].PositionIndex,
                        &Face.Vertices[2].TextureCoordinatesIndex,
                        &Face.Vertices[2].NormalIndex);
                }
                UInt64 GroupIndex = VectorSize(Groups) - 1;
                VectorAppend(Groups[GroupIndex].Faces, Face);
            } break;
            case 'm': {
                // Material library file.
                char SubString[64];

                sscanf(
                    LineBuffer,
                    "%s %s",
                    SubString,
                    MaterialFileName);

                // If found, save off the material file name.
                if (StringsNequalI(SubString, "mtllib", 6)) {
                    // TODO: verification
                }
            } break;
            case 'u': {
                // Any time there is a usemtl, assume a new group.
                // New named group or smoothing group, all faces coming after should be added to it.
                MeshGroupData NewGroup;
                NewGroup.Faces = VectorReserve(MeshFaceData, 16384);
                VectorAppend(Groups, NewGroup);

                // usemtl
                // Read the material name.
                char Token[64];
                sscanf(LineBuffer, "%s %s", Token, MaterialNames[CurrentMaterialNameCount]);
                CurrentMaterialNameCount++;
            } break;
            case 'g': {
                UInt64 GroupCount = VectorSize(Groups);

                // Process each group as a subobject.
                for (UInt64 i = 0; i < GroupCount; ++i) {
                    GeometryConfig NewData = {0};
                    StringNcopy(NewData.Name, Name, 255);
                    if (i > 0) {
                        StringAppendInt(NewData.Name, NewData.Name, i);
                    }
                    StringNcopy(NewData.MaterialName, MaterialNames[i], 255);

                    ProcessSubobject(Positions, Normals, TextureCoordinates, Groups[i].Faces, &NewData);
                    NewData.VertexCount = VectorSize(NewData.Vertices);
                    NewData.VertexSize = sizeof(Vertex3D);
                    NewData.IndexCount = VectorSize(NewData.Indices);
                    NewData.IndexSize = sizeof(UInt32);

                    VectorAppend(*OutGeometriesVector, NewData);

                    // Increment the number of objects.
                    VectorDestroy(Groups[i].Faces);
                    FMZeroMemory(MaterialNames[i], 64);
                }
                CurrentMaterialNameCount = 0;
                VectorClear(Groups);
                FMZeroMemory(Name, 512);
                //}

                // hit_name = true;

                // Read the name
                char Token[64];
                sscanf(LineBuffer, "%s %s", Token, Name);

            } break;
        }
        PreviousFirstChars[1] = PreviousFirstChars[0];
        PreviousFirstChars[0] = FirstChar;
    }  // each line

    // Process the remaining group since the last one will not have been trigged
    // by the finding of a new name.
    // Process each group as a subobject.
    UInt64 GroupCount = VectorSize(Groups);
    for (UInt64 i = 0; i < GroupCount; ++i) {
        GeometryConfig NewData = {0};
        StringNcopy(NewData.Name, Name, 255);
        if (i > 0) {
            StringAppendInt(NewData.Name, NewData.Name, i);
        }
        StringNcopy(NewData.MaterialName, MaterialNames[i], 255);

        ProcessSubobject(Positions, Normals, TextureCoordinates, Groups[i].Faces, &NewData);
        NewData.VertexCount = VectorSize(NewData.Vertices);
        NewData.VertexSize = sizeof(Vertex3D);
        NewData.IndexCount = VectorSize(NewData.Indices);
        NewData.IndexSize = sizeof(UInt32);

        VectorAppend(*OutGeometriesVector, NewData);

        // Increment the number of objects.
        VectorDestroy(Groups[i].Faces);
    }

    VectorDestroy(Groups);
    VectorDestroy(Positions);
    VectorDestroy(Normals);
    VectorDestroy(TextureCoordinates);

    if (StringLength(MaterialFileName) > 0) {
        // Load up the material file
        char FullMaterialPath[512];
        FMZeroMemory(FullMaterialPath, sizeof(char) * 512);
        StringDirectoryFromPath(FullMaterialPath, OutFsmFilename);
        StringAppendString(FullMaterialPath, FullMaterialPath, MaterialFileName);

        // Process material library file.
        if (!ImportObjMaterialLibraryFile(FullMaterialPath)) {
            FLERROR("Error reading obj mtl file.");
        }
    }

    // De-duplicate geometry
    UInt32 Count = VectorSize(*OutGeometriesVector);
    for (UInt64 i = 0; i < Count; ++i) {
        GeometryConfig* GConfig = &((*OutGeometriesVector)[i]);
        FLDEBUG("Geometry de-duplication process starting on geometry object named '%s'...", GConfig->Name);

        UInt32 NewVerticesCount = 0;
        Vertex3D* UniqueVertices = 0;
        GeometryDeduplicateVertices(GConfig->VertexCount, GConfig->Vertices, GConfig->IndexCount, GConfig->Indices, &NewVerticesCount, &UniqueVertices);

        // Destroy the old, large array...
        VectorDestroy(GConfig->Vertices);

        // And replace with the de-duplicated one.
        GConfig->Vertices = UniqueVertices;
        GConfig->VertexCount = NewVerticesCount;

        // Take a copy of the indices as a normal, non-vector
        UInt32* Indices = FMAllocate(sizeof(UInt32) * GConfig->IndexCount, MEMORY_TAG_ARRAY);
        FMCopyMemory(Indices, GConfig->Indices, sizeof(UInt32) * GConfig->IndexCount);
        // Destroy the vector
        VectorDestroy(GConfig->Indices);
        // Replace with the non-vector version.
        GConfig->Indices = Indices;
        // Also generate tangents here, this way tangents are also stored in the output file.
        GeometryGenerateTangents(GConfig->VertexCount, GConfig->Vertices, GConfig->IndexCount, GConfig->Indices);
    }

    // Output a ksm file, which will be loaded in the future.
    return WriteFsmFile(OutFsmFilename, Name, Count, *OutGeometriesVector);
}

void ProcessSubobject(Vec3* Positions, Vec3* Normals, Vec2* TextureCoordinates, MeshFaceData* Faces, GeometryConfig* OutData) {
    OutData->Indices = VectorCreate(UInt32);
    OutData->Vertices = VectorCreate(Vertex3D);
    Bool8 ExtentSet = false;
    FMZeroMemory(&OutData->MinExtents, sizeof(Vec3));
    FMZeroMemory(&OutData->MaxExtents, sizeof(Vec3));

    UInt64 FaceCount = VectorSize(Faces);
    UInt64 NormalCount = VectorSize(Normals);
    UInt64 TextureCoordinatesCount = VectorSize(TextureCoordinates);

    Bool8 SkipNormals = false;
    Bool8 SkipTextureCoordinates = false;
    if (NormalCount == 0) {
        FLWARN("No normals are present in this model.");
        SkipNormals = true;
    }
    if (TextureCoordinatesCount == 0) {
        FLWARN("No texture coordinates are present in this model.");
        SkipTextureCoordinates = true;
    }
    for (UInt64 f = 0; f < FaceCount; ++f) {
        MeshFaceData Face = Faces[f];

        // Each vertex
        for (UInt64 i = 0; i < 3; ++i) {
            MeshVertexIndexData IndexData = Face.Vertices[i];
            VectorAppend(OutData->Indices, (UInt32)(i + (f * 3)));

            Vertex3D Vertex = {0};

            Vec3 Position = Positions[IndexData.PositionIndex - 1];
            Vertex.Position = Position;

            // Check extents - min
            if (Position.x < OutData->MinExtents.x || !ExtentSet) {
                OutData->MinExtents.x = Position.x;
            }
            if (Position.y < OutData->MinExtents.y || !ExtentSet) {
                OutData->MinExtents.y = Position.y;
            }
            if (Position.z < OutData->MinExtents.z || !ExtentSet) {
                OutData->MinExtents.z = Position.z;
            }

            // Check extents - max
            if (Position.x > OutData->MaxExtents.x || !ExtentSet) {
                OutData->MaxExtents.x = Position.x;
            }
            if (Position.y > OutData->MaxExtents.y || !ExtentSet) {
                OutData->MaxExtents.y = Position.y;
            }
            if (Position.z > OutData->MaxExtents.z || !ExtentSet) {
                OutData->MaxExtents.z = Position.z;
            }

            ExtentSet = true;

            if (SkipNormals) {
                Vertex.Normal = Vec3Create(0, 0, 1);
            } else {
                Vertex.Normal = Normals[IndexData.NormalIndex - 1];
            }

            if (SkipTextureCoordinates) {
                Vertex.TextureCoordinates = Vec2Zero();
            } else {
                Vertex.TextureCoordinates = TextureCoordinates[IndexData.TextureCoordinatesIndex - 1];
            }

            // TODO: Color. Hardcode to white for now.
            Vertex.Color = Vec4One();

            VectorAppend(OutData->Vertices, Vertex);
        }
    }

    // Calculate the center based on the extents.
    for (UInt8 i = 0; i < 3; ++i) {
        OutData->Center.Elements[i] = (OutData->MinExtents.Elements[i] + OutData->MaxExtents.Elements[i]) / 2.0f;
    }
}

// TODO: Load the material library file, and create material definitions from it.
// These definitions should be output to .fmt files. These .fmt files are then
// loaded when the material is acquired on mesh load.
// NOTE: This should eventually account for duplicate materials. When the .fmt
// files are written, if the file already exists the material should have something
// such as a number appended to its name and a warning thrown to the console. The artist
// should make sure material names are unique. When the material is acquired, the _original_
// existing material name would be used, which would visually be wrong and serve as additional
// reinforcement of the message for material uniqueness.
// Material configs should not be returned or used here.
Bool8 ImportObjMaterialLibraryFile(const char* MaterialFilePath) {
    FLDEBUG("Importing obj .mtl file '%s'...", MaterialFilePath);
    // Grab the .mtl file, if it exists, and read the material information.
    FileHandle MaterialFile;
    if (!FilesystemOpen(MaterialFilePath, FILE_MODE_READ, false, &MaterialFile)) {
        FLERROR("Unable to open mtl file: %s", MaterialFilePath);
        return false;
    }

    MaterialConfig CurrentConfig = {0};
    Bool8 HitName = false;

    char* Line = nullptr;
    char LineBuffer[512];
    char* Pointer = &LineBuffer[0];
    UInt64 LineLength = 0;
    while (true) {
        if (!FilesystemReadLine(&MaterialFile, 512, &Pointer, &LineLength)) {
            break;
        }
        // Trim the line first.
        Line = StringTrim(LineBuffer);
        LineLength = StringLength(Line);

        // Skip blank lines.
        if (LineLength < 1) {
            continue;
        }

        char FirstChar = Line[0];

        switch (FirstChar) {
            case '#':
                // Skip comments
                continue;
            case 'K': {
                char SecondChar = Line[1];
                switch (SecondChar) {
                    case 'a':
                    case 'd': {
                        // Ambient/Diffuse color are treated the same at this level.
                        // ambient color is determined by the level.
                        char Token[64];
                        sscanf(
                            Line,
                            "%15s %f %f %f",
                            Token,
                            &CurrentConfig.BaseColor.r,
                            &CurrentConfig.BaseColor.g,
                            &CurrentConfig.BaseColor.b);

                        // NOTE: This is only used by the color shader, and will set to max_norm by default.
                        // Transparency could be added as a material property all its own at a later time.
                        CurrentConfig.BaseColor.a = 1.0f;

                    } break;
                    case 's': {
                        // Specular color
                        char Token[64];

                        // NOTE: Not using this for now.
                        Float32 SpecRubbish = 0.0f;
                        sscanf(
                            Line,
                            "%15s %f %f %f",
                            Token,
                            &SpecRubbish,
                            &SpecRubbish,
                            &SpecRubbish);
                    } break;
                }
            } break;
            case 'N': {
                char SecondChar = Line[1];
                switch (SecondChar) {
                    case 's': {
                        // Specular exponent
                        char Token[64];

                        sscanf(Line, "%15s %f", Token, &CurrentConfig.Shininess);
                    } break;
                }
            } break;
            case 'm': {
                // map
                char SubString[64];
                char TextureFileName[512];

                sscanf(
                    Line,
                    "%15s %511s",
                    SubString,
                    TextureFileName);

                if (StringsNequalI(SubString, "map_Kd", 6)) {
                    // Is a diffuse texture map
                    StringFilenameNoExtensionFromPath(CurrentConfig.BaseColorMapName, TextureFileName);
                } else if (StringsNequalI(SubString, "map_Ks", 6)) {
                    // Is a specular texture map
                    StringFilenameNoExtensionFromPath(CurrentConfig.SpecularMapName, TextureFileName);
                } else if (StringsNequalI(SubString, "map_bump", 8)) {
                    // Is a bump texture map
                    StringFilenameNoExtensionFromPath(CurrentConfig.NormalMapName, TextureFileName);
                }
            } break;
            case 'b': {
                // Some implementations use 'bump' instead of 'map_bump'.
                char SubString[64];
                char TextureFileName[512];

                sscanf(
                    Line,
                    "%15s %511s",
                    SubString,
                    TextureFileName);
                if (StringsNequalI(SubString, "bump", 4)) {
                    // Is a bump (normal) texture map
                    StringFilenameNoExtensionFromPath(CurrentConfig.NormalMapName, TextureFileName);
                }
            } break;
            case 'n': {
                char SubString[64];
                char MaterialName[512];

                sscanf(
                    Line,
                    "%15s %511s",
                    SubString,
                    MaterialName);
                if (StringsNequalI(SubString, "newmtl", 6)) {
                    // Is a material name.

                    // NOTE: Hardcoding default material shader name because all objects imported this way
                    // will be treated the same.
                    CurrentConfig.ShaderName = "Shader.Builtin.Material";
                    // NOTE: Shininess of 0 will cause problems in the shader. Use a default
                    // if this is the case.
                    if (CurrentConfig.Shininess == 0.0f) {
                        CurrentConfig.Shininess = 8.0f;
                    }
                    if (HitName) {
                        // Write out a fmt file and move on.
                        if (!WriteFmtFile(MaterialFilePath, &CurrentConfig)) {
                            FLERROR("Unable to write fmt file.");
                            return false;
                        }

                        // Reset the material for the next round.
                        FMZeroMemory(&CurrentConfig, sizeof(CurrentConfig));
                    }

                    HitName = true;

                    StringNcopy(CurrentConfig.Name, MaterialName, 256);
                }
            } break;
        }

    }  // each line

    // Write out the remaining fmt file.
    // NOTE: Hardcoding default material shader name because all objects imported this way
    // will be treated the same.
    CurrentConfig.ShaderName = "Shader.Builtin.Material";
    // NOTE: Shininess of 0 will cause problems in the shader. Use a default
    // if this is the case.
    if (CurrentConfig.Shininess == 0.0f) {
        CurrentConfig.Shininess = 8.0f;
    }
    if (!WriteFmtFile(MaterialFilePath, &CurrentConfig)) {
        FLERROR("Unable to write fmt file.");
        return false;
    }

    FilesystemClose(&MaterialFile);
    return true;
}

/**
 * @brief Write out a material file from config. This gets loaded by name later when the mesh
 * is requested for load.
 *
 * @param MaterialFilePath The filepath of the material library file which originally contained the material definition.
 * @param Config A pointer to the config to be converted to fmt.
 * @return True on success; otherwise false.
 */
Bool8 WriteFmtFile(const char* MaterialFilePath, MaterialConfig* Config) {
    // NOTE: The .obj file this came from (and resulting .mtl file) sit in the
    // models directory. This moves up a level and back into the materials folder.
    // TODO: Read from config and get an absolute path for output.
    const char* FormatStr = "%s../Materials/%s%s";
    FileHandle File;
    char Directory[320];
    StringDirectoryFromPath(Directory, MaterialFilePath);

    char FullFilePath[512];
    StringFormat(FullFilePath, FormatStr, Directory, Config->Name, ".fmt");
    if (!FilesystemOpen(FullFilePath, FILE_MODE_WRITE, false, &File)) {
        FLERROR("Error opening material file for writing: '%s'", FullFilePath);
        return false;
    }
    FLDEBUG("Writing .fmt file '%s'...", FullFilePath);

    char LineBuffer[512];
    FilesystemWriteLine(&File, "# Material File");
    FilesystemWriteLine(&File, "");

    FilesystemWriteLine(&File, "[Info]");
    FilesystemWriteLine(&File, "Version = 1.0"); // TODO: Hardcoded version
    StringFormat(LineBuffer, "Name = %s", Config->Name);
    FilesystemWriteLine(&File, LineBuffer);
    StringFormat(LineBuffer, "Shader = %s", Config->ShaderName);
    FilesystemWriteLine(&File, LineBuffer);
    FilesystemWriteLine(&File, "");

    FilesystemWriteLine(&File, "[Properties]");
    StringFormat(LineBuffer, "BaseColor = %.6f %.6f %.6f %.6f", Config->BaseColor.r, Config->BaseColor.g, Config->BaseColor.b, Config->BaseColor.a);
    FilesystemWriteLine(&File, LineBuffer);
    StringFormat(LineBuffer, "Shininess = %.6f", Config->Shininess);
    FilesystemWriteLine(&File, LineBuffer);
    FilesystemWriteLine(&File, "");

    FilesystemWriteLine(&File, "[Textures]");
    if (Config->BaseColorMapName[0]) {
        StringFormat(LineBuffer, "BaseColorMapName = %s", Config->BaseColorMapName);
        FilesystemWriteLine(&File, LineBuffer);
    }
    if (Config->SpecularMapName[0]) {
        StringFormat(LineBuffer, "SpecularMapName = %s", Config->SpecularMapName);
        FilesystemWriteLine(&File, LineBuffer);
    }
    if (Config->NormalMapName[0]) {
        StringFormat(LineBuffer, "NormalMapName = %s", Config->NormalMapName);
        FilesystemWriteLine(&File, LineBuffer);
    }

    FilesystemClose(&File);
    return true;
}

ResourceLoader MeshResourceLoaderCreate() {
    ResourceLoader Loader;
    Loader.Type = RESOURCE_TYPE_MESH;
    Loader.CustomType = 0;
    Loader.Load = MeshLoaderLoad;
    Loader.Unload = MeshLoaderUnload;
    Loader.TypePath = "Models";

    return Loader;
}