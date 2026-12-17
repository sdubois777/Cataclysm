// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmDurableFile.h"

#include "Cataclysm.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/MinWindows.h"
#include "Windows/HideWindowsPlatformTypes.h"
#endif

const TCHAR* FCataclysmDurableFile::PreviousSuffix = TEXT("_Previous");
const TCHAR* FCataclysmDurableFile::WritingSuffix = TEXT("_Writing");

// A NAMED NAMESPACE, NOT AN ANONYMOUS ONE: a unity build joins this file to others, and their anonymous namespaces
// would share these names.
namespace CataclysmDurableFile
{
	FString WithSuffix(const FString& Path, const TCHAR* Suffix)
	{
		const FString Extension = FPaths::GetExtension(Path, /*bIncludeDot=*/true);
		return Path.LeftChop(Extension.Len()) + Suffix + Extension;
	}

	/** Asked by size, which is -1 for a file that is not there, so asking logs nothing. */
	bool ExistsOnDisk(const FString& Path)
	{
		return IFileManager::Get().FileSize(*Path) >= 0;
	}

	bool ReadTextOf(const FString& Path, FString& OutText)
	{
		return ExistsOnDisk(Path)
			&& FFileHelper::LoadFileToString(OutText, *Path, FFileHelper::EHashOptions::None, FILEREAD_Silent);
	}

#if PLATFORM_WINDOWS
	/**
	 * Write all of `Bytes` to `Path`, replacing what is there, then `FlushFileBuffers` and close it.
	 *
	 * THE FLUSH IS WHAT THIS IS FOR. Without it the bytes may still be in the system's cache when the rename that
	 * follows is recorded, and a power cut then leaves a file of the right size holding zeros, which is what
	 * 2026-12-15 left. `tools/tests/test_durable_save_write_order.py` checks the calls are here and in this order; it
	 * cannot check that the data reached the disk.
	 */
	bool WriteAndFlush(const FString& Path, const TArray<uint8>& Bytes, FString& OutError)
	{
		HANDLE File = ::CreateFileW(*Path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (File == INVALID_HANDLE_VALUE)
		{
			OutError = FString::Printf(TEXT("'%s' could not be opened to write (Windows error %u)"), *Path,
									   ::GetLastError());
			return false;
		}

		int64 Written = 0;
		bool bWrote = true;
		while (bWrote && Written < Bytes.Num())
		{
			const DWORD Chunk = static_cast<DWORD>(FMath::Min<int64>(Bytes.Num() - Written, 1 << 30));
			DWORD Done = 0;
			bWrote = ::WriteFile(File, Bytes.GetData() + Written, Chunk, &Done, nullptr) != 0 && Done == Chunk;
			Written += Done;
		}
		const bool bFlushed = bWrote && ::FlushFileBuffers(File) != 0;
		const DWORD Error = ::GetLastError(); // Before CloseHandle, which may set its own.
		const bool bClosed = ::CloseHandle(File) != 0;

		if (!bWrote || !bFlushed || !bClosed)
		{
			OutError = FString::Printf(TEXT("'%s' could not be %s (Windows error %u)"), *Path,
									   !bWrote ? TEXT("written") : !bFlushed ? TEXT("flushed to the disk")
																			 : TEXT("closed"),
									   Error);
			return false;
		}
		return true;
	}
#endif
}

FString FCataclysmDurableFile::PreviousPathOf(const FString& Path)
{
	return CataclysmDurableFile::WithSuffix(Path, PreviousSuffix);
}

FString FCataclysmDurableFile::WritingPathOf(const FString& Path)
{
	return CataclysmDurableFile::WithSuffix(Path, WritingSuffix);
}

bool FCataclysmDurableFile::IsAJsonObject(const TArray<uint8>& Bytes)
{
	if (Bytes.IsEmpty())
	{
		return false;
	}
	FString Text;
	FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
	return IsAJsonObject(Text);
}

bool FCataclysmDurableFile::IsAJsonObject(const FString& Text)
{
	TSharedPtr<FJsonObject> Parsed;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	return FJsonSerializer::Deserialize(Reader, Parsed) && Parsed.IsValid();
}

bool FCataclysmDurableFile::ReadsThePrevious(bool bFileExists, bool bFileIsAJsonObject, bool bWritingExists)
{
	return bFileExists ? !bFileIsAJsonObject : bWritingExists;
}

bool FCataclysmDurableFile::Write(const FString& Path, const TArray<uint8>& Bytes, FString& OutError)
{
	OutError.Reset();

#if PLATFORM_WINDOWS
	using namespace CataclysmDurableFile;

	// THE FOLDER FIRST, as `FFileHelper::SaveArrayToFile` makes it: a new player's first save has none.
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree=*/true);

