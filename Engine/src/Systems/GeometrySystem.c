#include "GeometrySystem.h"

#include "Core/Logger.h"
#include "Core/FString.h"
#include "Core/Memory.h"

#include "Math/GeometryUtils.h"

#include "Renderer/CrystalFrontend.h"

#include "Systems/MaterialSystem.h"

typedef struct GeometryReference {
    UInt64 ReferneceCount;
    Geometry Geometry;
    Bool8 AutoRelease;
} GeometryReference;

typedef struct GeometrySystemState {
    GeometrySystemConfig Config;
    Geometry DefaultGeometry;
    Geometry Default2DGeometry;

    // Array of registered Meshes.
    GeometryReference* RegisteredGeometries;
} GeometrySystemState;

static GeometrySystemState* StatePtr = 0;

Bool8 CreateDefaultGeometries(GeometrySystemState* State);
Bool8 CreateGeometry(GeometrySystemState* State, GeometryConfig Config, Geometry* G);
void DestroyGeometry(GeometrySystemState* State, Geometry* G);

Bool8 GeometrySystemInitialize(UInt64* MemoryRequirement, void* State, GeometrySystemConfig Config)
{
    if (Config.MaxGeometryCount == 0) {
        FLFATAL("GeometrySystemInitialize - Config.MaxGeometryCount must be > 0.");
        return false;
    }

    // Block of memory will contain state structure, then block for array, then block for hashtable.
    UInt64 StructRequirement = sizeof(GeometrySystemState);
    UInt64 ArrayRequirement = sizeof(GeometryReference) * Config.MaxGeometryCount;
    *MemoryRequirement = StructRequirement + ArrayRequirement;

    if (!State) {
        return true;
    }

    StatePtr = State;
    StatePtr->Config = Config;

    // The array block is after the state. Already allocated, so just set the pointer.
    void* ArrayBlock = State + StructRequirement;
    StatePtr->RegisteredGeometries = ArrayBlock;

    // Invalidate all Geometries in the array.
    UInt32 Count = StatePtr->Config.MaxGeometryCount;
    for (UInt32 i = 0; i < Count; ++i) {
        StatePtr->RegisteredGeometries[i].Geometry.ID = InvalidID;
        StatePtr->RegisteredGeometries[i].Geometry.InternalID = InvalidID;
        StatePtr->RegisteredGeometries[i].Geometry.Generation = InvalidIDUInt16;
    }

    // Create default Geometry for use in the system.
    if (!CreateDefaultGeometries(StatePtr))
    {
        FLFATAL("Failed to create default Geometries, Application cannot run!");
        return false;
    }

    return true;
}

void GeometrySystemShutdown(void* State)
{
    (void)State;
    // Nothing to do, just derefrence i guess?
    // This function is useless...
    // So, how are you? good, great!
    // I dont know why i am here, i need to finish this bro ToT
}

Geometry* GeometrySystemAcquireByID(UInt32 ID)
{
    if (ID != InvalidID && StatePtr->RegisteredGeometries[ID].Geometry.ID != InvalidID)
    {
        StatePtr->RegisteredGeometries[ID].ReferneceCount++;
        return &StatePtr->RegisteredGeometries[ID].Geometry;
    }

    // Return default i guess? well... i need to make a function for it... nrn i guess.
    FLERROR("GeometrySystemAcquireByID cannot load invalid Geometry Id. returning nullptr");
    return nullptr;
}

Geometry* GeometrySystemAcquireFromConfig(GeometryConfig Config, Bool8 AutoRelease)
{
    Geometry* G = 0;
    for (UInt32 i = 0; i < StatePtr->Config.MaxGeometryCount; ++i)
    {
        if (StatePtr->RegisteredGeometries[i].Geometry.ID == InvalidID)
        {
            StatePtr->RegisteredGeometries[i].AutoRelease = AutoRelease;
            StatePtr->RegisteredGeometries[i].ReferneceCount = 1;
            G = &StatePtr->RegisteredGeometries[i].Geometry;
            G->ID = i;
            break;
        }
    }

    if (!G)
    {
        FLERROR("Unable to obtain free slot for geometry. adjust Config to allow more space, returning nullptr");
        return nullptr;
    }

    if (!CreateGeometry(StatePtr, Config, G))
    {
        FLERROR("Failed to create geometry. returning nullptr");
        return nullptr;
    }

    return G;
}

