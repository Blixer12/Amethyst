#include "FString.h"
#include "Core/Memory.h"
#include "Core/Logger.h"
#include "Containers/Vector.h"

#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>

#ifndef _MSC_VER
#include <strings.h>
#endif

UInt64 StringLength(const char* String)
{
    return strlen(String);
}

UInt32 StringUTF8Length(const char* String) {
    UInt32 Length = 0;
    for (UInt32 i = 0; i < __UINT32_MAX__; ++i, ++Length) {
        Int32 Codepoint = (Int32)String[i];
        if (Codepoint == 0) {
            break;
        }
        if (Codepoint >= 0 && Codepoint < 127) {
            // Normal ascii character, don't increment again.
            // i += 0; // Basically doing this.
        } else if ((Codepoint & 0xE0) == 0xC0) {
            // Double-byte character, increment once more.
            i += 1;
        } else if ((Codepoint & 0xF0) == 0xE0) {
            // Triple-byte character, increment twice more.
            i += 2;
        } else if ((Codepoint & 0xF8) == 0xF0) {
            // 4-byte character, increment thrice more.
            i += 3;
        } else {
            // NOTE: Not supporting 5 and 6-byte characters; return as invalid UTF-8.
            FLERROR("FString StringUTF8Length() - Not supporting 5 and 6-byte characters; Invalid UTF-8.");
            return 0;
        }
    }

    return Length;
}

Bool8 BytesToCodepoint(const char* Bytes, UInt32 Offset, Int32* OutCodepoint, UInt8* OutAdvance) {
    Int32 Codepoint = (Int32)Bytes[Offset];
    if (Codepoint >= 0 && Codepoint < 0x7F) {
        // Normal single-byte ascii character.
        *OutAdvance = 1;
        *OutCodepoint = Codepoint;
        return true;
    } else if ((Codepoint & 0xE0) == 0xC0) {
        // Double-byte character
        Codepoint = ((Bytes[Offset + 0] & 0b00011111) << 6) +
                    (Bytes[Offset + 1] & 0b00111111);
        *OutAdvance = 2;
        *OutCodepoint = Codepoint;
        return true;
    } else if ((Codepoint & 0xF0) == 0xE0) {
        // Triple-byte character
        Codepoint = ((Bytes[Offset + 0] & 0b00001111) << 12) +
                    ((Bytes[Offset + 1] & 0b00111111) << 6) +
                    (Bytes[Offset + 2] & 0b00111111);
        *OutAdvance = 3;
        *OutCodepoint = Codepoint;
        return true;
    } else if ((Codepoint & 0xF8) == 0xF0) {
        // 4-byte character
        Codepoint = ((Bytes[Offset + 0] & 0b00000111) << 18) +
                    ((Bytes[Offset + 1] & 0b00111111) << 12) +
                    ((Bytes[Offset + 2] & 0b00111111) << 6) +
                    (Bytes[Offset + 3] & 0b00111111);
        *OutAdvance = 4;
        *OutCodepoint = Codepoint;
        return true;
    } else {
        // NOTE: Not supporting 5 and 6-byte characters; return as invalid UTF-8.
        *OutAdvance = 0;
        *OutCodepoint = 0;
        FLERROR("FString BytesToCodepoint() - Not supporting 5 and 6-byte characters; Invalid UTF-8.");
        return false;
    }
}

char* StringDuplicate(const char* String)
{
    UInt64 Length = StringLength(String);
    char* Copy = FMAllocate(Length + 1, MEMORY_TAG_STRING);
    FMCopyMemory(Copy, String, Length);
    Copy[Length] = 0;
    return Copy;
}

void StringFree(char* String) {
    if (String) {
        UInt64 Size = 0;
        UInt16 Alignment = 0;
        if (FMGetMemorySizeAlignment(String, &Size, &Alignment)) {
            FMFreeAligned(String, Size, Alignment, MEMORY_TAG_STRING);
        } else {
            // TODO: report failure?
        }
    } else {
        // TODO: report null ptr?
    }
}

Bool8 StringsEqual(const char* String0, const char* String1)
{
    if (!String0 || !String1) {
        return (Bool8)(String0 == String1);
    }
    return (Bool8)(strcmp(String0, String1) == 0);
}

Bool8 StringsEqualI(const char* String0, const char* String1)
{
    #if defined(__GNUC__)
        return strcasecmp(String0, String1) == 0;
    #elif (defined _MSC_VER)
        return _strcmpi(String0, String1) == 0;
    #endif
}

Bool8 StringsNequal(const char* String0, const char* String1, UInt64 Length) {
    return strncmp(String0, String1, Length) == 0;
}

