// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSwingBand.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Cataclysm.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace CataclysmSwingBandFile
{
#define CATACLYSM_SWING_BAND(Name, Clip, BeginsAt, EndsAt, LengthCm, FromDeg, TurnsDeg, ...) \
	{TEXT(#Name), TEXT(Clip), BeginsAt, EndsAt, LengthCm, FromDeg, TurnsDeg, {__VA_ARGS__}},
	constexpr FCataclysmSwingBand Bands[] = {
#include "AbilitySystem/CataclysmSwingBandNumbers.inl"
	};
#undef CATACLYSM_SWING_BAND

	constexpr const TCHAR* WarSwordDust = TEXT("/Game/Effects/Systems/Skills/NS_War_Sword_Dust.NS_War_Sword_Dust");

	/** WAR'S SWORD, a cut from the right and one back from the left: steel light and grey matter torn along the path, and grey flecks off it.
	 *  The heights are where each band runs in the last part of its turn, which the flecks fly off (`tools/tests/test_swing_bands.py` compares
	 *  them with the strips); the dust, which begins earlier where the band is higher, is made that much higher itself. */
	constexpr FCataclysmSwingLook Looks[] = {
		{TEXT("War_Sword_Basic"), TEXT("Sword_CutRight"), TEXT("/Game/Effects/Meshes/SM_Swing_Sword_CutRight.SM_Swing_Sword_CutRight"),
		 TEXT("/Game/Effects/Materials/MI_Swing_War_Sword_CutRight.MI_Swing_War_Sword_CutRight"), WarSwordDust, 118.0f, false},
		{TEXT("War_Sword_Basic"), TEXT("Sword_CutLeft"), TEXT("/Game/Effects/Meshes/SM_Swing_Sword_CutLeft.SM_Swing_Sword_CutLeft"),
		 TEXT("/Game/Effects/Materials/MI_Swing_War_Sword_CutLeft.MI_Swing_War_Sword_CutLeft"), WarSwordDust, 115.0f, true},
	};

	TAutoConsoleVariable<int32> CVarSwingBand(TEXT("Cataclysm.SwingBand"), 1,
											  TEXT("1 shows the band of a weapon's swing and what flies off it, 0 shows neither: for measuring what they cost."));
}

TConstArrayView<FCataclysmSwingBand> FCataclysmSwingBand::All()
{
	return MakeArrayView(CataclysmSwingBandFile::Bands);
}

const FCataclysmSwingBand* FCataclysmSwingBand::Named(const TCHAR* Name)
{
	return All().FindByPredicate([Name](const FCataclysmSwingBand& Band) { return FCString::Strcmp(Band.Name, Name) == 0; });
}

float FCataclysmSwingBand::ShareAt(float Seconds) const
{
	const float At = FMath::Clamp(Seconds / (EndsAt - BeginsAt), 0.0f, 1.0f) * Steps;
	const int32 Low = FMath::Min(FMath::FloorToInt32(At), Steps - 1);
	return FMath::Lerp(Share[Low], Share[Low + 1], At - Low);
}

float FCataclysmSwingBand::SecondsAtShare(float OfTheTurn) const
{
	const float Step = (EndsAt - BeginsAt) / Steps;
	for (int32 Low = 0; Low < Steps; ++Low)
	{
		if (OfTheTurn <= Share[Low + 1])
		{
			// A STEP IN WHICH THE TIP DID NOT TURN has no place between its ends: its beginning is taken.
			const float Turned = Share[Low + 1] - Share[Low];
			return Step * (Low + (Turned > UE_SMALL_NUMBER ? FMath::Clamp((OfTheTurn - Share[Low]) / Turned, 0.0f, 1.0f) : 0.0f));
		}
	}
	return EndsAt - BeginsAt;
}

float FCataclysmSwingBand::ShareOfTip(const FVector& TipOnStrip) const
{
	// THE STRIP'S OWN SPACE IS THE BODY'S: +Y ahead, +X the left. Degrees to the left of straight ahead, as `tools/swing_bands.py` counts.
	const float Degrees = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(TipOnStrip.X, TipOnStrip.Y)));
	// FROM THE TURN'S MIDDLE, so that neither end lies at the jump from 180 to -180.
	return 0.5f + FMath::FindDeltaAngleDegrees(FromDeg + 0.5f * TurnsDeg, Degrees) / TurnsDeg;
}

