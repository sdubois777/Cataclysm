// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisuals.h"

#include "AbilitySystem/CataclysmBurningFloor.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmGroundEffect.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectileEffect.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmShotModels.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmSwingBand.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmSeenBody.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Items/CataclysmWhipRope.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ObjectKey.h"


namespace CataclysmSkillVisualsFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;

	/** Where our effects draw what lies on the ground: this far below themselves. */
	const FName FloorParameter(TEXT("Floor"));

	/** How full what an effect shows is, for one that asks. */
	const FName StrengthParameter(TEXT("Strength"));

	/** A shot's blow grows with each glance up to this many. Carom glances three times, and a row may give it more. */
	constexpr int32 MostBouncesSeen = 4;

	/**
	 * DRAWN BEFORE EVERY WARNING ON THE FLOOR, whose markers are at 0, so an enemy's warning shows through a player's fire.
	 * Without this the two are ordered by their distance to the camera, and the fire stands nearer.
	 */
	constexpr int32 BeforeWarnings = -10;

	TAutoConsoleVariable<int32> CVarSkillEffects(
		TEXT("Cataclysm.SkillEffects"), 1,
		TEXT("1: a skill with effects of its own draws them. 0: it draws what every skill draws, to compare the two."));

	FCataclysmSkillVisuals::FScopedTestAnswer* TestAnswer = nullptr;
	bool bTestAnswerLoads = false;

	/** The effect at a path, or null when there is none or it is not here yet. */
	UNiagaraSystem* SystemAt(const TCHAR* Path)
	{
		return FCataclysmReadyAssets::Get<UNiagaraSystem>(Path);
	}

	struct FPlaying
	{
		TWeakObjectPtr<UNiagaraComponent> Effect;
		uint64 BeganInFrame = 0;
	};

	/** The effects of each path playing now, oldest first. */
	TMap<FName, TArray<FPlaying>>& Playing()
	{
		static TMap<FName, TArray<FPlaying>> Now;
		return Now;
	}

	TConstArrayView<const FCataclysmOtherLook*> Others()
	{
		if (TestAnswer && !TestAnswer->InPlaceOfTheOtherLooks.IsEmpty())
		{
			return TestAnswer->InPlaceOfTheOtherLooks;
		}
		return FCataclysmOtherLook::All();
	}

	/** The table's rows of one skill. LOOKED UP AND NOT SEARCHED FOR, because a blow on twelve enemies asks some fifty times in one frame. */
	using FRowsOfOne = TArray<const FCataclysmSkillVisual*, TInlineAllocator<16>>;
	FRowsOfOne RowsOf(FName SkillRow)
	{
		FRowsOfOne Rows;
		if (TestAnswer && !TestAnswer->InPlaceOfTheTable.IsEmpty())
		{
			for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
			{
				if (SkillRow == FName(Visual.SkillRow))
				{
					Rows.Add(&Visual);
				}
			}
			return Rows;
		}
		static const TMap<FName, TArray<const FCataclysmSkillVisual*>> All = []
		{
			TMap<FName, TArray<const FCataclysmSkillVisual*>> ByRow;
			for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
			{
				ByRow.FindOrAdd(FName(Visual.SkillRow)).Add(&Visual);
			}
			return ByRow;
		}();
		if (const TArray<const FCataclysmSkillVisual*>* Known = All.Find(SkillRow))
		{
			Rows.Append(*Known);
		}
		return Rows;
	}

	/** The skills whose files have all been found. A FILE ONCE FOUND STAYS LOADED (`FCataclysmReadyAssets`), so a yes stays one. */
	TSet<FName>& Ready()
	{
		static TSet<FName> Rows;
		return Rows;
	}

	bool HasAt(FName SkillRow, EMoment Moment)
	{
		for (const FCataclysmSkillVisual* Visual : RowsOf(SkillRow))
		{
			if (Visual->Moment == Moment)
			{
				return true;
			}
		}
		for (const FCataclysmOtherLook* Other : Others())
		{
			if (Other->Has(SkillRow, Moment))
			{
				return true;
			}
		}
		return false;
	}

	/** Calls this with each other kind of look that shows something of the skill at this moment, and notes it for a test. */
	void WithOthers(FName SkillRow, EMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place, float UserYaw,
					TFunctionRef<void(const FCataclysmOtherLook&)> Show)
	{
		for (const FCataclysmOtherLook* Other : Others())
		{
			if (!Other->Has(SkillRow, Moment))
			{
				continue;
			}
			if (TestAnswer)
			{
				FCataclysmSkillVisuals::FAsked& One = TestAnswer->Asked.AddDefaulted_GetRef();
				One.SkillRow = SkillRow;
				One.Moment = Moment;
				One.At = Place.At;
				One.Toward = Place.Toward;
				One.DrawnCm = Place.RadiusCm;
				One.DamageType = DamageType;
				One.Yaw = static_cast<float>(FCataclysmSkillVisuals::FacingFor(Place, UserYaw).Yaw);
				One.bMirrored = Place.bMirrored;
				One.bFromACopy = Place.bFromACopy;
				One.Body = Place.Body;
				One.Seconds = Place.Seconds;
				One.LaidSeconds = Place.LaidSeconds;
				One.bTearsSomethingOut = Place.bTearsSomethingOut;
				if (TestAnswer->InPlaceOfTheOtherLooks.IsEmpty())
				{
					continue;
				}
			}
			Show(*Other);
		}
	}

	/** Ends the oldest of an effect until one more may begin. False when none may: see `HowManyToEnd`. */
	bool MakeRoomFor(const FCataclysmSkillVisual& Visual, bool bFromADevice = false)
	{
		TArray<FPlaying>& Now = Playing().FindOrAdd(FName(Visual.Path));
		Now.RemoveAll([](const FPlaying& One) { return !One.Effect.IsValid() || !One.Effect->IsActive(); });
		TArray<uint64> Began;
		for (const FPlaying& One : Now)
		{
			Began.Add(One.BeganInFrame);
		}
		const int32 End = FCataclysmSkillVisuals::HowManyToEnd(
			Began, bFromADevice ? FMath::Max(Visual.MostAtOnce, CataclysmSkillVisualRows::StruckAtOnce) : Visual.MostAtOnce, GFrameCounter);
		for (int32 Index = 0; Index < End; ++Index)
		{
			Now[Index].Effect->DestroyComponent();
		}
		Now.RemoveAt(0, FMath::Max(0, End));
		return End != INDEX_NONE;
	}

	/** Whether this enemy carries one of these, or burns when none is given. */
	bool StillCarries(AActor& Enemy, TConstArrayView<FGameplayTag> KeptBy)
	{
		if (KeptBy.IsEmpty())
		{
			UCataclysmSkillEffects::FRunningAilment Burn;
			return UCataclysmSkillEffects::RunningAilmentOn(&Enemy, UCataclysmSkillEffects::BurnTag(), Burn);
		}
		return KeptBy.ContainsByPredicate([&Enemy](const FGameplayTag& One) { return UCataclysmSkillEffects::HasTag(&Enemy, One); });
	}

	/** When a look with a latest end goes, and whose skill put it on whom. */
	struct FLatestEnd
	{
		double Until = 0.0;
		TWeakObjectPtr<const AActor> User;
		TWeakObjectPtr<const AActor> Struck;
		FName SkillRow;
	};

	/** Kept beside the look, because `KeepFor` and `LengthenMarks` move its end. */
	TMap<FObjectKey, FLatestEnd>& LatestEnds()
	{
		static TMap<FObjectKey, FLatestEnd> Now;
		return Now;
	}

	/**
	 * Ends what is on an enemy once it carries none of `KeptBy` any more, or after `AtMostSeconds` when that is above nought. ASKED FIVE TIMES A
	 * SECOND, and by itself: what keeps it may end by its time, by a cleanse or by a death.
	 */
	void EndWithWhatKeepsIt(UObject& Shown, UWorld& World, const AActor& User, AActor& Struck, FName SkillRow, TConstArrayView<FGameplayTag> KeptBy,
							float AtMostSeconds, TFunction<void()> End)
	{
		const FObjectKey Its(&Shown);
		LatestEnds().Remove(Its);
		if (AtMostSeconds > 0.0f)
		{
			for (auto It = LatestEnds().CreateIterator(); It; ++It)
			{
				if (!It.Key().ResolveObjectPtr())
				{
					It.RemoveCurrent();
				}
			}
			LatestEnds().Add(Its, {World.GetTimeSeconds() + AtMostSeconds, &User, &Struck, SkillRow});
		}
		const TSharedRef<FTimerHandle> Asking = MakeShared<FTimerHandle>();
		World.GetTimerManager().SetTimer(
			*Asking,
			FTimerDelegate::CreateWeakLambda(&Shown, [&World, Asking, Its, End = MoveTemp(End), Enemy = TWeakObjectPtr<AActor>(&Struck),
													  Kept = TArray<FGameplayTag>(KeptBy)]()
			{
				const FLatestEnd* const Latest = LatestEnds().Find(Its);
				if ((Latest && World.GetTimeSeconds() >= Latest->Until) || !Enemy.IsValid() || UCataclysmSkillEffects::IsDead(Enemy.Get())
					|| !StillCarries(*Enemy, Kept))
				{
					// COPIES FIRST, AND NOTHING IT HOLDS AFTER THEM: a look may clear its own timers as it ends (`ACataclysmDeathShown::End`),
					// and clearing this one destroys this function, `End` and `Asking` with it. A packaged game overwrites what is freed and
					// stopped here (2026-12-24); the editor does not.
					const TFunction<void()> Ends = End;
					FTimerHandle Mine = *Asking;
					UWorld& Where = World;
					LatestEnds().Remove(Its);
					Ends();
					Where.GetTimerManager().ClearTimer(Mine);
				}
			}),
			0.2f, /*bLoop=*/true);
	}

	/** The other kinds of look on enemies now, so that an enemy wears one of each and not one for every blow. */
	using FWorn = TTuple<FObjectKey, FName, EMoment, const FCataclysmOtherLook*>;
	TMap<FWorn, TWeakObjectPtr<AActor>>& Worn()
	{
		static TMap<FWorn, TWeakObjectPtr<AActor>> Now;
		return Now;
	}

	/** The colours of the damage type. */
	void Colour(UNiagaraComponent& Component, FName DamageType)
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Component.SetVariableLinearColor(CataclysmEffectParameterNames::ElementColour, Primary);
			Component.SetVariableLinearColor(CataclysmEffectParameterNames::ElementColourDark, Secondary);
		}
	}

	void Note(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place, float Scale, FName DamageType,
			  float UserYaw)
	{
		if (TestAnswer)
		{
			TestAnswer->Asked.Add({FName(Visual.SkillRow), Visual.Moment, Visual.Path, Place.At, Place.Toward, Scale, Visual.Size, Scale * Visual.MadeSizeCm,
								   static_cast<float>(FCataclysmSkillVisuals::FacingFor(Place, UserYaw).Yaw),
								   DamageType, Place.bFromTheLeft ? 180.0f : 0.0f, Place.bMirrored, Place.Body, Place.Seconds, Place.Strength, Place.bFromACopy,
								   Place.LaidSeconds, Place.bTearsSomethingOut});
		}
	}

	/** Coloured before it starts, because an effect takes its colours as its first particles are made. */
	/**
	 * WHAT LIES ON THE FLOOR ROUND A BODY goes along with it and does not turn (`FCataclysmSkillVisual::KeepsItsDirection`). For every look that is hung on
	 * a body as a whole, whoever hangs it there; what hangs on a part of one is not asked.
	 */
	void TurnAsItShould(USceneComponent& Hung, const FCataclysmSkillVisual& Visual)
	{
		if (Visual.KeepsItsDirection())
		{
			Hung.SetUsingAbsoluteRotation(true);
			Hung.SetWorldRotation(FRotator::ZeroRotator);
			// AT ONCE. Its rotation was nought before too, only against the body, so the engine sees no change and leaves it turned with the body until that
			// moves: the ring would lie askew and jump at the first step.
			Hung.UpdateComponentToWorld();
		}
	}

	/** In a test that asks for it: an empty component where the effect would hang (`FScopedTestAnswer::bHangsStandIns`). */
	void HangAStandIn(AActor& Owner, USceneComponent* HangsOn, FName Part, const FCataclysmSkillVisual& Visual, bool bOnTheWholeBody)
	{
		if (!TestAnswer || !TestAnswer->bHangsStandIns)
		{
			return;
		}
		USceneComponent* const StandIn = NewObject<USceneComponent>(&Owner);
		StandIn->SetupAttachment(HangsOn, Part);
		StandIn->RegisterComponent();
		if (bOnTheWholeBody)
		{
			TurnAsItShould(*StandIn, Visual);
		}
		TestAnswer->StandIns.Emplace(&Visual, StandIn);
	}

	void Start(UNiagaraComponent* Component, const FCataclysmSkillVisual& Visual, FName DamageType, const AActor& User,
			   const FCataclysmVisualPlace& Place, const FVector* OverTheFloorOf = nullptr)
	{
		if (!Component)
		{
			return;
		}
		Colour(*Component, DamageType);
		// WITH NO FLOOR FOUND the effect keeps its own figure, which is a standing body's. WHAT STANDS BEFORE A LARGE BODY is too high for the search, so it
		// is told whose floor it is over.
		if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), OverTheFloorOf ? *OverTheFloorOf : Place.At, FloorZ))
		{
			Component->SetVariableFloat(FloorParameter, static_cast<float>(Place.At.Z) - FloorZ);
		}
		if (Place.Strength != 1.0f)
		{
			Component->SetVariableFloat(StrengthParameter, Place.Strength);
		}
		Component->SetTranslucentSortPriority(BeforeWarnings);
		Component->Activate(/*bReset=*/true);
		Playing().FindOrAdd(FName(Visual.Path)).Add({Component, GFrameCounter});
	}
}