Bool8 StringsNequalI(const char* String0, const char* String1, UInt64 Length) {
#if defined(__GNUC__)
    return strncasecmp(String0, String1, Length) == 0;
#elif (defined _MSC_VER)
    return _strnicmp(String0, String1, Length) == 0;
#endif
}

Int32 StringFormat(char* Dest, const char* Format, ...) {
    if (Dest) {
        __builtin_va_list ArgPtr;
        va_start(ArgPtr, Format);
        Int32 Written = StringFormatV(Dest, Format, ArgPtr);
        va_end(ArgPtr);
        return Written;
    }
    return -1;
}

Int32 StringFormatV(char* Dest, const char* Format, void* VaListp) {
    if (Dest) {
        // Big, but can fit on the stack.
        char Buffer[32768];
        Int32 Written = vsnprintf(Buffer, 32768, Format, VaListp);
        Buffer[Written] = 0;
        FMCopyMemory(Dest, Buffer, Written + 1);

        return Written;
    }
    return -1;
}

char* StringEmpty(char* String)
{
    if (String)
    {
        String[0] = '\0';
    }

    return String;
}

char* StringCopy(char* Dest, const char* Source)
{
    return strcpy(Dest, Source);
}

char* StringNcopy(char* Dest, const char* Source, Int64 Length)
{
    return strncpy(Dest, Source, Length);
}

char* StringTrim(char* String)
{
    while (isspace((unsigned char)*String))
    {
        String++;
    }
        if (*String)
        {
            char* P = String;
            while (*P)
            {
                P++;
            }
            while(isspace((unsigned char)*(--P)))
        
            ;

        P[1] = '\0';
    }

    return String;
}

void StringMid(char* Dest, const char* Source, Int32 Start, Int32 Length)
{
    if (Length == 0)
    {
        return;
    }
    UInt64 SourceLength = StringLength(Source);
    if ((UInt64)Start >= SourceLength)
    {
        Dest[0] = 0;
        return;
    }
    if (Length > 0)
    {
        for (UInt64 i = Start, j = 0; j < (UInt64)Length && Source[i]; i++, j++)
        {
            Dest[j] = Source[i];
        }
        Dest[Start + Length] = 0;
    } else {
        UInt64 j = 0;
        for (UInt64 i = Start; Source[i]; i++, j++)
        {
            Dest[j] = Source[i];
        }
        Dest[Start + j] = 0;
    }
}

Int32 StringIndexOf(const char* String, char C)
{
    if (!String)
    {
        return -1;
    }
    UInt32 Length = StringLength(String);
    if (Length > 0)
    {
        for (UInt32 i = 0; i < Length; i++)
        {
            if (String[i] == C)
            {
                return i;
            }
        }
    }

    return -1;
}

Bool8 StringToVec4(const char* String, Vec4* Vector)
{
    if (!String)
    {
        return false;
    }

    FMZeroMemory(Vector, sizeof(Vec4));
    Int32 Result = sscanf(String, "%f %f %f %f", &Vector->x, &Vector->y, &Vector->z, &Vector->w);
    return Result != -1;
}

Bool8 StringToVec3(const char* String, Vec3* Vector)
{
    if (!String)
    {
        return false;
    }

    FMZeroMemory(Vector, sizeof(Vec3));
    Int32 Result = sscanf(String, "%f %f %f", &Vector->x, &Vector->y, &Vector->z);
    return Result != -1;
}

Bool8 StringToVec2(const char* String, Vec2* Vector)
{
    if (!String)
    {
        return false;
    }

    FMZeroMemory(Vector, sizeof(Vec2));
    Int32 Result = sscanf(String, "%f %f", &Vector->x, &Vector->y);
    return Result != -1;
}

Bool8 StringToFloat32(const char* String, Float32* Float)
{
    if (!String)
    {
        return false;
    }

    *Float = 0;
    Int32 Result = sscanf(String, "%f", Float);
    return Result != -1;
}

Bool8 StringToFloat64(const char* String, Float64* Float)
{
    if (!String)
    {
        return false;
    }

    *Float = 0;
    Int32 Result = sscanf(String, "%lf", Float);
    return Result != -1;
}

Bool8 StringToInt8(const char* String, Int8* Integer)
{
    if (!String)
    {
        return false;
    }

    *Integer = 0;
    Int32 Result = sscanf(String, "%hhi", Integer);
    return Result != -1;
}

Bool8 StringToInt16(const char* String, Int16* Integer)
{
    if (!String)
    {
        return false;
    }

    *Integer = 0;
    Int32 Result = sscanf(String, "%hi", Integer);
    return Result != -1;
}