	// 1. THE COPY THE NEW BYTES REPLACE, ONLY WHEN IT IS A JSON OBJECT. A file that went bad -- zero-filled by a power
	// cut under a build before this one, or anything else -- would otherwise overwrite the last good copy with itself
	// at the first write after it went bad. A file that cannot be read is treated the same way: the previous copy is
	// left alone and the write goes on, because the new bytes matter more than the copy.
	if (ExistsOnDisk(Path))
	{
		TArray<uint8> Old;
		if (FFileHelper::LoadFileToArray(Old, *Path, FILEREAD_Silent) && IsAJsonObject(Old)
			&& !WriteAndFlush(PreviousPathOf(Path), Old, OutError))
		{
			OutError = TEXT("the previous copy could not be kept: ") + OutError;
			return false;
		}
	}

	// 2. THE NEW BYTES, UNDER THEIR OWN NAME, flushed before anything points the file's name at them.
	const FString Writing = WritingPathOf(Path);
	if (!WriteAndFlush(Writing, Bytes, OutError))
	{
		::DeleteFileW(*Writing);
		return false;
	}

	// 3. ONE RENAME OVER THE FILE. Retried for a second: a reader holding the file open makes it fail, and the
	// engine's own move retries for the same reason.
	const double GiveUpAt = FPlatformTime::Seconds() + 1.0;
	while (!::MoveFileExW(*Writing, *Path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		if (FPlatformTime::Seconds() > GiveUpAt)
		{
			OutError = FString::Printf(TEXT("'%s' could not be renamed over '%s' (Windows error %u)"), *Writing,
									   *Path, ::GetLastError());
			::DeleteFileW(*Writing);
			return false;
		}
		FPlatformProcess::Sleep(0.01f);
	}
	return true;
#else
	if (!FFileHelper::SaveArrayToFile(Bytes, *Path))
	{
		OutError = FString::Printf(TEXT("'%s' could not be written"), *Path);
		return false;
	}
	return true;
#endif
}

bool FCataclysmDurableFile::ReadText(const FString& Path, FString& OutText, FString& OutPathRead)
{
	using namespace CataclysmDurableFile;
	OutText.Reset();
	OutPathRead.Reset();

	const bool bExists = ExistsOnDisk(Path);
	FString Text;
	const bool bIsAnObject = ReadTextOf(Path, Text) && IsAJsonObject(Text);
	if (bIsAnObject)
	{
		OutText = MoveTemp(Text);
		OutPathRead = Path;
		return true;
	}
	if (!ReadsThePrevious(bExists, bIsAnObject, ExistsOnDisk(WritingPathOf(Path))))
	{
		return false;
	}

	const FString Previous = PreviousPathOf(Path);
	FString PreviousText;
	if (!ReadTextOf(Previous, PreviousText) || !IsAJsonObject(PreviousText))
	{
		return false;
	}
	UE_LOG(LogCataclysm, Warning, TEXT("'%s' %s, so its previous copy '%s' was read instead."), *Path,
		   bExists ? TEXT("does not hold a JSON object") : TEXT("is missing beside a write that was cut off"),
		   *Previous);
	OutText = MoveTemp(PreviousText);
	OutPathRead = Previous;
	return true;
}