TConstArrayView<FCataclysmSkillVisual> FCataclysmSkillVisuals::Table()
{
	if (CataclysmSkillVisualsFile::TestAnswer && !CataclysmSkillVisualsFile::TestAnswer->InPlaceOfTheTable.IsEmpty())
	{
		return CataclysmSkillVisualsFile::TestAnswer->InPlaceOfTheTable;
	}
	// ONE ARRAY FOR EACH DAMAGE TYPE, joined once. A type's file is named in `CataclysmSkillVisualRows.h`.
	static const TArray<FCataclysmSkillVisual> All = []
	{
		TArray<FCataclysmSkillVisual> Joined;
		for (const TConstArrayView<FCataclysmSkillVisual>& Type : {CataclysmSkillVisualRows::Demonic(), CataclysmSkillVisualRows::Death(), CataclysmSkillVisualRows::Void(),
															   CataclysmSkillVisualRows::War(), CataclysmSkillVisualRows::WarHeavy(),
															   CataclysmSkillVisualRows::WarGreatsword(), CataclysmSkillVisualRows::WarSpear(),
															   CataclysmSkillVisualRows::WarClose(), CataclysmSkillVisualRows::WarCunning()})
		{
			Joined.Append(Type.GetData(), Type.Num());
		}
		return Joined;
	}();
	return All;
}

bool FCataclysmSkillVisuals::HasOwn(FName SkillRow)
{
	using namespace CataclysmSkillVisualsFile;
	if (CVarSkillEffects.GetValueOnGameThread() == 0)
	{
		return false;
	}
	if (!TestAnswer && Ready().Contains(SkillRow))
	{
		return true;
	}
	bool bHasRows = false;
	bool bAll = true;
	for (const FCataclysmSkillVisual* Visual : RowsOf(SkillRow))
	{
		// EACH IS ASKED FOR, so that what is not here yet comes for the next use.
		bHasRows = true;
		bAll &= TestAnswer ? bTestAnswerLoads : SystemAt(Visual->Path) != nullptr;
	}
	for (const FCataclysmOtherLook* Other : Others())
	{
		if (!Other->Has(SkillRow, {}))
		{
			continue;
		}
		bHasRows = true;
		bAll &= !TestAnswer || bTestAnswerLoads;
		for (const FString& File : TestAnswer ? TArray<FString>() : Other->FilesOf(SkillRow))
		{
			bAll &= FCataclysmReadyAssets::Find(*File) != nullptr;
		}
	}
	// AND THE GROUND IT BREAKS, so that a skill is never drawn half as its own and half as every skill is.
	if (bHasRows && !TestAnswer)
	{
		for (const FString& File : ACataclysmGroundLook::FilesOf(SkillRow))
		{
			bAll &= FCataclysmReadyAssets::Find(*File) != nullptr;
		}
	}
	if (bHasRows && bAll && !TestAnswer)
	{
		Ready().Add(SkillRow);
	}
	return bHasRows && bAll;
}

TArray<FString> FCataclysmSkillVisuals::FilesOf(TConstArrayView<FName> Asked)
{
	// AND WHAT A TRAP OR A GADGET OF THEIR DAMAGE TYPES SHOWS, and a widened strike's sweep: any of these skills may become either.
	TArray<FName> SkillRows(Asked);
	for (const FName Row : Asked)
	{
		if (FString Type; Row.ToString().Split(TEXT("_"), &Type, nullptr))
		{
			SkillRows.AddUnique(ForType(Device, FName(*Type)));
			SkillRows.AddUnique(ForType(AnyStrike, FName(*Type)));
		}
	}
	TArray<FString> Files;
	for (const FCataclysmSkillVisual& Visual : Table())
	{
		if (SkillRows.Contains(FName(Visual.SkillRow)))
		{
			Files.AddUnique(Visual.Path);
		}
	}
	for (const FCataclysmSkillMovement& Movement : FCataclysmSkillMovements::Table())
	{
		if (SkillRows.Contains(FName(Movement.SkillRow)))
		{
			Files.AddUnique(Movement.Path);
		}
	}
	for (const FName Row : SkillRows)
	{
		// THE BAND OF ITS SWING, a strip and its material: `CataclysmSwingBand.h`.
		for (const FString& Band : FCataclysmSwingLook::FilesOf(Row))
		{
			Files.AddUnique(Band);
		}
		for (const FString& Ground : ACataclysmGroundLook::FilesOf(Row))
		{
			Files.AddUnique(Ground);
		}
		for (const FCataclysmOtherLook* Other : CataclysmSkillVisualsFile::Others())
		{
			if (Other->Has(Row, {}))
			{
				for (const FString& File : Other->FilesOf(Row))
				{
					Files.AddUnique(File);
				}
			}
		}
		if (FCataclysmSkillBodies::FallsToAsh(Row))
		{
			Files.AddUnique(FCataclysmSkillBodies::EmbersPath);
			Files.AddUnique(FCataclysmSkillBodies::EmbersOnCardsPath);
		}
		if (FCataclysmSkillBodies::Heats(Row))
		{
			Files.AddUnique(FCataclysmSkillBodies::HeatPath);
		}
		if (FCataclysmSkillBodies::WeaponHeatOf(Row))
		{
			Files.AddUnique(FCataclysmSkillBodies::WeaponHeatPath);
		}
		FString Type;
		if (Row.ToString().Split(TEXT("_"), &Type, nullptr))
		{
			if (const TCHAR* Ground = UCataclysmGroundEffect::OwnSystemPathFor(FName(*Type)))
			{
				Files.AddUnique(Ground);
			}
		}
	}
	return Files;
}

