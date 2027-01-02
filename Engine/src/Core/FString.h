/**
 * @file FString.h
 * @author Blixer12
 * @brief This file contains a basic C string handling library.
 * 
 * @version 1.0
 * @date 2022-01-10
 * 
 * @copyright Amethyst is Copyright (c) Blixer12 2025-2026
 * 
 */

#pragma once

#include "Defines.h"
#include "Math/MathDef.h"


/**
 * @brief Duplicates the provided string. Note that this allocates new memory,
 * which should be freed by the caller.
 * @param String The string to be duplicated.
 * @returns A pointer to a newly-created character array (string).
 */
FAPI char* StringDuplicate(const char* String);

/**
 * @brief Frees the memory of the given string.
 * 
 * @param String The string to be freed.
 */
FAPI void StringFree(char* String);

/** 
 * @brief Gets the length of the given string.
 * @param String The string whose length to obtain.
 * @returns The length of the string.
 */
FAPI UInt64 StringLength(const char* String);

/**
 * @brief Gets the length of a string in UTF-8 (potentially multibyte) characters.
 * 
 * @param String The string to examine.
 * @return The UTF-8 length of the string.
 */
FAPI UInt32 StringUTF8Length(const char* String);

/**
 * @brief Obtains bytes needed from the byte array to form a UTF-8 codepoint,
 * also providing how many bytes the current character is.
 * 
 * @param Bytes The byte array to choose from.
 * @param Offset The offset in bytes to start from.
 * @param OutCodepoint A pointer to hold the UTF-8 codepoint.
 * @param OutAdvance A pointer to hold the advance, or how many bytes the codepoint takes.
 * @return True on success; otherwise false for invalid/unsupported UTF-8.
 */
FAPI Bool8 BytesToCodepoint(const char* Bytes, UInt32 Offset, Int32* OutCodepoint, UInt8* OutAdvance);

/** 
 * @brief Case-sensitive string comparison. 
 * @param String0 The first string to be compared.
 * @param String1 The second string to be compared.
 * @returns True if the same, otherwise false.
 */
FAPI Bool8 StringsEqual(const char* String0, const char* String1);

/** 
 * @brief Case-insensitive string comparison. 
 * @param String0 The first string to be compared.
 * @param String1 The second string to be compared.
 * @returns True if the same, otherwise false.
 */
FAPI Bool8 StringsEqualI(const char* String0, const char* String1);

/**
 * @brief Case-sensitive string comparison for a number of characters.
 *
 * @param String0 The first string to be compared.
 * @param String1 The second string to be compared.
 * @param Length The maximum number of characters to be compared.
 * @return True if the same, otherwise false.
 */
FAPI Bool8 StringsNequal(const char* String0, const char* String1, UInt64 Length);

/**
 * @brief Case-insensitive string comparison for a number of characters.
 *
 * @param String0 The first string to be compared.
 * @param String1 The second string to be compared.
 * @param Length The maximum number of characters to be compared.
 * @return True if the same, otherwise false.
 */
FAPI Bool8 StringsNequalI(const char* String0, const char* String1, UInt64 Length);

/** 
 * @brief Performs string formatting to dest given format string and parameters.
 * @param Dest The destination for the formatted string.
 * @param Format The format string to use for the operation
 * @param ... The format arguments.
 * @returns The length of the newly-formatted string.
 */
FAPI Int32 StringFormat(char* Dest, const char* Format, ...);

/**
 * @brief Performs variadic string formatting to dest given format string and va_list.
 * @param Dest The destination for the formatted string.
 * @param Format The string to be formatted.
 * @param VaListp The variadic argument list.
 * @returns The size of the data written.
 */
FAPI Int32 StringFormatV(char* Dest, const char* Format, void* VaListp);

/**
 * @brief Empties provided string
 *
 * @param String the String to be emptied
 * @return A pointer to String
 */
FAPI char* StringEmpty(char* String);

/**
 * @brief Copies the string in source to dest. Does not perform any allocations.
 * @param Dest The destination string.
 * @param Source The source string.
 * @returns A pointer to the destination string.
 */
FAPI char* StringCopy(char* Dest, const char* Source);

/**
 * @brief Copies the string in source to dest up to the given length. Does not perform any allocations.
 * @param Dest The destination string.
 * @param Source The source string.
 * @param Length The maximum length to be copied.
 * @returns A pointer to the destination string.
 */