void GeometrySystemConfigDispose(GeometryConfig* Config) {
    if (Config) {
        if (Config->Vertices) {
            FMFree(Config->Vertices, Config->VertexSize * Config->VertexCount, MEMORY_TAG_ARRAY);
        }
        if (Config->Indices) {
            FMFree(Config->Indices, Config->IndexSize * Config->IndexCount, MEMORY_TAG_ARRAY);
        }
        FMZeroMemory(Config, sizeof(GeometryConfig));
    }
}

void GeometrySystemRelease(Geometry* Geometry)
{
    if (Geometry && Geometry->ID != InvalidID)
    {
        GeometryReference* Reference = &StatePtr->RegisteredGeometries[Geometry->ID];

        // Take a copy of the ID
        UInt32 ID = Geometry->ID;
        if (Reference->Geometry.ID == ID)
        {
            if (Reference->ReferneceCount > 0)
            {
                Reference->ReferneceCount--;
            }

            if (Reference->ReferneceCount < 1 && Reference->AutoRelease)
            {
                DestroyGeometry(StatePtr, &Reference->Geometry);
                Reference->ReferneceCount = 0;
                Reference->AutoRelease = false;
            }
        } else {
            FLFATAL("Geometry ID mismatch. Check Registration logic, should NEVER OCCUR!!!");
        }

        return;
    }

    FLWARN("GeometrySystemRelease cannot release invalid geometry IDs, Nothing was done!");
}

Geometry* GeometrySystemGetDefault()
{
    if (StatePtr)
    {
        return &StatePtr->DefaultGeometry;
    }

    FLFATAL("GeometrySystemGetDefault called before system init!");
    return nullptr;
}

Geometry* GeometrySystemGetDefault2D()
{
    if (StatePtr)
    {
        return &StatePtr->Default2DGeometry;
    }

    FLFATAL("GeometrySystemGetDefault2D called before system init!");
    return nullptr;
}

Bool8 CreateGeometry(GeometrySystemState* State, GeometryConfig Config, Geometry* G)
{
    if (!CrystalCreateGeometry(G, Config.VertexSize, Config.VertexCount, Config.Vertices, Config.IndexSize, Config.IndexCount, Config.Indices))
    {
        State->RegisteredGeometries[G->ID].ReferneceCount = 0;
        State->RegisteredGeometries[G->ID].AutoRelease = false;
        G->ID = InvalidID; 
        G->Generation = InvalidIDUInt16;
        G->InternalID = InvalidID;
        
        return false;
    }

    if (StringLength(Config.MaterialName) > 0)
    {
        G->Material = MaterialSystemAcquire(Config.MaterialName);
        if (!G->Material)
        {
            G->Material = MaterialSystemGetDefault();
        }
    }

    // Copy over extents, center, etc.
    G->Center = Config.Center;
    G->Extents.Min = Config.MinExtents;
    G->Extents.Max = Config.MaxExtents;


    return true;
}

void DestroyGeometry(GeometrySystemState* State, Geometry* G)
{
    (void)State;
    CrystalDestroyGeometry(G);
    G->InternalID = InvalidID;
    G->Generation = InvalidIDUInt16;
    G->ID = InvalidID;

    StringEmpty(G->Name);

    if (G->Material && StringLength(G->Material->Name) > 0)
    {
        MaterialSystemRelease(G->Material->Name);
        G->Material = 0;
    }
}

