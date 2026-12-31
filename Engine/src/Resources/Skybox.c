#include "Skybox.h"

#include "Core/Logger.h"
#include "Renderer/CrystalFrontend.h"
#include "ResourceDef.h"
#include "Systems/GeometrySystem.h"
#include "Systems/ShaderSystem.h"
#include "Systems/TextureSystem.h"

Bool8 SkyboxCreate(const char* CubemapName, Skybox* OutSkybox) {
    TextureMap* CubeMap = &OutSkybox->CubeMap;
    CubeMap->FilterMagnify = CubeMap->FilterMinify = TEXTURE_FILTER_MODE_LINEAR;
    CubeMap->RepeatU = CubeMap->RepeatV = CubeMap->RepeatW = TEXTURE_REPEAT_CLAMP_TO_EDGE;
    CubeMap->Use = TEXTURE_USE_MAP_CUBEMAP;
    CubeMap->Texture = TextureSystemAcquireCube("BlueSky", true); // TODO: name is hardcoded.
    if (!CrystalTextureMapAcquireResources(CubeMap)) {
        FLFATAL("Unable to acquire resources for cube map texture.");
        return false;
    }
    GeometryConfig SkyboxCubeConfig = GeometrySystemGenerateCubeConfig(10.0f, 10.0f, 10.0f, 1.0f, 1.0f, CubemapName, 0);
    // Clear out the material name.
    SkyboxCubeConfig.MaterialName[0] = 0;
    OutSkybox->Geometry = GeometrySystemAcquireFromConfig(SkyboxCubeConfig, true);
    OutSkybox->RenderFrameNumber = InvalidIDUInt64;
    Shader* SkyboxShader = ShaderSystemGet("Shader.Builtin.Skybox"); // TODO: allow configurable shader? (though idk why, fancy stuff most likely)
    TextureMap* Maps[1] = {CubeMap};
    if (!CrystalShaderAcquireInstanceResources(SkyboxShader, Maps, &OutSkybox->InstanceID)) {
        FLFATAL("Unable to acquire shader resources for skybox texture.");
        return false;
    }
    return true;
}

void SkyboxDestroy(Skybox* SkyboxPtr) {
    if (SkyboxPtr) {
        CrystalTextureMapReleaseResources(&SkyboxPtr->CubeMap);
    }
}