TArray<FString> FCataclysmSkillVisuals::FilesForAnyWeapon()
{
	TArray<FString> Files = {UCataclysmCastEffect::SystemAssetPath,		 UCataclysmGroundEffect::SystemAssetPath,
			UCataclysmImpactEffect::SystemAssetPath,	 UCataclysmProjectileEffect::SystemAssetPath,
			UCataclysmStrikeEffect::SystemAssetPath,	 FCataclysmFallingArrow::MeshPath, FCataclysmShotModels::BoltPath,
			FCataclysmShotModels::BoulderPath,			 FCataclysmShotModels::PotionBottlePath,
			FCataclysmShotModels::SwordPath,			 FCataclysmShotModels::CometPath,
			ACataclysmTelegraphMarker::HazardMaterialPath, ACataclysmTelegraphMarker::HazardFloorMaterialPath,
			// GROUND ASKS FOR THESE ONCE, as it is laid, so whoever lays the first would else have none.
			ACataclysmBurningFloor::Model,				 ACataclysmBurningFloor::FlameMaterial,
			ACataclysmBurningFloor::SootMaterial,
			// THE FIGURE AN ECHO CHAMBER'S COPY OF ANY SKILL IS MADE BY (`FCataclysmSkillBodies::Ghost`).
			FCataclysmSkillBodies::EmbersPath,
			FCataclysmSkillBodies::EmbersOnCardsPath,
			TEXT("/Game/Data/DT_ElementVisuals.DT_ElementVisuals"),
			TEXT("/Game/Data/DT_StatusEffects.DT_StatusEffects"),
			UCataclysmDropRoll::EnemyDropTableAssetPath,
			UCataclysmDropRoll::GoldTableAssetPath};
	Files.Append(ACataclysmHurtingFloor::Files());
	Files.Append(UCataclysmWeaponMeshes::AllAssetPaths(UCataclysmWeaponMeshes::LoadTable()));
	Files.Append(UCataclysmWhipRopeComponent::MeshPaths());
	// AND HOW A BODY SETS ONE DOWN, the same movement whatever the damage type, so its row is under `Device` alone.
	const FName SetsDown[] = {FName(Device)};
	Files.Append(FilesOf(SetsDown));
	return Files;
}

void FCataclysmSkillVisuals::LoadAhead(TConstArrayView<FName> SkillRows, bool bWait)
{
	TArray<FString> Files = FilesForAnyWeapon();
	Files.Append(FilesOf(SkillRows));
	FCataclysmReadyAssets::LoadAhead(Files, bWait);
}

int32 FCataclysmSkillVisuals::HowManyToEnd(TConstArrayView<uint64> BeganInFrame, int32 MostAtOnce, uint64 ThisFrame)
{
	const int32 TooMany = FMath::Max(0, BeganInFrame.Num() + 1 - MostAtOnce);
	for (int32 Index = 0; Index < TooMany; ++Index)
	{
		if (BeganInFrame[Index] == ThisFrame)
		{
			return INDEX_NONE;
		}
	}
	return TooMany;
}

int32 FCataclysmSkillVisuals::MostAtOnce(FName SkillRow, ECataclysmVisualMoment Moment)
{
	int32 Fewest = MAX_int32;
	for (const FCataclysmSkillVisual* Row : CataclysmSkillVisualsFile::RowsOf(SkillRow))
	{
		Fewest = Row->Moment == Moment ? FMath::Min(Fewest, Row->MostAtOnce) : Fewest;
	}
	return Fewest;
}

bool FCataclysmSkillVisuals::IsALine(FName SkillRow, ECataclysmVisualMoment Moment)
{
	return HasOwn(SkillRow) && CataclysmSkillVisualsFile::RowsOf(SkillRow).ContainsByPredicate([Moment](const FCataclysmSkillVisual* Row)
	{
		return Row->Moment == Moment && Row->Size == ECataclysmVisualSize::Length;
	});
}

bool FCataclysmSkillVisuals::IsAsWideAsItStrikes(FName SkillRow, ECataclysmVisualMoment Moment)
{
	return HasOwn(SkillRow) && CataclysmSkillVisualsFile::RowsOf(SkillRow).ContainsByPredicate([Moment](const FCataclysmSkillVisual* Row)
	{
		return Row->Moment == Moment && Row->Size == ECataclysmVisualSize::Radius;
	});
}

bool FCataclysmSkillVisuals::EndsWithItsShot(FName SkillRow)
{
	return HasOwn(SkillRow) && CataclysmSkillVisualsFile::RowsOf(SkillRow).ContainsByPredicate([](const FCataclysmSkillVisual* Row)
	{
		return Row->Moment == ECataclysmVisualMoment::Arrive && Row->bBeforeTheBody;
	});
}

const TCHAR* const FCataclysmSkillVisuals::Device = TEXT("Device");
const TCHAR* const FCataclysmSkillVisuals::AnyStrike = TEXT("AnyStrike");

FName FCataclysmSkillVisuals::ForType(const TCHAR* Common, FName DamageType)
{
	return FName(*FString::Printf(TEXT("%s_%s"), *DamageType.ToString(), Common));
}

void FCataclysmSkillVisuals::PlayForADevice(const AActor* User, ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward,
											float RadiusCm, float TimesAsLarge, const AActor* Body, FName DamageType)
{
	FCataclysmVisualPlace Place;
	Place.At = At;
	Place.Toward = Toward;
	Place.RadiusCm = RadiusCm;
	Place.TimesAsLarge = TimesAsLarge;
	Place.Body = Body;
	Place.bFromADevice = true;
	const FName Type = TypeOrOf(User, DamageType);
	Play(User, ForType(Device, Type), Moment, Type, Place);
}

bool FCataclysmSkillVisuals::PlayForAnyStrike(const AActor* User, ECataclysmVisualMoment Moment, const FVector& At, const FVector& Toward,
											  float RadiusCm, const AActor* Body, FName DamageType)
{
	const FName Type = TypeOrOf(User, DamageType);
	const FName Row = ForType(AnyStrike, Type);
	if (!User || !HasFor(Row, Moment))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = At;
	Place.Toward = Toward;
	Place.RadiusCm = RadiusCm;
	Place.Body = Body;
	Play(User, Row, Moment, Type, Place);
	return true;
}

bool FCataclysmSkillVisuals::HasForAnyStrike(const AActor* User, ECataclysmVisualMoment Moment, FName DamageType)
{
	return User && HasFor(ForType(AnyStrike, TypeOrOf(User, DamageType)), Moment);
}

FName FCataclysmSkillVisuals::TypeOrOf(const AActor* User, FName DamageType)
{
	FName Type = DamageType.IsNone() ? UCataclysmCastEffect::DamageTypeFor(User, FGameplayTag()) : DamageType;
	// A PLAYER HAS NO DAMAGE TYPE OF ITS OWN, so what no skill is known for has the colours of the weapon in its hand.
	const APawn* const Pawn = Cast<APawn>(User);
	if (const ACataclysmPlayerState* const Player = Type.IsNone() && Pawn ? Pawn->GetPlayerState<ACataclysmPlayerState>() : nullptr)
	{
		const TArray<FName> Worn = Player->WornWeaponDamageTypes();
		Type = Worn.IsEmpty() ? NAME_None : Worn[0];
	}
	return Type;
}

bool FCataclysmSkillVisuals::HasFor(FName SkillRow, ECataclysmVisualMoment Moment)
{
	// AND IT CAN BE SHOWN: with a file missing, or the effects switched off, whoever asks draws what it would for a skill without one.
	return CataclysmSkillVisualsFile::HasAt(SkillRow, Moment) && HasOwn(SkillRow);
}

float FCataclysmSkillVisuals::ScaleFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place)
{
	float SizeCm = 0.0f;
	switch (Visual.Size)
	{
	case ECataclysmVisualSize::Radius:
		SizeCm = Place.RadiusCm;
		break;
	case ECataclysmVisualSize::Length:
		SizeCm = static_cast<float>(FVector::Dist2D(Place.At, Place.Toward));
		break;
	case ECataclysmVisualSize::Body:
		SizeCm = (Place.Body ? SizeOnABodyCm(Visual.Moment, *Place.Body) : Visual.MadeSizeCm) * Place.TimesAsLarge;
		break;
	}
	return SizeCm > 0.0f && Visual.MadeSizeCm > 0.0f ? SizeCm / Visual.MadeSizeCm : 1.0f;
}