Bool8 StringToInt32(const char* String, Int32* Integer)
{
    if (!String)
    {
        return false;
    }

    *Integer = 0;
    Int32 Result = sscanf(String, "%i", Integer);
    return Result != -1;
}

Bool8 StringToInt64(const char* String, Int64* Integer)
{
    if (!String)
    {
        return false;
    }

    *Integer = 0;
    Int32 Result = sscanf(String, "%lli", Integer);
    return Result != -1;
}

Bool8 StringToUInt8(const char* String, UInt8* UnsignedInteger)
{
    if (!String)
    {
        return false;
    }

    *UnsignedInteger = 0;
    Int32 Result = sscanf(String, "%hhu", UnsignedInteger);
    return Result != -1;
}

Bool8 StringToUInt16(const char* String, UInt16* UnsignedInteger)
{
    if (!String)
    {
        return false;
    }

    *UnsignedInteger = 0;
    Int32 Result = sscanf(String, "%hu", UnsignedInteger);
    return Result != -1;
}

Bool8 StringToUInt32(const char* String, UInt32* UnsignedInteger)
{
    if (!String)
    {
        return false;
    }

    *UnsignedInteger = 0;
    Int32 Result = sscanf(String, "%u", UnsignedInteger);
    return Result != -1;
}

Bool8 StringToUInt64(const char* String, UInt64* UnsignedInteger)
{
    if (!String)
    {
        return false;
    }

    *UnsignedInteger = 0;
    Int32 Result = sscanf(String, "%llu", UnsignedInteger);
    return Result != -1;
}

Bool8 StringToBool(const char* String, Bool8* Boolean)
{
    if (!String)
    {
        return false;
    }

    *Boolean = StringsEqual(String, "1") || StringsEqualI(String, "true");
    return *Boolean;
}

UInt32 StringSplit(const char* String, char Delimiter, char*** StringVector, Bool8 TrimEntries, Bool8 IncludeEmpty) {
    if (!String || !StringVector) {
        return 0;
    }

    char* Result = 0;
    UInt32 TrimmedLength = 0;
    UInt32 EntryCount = 0;
    UInt32 Length = StringLength(String);
    char Buffer[16384] = {0};  // If a single entry goes beyond this, well... just don't do that.
    UInt32 CurrentLength = 0;
    // Iterate each character until a delimiter is reached.
    for (UInt32 i = 0; i < Length; ++i) {
        char C = String[i];

        // Found delimiter, finalize string.
        if (C == Delimiter) {
            Buffer[CurrentLength] = 0;
            Result = Buffer;
            TrimmedLength = CurrentLength;
            // Trim if applicable
            if (TrimEntries && CurrentLength > 0) {
                Result = StringTrim(Result);
                TrimmedLength = StringLength(Result);
            }
            // Add new entry
            if (TrimmedLength > 0 || IncludeEmpty) {
                char* Entry = FMAllocate(sizeof(char) * (TrimmedLength + 1), MEMORY_TAG_STRING);
                if (TrimmedLength == 0) {
                    Entry[0] = 0;
                } else {
                    StringNcopy(Entry, Result, TrimmedLength);
                    Entry[TrimmedLength] = 0;
                }
                char** Array = *StringVector;
                VectorAppend(Array, Entry);
                *StringVector = Array;
                EntryCount++;
            }

            // Clear the buffer.
            FMZeroMemory(Buffer, sizeof(char) * 16384);
            CurrentLength = 0;
            continue;
        }

        Buffer[CurrentLength] = C;
        CurrentLength++;

    }

    // At the end of the string. If any chars are queued up, read them.
    Result = Buffer;
    TrimmedLength = CurrentLength;
    // Trim if applicable
    if (TrimEntries && CurrentLength > 0) {
        Result = StringTrim(Result);
        TrimmedLength = StringLength(Result);
    }
    // Add new entry
    if (TrimmedLength > 0 || IncludeEmpty) {
        char* Entry = FMAllocate(sizeof(char) * (TrimmedLength + 1), MEMORY_TAG_STRING);
        if (TrimmedLength == 0) {
            Entry[0] = 0;
        } else {
            StringNcopy(Entry, Result, TrimmedLength);
            Entry[TrimmedLength] = 0;
        }
        char** Array = *StringVector;
        VectorAppend(Array, Entry);
        *StringVector = Array;
        EntryCount++;
    }

    return EntryCount;
}

void StringCleanupSplitArray(char** StringVector) {
    if (StringVector) {
        UInt32 Count = VectorSize(StringVector);
        // Free each string.
        for (UInt32 i = 0; i < Count; ++i) {
            UInt32 Length = StringLength(StringVector[i]);
            FMFree(StringVector[i], sizeof(char) * (Length + 1), MEMORY_TAG_STRING);
        }

        // Clear the vector
        VectorClear(StringVector);
    }
}