float FCataclysmSwingBand::FrontAfter(float Before, float ClipSeconds, float Seen) const
{
	if (ClipSeconds < BeginsAt)
	{
		return Before;
	}
	const float ByTheClip = ShareAt(ClipSeconds - BeginsAt);
	const float Now = Seen >= 0.0f ? FMath::Min(Seen, ByTheClip + LeadsTheClipAtMost) : ByTheClip;
	return FMath::Clamp(FMath::Max(Before, Now), 0.0f, 1.0f);
}

float FCataclysmSwingBand::SecondsAfter(float Before, float ClipSeconds, float DeltaSeconds, float Front) const
{
	const float Fast = EndsAt - BeginsAt;
	// UNTIL THE BLADE HAS PASSED: the time at which the clip's own tip is where the front is. In the picture in which the clip goes past
	// the fast part's end the band is at that end, whatever the front has reached: it lies in the world from then on.
	if (ClipSeconds >= 0.0f && Before < Fast)
	{
		return ClipSeconds >= EndsAt ? Fast : FMath::Max(Before, FMath::Min(SecondsAtShare(Front), Fast));
	}
	return Before + FMath::Max(DeltaSeconds, 0.0f);
}

namespace CataclysmSwingBandFile
{
	/**
	 * Whether a clip that is blending out was BROKEN OFF and is not just ending by itself. The engine keeps that word to itself
	 * (`FAnimMontageInstance::bInterrupted` is private), so it is read from what a clip's own blend-out is: begun when as much real
	 * time is left of the clip as it takes (`FAnimMontageInstance::Advance`: `Stop(FAlphaBlend(Montage->BlendOut, PlayTimeToEnd))`), so
	 * it never ends before its clip. One that would, by more than this slack, was stopped from outside: a roll and the next clip in
	 * the slot blend out in a tenth of a second. A stop with a blend as long as what is left of the clip is not told from the clip's
	 * own end, and the body then shows the swing no shorter than if it had ended by itself.
	 */
	constexpr float EndsBeforeItsClipBySeconds = 0.005f;

	bool WasBrokenOff(const FAnimMontageInstance& Runs)
	{
		const UAnimMontage* const Clip = Runs.Montage;
		if (!Clip || !Runs.IsStopped())
		{
			return !Clip;
		}
		const float LeftOfTheClip = (Clip->GetPlayLength() - Runs.GetPosition()) / FMath::Max(FMath::Abs(Runs.GetPlayRate()), UE_KINDA_SMALL_NUMBER);
		return Runs.GetBlendTime() + EndsBeforeItsClipBySeconds < LeftOfTheClip;
	}
}

TConstArrayView<FCataclysmSwingLook> FCataclysmSwingLook::All()
{
	return MakeArrayView(CataclysmSwingBandFile::Looks);
}

const FCataclysmSwingLook* FCataclysmSwingLook::Find(FName SkillRow, const TCHAR* ClipPath)
{
	if (!ClipPath)
	{
		return nullptr;
	}
	return All().FindByPredicate([SkillRow, ClipPath](const FCataclysmSwingLook& Look) {
		const FCataclysmSwingBand* const Band = FCataclysmSwingBand::Named(Look.Band);
		return Band && SkillRow == FName(Look.SkillRow) && FCString::Stricmp(Band->Clip, ClipPath) == 0;
	});
}

bool FCataclysmSwingLook::HasFor(FName SkillRow)
{
	return All().ContainsByPredicate([SkillRow](const FCataclysmSwingLook& Look) { return SkillRow == FName(Look.SkillRow); });
}

TArray<FString> FCataclysmSwingLook::FilesOf(FName SkillRow)
{
	TArray<FString> Files;
	for (const FCataclysmSwingLook& Look : All())
	{
		if (SkillRow == FName(Look.SkillRow))
		{
			Files.AddUnique(Look.Strip);
			Files.AddUnique(Look.Material);
			Files.AddUnique(Look.Flecks);
		}
	}
	return Files;
}