FCataclysmSkillVisuals::FBeforeABody FCataclysmSkillVisuals::BeforeABody(const FVector& Camera, const FVector& Struck, const FVector& Middle, double RadiusCm,
																		 double HalfHeightCm)
{
	const double Way = FVector::Dist(Camera, Struck);
	if (Way < 1.0)
	{
		return {Struck, 1.0f};
	}
	const FVector Toward = (Camera - Struck) / Way;
	const FVector From = Struck - Middle;
	// THROUGH THE SIDE: where the line crosses the circle for the second time. A line straight up never does, and one that passes the body by has none.
	const double Level = Toward.SizeSquared2D();
	const double Along = From.X * Toward.X + From.Y * Toward.Y;
	const double Inside = Along * Along - Level * (From.SizeSquared2D() - RadiusCm * RadiusCm);
	const double Side = Level < UE_DOUBLE_SMALL_NUMBER ? Way : Inside > 0.0 ? (FMath::Sqrt(Inside) - Along) / Level : 0.0;
	const double Top = Toward.Z > UE_DOUBLE_SMALL_NUMBER ? (HalfHeightCm - From.Z) / Toward.Z : Way;
	const double Leaves = FMath::Max(0.0, FMath::Min(Side, Top));
	const double Before = FMath::Min(FMath::Max(Leaves + BeforeItsSurfaceCm, BeforeTheStruckPlaceCm), Way * MostOfTheWay);
	return {Struck + Toward * Before, static_cast<float>((Way - Before) / Way)};
}

FCataclysmSkillVisuals::FBeforeABody FCataclysmSkillVisuals::BeforeTheBody(const UWorld& World, const FVector& Struck, const AActor* Body)
{
	/** As the player's camera stands (`ACataclysmPlayerCharacter`). */
	constexpr double UsualWayCm = 800.0;
	// ON THE BODY THAT IS SEEN, which may be lower than its capsule or fly above it.
	const FVector On = Body ? FCataclysmSeenBody::OnTheSeen(*Body, Struck) : Struck;
	const APlayerController* const Controller = World.GetFirstPlayerController();
	const FVector Camera = Controller && Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetCameraLocation()
																		 : On - FRotator(-60.0f, 0.0f, 0.0f).Vector() * UsualWayCm;
	if (!Body)
	{
		return BeforeABody(Camera, On, On, 34.0, 90.0);
	}
	// THE CAPSULE'S OWN WIDTH: `GetSimpleCollisionRadius` is nought for the dead, and a blow that kills is drawn after the death.
	const ACharacter* const Character = Cast<ACharacter>(Body);
	const UCapsuleComponent* const Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	return BeforeABody(Camera, On, FCataclysmSeenBody::MiddleAt(*Body), Capsule ? Capsule->GetScaledCapsuleRadius() : Body->GetSimpleCollisionRadius(),
					   FCataclysmSeenBody::HeightCm(*Body) * 0.5);
}

bool FCataclysmSkillVisuals::FlashesAtABlow(ECataclysmVisualMoment Moment)
{
	// ALL THAT IS DRAWN ON A BODY AT A MOMENT, but the mark that festers there for two seconds.
	return IsDrawnOnTheBody(Moment) && Moment != ECataclysmVisualMoment::Fester;
}

float FCataclysmSkillVisuals::SizeOnABodyCm(ECataclysmVisualMoment Moment, const AActor& Body)
{
	// THE BODY THAT IS SEEN, and not the capsule. BUT THE FLASH OF A BLOW IS NEVER SMALLER THAN THE ONE THE OWNER APPROVED (`FlashNeverSmallerThanCm`):
	// its place was the fault, and not its size. ONE THAT STATES NO HEIGHT STAYS AS IT WAS, as large as its capsule.
	const float SeenCm = FCataclysmSeenBody::HeightCm(Body);
	return FlashesAtABlow(Moment) && FCataclysmSeenBody::KnowsItsHeight(Body) ? FMath::Max(SeenCm, FlashNeverSmallerThanCm) : SeenCm;
}

FRotator FCataclysmSkillVisuals::FacingFor(const FCataclysmVisualPlace& Place, float UserYaw)
{
	// FLAT, so an effect made to lie along the ground is not tipped toward a point above or below.
	const FVector Way = Place.Toward - Place.At;
	const float Yaw = Way.SizeSquared2D() < 1.0 ? UserYaw : static_cast<float>(Way.Rotation().Yaw);
	// HALF A TURN ABOUT THE WAY IT POINTS is the same line drawn from its other end: right and low to left and high becomes left
	// and high to right and low, which is how a cut and the cut back go.
	return FRotator(0.0f, Yaw, Place.bFromTheLeft ? 180.0f : 0.0f);
}

namespace CataclysmSkillVisualsFile
{
	bool IsNoLine(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place)
	{
		return Visual.Size == ECataclysmVisualSize::Length && FVector::Dist2D(Place.At, Place.Toward) < FCataclysmSkillVisuals::ShortestLineCm;
	}
}

bool FCataclysmSkillVisuals::GoesAlongWithTheBody(ECataclysmVisualMoment Moment)
{
	using EMoment = ECataclysmVisualMoment;
	// WHAT A BLOW LANDED ON TAKES ITS FLAMES ALONG when it moves, and a user who runs the light that climbs its legs, and the flare of an attack
	// that landed (`AsItLands`: Slipstream's stood where its user had been). The other moments stay where they happened: the user has gone from the
	// place it left.
	return Moment == EMoment::Hit || Moment == EMoment::Crossed || Moment == EMoment::Fester || Moment == EMoment::Blocked || Moment == EMoment::Spent
		|| Moment == EMoment::FireTaken || Moment == EMoment::Pushed || Moment == EMoment::Fed || Moment == EMoment::AsItLands
		|| Moment == EMoment::OpensAgain || Moment == EMoment::AlsoCut;
}

bool FCataclysmSkillVisuals::IsDrawnOnTheBody(ECataclysmVisualMoment Moment)
{
	using EMoment = ECataclysmVisualMoment;
	// NOT THE ONES WHOSE `Body` IS WHERE A LINE ENDS (`FireLeaps`, `HandedOn`, `Ordered`): their `At` is somebody else's place. NOR `Pushed`, which is at
	// the feet, nor what is on the user (`Blocked`, `Fed`, `AsItLands`), whose own body is as high as its capsule.
	return Moment == EMoment::Hit || Moment == EMoment::StruckAgain || Moment == EMoment::Phantom || Moment == EMoment::Crossed || Moment == EMoment::Fester
		|| Moment == EMoment::Rupture || Moment == EMoment::Spent || Moment == EMoment::OnHeavyArmour || Moment == EMoment::Nailed || Moment == EMoment::Speared
		|| Moment == EMoment::IntoFlesh || Moment == EMoment::OpensAgain || Moment == EMoment::AlsoCut;
}

FCataclysmVisualPlace FCataclysmSkillVisuals::OnTheSeenBody(ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place)
{
	const float Higher = Place.Body && IsDrawnOnTheBody(Moment) ? FCataclysmSeenBody::MiddleOverTheCapsulesCm(*Place.Body) : 0.0f;
	if (Higher == 0.0f)
	{
		return Place;
	}
	FCataclysmVisualPlace Seen = Place;
	Seen.At.Z += Higher;
	if (FVector::DistSquared2D(Place.At, Place.Toward) <= FMath::Square(FacesFromWithinCm))
	{
		Seen.Toward.Z += Higher;
	}
	return Seen;
}

FCataclysmVisualPlace FCataclysmSkillVisuals::OnItsSkin(ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& OnTheSeen)
{
	if (Moment != ECataclysmVisualMoment::Hit || !OnTheSeen.Body || !OnTheSeen.StruckFrom)
	{
		return OnTheSeen;
	}
	// FROM THE BODY'S MIDDLE TOWARD THE BLOW, and as far beside that line as whoever asked had put it beside the middle.
	const FVector Middle = FCataclysmSeenBody::MiddleAt(*OnTheSeen.Body);
	const FVector Moved = FCataclysmSeenBody::SkinToward(*OnTheSeen.Body, *OnTheSeen.StruckFrom) - Middle;
	FCataclysmVisualPlace Skin = OnTheSeen;
	Skin.At += Moved;
	if (FVector::DistSquared2D(OnTheSeen.At, OnTheSeen.Toward) <= FMath::Square(FacesFromWithinCm))
	{
		Skin.Toward += Moved;
	}
	return Skin;
}

bool FCataclysmSkillVisuals::IsPulledNotPushed(const AActor& Body, const FVector& From)
{
	// PUSHED AWAY is farther from there by the rules than it is seen. All else that slides has been pulled.
	return !FCataclysmBodySlide::OffsetNow(&Body).IsZero()
		&& FVector::Dist2D(Body.GetActorLocation(), From) <= FVector::Dist2D(FCataclysmBodySlide::SeenAt(Body), From) + FCataclysmBodySlide::ShortestCm;
}

