BuildDir := bin
ObjDir := obj

Assembly := Tools
Extension := 
CompilerFlags := -g -MD -Wall -Werror -Werror=vla -std=c23 -fdeclspec -fPIC
IncludeFlags := -Iengine/src -I$(VULKAN_SDK)\include
LinkerFlags := -L./$(BuildDir)/ -lengine -Wl,-rpath,.
Defines := -D_DEBUG -DFIMPORT

# Make does not offer a recursive wildcard function, so here's one:
#RWildcard=$(wildcard $1$2) $(foreach d,$(wildcard $1*),$(call RWildcard,$d/,$2))

SrcFiles := $(shell find $(Assembly) -name *.c)		# .c files
Directories := $(shell find $(Assembly) -type d)		# directories with .h files
ObjFiles := $(SrcFiles:%=$(ObjDir)/%.o)		# compiled .o objects

all: Scaffold Compile Link

.PHONY: Scaffold
Scaffold: # create build directory
	@echo Scaffolding folder structure...
	@mkdir -p $(addprefix $(ObjDir)/,$(Directories))
	@echo Done.

.PHONY: Link
Link: Scaffold $(ObjFiles) # link
	@echo Linking $(Assembly)...
	clang $(ObjFiles) -o $(BuildDir)/$(Assembly)$(Extension) $(LinkerFlags)

.PHONY: Compile
Compile: #compile .c files
	@echo Compiling...

.PHONY: Clean
Clean: # clean build directory
	rm -rf $(BuildDir)/$(Assembly)
	rm -rf $(ObjDir)/$(Assembly)

$(ObjDir)/%.c.o: %.c # compile .c to .o object
	@echo   $<...
	@clang $< $(CompilerFlags) -c -o $@ $(Defines) $(IncludeFlags)

-include $(ObjFiles:.o=.d)