UCataclysmSwingBandComponent::UCataclysmSwingBandComponent()
{
	// IT TICKS ONLY WHILE IT IS SEEN, a third of a second for each blow.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// SOMETHING SEEN AND NOTHING ELSE: it touches nothing, throws no shadow, takes no decal and is in no lighting but its own.
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	bReceivesDecals = false;
	bAffectDynamicIndirectLighting = false;
	bAffectDistanceFieldLighting = false;
	bVisibleInRayTracing = false;
	bUseAsOccluder = false;
	SetVisibility(false);
}

FVector UCataclysmSwingBandComponent::TipOf(const FBox& Model, const FTransform& InTheHand)
{
	// WHERE THE HAND HOLDS IT, in the model's own space: the socket is the weapon component's parent, so its own nought brought back.
	const FVector Grip = InTheHand.InverseTransformPosition(FVector::ZeroVector);
	const FVector Size = Model.GetSize();
	const int32 Long = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : Size.Y >= Size.Z ? 1 : 2;
	FVector Low = Model.GetCenter();
	FVector High = Low;
	Low[Long] = Model.Min[Long];
	High[Long] = Model.Max[Long];
	return FVector::DistSquared(Low, Grip) > FVector::DistSquared(High, Grip) ? Low : High;
}

bool UCataclysmSwingBandComponent::Begin(FName SkillRow, const TCHAR* ClipPath, USkeletalMeshComponent* Body, const UAnimMontage* Montage, bool bLeft,
											const USceneComponent* Weapon, const FVector& TipOnWeapon)
{
	const FCataclysmSwingLook* const Found =
		CataclysmSwingBandFile::CVarSwingBand.GetValueOnGameThread() != 0 ? FCataclysmSwingLook::Find(SkillRow, ClipPath) : nullptr;
	const FCataclysmSwingBand* const Its = Found ? FCataclysmSwingBand::Named(Found->Band) : nullptr;
	// WHAT IS NOT LOADED YET IS NOT WAITED FOR: this swing then shows no band, and the files come for the next.
	UStaticMesh* const Strip = Its ? FCataclysmReadyAssets::Get<UStaticMesh>(Found->Strip) : nullptr;
	UMaterialInterface* const Wears = Its ? FCataclysmReadyAssets::Get<UMaterialInterface>(Found->Material) : nullptr;
	if (!Strip || !Wears || !Body || !Montage)
	{
		return false;
	}
	Band = Its;
	Look = Found;
	bFlecksThrown = false;
	bBrokenOff = false;
	ThrownFlecks.Reset();
	OnBody = Body;
	Playing = Montage;
	Blade = Weapon;
	TipOnBlade = TipOnWeapon;
	Seconds = 0.0f;
	Front = 0.0f;
	SeenLed = 0.0f;
	SeenLagged = 0.0f;
	TipsRead = 0;
	bLiesInTheWorld = false;
	if (GetStaticMesh() != Strip)
	{
		SetStaticMesh(Strip);
	}
	if (GetMaterial(0) != Wears)
	{
		SetMaterial(0, Wears);
	}
	// IN THE BODY'S OWN SPACE, where the strip was measured. The left hand's blow is the same clip with the pose mirrored.
	SetAbsolute(false, false, false);
	if (GetAttachParent() != Body)
	{
		AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
	// THE FIGURE'S SIZE NEEDS NO WORD HERE: the strip hangs on the body's mesh, and a body of another height is that mesh scaled, so the
	// strip, its radius and its height are scaled with it. The tip is read in the strip's own space, so `ReadFromCm` follows it too. A
	// scale given here as well would count the size twice.
	SetRelativeTransform(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(bLeft ? -1.0 : 1.0, 1.0, 1.0)));
	SetTranslucentSortPriority(SortsAt);
	// AFTER THE BODY, whose tick moves the clip on: the front is then where the blade is in the same picture.
	AddTickPrerequisiteComponent(Body);
	SetCustomPrimitiveDataFloat(MomentIndex, Its->CellShownAt(0.0f));
	SetCustomPrimitiveDataFloat(StrengthIndex, 1.0f);
	SetCustomPrimitiveDataFloat(FrontIndex, 0.0f);
	if (Weapon && Weapon->GetAttachParent())
	{
		// HOW FAR THE WEAPON REACHES FROM THE HAND, as the game has it: the strips were measured with a figure of `tools/swing_bands.py`
		// (`blade_cm`), and the film of 2026-12-31 showed the Sword about 12 cm longer than that. Said once for each length.
		static float LastSaid = -1.0f;
		const float Reaches = static_cast<float>(FVector::Dist(Weapon->GetComponentTransform().TransformPosition(TipOnWeapon),
																  Weapon->GetAttachParent()->GetSocketLocation(Weapon->GetAttachSocketName())));
		if (!FMath::IsNearlyEqual(Reaches, LastSaid, 0.05f))
		{
			LastSaid = Reaches;
			UE_LOG(LogCataclysm, Log, TEXT("Swing band %s: the weapon's tip is %.1f cm from the hand that holds it."), Its->Name, Reaches);
		}
	}
	SetVisibility(true);
	SetComponentTickEnabled(true);
	return true;
}