float FCataclysmSkillVisuals::SecondsUntilAPulledBodyIsThere(const AActor& Body, const FVector& From)
{
	return IsPulledNotPushed(Body, From) ? FCataclysmBodySlide::SecondsUntilSeenAt(&Body, Body.GetActorLocation()) : 0.0f;
}

USceneComponent* FCataclysmSkillVisuals::WhatItGoesAlongWith(ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place)
{
	if (!GoesAlongWithTheBody(Moment) || !Place.Body || !Place.Body->GetRootComponent())
	{
		return nullptr;
	}
	// WITH THE BODY AS IT IS SEEN, which slides after the enemy is there already (`FCataclysmBodySlide`). BUT THE BLOW THAT PUSHES IT STAYS WHERE IT
	// LANDED: the body slides out of its burst. AND THE BLOW THAT PULLS IT GOES WITH IT, to where it is pulled.
	const bool bSlides = !FCataclysmBodySlide::OffsetNow(Place.Body).IsZero();
	const bool bPulled = bSlides && Place.StruckFrom && IsPulledNotPushed(*Place.Body, *Place.StruckFrom);
	return Moment != ECataclysmVisualMoment::Pushed && bSlides && !bPulled ? Place.Body->GetRootComponent() : FCataclysmBodySlide::HangsOn(*Place.Body);
}

void FCataclysmSkillVisuals::Play(const AActor* User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType,
								  const FCataclysmVisualPlace& Asked)
{
	using namespace CataclysmSkillVisualsFile;
	UWorld* World = User ? User->GetWorld() : nullptr;
	if (!World || !HasOwn(SkillRow))
	{
		return;
	}
	// ON THE BODY THAT IS SEEN, for what is drawn on one, and a blow on the skin of the side it came from: every effect, and the lash. A LOOK OF MODELS
	// GETS THE PLACE AS IT WAS ASKED: each of those puts itself on bones, or on the capsule by figures of its own (`docs/DECISIONS.md`, 2026-12-30).
	const FCataclysmVisualPlace Place = OnItsSkin(Moment, OnTheSeenBody(Moment, Asked));
	// ONE LASH IS SEEN IN A BLOW: the skill's own, or that of the whip in the hand.
	UCataclysmWhipRopeComponent::OnMoment(*User, SkillRow, Moment, Place);
	for (const FCataclysmSkillVisual* Row : RowsOf(SkillRow))
	{
		const FCataclysmSkillVisual& Visual = *Row;
		if (Visual.Moment != Moment || IsNoLine(Visual, Place))
		{
			continue;
		}
		FCataclysmVisualPlace Shown = Place;
		float Scale = ScaleFor(Visual, Place);
		if (Visual.bBeforeTheBody)
		{
			// FROM THE PLACE AS IT WAS ASKED, and not from the skin: a form that stands there too (the Void's ball) asks the same, and gets one place.
			const FBeforeABody Before = BeforeTheBody(*World, Asked.At, Asked.Body);
			Shown.Toward += Before.At - Shown.At;
			Shown.At = Before.At;
			Scale = Before.Share;
		}
		Note(Visual, Shown, Scale, DamageType, User->GetActorRotation().Yaw);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		if (!MakeRoomFor(Visual, Place.bFromADevice))
		{
			continue;
		}
		const FRotator Facing = FacingFor(Place, User->GetActorRotation().Yaw);
		const FVector Size(Scale, Place.bMirrored ? -Scale : Scale, Scale);
		// WHAT STANDS BEFORE A BODY STANDS IN THE AIR and goes along with nobody.
		USceneComponent* const GoesWith = Visual.bBeforeTheBody ? nullptr : WhatItGoesAlongWith(Moment, Place);
		const bool bGoesAlong = GoesWith != nullptr;
		UNiagaraComponent* Component = bGoesAlong
			? UNiagaraFunctionLibrary::SpawnSystemAttached(
				  System, GoesWith, NAME_None, Place.At, Facing, Size,
				  EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true, ENCPoolMethod::None,
				  /*bAutoActivate=*/false)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Shown.At, Facing, Size,
															 /*bAutoDestroy=*/true, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType, *User, Shown, Visual.bBeforeTheBody ? &Asked.At : nullptr);
		if (Moment == EMoment::Pushed && Component && Place.Seconds > 0.0f)
		{
			// MADE TO RUN UNTIL IT IS STOPPED.
			FTimerHandle Stops;
			World->GetTimerManager().SetTimer(Stops, FTimerDelegate::CreateWeakLambda(Component, [Component]() { Component->Deactivate(); }),
											  Place.Seconds, /*bLoop=*/false);
		}
	}
	WithOthers(SkillRow, Moment, DamageType, Asked, User->GetActorRotation().Yaw,
			   [&](const FCataclysmOtherLook& Other) { Other.Play(*User, SkillRow, Moment, DamageType, Asked); });
}

TArray<TWeakObjectPtr<UObject>> FCataclysmSkillVisuals::BeginLasting(
	AActor* User, FName SkillRow, FName DamageType, ECataclysmVisualMoment Moment, USceneComponent* On, FName Socket,
	const FVector& Offset, float RadiusCm, bool bFromADevice, float Strength, float Seconds)
{
	using namespace CataclysmSkillVisualsFile;
	TArray<TWeakObjectPtr<UObject>> Lasting;
	if (!User || !User->GetRootComponent() || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	FCataclysmVisualPlace Place;
	// ON THE WHOLE BODY IT HANGS AT THE MIDDLE OF WHAT IS SEEN: an enemy that wears one (Death's drops, a creature taken over) may stand lower than its
	// capsule. Nought for the player, whose body is as high as its capsule.
	const FVector AtItsMiddle(0.0, 0.0, FCataclysmSeenBody::MiddleOverTheCapsulesCm(*User) / FMath::Max(User->GetActorScale3D().Z, 0.01));
	Place.At = !On ? FCataclysmSeenBody::MiddleAt(*User) : Socket.IsNone() ? On->GetComponentTransform().TransformPosition(Offset) : On->GetSocketLocation(Socket);
	Place.Toward = Place.At;
	Place.Body = User;
	Place.RadiusCm = RadiusCm;
	Place.Strength = Strength;
	Place.bFromADevice = bFromADevice;
	Place.Seconds = Seconds;
	// WHAT FLIES POINTS THE WAY IT FLIES, upright, because some of these have a front (Cinder Rush's wedge).
	const bool bFlies = (Moment == ECataclysmVisualMoment::Flight || Moment == ECataclysmVisualMoment::FlightBack) && On;
	const float Yaw = static_cast<float>(bFlies ? On->GetComponentRotation().Yaw : User->GetActorRotation().Yaw);
	USceneComponent* const HangsOn = On ? On : FCataclysmBodySlide::HangsOn(*User);
	for (const FCataclysmSkillVisual* Row : RowsOf(SkillRow))
	{
		const FCataclysmSkillVisual& Visual = *Row;
		if (Visual.Moment != Moment)
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		Note(Visual, Place, Scale, DamageType, Yaw);
		HangAStandIn(*User, HangsOn, Socket, Visual, /*bOnTheWholeBody=*/!On);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		if (!MakeRoomFor(Visual, bFromADevice))
		{
			continue;
		}
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
			System, HangsOn, Socket, On ? Offset : AtItsMiddle, FRotator::ZeroRotator, FVector(Scale),
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false);
		if (Component && !On)
		{
			TurnAsItShould(*Component, Visual);
		}
		if (Component && On)
		{
			// UPRIGHT, AND NOT AS LARGE AGAIN AS THE PART IS: a greataxe is drawn at 1.75 times its model.
			Component->SetUsingAbsoluteRotation(true);
			Component->SetUsingAbsoluteScale(true);
			Component->SetWorldRotation(FRotator(0.0f, bFlies ? Yaw : 0.0f, 0.0f));
			Component->SetWorldScale3D(FVector(Scale));
			if (bFlies)
			{
				// AND TURNS AS THAT DOES, where it glances or comes back.
				On->TransformUpdated.AddWeakLambda(Component, [Component](USceneComponent* Shot, EUpdateTransformFlags, ETeleportType)
				{
					const FRotator Flies(0.0, Shot->GetComponentRotation().Yaw, 0.0);
					if (!Component->GetComponentRotation().Equals(Flies, 0.5))
					{
						Component->SetWorldRotation(Flies);
					}
				});
			}
		}
		Start(Component, Visual, DamageType, *User, Place);
		Lasting.Add(Component);
	}
	WithOthers(SkillRow, Moment, DamageType, Place, Yaw, [&](const FCataclysmOtherLook& Other)
	{
		Lasting.Add(Other.Begin(*User, SkillRow, Moment, DamageType, Place, HangsOn));
	});
	UCataclysmWhipRopeComponent::OnLasting(*User, SkillRow, Moment, Lasting, bFromADevice);
	return Lasting;
}

