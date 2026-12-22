// Copyright Stephen Dubois. All Rights Reserved.

#include "CataclysmEditor.h"
#include "Audio/CataclysmSoundCues.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#include "UObject/ICookInfo.h"

/**
 * PUTS EVERY FILE OF THE SOUND TABLE IN THE PACKAGE. The game loads its sounds by a path written as text, which the
 * cooker does not follow. The table's files are named one at a time and not by their folders in `DefaultGame.ini`,
 * because a hero's sound folder holds hundreds of files the game never plays. `tools/package_game.py` checks, before a
 * package is made, that this is here and that each file is on the disk.
 */
class FCataclysmEditorModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		Handle = UE::Cook::FDelegates::ModifyCook.AddStatic(&FCataclysmEditorModule::AddTheSounds);
	}

	virtual void ShutdownModule() override
	{
		UE::Cook::FDelegates::ModifyCook.Remove(Handle);
	}

private:
	static void AddTheSounds(UE::Cook::ICookInfo&, TArray<UE::Cook::FPackageCookRule>& Rules)
	{
		const TArray<FString> Packages = FCataclysmSoundCues::AllPackagePaths();
		int32 Added = 0;
		for (const FString& Package : Packages)
		{
			if (FPackageName::DoesPackageExist(Package))
			{
				UE::Cook::FPackageCookRule& Rule = Rules.AddDefaulted_GetRef();
				Rule.PackageName = FName(*Package);
				Rule.InstigatorName = FName(TEXT("CataclysmSounds"));
				Rule.CookRule = UE::Cook::EPackageCookRule::AddToCook;
				++Added;
			}
		}
		UE_LOG(LogTemp, Display, TEXT("SOUNDS: %d of the table's %d files are added to the cook."), Added, Packages.Num());
	}

	FDelegateHandle Handle;
};

IMPLEMENT_MODULE(FCataclysmEditorModule, CataclysmEditor);
