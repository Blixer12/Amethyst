Dir := $(subst /,\,${CURDIR})
BuildDir := bin
ObjDir := Object

Assembly := Tools
Extension := .exe

CompilerFlags := /Z7 /W4 /WX /TC -Werror=vla /std:clatest /clang:-MMD /clang:-MF /clang:"$@.d"
IncludeFlags := /IEngine\src /ITools\src /I"$(VULKAN_SDK)\Include"
LinkerFlags := /link /DEBUG /PDB:"$(BuildDir)\$(Assembly).pdb" /LIBPATH:"$(BuildDir)" Amethyst.lib user32.lib /OUT:"$(BuildDir)\$(Assembly)$(Extension)"
Defines := /D_DEBUG /DFIMPORT /D_CRT_SECURE_NO_WARNINGS

# /D_DEBUG /DFRELEASE

RWildcard = $(wildcard $1$2) $(foreach d,$(wildcard $1*),$(call RWildcard,$d/,$2))

SrcFiles := $(call RWildcard,$(Assembly)/,*.c)
ObjFiles := $(SrcFiles:%.c=$(ObjDir)/%.c.obj)

all: Scaffold Compile Link

.PHONY: Scaffold
Scaffold:
	@echo Scaffolding folder structure...
	-@if not exist "$(BuildDir)" mkdir "$(BuildDir)"
	-@if not exist "$(ObjDir)\$(Assembly)\src" mkdir "$(ObjDir)\$(Assembly)\src"
	@echo Done.

.PHONY: Compile
Compile: $(ObjFiles)
	@echo Compiling done.

.PHONY: Link
Link: Scaffold Compile
	@echo Linking $(Assembly)...
	@clang-cl $(ObjFiles) $(CompilerFlags) $(Defines) $(IncludeFlags) $(LinkerFlags)

.PHONY: Clean
Clean:
	@if exist "$(BuildDir)\$(Assembly)$(Extension)" del /f /q "$(BUILD_DIR)\$(Assembly)$(Extension)"
	@if exist "$(BuildDir)\$(Assembly).pdb" del /f /q "$(BuildDir)\$(Assembly).pdb"
	@if exist "$(ObjDir)\$(Assembly)" rmdir /s /q "$(ObjDir)\$(Assembly)"

$(ObjDir)/%.c.obj: %.c
	@echo Compiling $<...
	@if not exist "$(subst /,\,$(dir $@))" mkdir "$(subst /,\,$(dir $@))"
	@clang-cl $< $(CompilerFlags) /c /Fo:"$@" $(Defines) $(IncludeFlags)

-include $(ObjFiles:.c.obj=.d)