TArray<TWeakObjectPtr<UObject>> FCataclysmSkillVisuals::BeginOnWeaponAndShoulders(AActor* User, FName SkillRow,
																								FName DamageType, float Strength)
{
	TArray<TWeakObjectPtr<UObject>> Lasting;
	const ACharacter* Body = Cast<ACharacter>(User);
	if (!Body || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	if (UStaticMeshComponent* Weapon = FCataclysmSkillBodies::WeaponInTheHand(*Body, SkillRow))
	{
		const FVector Hand = Weapon->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector);
		Lasting.Append(BeginLasting(User, SkillRow, DamageType, ECataclysmVisualMoment::Weapon, Weapon, NAME_None,
									Hand + FVector(0.0, 0.0, FCataclysmSkillBodies::StrikingEndCm(*Weapon) * 0.85), /*RadiusCm=*/0.0f,
									/*bFromADevice=*/false, Strength));
	}
	for (const TCHAR* Shoulder : {TEXT("upperarm_l"), TEXT("upperarm_r")})
	{
		if (USkeletalMeshComponent* Mesh = Body->GetMesh(); Mesh && Mesh->DoesSocketExist(Shoulder))
		{
			Lasting.Append(BeginLasting(User, SkillRow, DamageType, ECataclysmVisualMoment::Shoulders, Mesh, Shoulder, FVector::ZeroVector,
										 /*RadiusCm=*/0.0f, /*bFromADevice=*/false, Strength));
		}
	}
	return Lasting;
}

TArray<TWeakObjectPtr<UObject>> FCataclysmSkillVisuals::BeginFlight(AActor* User, AActor& Shot, FName SkillRow, FName DamageType,
																	   float StrikesToEachSideCm, bool bFromADevice, float Strength)
{
	const bool bHas = CataclysmSkillVisualsFile::HasAt(SkillRow, ECataclysmVisualMoment::Flight);
	if (!User || !bHas || !Shot.GetRootComponent() || !HasOwn(SkillRow))
	{
		return {};
	}
	// WHAT EVERY SHOT IS DRAWN WITH GOES ONLY ONCE THIS SKILL'S OWN HAS BEGUN: with too many in the air it may not, and then the shot
	// keeps the usual one. Listed first, because its own joins the same components.
	const TInlineComponentArray<UNiagaraComponent*> Usual(&Shot);
	const TArray<TWeakObjectPtr<UObject>> Own =
		BeginLasting(User, SkillRow, DamageType, ECataclysmVisualMoment::Flight, Shot.GetRootComponent(), NAME_None, FVector::ZeroVector,
					 StrikesToEachSideCm, bFromADevice, Strength);
	if (!Own.ContainsByPredicate([](const TWeakObjectPtr<UObject>& One) { return One.IsValid(); }))
	{
		return Own;
	}
	for (UNiagaraComponent* One : Usual)
	{
		One->DestroyComponent();
	}
	return Own;
}

float FCataclysmSkillVisuals::SpentTimesAsLarge(float ShareOfWhatItHolds)
{
	return FMath::Lerp(0.6f, 1.4f, FMath::Clamp(ShareOfWhatItHolds, 0.0f, 1.0f));
}

void FCataclysmSkillVisuals::PlaySpent(const AActor& User, const AActor& Struck, FName SkillRow, FName DamageType, float ShareOfWhatItHolds)
{
	FCataclysmVisualPlace Place;
	// AGAINST THE CAPSULE'S MIDDLE: `Play` puts it on the body that is seen (`IsDrawnOnTheBody`).
	Place.At = FCataclysmBodySlide::SeenAt(Struck);
	Place.Toward = Place.At + (Place.At - User.GetActorLocation()).GetSafeNormal2D() * 100.0;
	Place.Body = &Struck;
	Place.TimesAsLarge = SpentTimesAsLarge(ShareOfWhatItHolds);
	Play(&User, SkillRow, ECataclysmVisualMoment::Spent, DamageType, Place);
}

TArray<TWeakObjectPtr<UObject>> FCataclysmSkillVisuals::BeginStanding(
	const AActor& User, FName SkillRow, FName DamageType, ECataclysmVisualMoment Moment, const FVector& At, float RadiusCm)
{
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = At;
	Place.RadiusCm = RadiusCm;
	return BeginStanding(User, SkillRow, DamageType, Moment, Place);
}

TArray<TWeakObjectPtr<UObject>> FCataclysmSkillVisuals::BeginStanding(
	const AActor& User, FName SkillRow, FName DamageType, ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place)
{
	using namespace CataclysmSkillVisualsFile;
	TArray<TWeakObjectPtr<UObject>> Lasting;
	if (!User.GetWorld() || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	for (const FCataclysmSkillVisual* Row : RowsOf(SkillRow))
	{
		const FCataclysmSkillVisual& Visual = *Row;
		if (Visual.Moment != Moment || IsNoLine(Visual, Place))
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		const float Yaw = User.GetActorRotation().Yaw;
		Note(Visual, Place, Scale, DamageType, Yaw);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System || !MakeRoomFor(Visual, Place.bFromADevice))
		{
			continue;
		}
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			User.GetWorld(), System, Place.At, FacingFor(Place, Yaw), FVector(Scale), /*bAutoDestroy=*/true, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType, User, Place);
		Lasting.Add(Component);
	}
	WithOthers(SkillRow, Moment, DamageType, Place, User.GetActorRotation().Yaw, [&](const FCataclysmOtherLook& Other)
	{
		Lasting.Add(Other.Begin(User, SkillRow, Moment, DamageType, Place, /*On=*/nullptr));
	});
	// THE WHIP IN THE HAND IS NOT ASKED: what stands at a place, as a storm that was left there, is not in its user's hand.
	return Lasting;
}

TArray<const AActor*> CataclysmSkillVisualRows::NearestOf(TConstArrayView<AActor*> These, const FVector& To, int32 Most)
{
	TArray<const AActor*> Nearest;
	for (const AActor* One : These)
	{
		if (IsValid(One))
		{
			Nearest.Add(One);
		}
	}
	Nearest.StableSort([&To](const AActor& One, const AActor& Other)
	{
		return FVector::DistSquared2D(One.GetActorLocation(), To) < FVector::DistSquared2D(Other.GetActorLocation(), To);
	});
	if (Nearest.Num() > FMath::Max(0, Most))
	{
		Nearest.SetNum(FMath::Max(0, Most));
	}
	return Nearest;
}

