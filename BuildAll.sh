#!/bin/bash
# Build script for cleaning and/or building everything
PLATFORM="$1"
ACTION="$2"
TARGET="$3"

set echo off

if [ $ACTION = "All" ] || [ $ACTION = "Build" ]
then
   ACTION="All"
   ACTION_STR="Building"
   ACTION_STR_PAST="built"
   DO_VERSION="Yes"
elif [ $ACTION = "Clean" ]
then
   ACTION="Clean"
   ACTION_STR="Cleaning"
   ACTION_STR_PAST="cleaned"
   DO_VERSION="No"
else
   echo "Unknown action $ACTION. Aborting" && exit
fi

echo "$ACTION_STR everything on $PLATFORM ($TARGET)..."

make -f Makefile.Executable.mak $ACTION TARGET=$TARGET ASSEMBLY=VersionGen
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

make -f Makefile.Engine.mak $ACTION TARGET=$TARGET VER_MAJOR=0 VER_MINOR=1 VER_PATCH=0 DO_VERSION=$DO_VERSION
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

make -f Makefile.Executable.mak $ACTION TARGET=$TARGET ASSEMBLY=Launcher
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

make -f Makefile.Executable.mak $ACTION TARGET=$TARGET ASSEMBLY=Tests
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

make -f Makefile.Executable.mak $ACTION TARGET=$TARGET ASSEMBLY=Tools
ERRORLEVEL=$?
if [ $ERRORLEVEL -ne 0 ]
then
echo "Error:"$ERRORLEVEL && exit
fi

echo "All assemblies $ACTION_STR_PAST successfully on $PLATFORM ($TARGET)."