Bool8 CreateDefaultGeometries(GeometrySystemState* State)
{
    State->DefaultGeometry.ID = InvalidID;
    State->DefaultGeometry.InternalID = InvalidID;
    State->DefaultGeometry.Generation = InvalidIDUInt16;

    State->Default2DGeometry.ID = InvalidID;
    State->Default2DGeometry.InternalID = InvalidID;
    State->Default2DGeometry.Generation = InvalidIDUInt16;

    Vertex3D Vertices[4];
    FMZeroMemory(Vertices, sizeof(Vertex3D) * 4);

    const Float32 Factor = 10.0f;

    Vertices[0].Position.x = -0.5 * Factor;
    Vertices[0].Position.y = -0.5 * Factor;
    Vertices[0].TextureCoordinates.u = 0.0f;
    Vertices[0].TextureCoordinates.v = 0.0f;

    Vertices[1].Position.x = 0.5 * Factor;
    Vertices[1].Position.y = 0.5 * Factor;
    Vertices[1].TextureCoordinates.u = 1.0f;
    Vertices[1].TextureCoordinates.v = 1.0f;

    Vertices[2].Position.x = -0.5 * Factor;
    Vertices[2].Position.y = 0.5 * Factor;
    Vertices[2].TextureCoordinates.u = 0.0f;
    Vertices[2].TextureCoordinates.v = 1.0f;

    Vertices[3].Position.x = 0.5 * Factor;
    Vertices[3].Position.y = -0.5 * Factor;
    Vertices[3].TextureCoordinates.u = 1.0f;
    Vertices[3].TextureCoordinates.v = 0.0f;

    UInt32 Indices[6] = {0, 1, 2, 0, 3, 1};

    State->DefaultGeometry.InternalID = InvalidID;
    if (!CrystalCreateGeometry(&State->DefaultGeometry, sizeof(Vertex3D), 4, Vertices, sizeof(UInt32), 6,Indices))
    {
        FLFATAL("Failed to create default 3D geometry. Application cannot continue");
        return false;
    }

    State->DefaultGeometry.Material = MaterialSystemGetDefault();
    
    Vertex2D Vertices2D[4];
    FMZeroMemory(Vertices2D, sizeof(Vertex2D) * 4);

    Vertices2D[0].Position.x = -0.5 * Factor;
    Vertices2D[0].Position.y = -0.5 * Factor;
    Vertices2D[0].TextureCoordinates.u = 0.0f;
    Vertices2D[0].TextureCoordinates.v = 0.0f;

    Vertices2D[1].Position.x = 0.5 * Factor;
    Vertices2D[1].Position.y = 0.5 * Factor;
    Vertices2D[1].TextureCoordinates.u = 1.0f;
    Vertices2D[1].TextureCoordinates.v = 1.0f;

    Vertices2D[2].Position.x = -0.5 * Factor;
    Vertices2D[2].Position.y = 0.5 * Factor;
    Vertices2D[2].TextureCoordinates.u = 0.0f;
    Vertices2D[2].TextureCoordinates.v = 1.0f;

    Vertices2D[3].Position.x = 0.5 * Factor;
    Vertices2D[3].Position.y = -0.5 * Factor;
    Vertices2D[3].TextureCoordinates.u = 1.0f;
    Vertices2D[3].TextureCoordinates.v = 0.0f;

    UInt32 Indices2D[6] = {2, 1, 0, 3, 0, 1};

    if (!CrystalCreateGeometry(&State->Default2DGeometry, sizeof(Vertex2D), 4, Vertices2D, sizeof(UInt32), 6, Indices2D))
    {
        FLFATAL("Failed to create default 2D geometry. Application cannot continue");
        return false;
    }

    State->Default2DGeometry.Material = MaterialSystemGetDefault();

    return true;
}