void StringAppendString(char* Dest, const char* Source, const char* String) {
    sprintf(Dest, "%s%s", Source, String);
}

void StringAppendInt(char* Dest, const char* Source, Int64 Integer) {
    sprintf(Dest, "%s%lli", Source, Integer);
}

void StringAppendFloat(char* Dest, const char* Source, Float32 Float) {
    sprintf(Dest, "%s%f", Source, Float);
}

void StringAppendBool(char* Dest, const char* Source, Bool8 Boolean) {
    sprintf(Dest, "%s%s", Source, Boolean ? "true" : "false");
}

void StringAppendChar(char* Dest, const char* Source, char Character) {
    sprintf(Dest, "%s%c", Source, Character);
}

void StringDirectoryFromPath(char* Dest, const char* Path) {
    UInt64 Length = strlen(Path);
    for (Int32 i = Length; i >= 0; --i) {
        char c = Path[i];
        if (c == '/' || c == '\\') {
            strncpy(Dest, Path, i + 1);
            return;
        }
    }
}

void StringFilenameFromPath(char* Dest, const char* Path) {
    UInt64 Length = strlen(Path);
    for (Int32 i = Length; i >= 0; --i) {
        char c = Path[i];
        if (c == '/' || c == '\\') {
            strcpy(Dest, Path + i + 1);
            return;
        }
    }
}

void StringFilenameNoExtensionFromPath(char* Dest, const char* Path) {
    UInt64 Length = strlen(Path);
    UInt64 Start = 0;
    UInt64 End = 0;
    for (Int32 i = Length; i >= 0; --i) {
        char c = Path[i];
        if (End == 0 && c == '.') {
            End = i;
        }
        if (Start == 0 && (c == '/' || c == '\\')) {
            Start = i + 1;
            break;
        }
    }

    StringMid(Dest, Path, Start, End - Start);
}

// ----------------------
// FString implementation
// ----------------------

/**
 * @brief
 *
 * @param String
 * @param Length The string length not including the null terminator.
 */
void FStringEnsureAllocated(FString* String, UInt32 Length) {
    if (String) {
        if (String->Allocated < Length + 1) {
            char* NewData = FMAllocate(sizeof(char) * Length + 1, MEMORY_TAG_STRING);
            if (String->Data) {
                // Copy over data if there is data to copy.
                if (String->Length > 0) {
                    StringNcopy(NewData, String->Data, String->Length);
                }
                // Clean up old data
                FMFree(String->Data, sizeof(char) * String->Length + 1, MEMORY_TAG_STRING);
            }

            String->Data = NewData;
            String->Length = Length;
            String->Allocated = Length + 1;
        }
    }
}

void FStringCreate(FString* OutString) {
    if (!OutString) {
        FLERROR("FStringCreate requires a valid pointer to a string.");
        return;
    }

    FMZeroMemory(OutString, sizeof(FString));

    FStringEnsureAllocated(OutString, 0);
    OutString->Data[0] = 0;  // Null terminator.
}

void FStringFromCString(const char* Source, FString* OutString){
    if (!OutString) {
        FLERROR("FStringFromCString requires a valid pointer to a string.");
        return;
    }

    UInt32 SourceLength = StringLength(Source);
    FMZeroMemory(OutString, sizeof(FString));

    FStringEnsureAllocated(OutString, SourceLength);

    StringNcopy(OutString->Data, Source, SourceLength);
    OutString->Data[SourceLength] = 0;
}

void FStringDestroy(FString* String) {
    if (String) {
        FMFree(String->Data, sizeof(char) * String->Allocated, MEMORY_TAG_STRING);
        FMZeroMemory(String, sizeof(FString));
    }
}

UInt32 FStringLength(const FString* String) {
    return String ? String->Length : 0;
}

UInt32 FStringUTF8Length(const FString* String) {
    return String ? StringUTF8Length(String->Data) : 0;
}

void FStringAppendString(FString* String, const char* Source) {
    if (String && Source) {
        UInt32 Length = StringLength(Source);
        FStringEnsureAllocated(String, String->Length + Length);
        StringNcopy(String->Data + String->Length, Source, Length);
        String->Data[String->Length + Length] = 0;
        String->Length = String->Length + Length;
    }
}

void FStringAppendFString(FString* String, const FString* Source) {
    if (String && Source) {
        FStringEnsureAllocated(String, String->Length + Source->Length);
        StringNcopy(String->Data + String->Length, Source->Data, Source->Length);
        String->Data[String->Length + Source->Length] = 0;
        String->Length = String->Length + Source->Length;
    }
}