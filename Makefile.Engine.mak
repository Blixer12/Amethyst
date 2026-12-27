BUILD_DIR := bin
OBJ_DIR := Object
SRC_DIR := Engine

ASSEMBLY := Amethyst

DEFINES := -DFEXPORT

# Detect OS and architecture.
ifeq ($(OS),Windows_NT)
    # WIN32
	BUILD_PLATFORM := Windows
	EXTENSION := .dll
	COMPILER_FLAGS := -std=c23 -Wall -Werror -Wvla -Wgnu-folding-constant -Wno-missing-braces -fdeclspec
	INCLUDE_FLAGS := -IEngine\src -I$(VULKAN_SDK)\include
	LINKER_FLAGS := -shared -luser32 -lvulkan-1 -L$(VULKAN_SDK)\Lib -L$(OBJ_DIR)\Engine
	DEFINES += -D_CRT_SECURE_NO_WARNINGS

# Make does not offer a recursive wildcard function, and Windows needs one, so here it is:
	rwildcard=$(wildcard $1$2) $(foreach d,$(wildcard $1*),$(call rwildcard,$d/,$2))
	DIR := $(subst /,\,${CURDIR})
	
	# .c files
	SRC_FILES := $(call rwildcard,$(SRC_DIR)/,*.c)
	# directories with .h files
	DIRECTORIES := \$(SRC_DIR)\src $(subst $(DIR),,$(shell dir $(SRC_DIR)\src /S /AD /B | findstr /i src)) 
	OBJ_FILES := $(SRC_FILES:%=$(OBJ_DIR)/%.o)
    ifeq ($(PROCESSOR_ARCHITEW6432),AMD64)
        # AMD64
    else
        ifeq ($(PROCESSOR_ARCHITECTURE),AMD64)
            # AMD64
        endif
        ifeq ($(PROCESSOR_ARCHITECTURE),x86)
            # IA32
        endif
    endif
else
    UNAME_S := $(shell uname -s)
    ifeq ($(UNAME_S),Linux)
        # LINUX
		BUILD_PLATFORM := Linux
		EXTENSION := .so
		COMPILER_FLAGS := -std=c23 -Wall -Werror -Wvla -Wgnu-folding-constant -Wno-missing-braces -fdeclspec -fPIC
		INCLUDE_FLAGS := -IEngine/src -I$(VULKAN_SDK)/include
		LINKER_FLAGS := -shared -lvulkan -lxcb -lX11 -lX11-xcb -lxkbcommon -L$(VULKAN_SDK)/lib -L/usr/X11R6/lib
		# .c files
		SRC_FILES := $(shell find $(SRC_DIR) -name "*.c")
		# directories with .h files
		DIRECTORIES := $(shell find $(SRC_DIR) -type d)
		OBJ_FILES := $(SRC_FILES:%=$(OBJ_DIR)/%.o)
    endif
    ifeq ($(UNAME_S),Darwin)
        # OSX
		BUILD_PLATFORM := MacOS
		EXTENSION := .dylib
		COMPILER_FLAGS := -std=c23 -Wall -Werror -Wvla -Wgnu-folding-constant -Wno-missing-braces -fdeclspec -fPIC -ObjC
		INCLUDE_FLAGS := -IEngine/src
		LINKER_FLAGS := -shared -dynamiclib -install_name @rpath/libAmethyst.dylib -lvulkan -lobjc -framework AppKit -framework QuartzCore
		# .c and .m files
		SRC_FILES := $(shell find $(SRC_DIR) -type f \( -name "*.c" -o -name "*.m" \))
		# directories with .h files
		DIRECTORIES := $(shell find $(SRC_DIR) -type d)
		OBJ_FILES := $(SRC_FILES:%=$(OBJ_DIR)/%.o)
    endif
    UNAME_P := $(shell uname -p)
    ifeq ($(UNAME_P),x86_64)
        # AMD64
    endif
    ifneq ($(filter %86,$(UNAME_P)),)
        # IA32
    endif	
    ifneq ($(filter arm%,$(UNAME_P)),)
        # ARM
    endif
endif

# Defaults to debug unless release is specified.
ifeq ($(TARGET),Release)
# release
else
# debug
DEFINES += -D_DEBUG
COMPILER_FLAGS += -g -MD
LINKER_FLAGS += -g
endif

All: scaffold compile link

.PHONY: scaffold
scaffold: # create build directory
ifeq ($(BUILD_PLATFORM),Windows)
	-@setlocal enableextensions enabledelayedexpansion && mkdir $(addprefix $(OBJ_DIR), $(DIRECTORIES)) 2>NUL || cd .
	-@setlocal enableextensions enabledelayedexpansion && mkdir $(BUILD_DIR) 2>NUL || cd .
else
	@mkdir -p $(BUILD_DIR)
	@mkdir -p $(addprefix $(OBJ_DIR)/,$(DIRECTORIES))
endif

.PHONY: genversion
genversion: scaffold
ifeq ($(DO_VERSION),Yes)
ifeq ($(BUILD_PLATFORM),Windows)
	@"$(DIR)\$(BUILD_DIR)\VersionGen.exe" $(VER_MAJOR) $(VER_MINOR) $(VER_PATCH) "$(DIR)\$(SRC_DIR)\src\Version.h" "$(DIR)\$(OBJ_DIR)\Build.State"
else
	@./$(BUILD_DIR)/VersionGen $(VER_MAJOR) $(VER_MINOR) $(VER_PATCH) $(SRC_DIR)/src/Version.h $(OBJ_DIR)/Build.State
endif
endif

.PHONY: link
link: genversion $(OBJ_FILES) # link
	@echo Linking "$(ASSEMBLY)"...
ifeq ($(BUILD_PLATFORM),Windows)
	@clang $(OBJ_FILES) -o $(BUILD_DIR)\$(ASSEMBLY)$(EXTENSION) $(LINKER_FLAGS)
else
	@clang $(OBJ_FILES) -o $(BUILD_DIR)/lib$(ASSEMBLY)$(EXTENSION) $(LINKER_FLAGS)
endif

.PHONY: compile
compile:
	@echo --- Performing "$(ASSEMBLY)" $(TARGET) build ---

.PHONY: clean
Clean: # clean build directory
	@echo --- Cleaning "$(ASSEMBLY)" ---
ifeq ($(BUILD_PLATFORM),Windows)
	@if exist $(BUILD_DIR)\$(ASSEMBLY)$(EXTENSION) del $(BUILD_DIR)\$(ASSEMBLY)$(EXTENSION)
# Windows builds include a lot of files... get them all.
	@if exist $(BUILD_DIR)\$(ASSEMBLY).* del $(BUILD_DIR)\$(ASSEMBLY).*
	@if exist $(OBJ_DIR)\$(SRC_DIR) rmdir /s /q $(OBJ_DIR)\$(SRC_DIR)
else
	@rm -rf $(BUILD_DIR)/lib$(ASSEMBLY)$(EXTENSION)
	@rm -rf $(OBJ_DIR)/$(SRC_DIR)
endif

# compile .c to .o object for Windows, linux and mac
$(OBJ_DIR)/%.c.o: %.c 
	@echo   $<...
	@clang $< $(COMPILER_FLAGS) -c -o $@ $(DEFINES) $(INCLUDE_FLAGS)

# compile .m to .o object only for MacOS
ifeq ($(BUILD_PLATFORM),MacOS)
$(OBJ_DIR)/%.m.o: %.m
	@echo   $<...
	@clang $< $(COMPILER_FLAGS) -c -o $@ $(DEFINES) $(INCLUDE_FLAGS)
endif

-include $(OBJ_FILES:.o=.d)