TArray<TWeakObjectPtr<UObject>> FCataclysmSkillVisuals::BeginWound(
	const AActor& User, AActor& Struck, FName SkillRow, FName DamageType, const FVector& StruckFrom, TConstArrayView<FGameplayTag> KeptBy,
	ECataclysmVisualMoment Moment, float AtMostSeconds, float LaidSeconds, bool bFromADevice, bool bLaterBlow, float Strength)
{
	using namespace CataclysmSkillVisualsFile;
	TArray<TWeakObjectPtr<UObject>> Lasting;
	UWorld* World = User.GetWorld();
	if (!World || !Struck.GetRootComponent() || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	FCataclysmVisualPlace Place;
	// WHERE THE BLOW CAME FROM, which is not the user's place when a trap or a gadget struck it.
	// ON THE BODY THAT IS SEEN: at a hound, whose back is 130 cm high in a capsule of 212, this was 126 cm over the floor.
	const FVector Middle = FCataclysmSeenBody::MiddleAt(Struck);
	const FVector ToUser = (StruckFrom - Middle).GetSafeNormal2D();
	Place.At = Middle + ToUser * Struck.GetSimpleCollisionRadius() * 0.7f + FVector(0.0f, 0.0f, 20.0f);
	Place.Toward = Place.At + ToUser;
	Place.Body = &Struck;
	Place.bFromADevice = bFromADevice;
	Place.bLaterBlow = bLaterBlow;
	Place.Seconds = AtMostSeconds;
	Place.LaidSeconds = LaidSeconds;
	Place.Strength = Strength;
	// WITH THE BODY AS IT IS SEEN: a wound that jumped ahead would wait there for the enemy it is on.
	USceneComponent* On = FCataclysmBodySlide::HangsOn(Struck);
	FName Bone;
	if (Moment == ECataclysmVisualMoment::Mad)
	{
		// OUT OF ITS EYES, which look the way it does, and with its head wherever that goes.
		const ACharacter* const Its = Cast<ACharacter>(&Struck);
		USkeletalMeshComponent* const Mesh = Its ? Its->GetMesh() : nullptr;
		if (Mesh && Mesh->DoesSocketExist(TEXT("head")))
		{
			On = Mesh;
			Bone = TEXT("head");
		}
		Place.At = !Bone.IsNone() ? On->GetSocketLocation(Bone) : Middle + FVector(0.0, 0.0, FCataclysmSeenBody::HeightCm(Struck) * 0.4);
		Place.Toward = Place.At + Struck.GetActorForwardVector();
	}
	const bool bOnTheWholeBody = Bone.IsNone();
	for (const FCataclysmSkillVisual* Row : RowsOf(SkillRow))
	{
		const FCataclysmSkillVisual& Visual = *Row;
		if (Visual.Moment != Moment)
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		Note(Visual, Place, Scale, DamageType, User.GetActorRotation().Yaw);
		HangAStandIn(Struck, On, Bone, Visual, bOnTheWholeBody);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		for (const FPlaying& Before : Playing().FindOrAdd(FName(Visual.Path)))
		{
			if (Before.Effect.IsValid() && Before.Effect->GetAttachParent() == On)
			{
				Before.Effect->DestroyComponent();
			}
		}
		if (!MakeRoomFor(Visual))
		{
			continue;
		}
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
			System, On, Bone, Place.At, FacingFor(Place, 0.0f), FVector(Scale),
			EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false);
		if (Component && bOnTheWholeBody)
		{
			// CONFLAGRATION'S FLAMES AT THE FEET come this way and not by `BeginLasting`, because the aura sets alight.
			TurnAsItShould(*Component, Visual);
		}
		Start(Component, Visual, DamageType, User, Place);
		if (!Component)
		{
			continue;
		}
		Lasting.Add(Component);
		EndWithWhatKeepsIt(*Component, *World, User, Struck, SkillRow, WhatKeeps(Visual, KeptBy), AtMostSeconds, [Component]() { Component->Deactivate(); });
	}
	WithOthers(SkillRow, Moment, DamageType, Place, User.GetActorRotation().Yaw, [&](const FCataclysmOtherLook& Other)
	{
		for (auto It = Worn().CreateIterator(); It; ++It)
		{
			if (!It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		const FWorn Its(FObjectKey(&Struck), SkillRow, Moment, &Other);
		if (const TWeakObjectPtr<AActor>* Before = Worn().Find(Its))
		{
			Other.End(*Before->Get());
		}
		if (AActor* Made = Other.Begin(User, SkillRow, Moment, DamageType, Place, FCataclysmBodySlide::HangsOn(Struck)))
		{
			Worn().Add(Its, Made);
			Lasting.Add(Made);
			EndWithWhatKeepsIt(*Made, *World, User, Struck, SkillRow, KeptBy, AtMostSeconds, [Made, &Other]() { Other.End(*Made); });
		}
	});
	return Lasting;
}

void FCataclysmSkillVisuals::BeginOnTheMad(const AActor& By, AActor& Mad, FName SkillRow)
{
	// ITS SKILL'S DAMAGE TYPE IS THE FIRST WORD OF ITS ROW.
	FString Type;
	FString Rest;
	SkillRow.ToString().Split(TEXT("_"), &Type, &Rest);
	const FName Drawn = TypeOrOf(&By, Type.IsEmpty() ? NAME_None : FName(*Type));
	const FName Row = ForType(AnyStrike, Drawn);
	if (HasFor(Row, ECataclysmVisualMoment::Mad))
	{
		const FGameplayTag Its = UCataclysmTeams::MadnessTag();
		BeginWound(By, Mad, Row, Drawn, By.GetActorLocation(), MakeArrayView(&Its, 1), ECataclysmVisualMoment::Mad);
	}
}

void FCataclysmSkillVisuals::BeginOnTheCommanded(const AActor& Commander, ACataclysmEnemyCharacter& Taken)
{
	UWorld* const World = Taken.GetWorld();
	if (!World || Taken.ShownAsCommandedBy == &Commander || UCataclysmSkillEffects::IsDead(&Taken))
	{
		return;
	}
	// ITS SKILL'S DAMAGE TYPE IS THE FIRST WORD OF ITS ROW. A creature no skill took (Dominion) has no row, and `AnyStrike` has no look for it.
	FString Type;
	FString Rest;
	Taken.TakenBySkillRow.ToString().Split(TEXT("_"), &Type, &Rest);
	const FName Drawn = TypeOrOf(&Commander, Type.IsEmpty() ? NAME_None : FName(*Type));
	const FName Row = HasFor(Taken.TakenBySkillRow, ECataclysmVisualMoment::Commanded) ? Taken.TakenBySkillRow : ForType(AnyStrike, Drawn);
	if (!HasFor(Row, ECataclysmVisualMoment::Commanded))
	{
		return;
	}
	// NO MORE THAN MAY SHOW IT AT ONCE: one more would take it from the oldest, which would ask for it again, and so on for ever.
	int32 ShowIt = 0;
	for (const AActor* One : UCataclysmCommand::ThingsCommandedBy(&Commander))
	{
		const ACataclysmEnemyCharacter* const Other = Cast<ACataclysmEnemyCharacter>(One);
		ShowIt += Other && Other->ShownAsCommandedBy == &Commander ? 1 : 0;
	}
	if (ShowIt >= MostAtOnce(Row, ECataclysmVisualMoment::Commanded))
	{
		return;
	}
	const auto Fullness = [](const ACataclysmEnemyCharacter& Its, const UWorld& In)
	{
		return Its.IgnoredByOldPackUntilSeconds > In.GetTimeSeconds() ? 0.0f : 1.0f;
	};
	const TSharedRef<float> Now = MakeShared<float>(Fullness(Taken, *World));
	const TArray<TWeakObjectPtr<UObject>> Shown = BeginLasting(&Taken, Row, Drawn, ECataclysmVisualMoment::Commanded, *Now);
	if (!AnyBegan(Shown))
	{
		return;
	}
	Taken.ShownAsCommandedBy = &Commander;

	const TSharedRef<FTimerHandle> Asking = MakeShared<FTimerHandle>();
	World->GetTimerManager().SetTimer(
		*Asking,
		FTimerDelegate::CreateWeakLambda(&Taken, [&Taken, World, Asking, Shown, Now, Fullness]()
		{
			const AActor* const By = Taken.ShownAsCommandedBy.Get();
			// AND ONLY WHILE IT IS THERE: one that something else ended is asked for again (`UCataclysmNecromancerArmy::ThrallStep`).
			if (By && !UCataclysmSkillEffects::IsDead(&Taken) && UCataclysmCommand::CommanderOf(&Taken) == By && IsAnySeen(Shown))
			{
				if (const float Next = Fullness(Taken, *World); Next != *Now)
				{
					*Now = Next;
					SetStrength(Shown, Next);
				}
				return;
			}
			// COPIES FIRST, AND NOTHING IT HOLDS AFTER THEM, as in `EndWithWhatKeepsIt`.
			TArray<TWeakObjectPtr<UObject>> Its = Shown;
			FTimerHandle Mine = *Asking;
			UWorld* const Where = World;
			Taken.ShownAsCommandedBy.Reset();
			EndLasting(Its);
			Where->GetTimerManager().ClearTimer(Mine);
		}),
		0.2f, /*bLoop=*/true);
}

void FCataclysmSkillVisuals::BeginHeldLine(const AActor& User, TConstArrayView<AActor*> Line, FName SkillRow, FName DamageType,
										   TConstArrayView<FGameplayTag> KeptBy)
{
	AActor* const First = Line.Num() > 1 ? Line[0] : nullptr;
	const AActor* const Last = Line.IsEmpty() ? nullptr : Line.Last();
	UWorld* const World = User.GetWorld();
	if (!World || !IsValid(First) || !IsValid(Last))
	{
		return;
	}
	FCataclysmVisualPlace Place;
	Place.At = First->GetActorLocation();
	Place.Toward = Last->GetActorLocation();
	Place.Body = First;
	TArray<TWeakObjectPtr<UObject>> Lasting = BeginStanding(User, SkillRow, DamageType, ECataclysmVisualMoment::HeldLine, Place);
	Lasting.RemoveAll([](const TWeakObjectPtr<UObject>& One) { return !One.IsValid(); });
	if (!Lasting.IsEmpty())
	{
		CataclysmSkillVisualsFile::EndWithWhatKeepsIt(*Lasting[0], *World, User, *First, SkillRow, KeptBy, /*AtMostSeconds=*/0.0f, [Lasting]()
		{
			TArray<TWeakObjectPtr<UObject>> Its = Lasting;
			EndLasting(Its);
		});
	}
}

bool FCataclysmSkillVisuals::IsAnySeen(const TArray<TWeakObjectPtr<UObject>>& Lasting)
{
	using namespace CataclysmSkillVisualsFile;
	if (TestAnswer && TestAnswer->InPlaceOfTheOtherLooks.IsEmpty())
	{
		return true;
	}
	return Lasting.ContainsByPredicate([](const TWeakObjectPtr<UObject>& One)
	{
		const UObject* const Shown = One.Get();
		const UFXSystemComponent* const Effect = Cast<UFXSystemComponent>(Shown);
		return Shown && (!Effect || Effect->IsActive());
	});
}

TArray<FGameplayTag> FCataclysmSkillVisuals::WhatKeeps(const FCataclysmSkillVisual& Visual, TConstArrayView<FGameplayTag> KeptBy)
{
	// A TAG THAT DOES NOT EXIST IS CARRIED BY NOBODY, so a misspelt one shows nothing for longer than a moment.
	return Visual.KeptByTag ? TArray<FGameplayTag>{FGameplayTag::RequestGameplayTag(FName(Visual.KeptByTag), /*ErrorIfNotFound=*/false)}
							: TArray<FGameplayTag>(KeptBy);
}

void FCataclysmSkillVisuals::KeepFor(const TArray<TWeakObjectPtr<UObject>>& Lasting, float Seconds)
{
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		const UWorld* const World = One.IsValid() ? One->GetWorld() : nullptr;
		if (CataclysmSkillVisualsFile::FLatestEnd* const Latest = World ? CataclysmSkillVisualsFile::LatestEnds().Find(FObjectKey(One.Get())) : nullptr)
		{
			Latest->Until = World->GetTimeSeconds() + Seconds;
		}
	}
}

void FCataclysmSkillVisuals::LengthenMarks(const AActor& User, const AActor& Struck, FName SkillRow, float Seconds)
{
	for (TPair<FObjectKey, CataclysmSkillVisualsFile::FLatestEnd>& One : CataclysmSkillVisualsFile::LatestEnds())
	{
		if (One.Value.User.Get() == &User && One.Value.Struck.Get() == &Struck && One.Value.SkillRow == SkillRow)
		{
			One.Value.Until += Seconds;
		}
	}
}

void FCataclysmSkillVisuals::Resize(const TArray<TWeakObjectPtr<UObject>>& Lasting, float Times)
{
	using namespace CataclysmSkillVisualsFile;
	TArray<TWeakObjectPtr<UObject>> Rest;
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		AActor* const Shown = Cast<AActor>(One.Get());
		if (!Shown || !Others().ContainsByPredicate([Shown](const FCataclysmOtherLook* Other) { return Other->bBeginsAnewToResize && Other->End(*Shown); }))
		{
			Rest.Add(One);
		}
	}
	// ONE THAT BEGINS ANEW TAKES THE REST WITH IT: whoever holds them begins all of them again, and only once none is seen any more. Pall of
	// Ending's mist stayed otherwise, and its grey floor never came back.
	if (Rest.Num() < Lasting.Num())
	{
		EndLasting(Rest);
		return;
	}
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		AActor* const Shown = Cast<AActor>(One.Get());
		if (USceneComponent* const Its = Shown ? Shown->GetRootComponent() : Cast<USceneComponent>(One.Get()))
		{
			Its->SetRelativeScale3D(Its->GetRelativeScale3D() * Times);
		}
	}
}

