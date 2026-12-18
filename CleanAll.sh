#!/bin/bash

# Exit immediately if any command fails
set -e

echo "Cleaning all build artifacts..."

# 1. Clean the Engine
echo "----------------------------------------"
make -f Makefile.Engine.Linux.mak clean
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

# 2. Clean the Launcher
echo "----------------------------------------"
make -f Makefile.Launcher.Linux.mak clean
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

# 3. Clean the Tests
echo "----------------------------------------"
make -f Makefile.Tests.Linux.mak clean
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

# 4. Clean the Tools
echo "----------------------------------------"
make -f Makefile.Tools.Linux.mak clean
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

echo "----------------------------------------"
echo "All assemblies cleaned successfully."