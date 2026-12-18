#include "Mesh.h"

#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Systems/JobSystem.h"

#include "Systems/ResourceSystem.h"
#include "Systems/GeometrySystem.h"
#include "Renderer/CrystalDef.inl"

// Also used as result_data from job.
typedef struct MeshLoadParams {
    const char* ResourceName;
    Mesh* OutMesh;
    Resource MeshResource;
} MeshLoadParams;

/**
 * @brief Called when the job completes successfully.
 *
 * @param Parameters The parameters passed from the job after completion.
 */
void MeshLoadJobSuccess(void* Parameters) {
    MeshLoadParams* MeshParams = (MeshLoadParams*)Parameters;

    // This also handles the GPU upload. Can't be jobified until the renderer is multithreaded.
    GeometryConfig* Configs = (GeometryConfig*)MeshParams->MeshResource.Data;
    MeshParams->OutMesh->GeometryCount = MeshParams->MeshResource.DataSize;
    MeshParams->OutMesh->Geometries = FMAllocate(sizeof(Geometry*) * MeshParams->OutMesh->GeometryCount, MEMORY_TAG_ARRAY);
    for (UInt32 i = 0; i < MeshParams->OutMesh->GeometryCount; ++i) {
        MeshParams->OutMesh->Geometries[i] = GeometrySystemAcquireFromConfig(Configs[i], true);
    }
    MeshParams->OutMesh->Generation++;

    FLTRACE("Successfully loaded mesh '%s'.", MeshParams->ResourceName);

    ResourceSystemUnload(&MeshParams->MeshResource);
}

/**
 * @brief Called when the job fails.
 *
 * @param Parameters Parameters passed when a job fails.
 */
void MeshLoadJobFail(void* Parameters) {
    MeshLoadParams* MeshParams = (MeshLoadParams*)Parameters;

    FLERROR("Failed to load mesh '%s'.", MeshParams->ResourceName);

    ResourceSystemUnload(&MeshParams->MeshResource);
}

/**
 * @brief Called when a mesh loading job begins.
 *
 * @param params Mesh loading parameters.
 * @param result_data Result data passed to the completion callback.
 * @return True on job success; otherwise false.
 */
Bool8 MeshLoadJobStart(void* Parameters, void* ResultData) {
    MeshLoadParams* LoadParams = (MeshLoadParams*)Parameters;
    Bool8 Result = ResourceSystemLoad(LoadParams->ResourceName, RESOURCE_TYPE_MESH, 0, &LoadParams->MeshResource);

    // NOTE: The load params are also used as the result data here, only the mesh_resource field is populated now.
    FMCopyMemory(ResultData, LoadParams, sizeof(MeshLoadParams));

    return Result;
}

Bool8 MeshLoadFromResource(const char* ResourceName, Mesh* MeshPtr) {
    MeshPtr->Generation = InvalidIDUInt8;

    MeshLoadParams params;
    params.ResourceName = ResourceName;
    params.OutMesh = MeshPtr;
    params.MeshResource = (Resource){};

    JobInfo Job = JobCreate(MeshLoadJobStart, MeshLoadJobSuccess, MeshLoadJobFail, &params, sizeof(MeshLoadParams), sizeof(MeshLoadParams));
    JobSystemSubmit(Job);

    return true;
}

void MeshUnload(Mesh* MeshPtr) {
    if (MeshPtr) {
        for (UInt32 i = 0; i < MeshPtr->GeometryCount; ++i) {
            GeometrySystemRelease(MeshPtr->Geometries[i]);
        }

        FMFree(MeshPtr->Geometries, sizeof(Geometry*) * MeshPtr->GeometryCount, MEMORY_TAG_ARRAY);
        FMZeroMemory(MeshPtr, sizeof(Mesh));

        // For good measure, invalidate the geometry so it doesn't attempt to be rendered.
        MeshPtr->Generation = InvalidIDUInt8;
    }
}