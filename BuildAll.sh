#!/bin/bash

# Exit immediately if any command fails
set -e

echo "Building everything..."

# 1. Build the Engine
echo "----------------------------------------"
make -f Makefile.Engine.Linux.mak
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

# 2. Build the Launcher
echo "----------------------------------------"
make -f Makefile.Launcher.Linux.mak
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

# 3. Build the Tests
echo "----------------------------------------"
make -f Makefile.Tests.Linux.mak
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

# 4. Build the Tools
echo "----------------------------------------"
make -f Makefile.Tools.Linux.mak all
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

echo "----------------------------------------"
echo "All assemblies built successfully."