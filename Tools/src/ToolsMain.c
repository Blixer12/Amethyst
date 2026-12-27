#include <Defines.h>
#include <Core/Logger.h>
#include <Core/FString.h>

#include <stdio.h>
#include <stdlib.h>

void PrintHelp();
Int32 ProcessShaders(Int32 ArgumentCount, char** ArgumentVector);
static Int32 RunInteractivePrompt();

Int32 main(Int32 ArgumentCount, char** ArgumentVector) {

    // If launched with no arguments, enter an interactive prompt so the user can type commands.
    if (ArgumentCount < 2) {
        return RunInteractivePrompt();
    }

    // The second argument tells us what mode to go into.
    if (StringsEqualI(ArgumentVector[1], "BuildShaders") || StringsEqualI(ArgumentVector[1], "Shaders")) {
        return ProcessShaders(ArgumentCount, ArgumentVector);
    } else if (StringsEqualI(ArgumentVector[1], "Help")) {
        PrintHelp();
        return 0;
    } else {
        FLERROR("Unrecognized argument '%s'.", ArgumentVector[1]);
        PrintHelp();
        return -2;
    }
}

static Int32 RunInteractivePrompt() {
    char Line[1024];
    PrintHelp();

    while (true) {
        printf("\nAmethyst> ");
        fflush(stdout);

        if (!fgets(Line, sizeof(Line), stdin)) {
            break;
        }

        // Strip trailing newline/carriage return.
        Int32 Len = StringLength(Line);
        while (Len > 0 && (Line[Len - 1] == '\n' || Line[Len - 1] == '\r')) {
            Line[--Len] = 0;
        }

        if (Len == 0) {
            continue;
        }

        if (StringsEqualI(Line, "exit") || StringsEqualI(Line, "quit")) {
            break;
        }

        if (StringsEqualI(Line, "help")) {
            PrintHelp();
            continue;
        }

        // Tokenize simple space-separated input into an ArgumentVector with a dummy program name at [0].
        char* Tokens[64];
        Int32 TokenCount = 0;
        Tokens[TokenCount++] = "Tools";

        char* Cursor = Line;
        while (*Cursor && TokenCount < 63) {
            while (*Cursor == ' ' || *Cursor == '\t') {
                *Cursor++ = 0;
            }
            if (!*Cursor) {
                break;
            }
            Tokens[TokenCount++] = Cursor;
            while (*Cursor && *Cursor != ' ' && *Cursor != '\t') {
                Cursor++;
            }
        }
        Tokens[TokenCount] = 0;

        if (StringsEqualI(Tokens[1], "BuildShaders") || StringsEqualI(Tokens[1], "Shaders")) {
            ProcessShaders(TokenCount, Tokens);
        } else {
            FLERROR("Unrecognized command '%s'. Type 'help' or 'exit'.", Tokens[1]);
        }
    }

    FLINFO("Exiting Amethyst tools.");
    return 0;
}

Int32 ProcessShaders(Int32 ArgumentCount, char** ArgumentVector) {
    if (ArgumentCount < 3) {
        FLERROR("Build shaders mode requires at least one additional argument.");
        return -3;
    }

    char* SdkPath = getenv("VULKAN_SDK");
    if (!SdkPath) {
        FLERROR("Environment variable VULKAN_SDK not found. Check your Vulkan installation.");
        return -4;
    }

    // Starting at third argument. One argument = 1 shader.
    for (UInt32 i = 2; i < (UInt32)ArgumentCount; ++i) {
        char EndPath[10];
        Int32 Length = StringLength(ArgumentVector[i]);
        StringNcopy(EndPath, ArgumentVector[i] + Length - 9, 9);

        // Parse the stage from the file name.
        char Stage[5];
        if (StringsEqualI(EndPath, "frag.glsl")) {
            StringNcopy(Stage, "frag", 4);
        } else if (StringsEqualI(EndPath, "vert.glsl")) {
            StringNcopy(Stage, "vert", 4);
        } else if (StringsEqualI(EndPath, "geom.glsl")) {
            StringNcopy(Stage, "geom", 4);
        } else if (StringsEqualI(EndPath, "comp.glsl")) {
            StringNcopy(Stage, "comp", 4);
        }
        Stage[4] = 0;

        // Output filename, just has different extension of spv.
        char OutFilename[255];
        StringNcopy(OutFilename, ArgumentVector[i], Length - 4);
        StringNcopy(OutFilename + Length - 4, "spv", 3);
        OutFilename[Length - 1] = 0;

        FLINFO("Processing %s -> %s...", ArgumentVector[i], OutFilename);

        char Command[4096];
#ifdef FPLATFORM_WINDOWS
        StringFormat(Command, "\"\"%s\\bin\\glslc.exe\" -fshader-stage=%s \"%s\" -o \"%s\"\"",
                     SdkPath, Stage, ArgumentVector[i], OutFilename);
#else
        StringFormat(Command, "\"%s/bin/glslc\" -fshader-stage=%s \"%s\" -o \"%s\"",
                     SdkPath, Stage, ArgumentVector[i], OutFilename);
#endif
        Int32 RetCode = system(Command);
        if (RetCode != 0) {
            FLERROR("Error compiling shader. See logs. Aborting process.");
            return -5;
        }
    }

    FLINFO("Successfully processed all shaders.");
    return 0;
}

void PrintHelp() {
#ifdef FPLATFORM_WINDOWS
    const char* Extension = ".exe";
#else
    const char* Extension = "";
#endif
    FLINFO(
        "Amethyst Game Engine Tools, Copyright (c) 2025 Amethyst Engine. All rights reserved.\n\
  usage:  Tools%s <mode> [arguments...]\n\
  \n\
  modes:\n\
    BuildShaders -  Builds shaders provided in arguments. For example,\n\
                    to compile Vulkan shaders to .spv from GLSL, a list of filenames\n\
                    should be provided that all end in <stage>.glsl, where <stage> is\n\
                    replaced by one of the following supported stages:\n\
                        vert, frag, geom, comp\n\
                    The compiled .spv file is output to the same path as the input file.\n\
  \n\
  interactive commands (when run with no arguments):\n\
    help         -  Prints this help message.\n\
    exit / quit  -  Exits the tool.\n",
        Extension);
}