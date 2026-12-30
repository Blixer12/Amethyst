@echo off

echo "Compiling Shaders..."

PUSHD bin
Tools.exe BuildShaders ^
..\Assets\Shaders\Builtin.MaterialShader.vert.glsl ^
..\Assets\Shaders\Builtin.MaterialShader.frag.glsl ^
..\Assets\Shaders\Builtin.UIShader.vert.glsl ^
..\Assets\Shaders\Builtin.UIShader.frag.glsl ^
..\Assets\Shaders\Builtin.SkyboxShader.vert.glsl ^
..\Assets\Shaders\Builtin.SkyboxShader.frag.glsl ^
..\Assets\Shaders\Builtin.UIPickShader.vert.glsl ^
..\Assets\Shaders\Builtin.UIPickShader.frag.glsl ^
..\Assets\Shaders\Builtin.WorldPickShader.vert.glsl ^
..\Assets\Shaders\Builtin.WorldPickShader.frag.glsl

IF %ERRORLEVEL% NEQ 0 (echo Error:%ERRORLEVEL% && exit)

POPD


echo "Done."