float UCataclysmSwingBandComponent::SeenShare() const
{
	const USceneComponent* const Weapon = Blade.Get();
	if (!Band || !Weapon)
	{
		return -1.0f;
	}
	// IN THE STRIP'S OWN SPACE, which is the body's, mirrored for the left hand and scaled as the body's mesh is.
	const FVector Tip = GetComponentTransform().InverseTransformPosition(Weapon->GetComponentTransform().TransformPosition(TipOnBlade));
	return Tip.Size2D() >= FCataclysmSwingBand::ReadFromCm ? Band->ShareOfTip(Tip) : -1.0f;
}

void UCataclysmSwingBandComponent::Advance(float ClipSeconds, float DeltaSeconds)
{
	// ONLY WHILE IT IS ON THE BODY: once it lies in the world its front stays, and the strip's own space is the body's no longer.
	AdvanceSeeing(ClipSeconds, DeltaSeconds, bLiesInTheWorld ? -1.0f : SeenShare());
}

void UCataclysmSwingBandComponent::AdvanceSeeing(float ClipSeconds, float DeltaSeconds, float Seen)
{
	if (!Band)
	{
		return;
	}
	if (ClipSeconds < 0.0f && Seconds <= 0.0f)
	{
		// BROKEN OFF IN ITS WIND-UP, by a roll, another clip or death, before the blade was fast: no blow was struck and nothing of the band
		// was drawn, so nothing flies off it either. Its time must not begin by the world's seconds here, or flecks and dust appear
		// beside a player who dodged.
		End();
		return;
	}
	if (!bLiesInTheWorld)
	{
		Front = Band->FrontAfter(Front, ClipSeconds, Seen);
		if (Seen >= 0.0f && ClipSeconds >= Band->BeginsAt && ClipSeconds < Band->EndsAt)
		{
			// HOW FAR THE SEEN TIP IS FROM THE CLIP'S OWN, for the line said when the band ends.
			const float ByTheClip = Band->ShareAt(ClipSeconds - Band->BeginsAt);
			SeenLed = FMath::Max(SeenLed, Seen - ByTheClip);
			SeenLagged = FMath::Max(SeenLagged, ByTheClip - Seen);
			++TipsRead;
		}
	}
	Seconds = Band->SecondsAfter(Seconds, ClipSeconds, DeltaSeconds, Front);
	if (Seconds >= FCataclysmSwingBand::LastsSeconds)
	{
		End();
		return;
	}
	if (!bLiesInTheWorld && Seconds >= Band->EndsAt - Band->BeginsAt)
	{
		// THE BLADE HAS PASSED. What thins now hangs where it was, as matter does, and does not turn with whoever struck.
		const FTransform Where = GetComponentTransform();
		SetAbsolute(true, true, true);
		SetWorldTransform(Where);
		bLiesInTheWorld = true;
	}
	SetCustomPrimitiveDataFloat(MomentIndex, Band->CellShownAt(Seconds));
	SetCustomPrimitiveDataFloat(FrontIndex, Front);
	if (!bFlecksThrown && Seconds >= FCataclysmSwingBand::FlecksAfterSeconds)
	{
		ThrowTheFlecks();
	}
}

