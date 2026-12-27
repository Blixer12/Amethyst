@ECHO OFF
REM Build script for cleaning and/or building everything

SET PLATFORM=%1
SET ACTION=%2
SET TARGET=%3

if "%ACTION%" == "Build" (
    SET ACTION=All
    SET ACTION_STR=Building
    SET ACTION_STR_PAST=built
    SET DO_VERSION=Yes
) else (
    if "%ACTION%" == "Clean" (
        SET ACTION=Clean
        SET ACTION_STR=Cleaning
        SET ACTION_STR_PAST=cleaned
        SET DO_VERSION=No
    ) else (
        echo "Unknown action %ACTION%. Aborting" && exit
    )
)

ECHO "%ACTION_STR% everything on %PLATFORM% (%TARGET%)..."

REM Version Generator
make -f "Makefile.Executable.mak" %ACTION% TARGET=%TARGET% ASSEMBLY=VersionGen
IF %ERRORLEVEL% NEQ 0 (echo Error:%ERRORLEVEL% && exit)

REM Engine
make -f "Makefile.Engine.mak" %ACTION% TARGET=%TARGET% VER_MAJOR=0 VER_MINOR=1 VER_PATCH=0 DO_VERSION=%DO_VERSION%
IF %ERRORLEVEL% NEQ 0 (echo Error:%ERRORLEVEL% && exit)

REM Launcher
make -f "Makefile.Executable.mak" %ACTION% TARGET=%TARGET% ASSEMBLY=Launcher
IF %ERRORLEVEL% NEQ 0 (echo Error:%ERRORLEVEL% && exit)

REM Tests
make -f "Makefile.Executable.mak" %ACTION% TARGET=%TARGET% ASSEMBLY=Tests
IF %ERRORLEVEL% NEQ 0 (echo Error:%ERRORLEVEL% && exit)

REM Tools
make -f "Makefile.Executable.mak" %ACTION% TARGET=%TARGET% ASSEMBLY=Tools
IF %ERRORLEVEL% NEQ 0 (echo Error:%ERRORLEVEL% && exit)

ECHO "All assemblies %ACTION_STR_PAST% successfully on %PLATFORM% (%TARGET%)."