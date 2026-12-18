#!/bin/bash

echo "Compiling Shaders..."

pushd bin
# The tools command to build shaders.
./Tools BuildShaders \
../Assets/Shaders/Builtin.MaterialShader.vert.glsl \
../Assets/Shaders/Builtin.MaterialShader.frag.glsl \
../Assets/Shaders/Builtin.UIShader.vert.glsl \
../Assets/Shaders/Builtin.UIShader.frag.glsl \
../Assets/Shaders/Builtin.SkyboxShader.vert.glsl \
../Assets/Shaders/Builtin.SkyboxShader.frag.glsl \

ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi
popd

echo "Done."