FAPI char* StringNcopy(char* Dest, const char* Source, Int64 Length);

/**
 * @brief Performs an in-place trim of the provided string.
 * This removes all whitespace from both ends of the string.
 * 
 * Done by placing zeroes in the string at relevant points.
 * @param String The string to be trimmed.
 * @returns A pointer to the trimmed string.
 */
FAPI char* StringTrim(char* String);

/**
 * @brief Gets a substring of the source string between start and length or to the end of the string.
 * If length is negative or 0, goes to the end of the string.
 * 
 * Done by placing zeroes in the string at relevant points.
 * @param Dest The string that gets outputted.
 * @param Source The string that gets cut
 * @param Start the placve to start copying
 * @param Length the amount that is to be copied
 */
FAPI void StringMid(char* Dest, const char* Source, Int32 Start, Int32 Length);

/**
 * @brief Returns the Index of the first ouccuranc of C in String, otherwise -1
 *
 * @param String the string to be scanned
 * @param C The character to search for
 * @return The index of the first occurance of C, otherwise -1 if not dount
 */
FAPI Int32 StringIndexOf(const char* String, char C);

/**
 * @brief Attempts to parse a vector from the provided string
 *
 * @param String the string to parse from, should be space-delimited (i.e. "1.0, 2.0, 3.0, 4.0")
 * @param Vector A pointer to the vector to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToVec4(const char* String, Vec4* Vector);

/**
 * @brief Attempts to parse a vector from the provided string
 *
 * @param String the string to parse from, should be space-delimited (i.e. "1.0, 2.0, 3.0")
 * @param Vector A pointer to the vector to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToVec3(const char* String, Vec3* Vector);

/**
 * @brief Attempts to parse a vector from the provided string
 *
 * @param String the string to parse from, should be space-delimited (i.e. "1.0, 2.0")
 * @param Vector A pointer to the vector to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToVec2(const char* String, Vec2* Vector);

/**
 * @brief Attempts to parse a Float32 from the provided string
 *
 * @param String the string to parse from
 * @param Float A pointer to the Float to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToFloat32(const char* String, Float32* Float);

/**
 * @brief Attempts to parse a Float64 from the provided string
 *
 * @param String the string to parse from
 * @param Float A pointer to the Float to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToFloat64(const char* String, Float64* Float);

/**
 * @brief Attempts to parse a 8-bit Integer from the provided string
 *
 * @param String the string to parse from
 * @param Integer A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToInt8(const char* String, Int8* Integer);

/**
 * @brief Attempts to parse a 16-bit Integer from the provided string
 *
 * @param String the string to parse from
 * @param Integer A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToInt16(const char* String, Int16* Integer);

/**
 * @brief Attempts to parse a 32-bit Integer from the provided string
 *
 * @param String the string to parse from
 * @param Integer A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToInt32(const char* String, Int32* Integer);

/**
 * @brief Attempts to parse a 64-bit Integer from the provided string
 *
 * @param String the string to parse from
 * @param Integer A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToInt64(const char* String, Int64* Integer);

/**
 * @brief Attempts to parse a 8-bit Unsigned Integer from the provided string
 *
 * @param String the string to parse from
 * @param UnsignedInteger A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToUInt8(const char* String, UInt8* UnsignedInteger);

/**
 * @brief Attempts to parse a 16-bit Unsigned Integer from the provided string
 *
 * @param String the string to parse from
 * @param UnsignedInteger A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToUInt16(const char* String, UInt16* UnsignedInteger);

/**
 * @brief Attempts to parse a 32-bit Unsigned Integer from the provided string
 *
 * @param String the string to parse from
 * @param UnsignedInteger A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToUInt32(const char* String, UInt32* UnsignedInteger);

/**
 * @brief Attempts to parse a 64-bit Unsigned Integer from the provided string
 *
 * @param String the string to parse from
 * @param UnsignedInteger A pointer to the Integer to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToUInt64(const char* String, UInt64* UnsignedInteger);

/**
 * @brief Attempts to parse a vector from the provided string
 *
 * @param String the string to parse from. "True" or "1" are true; anything false
 * @param Boolean A pointer to the Boolean to write to
 * @return True if parsed successfully; otherwise false
 */