void UCataclysmSwingBandComponent::ThrowTheFlecks()
{
	bFlecksThrown = true;
	UNiagaraSystem* const Flecks = Look ? FCataclysmReadyAssets::Get<UNiagaraSystem>(Look->Flecks) : nullptr;
	if (!Flecks)
	{
		return;
	}
	// ON THE STRIP, so they are where the band is and lie in the world with it. THE EFFECT IS MADE IN THE BAND'S OWN TURN: its +X points
	// where the tip is when the fast part begins, and the tip turns toward its -Y. The strip's own +X is the body's left and its +Y ahead,
	// and `FromDeg` counts to the left of ahead. FOR THE CUT FROM THE LEFT, whose tip turns the other way, the sides change places; nothing
	// is turned over.
	ThrownFlecks = Flecks;
	FlecksAt = FVector(0.0, 0.0, Look->FlecksHighCm);
	FlecksScale = FVector(1.0, Look->bFromTheLeft ? -1.0 : 1.0, 1.0);
	FlecksYaw = 90.0f - (Band ? Band->FromDeg : 0.0f);
	UNiagaraComponent* const Thrown =
		UNiagaraFunctionLibrary::SpawnSystemAttached(Flecks, this, NAME_None, FlecksAt, FRotator(0.0, FlecksYaw, 0.0), FlecksScale,
													 EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, ENCPoolMethod::None,
													 /*bAutoActivate=*/true);
	if (Thrown)
	{
		// ITS DUST LIES UNDER THE SLIVERS: one step before the strip among what is seen through.
		Thrown->SetTranslucentSortPriority(DustSortsAt);
	}
}

const UNiagaraSystem* UCataclysmSwingBandComponent::FlecksThrown() const
{
	return ThrownFlecks.Get();
}

void UCataclysmSwingBandComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const USkeletalMeshComponent* const Body = OnBody.Get();
	const UAnimInstance* const Moves = Body ? Body->GetAnimInstance() : nullptr;
	const UAnimMontage* const Montage = Playing.Get();
	// THE CLIP'S INSTANCE ITSELF IS ASKED, and not whether the clip "plays" (2026-12-31). The engine begins a clip's own blend-out
	// `AttackBlendOutSeconds` of REAL time before its end, and from then `Montage_IsPlaying` and `Montage_GetPosition` answer as if it
	// were over, though it runs on to its end. At a raised attack speed that moment lies before the blade has passed (from about 2.3
	// attacks a second) or before it is fast at all (from 3), and the band stopped short or was not seen. Every swing has a montage of
	// its own (`PlaySlotAnimationAsDynamicMontage`), so this is this swing's instance.
	const FAnimMontageInstance* const Runs = Moves && Montage ? Moves->GetInstanceForMontage(Montage) : nullptr;
	// THE CLIP THAT WAS BROKEN OFF, by a roll or by the next attack, counts no longer, and never again: what is drawn of the band goes
	// on thinning.
	bBrokenOff = bBrokenOff || !Runs || CataclysmSwingBandFile::WasBrokenOff(*Runs);
	Advance(bBrokenOff ? -1.0f : Runs->GetPosition(), DeltaTime);
}

void UCataclysmSwingBandComponent::End()
{
	if (USkeletalMeshComponent* const Body = OnBody.Get())
	{
		RemoveTickPrerequisiteComponent(Body);
	}
	// WHAT THE TIP DID AGAINST ITS CLIP, said for the first swings of a run only: a film is read for it, and play is not filled with it.
	static int32 Said = 0;
	if (Band && TipsRead > 0 && Said < 24)
	{
		++Said;
		UE_LOG(LogCataclysm, Log, TEXT("Swing band %s: its tip was read in %d pictures; seen at most %.0f degrees ahead of the clip's and %.0f behind; front %.2f."),
			   Band->Name, TipsRead, SeenLed * FMath::Abs(Band->TurnsDeg), SeenLagged * FMath::Abs(Band->TurnsDeg), Front);
	}
	Band = nullptr;
	Look = nullptr;
	Blade.Reset();
	OnBody.Reset();
	Playing.Reset();
	SetComponentTickEnabled(false);
	SetVisibility(false);
}