void FCataclysmSkillVisuals::MoveStanding(const TArray<TWeakObjectPtr<UObject>>& Lasting, const FVector& At)
{
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		AActor* const Shown = Cast<AActor>(One.Get());
		if (ACataclysmModelLook* const Models = Cast<ACataclysmModelLook>(Shown))
		{
			// IT KEEPS TO THE FLOOR UNDER THE NEW PLACE when it lies on one.
			Models->MoveTo(At);
		}
		else if (USceneComponent* const Its = Shown ? Shown->GetRootComponent() : Cast<USceneComponent>(One.Get()))
		{
			Its->SetWorldLocation(At);
		}
	}
}

bool FCataclysmSkillVisuals::HasRoomFor(FName SkillRow, ECataclysmVisualMoment Moment)
{
	using namespace CataclysmSkillVisualsFile;
	if (TestAnswer)
	{
		return !TestAnswer->bNoRoom;
	}
	for (const FCataclysmSkillVisual* Row : RowsOf(SkillRow))
	{
		const TArray<FPlaying>* const Now = Row->Moment == Moment ? Playing().Find(FName(Row->Path)) : nullptr;
		if (Now && Now->FilterByPredicate([](const FPlaying& One) { return One.Effect.IsValid() && One.Effect->IsActive(); }).Num() >= Row->MostAtOnce)
		{
			return false;
		}
	}
	return true;
}

void FCataclysmSkillVisuals::SetStrength(const TArray<TWeakObjectPtr<UObject>>& Lasting, float Strength)
{
	using namespace CataclysmSkillVisualsFile;
	const float Full = FMath::Clamp(Strength, 0.0f, 1.0f);
	if (TestAnswer)
	{
		TestAnswer->Strengths.Add(Full);
	}
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		if (UNiagaraComponent* const Component = Cast<UNiagaraComponent>(One.Get()))
		{
			Component->SetVariableFloat(StrengthParameter, Full);
		}
		else if (AActor* const Shown = Cast<AActor>(One.Get()))
		{
			for (const FCataclysmOtherLook* Other : Others())
			{
				if (Other->SetStrength)
				{
					Other->SetStrength(*Shown, Full);
				}
			}
		}
	}
}

float FCataclysmSkillVisuals::StrengthOfACount(int32 Count, int32 Half)
{
	const float Counted = static_cast<float>(FMath::Max(Count, 0));
	return Counted / (Counted + static_cast<float>(FMath::Max(Half, 1)));
}

bool FCataclysmSkillVisuals::AnyBegan(const TArray<TWeakObjectPtr<UObject>>& Lasting)
{
	return CataclysmSkillVisualsFile::TestAnswer
		|| Lasting.ContainsByPredicate([](const TWeakObjectPtr<UObject>& One) { return One.IsValid(); });
}

float FCataclysmSkillVisuals::BounceStrength(int32 Bounces)
{
	using namespace CataclysmSkillVisualsFile;
	if (Bounces < 0)
	{
		return 1.0f;
	}
	return static_cast<float>(FMath::Clamp(Bounces, 0, MostBouncesSeen)) / static_cast<float>(MostBouncesSeen);
}

float FCataclysmSkillVisuals::BounceTimesAsLarge(int32 Bounces)
{
	return 1.0f + 0.6f * BounceStrength(FMath::Max(Bounces, 0));
}

void FCataclysmSkillVisuals::StretchBetween(const TArray<TWeakObjectPtr<UObject>>& Lasting, const TArray<float>& ScaleForACm,
											const FVector& From, const FVector& To)
{
	if (CataclysmSkillVisualsFile::TestAnswer)
	{
		CataclysmSkillVisualsFile::TestAnswer->Followed.Emplace(From, To);
	}
	const FVector Way = To - From;
	const float LengthCm = FMath::Max(static_cast<float>(Way.Size()), ShortestLineCm);
	// NOT FLAT, unlike a strike's line: one end may stand on a stair above the other.
	const FRotator Along = Way.IsNearlyZero() ? FRotator::ZeroRotator : Way.Rotation();
	for (int32 Index = 0; Index < Lasting.Num(); ++Index)
	{
		if (USceneComponent* const Effect = Cast<USceneComponent>(Lasting[Index].Get()))
		{
			Effect->SetWorldTransform(FTransform(Along, From, FVector(LengthCm * ScaleForACm[Index])));
		}
		else if (AActor* const Shown = Cast<AActor>(Lasting[Index].Get()))
		{
			Shown->SetActorTransform(FTransform(Along, From, FVector(LengthCm * ScaleForACm[Index])));
		}
	}
}

bool FCataclysmLineBetween::Begin(const AActor& User, FName SkillRow, FName DamageType, const FVector& From, const FVector& To, float Taut)
{
	if (HasBegun())
	{
		return true;
	}
	End();
	const float LengthCm = static_cast<float>(FVector::Dist2D(From, To));
	if (LengthCm < FCataclysmSkillVisuals::ShortestLineCm || !FCataclysmSkillVisuals::HasFor(SkillRow, ECataclysmVisualMoment::Between)
		|| !FCataclysmSkillVisuals::HasRoomFor(SkillRow, ECataclysmVisualMoment::Between))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = From;
	Place.Toward = To;
	Place.Strength = FMath::Clamp(Taut, 0.0f, 1.0f);
	Lasting = FCataclysmSkillVisuals::BeginStanding(User, SkillRow, DamageType, ECataclysmVisualMoment::Between, Place);
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		const USceneComponent* const Effect = Cast<USceneComponent>(One.Get());
		const AActor* const Shown = Cast<AActor>(One.Get());
		const float Scale = static_cast<float>(Effect ? Effect->GetComponentScale().X : Shown ? Shown->GetActorScale3D().X : 1.0);
		ScaleForACm.Add(Scale / LengthCm);
	}
	LastTaut = Place.Strength;
	bHasBegun = true;
	return HasBegun();
}

void FCataclysmLineBetween::Follow(const FVector& From, const FVector& To, float Taut)
{
	if (!bHasBegun)
	{
		return;
	}
	FCataclysmSkillVisuals::StretchBetween(Lasting, ScaleForACm, From, To);
	// A FIFTIETH IS NOT SEEN, and this is asked in every frame.
	const float Now = FMath::Clamp(Taut, 0.0f, 1.0f);
	if (FMath::Abs(Now - LastTaut) > 0.02f)
	{
		LastTaut = Now;
		FCataclysmSkillVisuals::SetStrength(Lasting, Now);
	}
}

void FCataclysmLineBetween::End()
{
	FCataclysmSkillVisuals::EndLasting(Lasting);
	ScaleForACm.Reset();
	LastTaut = -1.0f;
	bHasBegun = false;
}

void FCataclysmSkillVisuals::EndLasting(TArray<TWeakObjectPtr<UObject>>& Lasting)
{
	for (const TWeakObjectPtr<UObject>& One : Lasting)
	{
		if (UFXSystemComponent* Component = Cast<UFXSystemComponent>(One.Get()))
		{
			// NOT DESTROYED: what is already in the air fades, and the component goes by itself afterwards.
			Component->Deactivate();
		}
		else if (AActor* Shown = Cast<AActor>(One.Get()))
		{
			for (const FCataclysmOtherLook* Other : CataclysmSkillVisualsFile::Others())
			{
				if (Other->End(*Shown))
				{
					break;
				}
			}
		}
	}
	Lasting.Reset();
}

FCataclysmSkillVisuals::FScopedTestAnswer::FScopedTestAnswer(bool bEveryEffectLoads)
{
	CataclysmSkillVisualsFile::TestAnswer = this;
	CataclysmSkillVisualsFile::bTestAnswerLoads = bEveryEffectLoads;
}

FCataclysmSkillVisuals::FScopedTestAnswer::~FScopedTestAnswer()
{
	CataclysmSkillVisualsFile::TestAnswer = nullptr;
}
