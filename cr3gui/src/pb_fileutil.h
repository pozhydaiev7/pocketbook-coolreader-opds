/*
 * Small helpers for files, shared by the parts of the program that write or name them. No header
 * of the firmware or of the engine: the PC checks build this file alone.
 */
#ifndef PB_FILEUTIL_H_INCLUDED
#define PB_FILEUTIL_H_INCLUDED

#include <stdio.h>
#include <string>

/// Ends the writing of a file made under a temporary name: closes it and gives it its own name.
/// written: every write before went well. toDisk: the contents reach the disk before the name does
/// (fsync): on the FAT of the reader a file renamed without it may be empty after the power is lost.
/// False when anything failed: the temporary file is removed, the file of that name stays as it was.
bool pbCommitFile(FILE * f, bool written, const std::string & temp, const std::string & path, bool toDisk);

/// The first max bytes of a UTF-8 text at most, no character cut in two.
std::string pbUtf8Head(const std::string & text, size_t max);

/// A name of a file that stays in its folder: no folders, no characters the FAT32 of the reader
/// refuses, not hidden, not empty, 200 bytes at most with its extension kept.
std::string pbSafeFileName(const std::string & given);

/// Milliseconds of a clock nobody sets (the time of the reader jumps when it is taken from the
/// network): for the time between two moments only.
long long pbMonotonicMs();

#endif