GeometryConfig GeometrySystemGeneratePlaneConfig(Float32 Width, Float32 Height, UInt32 XSegmentCount, UInt32 YSegmentCount, Float32 TileX, Float32 TileY, const char* Name, const char* MaterialName)
{
    if (Width == 0.0f)
    {
        FLWARN("Width must be nonzero, defaulting to one");
        Width = 1.0f;
    }
    if (Height == 0.0f)
    {
        FLWARN("Height must be nonzero, defaulting to one");
        Height = 1.0f;
    }
    
    if (XSegmentCount < 1)
    {
        FLWARN("XSegmentCount must be positive, defaulting to one");
        XSegmentCount = 1;
    }

    if (YSegmentCount < 1)
    {
        FLWARN("YSegmentCount must be positive, defaulting to one");
        YSegmentCount = 1;
    }

    if (TileX == 0.0f)
    {
        FLWARN("TileX must be nonzero, defaulting to one");
        TileX = 1.0f;
    }

    if (TileY == 0.0f)
    {
        FLWARN("TileY must be nonzero, defaulting to one");
        TileY = 1.0f;
    }

    GeometryConfig Config;
    // Assuming GeometryConfig holds fixed-size strings or you use a string copy function here
    StringCopy(Config.Name, Name);
    StringCopy(Config.MaterialName, MaterialName);

    Config.VertexSize = sizeof(Vertex3D);
    Config.IndexSize = sizeof(UInt32);
    
    Config.VertexCount = (XSegmentCount + 1) * (YSegmentCount + 1);
    Config.IndexCount = XSegmentCount * YSegmentCount * 6;

    Config.Vertices = FMAllocate(sizeof(Vertex3D) * Config.VertexCount, MEMORY_TAG_ARRAY);
    Config.Indices = FMAllocate(sizeof(UInt32) * Config.IndexCount, MEMORY_TAG_ARRAY);

    Float32 HalfWidth = Width * 0.5f;
    Float32 HalfHeight = Height * 0.5f;
    Float32 SegmentWidth = Width / XSegmentCount;
    Float32 SegmentHeight = Height / YSegmentCount;

    // Generate Vertices
    for (UInt32 y = 0; y <= YSegmentCount; ++y)
    {
        for (UInt32 x = 0; x <= XSegmentCount; ++x)
        {
            UInt32 Index = y * (XSegmentCount + 1) + x;
            
            Vertex3D* Vertices = (Vertex3D*)Config.Vertices;

            Vertices[Index].Position.x = (x * SegmentWidth) - HalfWidth;
            Vertices[Index].Position.y = (y * SegmentHeight) - HalfHeight;
            Vertices[Index].Position.z = 0.0f;

            Vertices[Index].TextureCoordinates.u = ((Float32)x / XSegmentCount) * TileX;
            Vertices[Index].TextureCoordinates.v = ((Float32)y / YSegmentCount) * TileY;
        }
    }

    // Generate Indices
    UInt32 IndexOffset = 0;
    for (UInt32 y = 0; y < YSegmentCount; ++y)
    {
        for (UInt32 x = 0; x < XSegmentCount; ++x)
        {
            UInt32 Index = y * (XSegmentCount + 1) + x;

            UInt32* Indices = (UInt32*)Config.Indices;

            // Triangle 1
            Indices[IndexOffset++] = Index;
            Indices[IndexOffset++] = Index + 1;
            Indices[IndexOffset++] = Index + XSegmentCount + 1;

            // Triangle 2
            Indices[IndexOffset++] = Index + XSegmentCount + 1;
            Indices[IndexOffset++] = Index + 1;
            Indices[IndexOffset++] = Index + XSegmentCount + 2;
        }
    }

    if (Name && StringLength(Name) > 0) {
        StringNcopy(Config.Name, Name, GeometryNameMaxLength);
    } else {
        StringNcopy(Config.Name, DefaultGeometryName, GeometryNameMaxLength);
    }

    if (MaterialName && StringLength(MaterialName) > 0) {
        StringNcopy(Config.MaterialName, MaterialName, GeometryNameMaxLength);
    } else {
        StringNcopy(Config.MaterialName, DefaultMaterialName, MaterialNameMaxLength);
    }

    return Config;
}

