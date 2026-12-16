// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * Writing a file that holds one JSON object so that a power cut leaves a whole file, and reading it back with a
 * fallback to the copy the last write replaced. On 2026-12-15 the power went out while the packaged game was saving,
 * and three save files kept their size but held only zero bytes (`docs/DECISIONS.md`, 2026-12-16).
 *
 * THE WRITE, on Windows (`Write`):
 *   1. if the file holds a JSON object, its bytes are copied to `<name>_Previous.<ext>`, written and flushed;
 *      otherwise `_Previous` is left as it is, so a file that went bad never replaces the last good copy;
 *   2. the new bytes are written to `<name>_Writing.<ext>` and flushed;
 *   3. `MoveFileExW` renames `_Writing` over the file, with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`.
 * Any step that fails fails the write and leaves the file as it was.
 *
 * WHAT IS NOT PROVEN. No Microsoft page read for this (ReplaceFileW, MoveFileExW, FlushFileBuffers and "Alternatives
 * to using Transactional NTFS", 2026-12-16) calls a rename atomic. That the file is never missing rests on an
 * inference: NTFS records a same-volume rename that replaces a file as one journaled change. Nothing here can test
 * that without cutting the power. `FlushFileBuffers` promises the data reaches the device; it says nothing about the
 * drive's own cache. `docs/DECISIONS.md`, 2026-12-16, has the reasoning, and why `ReplaceFileW` was not used.
 *
 * EVERY OTHER PLATFORM writes in place, as `FFileHelper::SaveArrayToFile` does, because none is built and the
 * guarantees above are Windows'.
 */
struct CATACLYSM_API FCataclysmDurableFile
{
	/** What the copy the last write replaced has after the file's own name, before its extension. */
	static const TCHAR* PreviousSuffix;

	/** What the new bytes are written under, after the file's own name, before its extension, until the rename. */
	static const TCHAR* WritingSuffix;

	/** `<dir>/<name>_Previous.<ext>` for `<dir>/<name>.<ext>`. */
	static FString PreviousPathOf(const FString& Path);

	/** `<dir>/<name>_Writing.<ext>` for `<dir>/<name>.<ext>`. */
	static FString WritingPathOf(const FString& Path);

	/** Whether these bytes, read as text the way the save readers read them, parse as a JSON object. */
	static bool IsAJsonObject(const TArray<uint8>& Bytes);

	/** The same, for text already read. */
	static bool IsAJsonObject(const FString& Text);

	/**
	 * THE ONE RULE FOR WHEN A READ USES THE PREVIOUS COPY, shared by the save slots and the loot filter file.
	 *
	 * - The file is there and holds a JSON object: no, it is read.
	 * - The file is there and does not (empty, zero-filled, cut off, not JSON): yes.
	 * - The file is missing: only when a `_Writing` copy is beside it. Only a write that was cut off leaves one,
	 *   so a file that was deleted is never brought back by its previous copy.
	 */
	static bool ReadsThePrevious(bool bFileExists, bool bFileIsAJsonObject, bool bWritingExists);

	/**
	 * Write `Bytes` to `Path` as described above. Synchronous; call it off the game thread when it can wait.
	 *
	 * @return whether the bytes are in `Path`; when false, `OutError` says which step failed and `Path` is unchanged.
	 */
	static bool Write(const FString& Path, const TArray<uint8>& Bytes, FString& OutError);

	/**
	 * Read the text of `Path`, or of its previous copy when `ReadsThePrevious` says so.
	 *
	 * @param OutPathRead  the file the text came from; empty when nothing was read.
	 * @return whether text holding a JSON object was read.
	 */
	static bool ReadText(const FString& Path, FString& OutText, FString& OutPathRead);
};