FAPI Bool8 StringToBool(const char* String, Bool8* Boolean);

/**
 * @brief Splits the given string by the delimiter provided and stores in the
 * provided vector. Optionally trims each entry. NOTE: A string allocation
 * occurs for each entry, and must be freed by the caller.
 *
 * @param String The string to be split.
 * @param Delimiter The character to split by.
 * @param StringVector A pointer to a vector of char arrays to hold the entries. NOTE: must be a Vector.
 * @param TrimEntries Trims each entry if true.
 * @param IncludeEmpty Indicates if empty entries should be included.
 * @return The number of entries yielded by the split operation.
 */
FAPI UInt32 StringSplit(const char* String, char Delimiter, char*** StringVector, Bool8 TrimEntries, Bool8 IncludeEmpty);

/**
 * @brief Cleans up string allocations in vector, but does not
 * free the vector itself.
 *
 * @param StringVector The vector to be cleaned up.
 */
FAPI void StringCleanupSplitArray(char** StringVector);

/**
 * Appends Append to Source and returns a new string.
 * @param Dest The destination string.
 * @param Source The string to be appended to.
 * @param String The string to append to Source.
 * @returns A new string containing the concatenation of the two strings.
 */
FAPI void StringAppendString(char* Dest, const char* Source, const char* String);

/**
 * @brief Appends the supplied integer to Source and outputs to Dest.
 * 
 * @param Dest The destination for the string.
 * @param Source The string to be appended to.
 * @param Integer The integer to be appended.
 */
FAPI void StringAppendInt(char* Dest, const char* Source, Int64 Integer);

/**
 * @brief Appends the supplied float to Source and outputs to Dest.
 * 
 * @param Dest The destination for the string.
 * @param Source The string to be appended to.
 * @param Float The float to be appended.
 */
FAPI void StringAppendFloat(char* Dest, const char* Source, Float32 Float);

/**
 * @brief Appends the supplied boolean (as either "true" or "false") to Source and outputs to Dest.
 * 
 * @param Dest The destination for the string.
 * @param Source The string to be appended to.
 * @param Boolean The boolean to be appended.
 */
FAPI void StringAppendBool(char* Dest, const char* Source, Bool8 Boolean);

/**
 * @brief Appends the supplied character to Source and outputs to Dest.
 * 
 * @param Dest The destination for the string.
 * @param Source The string to be appended to.
 * @param Charachter The character to be appended.
 */
FAPI void StringAppendChar(char* Dest, const char* Source, char Charachter);

/**
 * @brief Extracts the directory from a full file path.
 * 
 * @param Dest The destination for the path.
 * @param Path The full path to extract from.
 */
FAPI void StringDirectoryFromPath(char* Dest, const char* Path);

/**
 * @brief Extracts the filename (including file extension) from a full file path.
 * 
 * @param Dest The destination for the filename.
 * @param Path The full path to extract from.
 */
FAPI void StringFilenameFromPath(char* Dest, const char* Path);

/**
 * @brief Extracts the filename (excluding file extension) from a full file path.
 * 
 * @param Dest The destination for the filename.
 * @param Path The full path to extract from.
 */
FAPI void StringFilenameNoExtensionFromPath(char* Dest, const char* Path);

// ----------------------
// FString implementation
// ----------------------

/**
 * @brief A FString is a managed string for higher-level logic to use. It is
 * safer and, in some cases quicker than a typical CString because it maintains
 * length/allocation information and doesn't have to use strlen on most of its
 * internal operations. (derived from kstring)
 */
typedef struct FString {
    /** @brief The current length of the string in bytes. */
    UInt32 Length;
    /** @brief The amount of currently allocated memory. Always accounts for a null terminator. */
    UInt32 Allocated;
    /** @brief The raw string data. */
    char* Data;
} FString;

FAPI void FStringCreate(FString* OutString);
FAPI void FStringFromCString(const char* Source, FString* OutString);
FAPI void FStringDestroy(FString* String);

FAPI UInt32 FStringLength(const FString* String);
FAPI UInt32 FStringUTF8Length(const FString* String);

FAPI void FStringAppendString(FString* String, const char* Source);
FAPI void FStringAppendFString(FString* String, const FString* Source);