GeometryConfig GeometrySystemGenerateCubeConfig(Float32 Width, Float32 Height, Float32 Depth, Float32 TileX, Float32 TileY, const char* Name, const char* MaterialName) {
    if (Width == 0) {
        FLWARN("Width must be nonzero. Defaulting to one.");
        Width = 1.0f;
    }
    if (Height == 0) {
        FLWARN("Height must be nonzero. Defaulting to one.");
        Height = 1.0f;
    }
    if (Depth == 0) {
        FLWARN("Depth must be nonzero. Defaulting to one.");
        Depth = 1;
    }
    if (TileX == 0) {
        FLWARN("TileX must be nonzero. Defaulting to one.");
        TileX = 1.0f;
    }
    if (TileY == 0) {
        FLWARN("TileY must be nonzero. Defaulting to one.");
        TileY = 1.0f;
    }

    GeometryConfig Config;
    Config.VertexSize = sizeof(Vertex3D);
    Config.VertexCount = 4 * 6;  // 4 verts per side, 6 sides
    Config.Vertices = FMAllocate(sizeof(Vertex3D) * Config.VertexCount, MEMORY_TAG_ARRAY);
    Config.IndexSize = sizeof(UInt32);
    Config.IndexCount = 6 * 6;  // 6 indices per side, 6 sides
    Config.Indices = FMAllocate(sizeof(UInt32) * Config.IndexCount, MEMORY_TAG_ARRAY);

    Float32 HalfWidth = Width * 0.5f;
    Float32 HalfHeight = Height * 0.5f;
    Float32 HalfDepth = Depth * 0.5f;
    Float32 MinX = -HalfWidth;
    Float32 MinY = -HalfHeight;
    Float32 MinZ = -HalfDepth;
    Float32 MaxX = HalfWidth;
    Float32 MaxY = HalfHeight;
    Float32 MaxZ = HalfDepth;
    Float32 MinUVX = 0.0f;
    Float32 MinUVY = 0.0f;
    Float32 MaxUVX = TileX;
    Float32 MaxUVY = TileY;

    Config.MinExtents.x = MinX;
    Config.MinExtents.y = MinY;
    Config.MinExtents.z = MinZ;
    Config.MaxExtents.x = MaxX;
    Config.MaxExtents.y = MaxY;
    Config.MaxExtents.z = MaxZ;
    // Always 0 since min/max of each axis are -/+ half of the size.
    Config.Center.x = 0;
    Config.Center.y = 0;
    Config.Center.z = 0;

    Vertex3D Vertices[24];

    // Front face (+Z)
    Vertices[(0 * 4) + 0].Position = (Vec3){.x = MinX, .y = MinY, .z = MaxZ};
    Vertices[(0 * 4) + 1].Position = (Vec3){.x = MaxX, .y = MaxY, .z = MaxZ};
    Vertices[(0 * 4) + 2].Position = (Vec3){.x = MinX, .y = MaxY, .z = MaxZ};
    Vertices[(0 * 4) + 3].Position = (Vec3){.x = MaxX, .y = MinY, .z = MaxZ};
    Vertices[(0 * 4) + 0].TextureCoordinates = (Vec2){.u = MinUVX, .v = MinUVY};
    Vertices[(0 * 4) + 1].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MaxUVY};
    Vertices[(0 * 4) + 2].TextureCoordinates = (Vec2){.u = MinUVX, .v = MaxUVY};
    Vertices[(0 * 4) + 3].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MinUVY};
    Vertices[(0 * 4) + 0].Normal = (Vec3){.x = 0, .y = 0, .z = 1};
    Vertices[(0 * 4) + 1].Normal = (Vec3){.x = 0, .y = 0, .z = 1};
    Vertices[(0 * 4) + 2].Normal = (Vec3){.x = 0, .y = 0, .z = 1};
    Vertices[(0 * 4) + 3].Normal = (Vec3){.x = 0, .y = 0, .z = 1};

    // Back face (-Z)
    Vertices[(1 * 4) + 0].Position = (Vec3){.x = MaxX, .y = MinY, .z = MinZ};
    Vertices[(1 * 4) + 1].Position = (Vec3){.x = MinX, .y = MaxY, .z = MinZ};
    Vertices[(1 * 4) + 2].Position = (Vec3){.x = MaxX, .y = MaxY, .z = MinZ};
    Vertices[(1 * 4) + 3].Position = (Vec3){.x = MinX, .y = MinY, .z = MinZ};
    Vertices[(1 * 4) + 0].TextureCoordinates = (Vec2){.u = MinUVX, .v = MinUVY};
    Vertices[(1 * 4) + 1].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MaxUVY};
    Vertices[(1 * 4) + 2].TextureCoordinates = (Vec2){.u = MinUVX, .v = MaxUVY};
    Vertices[(1 * 4) + 3].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MinUVY};
    Vertices[(1 * 4) + 0].Normal = (Vec3){.x = 0, .y = 0, .z = -1};
    Vertices[(1 * 4) + 1].Normal = (Vec3){.x = 0, .y = 0, .z = -1};
    Vertices[(1 * 4) + 2].Normal = (Vec3){.x = 0, .y = 0, .z = -1};
    Vertices[(1 * 4) + 3].Normal = (Vec3){.x = 0, .y = 0, .z = -1};

    // Left face (-X)
    Vertices[(2 * 4) + 0].Position = (Vec3){.x = MinX, .y = MinY, .z = MinZ};
    Vertices[(2 * 4) + 1].Position = (Vec3){.x = MinX, .y = MaxY, .z = MaxZ};
    Vertices[(2 * 4) + 2].Position = (Vec3){.x = MinX, .y = MaxY, .z = MinZ};
    Vertices[(2 * 4) + 3].Position = (Vec3){.x = MinX, .y = MinY, .z = MaxZ};
    Vertices[(2 * 4) + 0].TextureCoordinates = (Vec2){.u = MinUVX, .v = MinUVY};
    Vertices[(2 * 4) + 1].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MaxUVY};
    Vertices[(2 * 4) + 2].TextureCoordinates = (Vec2){.u = MinUVX, .v = MaxUVY};
    Vertices[(2 * 4) + 3].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MinUVY};
    Vertices[(2 * 4) + 0].Normal = (Vec3){.x = -1, .y = 0, .z = 0};
    Vertices[(2 * 4) + 1].Normal = (Vec3){.x = -1, .y = 0, .z = 0};
    Vertices[(2 * 4) + 2].Normal = (Vec3){.x = -1, .y = 0, .z = 0};
    Vertices[(2 * 4) + 3].Normal = (Vec3){.x = -1, .y = 0, .z = 0};

    // Right face (+X)
    Vertices[(3 * 4) + 0].Position = (Vec3){.x = MaxX, .y = MinY, .z = MaxZ};
    Vertices[(3 * 4) + 1].Position = (Vec3){.x = MaxX, .y = MaxY, .z = MinZ};
    Vertices[(3 * 4) + 2].Position = (Vec3){.x = MaxX, .y = MaxY, .z = MaxZ};
    Vertices[(3 * 4) + 3].Position = (Vec3){.x = MaxX, .y = MinY, .z = MinZ};
    Vertices[(3 * 4) + 0].TextureCoordinates = (Vec2){.u = MinUVX, .v = MinUVY};
    Vertices[(3 * 4) + 1].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MaxUVY};
    Vertices[(3 * 4) + 2].TextureCoordinates = (Vec2){.u = MinUVX, .v = MaxUVY};
    Vertices[(3 * 4) + 3].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MinUVY};
    Vertices[(3 * 4) + 0].Normal = (Vec3){.x = 1, .y = 0, .z = 0};
    Vertices[(3 * 4) + 1].Normal = (Vec3){.x = 1, .y = 0, .z = 0};
    Vertices[(3 * 4) + 2].Normal = (Vec3){.x = 1, .y = 0, .z = 0};
    Vertices[(3 * 4) + 3].Normal = (Vec3){.x = 1, .y = 0, .z = 0};

    // Bottom face (-Y)
    Vertices[(4 * 4) + 0].Position = (Vec3){.x = MaxX, .y = MinY, .z = MaxZ};
    Vertices[(4 * 4) + 1].Position = (Vec3){.x = MinX, .y = MinY, .z = MinZ};
    Vertices[(4 * 4) + 2].Position = (Vec3){.x = MaxX, .y = MinY, .z = MinZ};
    Vertices[(4 * 4) + 3].Position = (Vec3){.x = MinX, .y = MinY, .z = MaxZ};
    Vertices[(4 * 4) + 0].TextureCoordinates = (Vec2){.u = MinUVX, .v = MinUVY};
    Vertices[(4 * 4) + 1].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MaxUVY};
    Vertices[(4 * 4) + 2].TextureCoordinates = (Vec2){.u = MinUVX, .v = MaxUVY};
    Vertices[(4 * 4) + 3].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MinUVY};
    Vertices[(4 * 4) + 0].Normal = (Vec3){.x = 0, .y = -1, .z = 0};
    Vertices[(4 * 4) + 1].Normal = (Vec3){.x = 0, .y = -1, .z = 0};
    Vertices[(4 * 4) + 2].Normal = (Vec3){.x = 0, .y = -1, .z = 0};
    Vertices[(4 * 4) + 3].Normal = (Vec3){.x = 0, .y = -1, .z = 0};

    // Top face (+Y)
    Vertices[(5 * 4) + 0].Position = (Vec3){.x = MinX, .y = MaxY, .z = MaxZ};
    Vertices[(5 * 4) + 1].Position = (Vec3){.x = MaxX, .y = MaxY, .z = MinZ};
    Vertices[(5 * 4) + 2].Position = (Vec3){.x = MinX, .y = MaxY, .z = MinZ};
    Vertices[(5 * 4) + 3].Position = (Vec3){.x = MaxX, .y = MaxY, .z = MaxZ};
    Vertices[(5 * 4) + 0].TextureCoordinates = (Vec2){.u = MinUVX, .v = MinUVY};
    Vertices[(5 * 4) + 1].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MaxUVY};
    Vertices[(5 * 4) + 2].TextureCoordinates = (Vec2){.u = MinUVX, .v = MaxUVY};
    Vertices[(5 * 4) + 3].TextureCoordinates = (Vec2){.u = MaxUVX, .v = MinUVY};
    Vertices[(5 * 4) + 0].Normal = (Vec3){.x = 0, .y = 1, .z = 0};
    Vertices[(5 * 4) + 1].Normal = (Vec3){.x = 0, .y = 1, .z = 0};
    Vertices[(5 * 4) + 2].Normal = (Vec3){.x = 0, .y = 1, .z = 0};
    Vertices[(5 * 4) + 3].Normal = (Vec3){.x = 0, .y = 1, .z = 0};

    FMCopyMemory(Config.Vertices, Vertices, Config.VertexSize * Config.VertexCount);

    for (UInt32 i = 0; i < 6; ++i) {
        UInt32 VertexOffset = i * 4;
        UInt32 IndexOffset = i * 6;
        ((UInt32*)Config.Indices)[IndexOffset + 0] = VertexOffset + 0;
        ((UInt32*)Config.Indices)[IndexOffset + 1] = VertexOffset + 1;
        ((UInt32*)Config.Indices)[IndexOffset + 2] = VertexOffset + 2;
        ((UInt32*)Config.Indices)[IndexOffset + 3] = VertexOffset + 0;
        ((UInt32*)Config.Indices)[IndexOffset + 4] = VertexOffset + 3;
        ((UInt32*)Config.Indices)[IndexOffset + 5] = VertexOffset + 1;
    }

    if (Name && StringLength(Name) > 0) {
        StringNcopy(Config.Name, Name, GeometryNameMaxLength);
    } else {
        StringNcopy(Config.Name, DefaultGeometryName, GeometryNameMaxLength);
    }

    if (MaterialName && StringLength(MaterialName) > 0) {
        StringNcopy(Config.MaterialName, MaterialName, MaterialNameMaxLength);
    } else {
        StringNcopy(Config.MaterialName, DefaultMaterialName, MaterialNameMaxLength);
    }

    GeometryGenerateTangents(Config.VertexCount, Config.Vertices, Config.IndexCount, Config.Indices);

    return Config;
}