// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmVoidSpearLook.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmEmptyHand.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidSlime.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

namespace CataclysmVoidSpearLookFile
{
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;
	using EPart = ECataclysmBodyPart;
	using FIts = FCataclysmVoidSpearLook;

	/** By these a layer on a body is known. */
	const FName FarAway(TEXT("VoidSpearFarAway"));
	const FName OfTheCopy(TEXT("VoidSpearCopy"));
	const FName ThePoint(TEXT("VoidSpearPoint"));
	constexpr float Never = 1.0e9f;
	/** Under every other mark on the floor, the body of Feeding Dark too. */
	constexpr int32 UnderAllOthers = -12;

#if !UE_BUILD_SHIPPING
	/** FOR THE PICTURE RUN ALONE: Long Dark without its dark, to measure what that costs. */
	TAutoConsoleVariable<int32> LongDarkLeftOut(TEXT("Cataclysm.LongDarkLeftOut"), 0,
												TEXT("1 leaves the dark floor of the Void Spear's Long Dark out, 2 the outlines of the enemies in it too, to measure what they cost."));
#endif

	double RadiusOf(const AActor* Body)
	{
		return Body ? FMath::Max(20.0, static_cast<double>(Body->GetSimpleCollisionRadius())) : 34.0;
	}

	double HeightOf(const AActor* Body)
	{
		return Body ? FMath::Max(60.0, 2.0 * Body->GetSimpleCollisionHalfHeight()) : 180.0;
	}

	USkeletalMeshComponent* SkinOf(const AActor* Body)
	{
		const ACharacter* const Character = Cast<ACharacter>(Body);
		USkeletalMeshComponent* const Mesh = Character ? Character->GetMesh() : nullptr;
		return Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh : nullptr;
	}

	/** A part of the body: where it is and what to hang on. The body's middle where it has no such bone. */
	struct FOnBody
	{
		FVector At = FVector::ZeroVector;
		FCataclysmModelHold Holds;
	};
	FOnBody PartOf(const AActor& Body, EPart Part, bool bKeepsItsDirection)
	{
		FOnBody Its;
		USkeletalMeshComponent* const Skin = SkinOf(&Body);
		const FName Bone = Skin ? FCataclysmBodyBones::Find(Skin, Part) : NAME_None;
		Its.Holds.bKeepsItsDirection = bKeepsItsDirection;
		if (Bone.IsNone())
		{
			Its.At = FCataclysmBodySlide::SeenAt(Body);
			Its.Holds.On = FCataclysmBodySlide::HangsOn(Body);
			return Its;
		}
		Its.At = Skin->GetSocketLocation(Bone);
		Its.Holds.On = Skin;
		Its.Holds.Bone = Bone;
		return Its;
	}

	FCataclysmVoidFormAsk Form(EForm Which, const FVector& At, const FVector& Toward, double LengthCm, double SizeCm, float Seconds, float LateSeconds = 0.0f)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = Which;
		Ask.At = At;
		Ask.Toward = Toward;
		Ask.LengthCm = static_cast<float>(LengthCm);
		Ask.SizeCm = static_cast<float>(SizeCm);
		Ask.Seconds = Seconds;
		Ask.LateSeconds = LateSeconds;
		return Ask;
	}

	/** One of these, empty, at a place. */
	template <typename Kind>
	Kind* Spawned(const AActor& User, const FVector& At)
	{
		UWorld* const World = User.GetWorld();
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Always.ObjectFlags |= RF_Transient;
		return World ? World->SpawnActor<Kind>(At, FRotator::ZeroRotator, Always) : nullptr;
	}

	FLinearColor Violet()
	{
		FLinearColor Primary(0.485f, 0.188f, 0.913f);
		FLinearColor Secondary;
		UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary);
		return Primary;
	}

	double Now(const AActor& Any)
	{
		return Any.GetWorld()->GetTimeSeconds();
	}

	/** At most `MostOnEnemies` of a kind: the oldest closes. */
	enum class EKind : uint8
	{
		Tears,
		Threads,
		Throws,
		Count
	};
	void Keep(EKind Kind, ACataclysmModelLook* Made)
	{
		static TArray<TWeakObjectPtr<ACataclysmModelLook>> All[static_cast<int32>(EKind::Count)];
		if (!Made)
		{
			return;
		}
		TArray<TWeakObjectPtr<ACataclysmModelLook>>& Its = All[static_cast<int32>(Kind)];
		Its.RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return !One.IsValid() || One->IsEnding(); });
		while (Its.Num() >= FIts::MostOnEnemies)
		{
			Its[0]->Close();
			Its.RemoveAt(0);
		}
		Its.Add(Made);
	}

	// ---------------------------------------------------------------- Long Dark

	/** AT A HIT small arms come out of the dark floor and fling the enemy outward: out of a small flat stain where it stood, bent after it. */
	void TheDarkFlingsIt(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const AActor& Body = *Place.Body;
		const FVector Stood = Place.Toward;
		const FVector Out = (Body.GetActorLocation() - Stood).GetSafeNormal2D(UE_SMALL_NUMBER, (Stood - User.GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector));
		const double High = HeightOf(&Body);
		const double Round = RadiusOf(&Body);
		TArray<FCataclysmVoidFormAsk, TInlineAllocator<4>> Asks;
		Asks.Add(Form(EForm::Hole, Stood, Stood, /*flat*/ 0.0, FMath::Clamp(Round * 2.6, 70.0, 200.0), 0.75f));
		// NO TWO ALIKE AND NONE OPPOSITE ANOTHER: three that reach after what they threw.
		constexpr struct
		{
			double Degrees;
			double Long;
			double Thick;
			float Late;
		} Arms[] = {{-34.0, 0.75, 0.10, 0.0f}, {9.0, 0.95, 0.125, 0.02f}, {51.0, 0.62, 0.085, 0.05f}};
		for (const auto& One : Arms)
		{
			const FVector At = Stood - Out.RotateAngleAxis(One.Degrees, FVector::UpVector) * Round * 0.8;
			FCataclysmVoidFormAsk& Arm = Asks.Add_GetRef(
				Form(EForm::Arm, At, At + Out * 400.0, FMath::Clamp(High * One.Long, 70.0, 260.0), FMath::Clamp(High * One.Thick, 9.0, 34.0), 0.6f, One.Late));
			Arm.Bend = 1.5f;
		}
		Keep(EKind::Throws, FCataclysmVoidForms::Show(User, Asks));
	}

	// ---------------------------------------------------------------- Lance of Nothing

	/** THE TEAR OPENS WIDER AT EVERY ENEMY: a second one in the body, along the same line, as high as a third of it. */
	void ItOpensWider(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const FOnBody Chest = PartOf(*Place.Body, EPart::Chest, /*bKeepsItsDirection=*/true);
		const FVector CameFrom = Place.StruckFrom.Get(User.GetActorLocation());
		const FVector Along = (Chest.At - CameFrom).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector());
		const double High = HeightOf(Place.Body);
		const FVector At = Chest.At + FCataclysmVoidForms::TowardTheCamera(*User.GetWorld()) * RadiusOf(Place.Body) * 0.7;
		// THE LAST ONES ARE OPEN FOR LESS LONG, so that all of it is shut 0.9 seconds after the thrust, however far away they stand.
		constexpr double FliesCmASecond = 2600.0;
		const float Open = static_cast<float>(FMath::Clamp(0.86 - FVector::Dist2D(Chest.At, User.GetActorLocation()) / FliesCmASecond, 0.32, 0.5));
		const FCataclysmVoidFormAsk Tear =
			Form(EForm::Tear, At, At + Along * 100.0, FMath::Clamp(High * 1.15, 90.0, 380.0), FMath::Clamp(High * 0.42, 34.0, 150.0), Open);
		Keep(EKind::Tears, FCataclysmVoidForms::Show(User, MakeArrayView(&Tear, 1), Chest.Holds));
	}

	// ---------------------------------------------------------------- Vanishing Point

	/** FROM EVERYBODY IT DRAGS a bundle of threads to the point they are dragged to: where the user left, and with the enchantment where it came out. */
	void ThreadsIntoThePoint(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const ACataclysmVioletPoint* const Point = ACataclysmVioletPoint::Of(User, /*bOpens=*/Place.bDragsToItsArrival);
		// A COPY THAT USES IT has no point that opens: its threads end where the enemy does.
		const FVector To = Point && (!Place.bDragsToItsArrival || (!Place.bFromADevice && !Place.bFromACopy)) ? Point->PointAt() : Place.Toward;
		const FCataclysmVoidFormAsk Threads = Form(EForm::Threads, Place.At + FVector(0.0, 0.0, 15.0), To, 0.0, 9.0, 0.4f);
		Keep(EKind::Threads, FCataclysmVoidForms::Show(User, MakeArrayView(&Threads, 1)));
	}

	// ---------------------------------------------------------------- what the game asks

	struct FRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
	};
	TConstArrayView<FRow> Rows()
	{
		static const FRow All[] = {
			{FIts::SupportRow, EMoment::While},		 {FIts::SupportRow, EMoment::ThrownOut},	{FIts::HeavyRow, EMoment::Flight},	  {FIts::HeavyRow, EMoment::Hit},
			{FIts::HeavyRow, EMoment::FlightBack},	 {FIts::UltimateRow, EMoment::Readies},	{FIts::UltimateRow, EMoment::LeftBehind},
			{FIts::UltimateRow, EMoment::Recalled},	 {FIts::MovementRow, EMoment::Leave},	{FIts::MovementRow, EMoment::Arrive}, {FIts::MovementRow, EMoment::Dragged},
			{FIts::SpecialRow, EMoment::Flight},	 {FIts::SpecialRow, EMoment::Pinned},	{FIts::SpecialRow, EMoment::TornFree}};
		return All;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		return Rows().ContainsByPredicate([&](const FRow& One) { return SkillRow == FName(One.SkillRow) && (!Moment.IsSet() || *Moment == One.Moment); });
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		if (!Has(SkillRow, {}))
		{
			return {};
		}
		const auto Is = [SkillRow](const TCHAR* Row) { return SkillRow == FName(Row); };
		if (Is(FIts::SupportRow))
		{
			TArray<FString> Files = FCataclysmVoidForms::FilesOf({EForm::Hole, EForm::Arm});
			Files.Append({FIts::DarkMaterial, FIts::FarEdgeMaterial});
			return Files;
		}
		if (Is(FIts::HeavyRow))
		{
			return FCataclysmVoidForms::FilesOf({EForm::Tear});
		}
		if (Is(FIts::UltimateRow))
		{
			TArray<FString> Files = FCataclysmVoidForms::FilesOf({EForm::Eye, EForm::Threads, EForm::Cloth});
			Files.Append({FIts::ColumnModel, FIts::ColumnMaterial, FIts::TurnsMaterial});
			return Files;
		}
		if (Is(FIts::MovementRow))
		{
			TArray<FString> Files = FCataclysmVoidForms::FilesOf({EForm::Threads, EForm::Ball, EForm::Lens});
			Files.Append({FCataclysmVoidSlime::Material, FIts::FarEdgeMaterial});
			return Files;
		}
		TArray<FString> Files = FCataclysmVoidForms::FilesOf({EForm::Arm, EForm::Tear});
		Files.Append({FIts::HooksModel, FIts::BoneMaterial});
		return Files;
	}

	bool IsTheUsersOwn(const FCataclysmVisualPlace& Place)
	{
		return !Place.bFromADevice && !Place.bFromACopy;
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (!User.GetWorld() || !Has(SkillRow, Moment))
		{
			return;
		}
		const bool bHasABody = IsValid(Place.Body);
		switch (Moment)
		{
		case EMoment::ThrownOut:
			if (bHasABody)
			{
				TheDarkFlingsIt(User, Place);
			}
			return;
		case EMoment::Hit:
			if (bHasABody)
			{
				ItOpensWider(User, Place);
			}
			return;
		case EMoment::Recalled:
			if (ACataclysmStandingAxis* const Its = ACataclysmStandingAxis::Of(User, Place.At))
			{
				Its->LosesItsSpear();
			}
			ACataclysmSpearOnItsWay::Begin(User, SkillRow, Place.At, /*bToTheHand=*/true, 0.0f, FIts::RecalledSeconds, IsTheUsersOwn(Place));
			return;
		case EMoment::Leave:
			if (IsTheUsersOwn(Place))
			{
				// A SECOND USE WHILE THE BODY IS STILL HIDDEN: a copy has only the parts that are seen.
				ACataclysmNotYetThere::IsSeenAgain(User);
			}
			ACataclysmVioletPoint::Begin(User, Place.At, IsTheUsersOwn(Place), /*bOpens=*/false);
			return;
		case EMoment::Arrive:
			if (IsTheUsersOwn(Place))
			{
				ACataclysmNotYetThere::IsSeenAgain(User);
				if (Place.bDragsToItsArrival)
				{
					// BEFORE THE BODY IS HIDDEN, or what comes out of the point has no head, no hair and no gear.
					ACataclysmVioletPoint::Begin(User, User.GetActorLocation(), /*bWithTheBody=*/true, /*bOpens=*/true);
				}
				ACataclysmNotYetThere::Begin(User);
			}
			return;
		case EMoment::Dragged:
			ThreadsIntoThePoint(User, Place);
			return;
		case EMoment::TornFree:
			if (bHasABody)
			{
				ACataclysmHookedSpear::FliesOn(User, Place.At, *const_cast<AActor*>(Place.Body));
			}
			return;
		default:
			return;
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		if (!User.GetWorld() || !Has(SkillRow, Moment))
		{
			return nullptr;
		}
		switch (Moment)
		{
		case EMoment::While:
			return IsTheUsersOwn(Place) ? ACataclysmLongDark::Begin(User) : nullptr;
		case EMoment::Flight:
			if (!On)
			{
				return nullptr;
			}
			if (SkillRow == FName(FIts::HeavyRow))
			{
				return ACataclysmLanceTear::Begin(User, *On, /*bTurnsOver=*/false);
			}
			return ACataclysmHookedSpear::FliesWith(User, *On, IsTheUsersOwn(Place));
		case EMoment::FlightBack:
			return On ? ACataclysmLanceTear::Begin(User, *On, /*bTurnsOver=*/true) : nullptr;
		case EMoment::Readies:
			return ACataclysmSpearOnItsWay::Begin(User, SkillRow, Place.At, /*bToTheHand=*/false, FMath::Max(0.0f, Place.Seconds - FIts::ThrownSeconds),
												  FMath::Min(Place.Seconds, FIts::ThrownSeconds), IsTheUsersOwn(Place));
		case EMoment::LeftBehind:
			return ACataclysmStandingAxis::Begin(User, Place.At, Place.RadiusCm, IsTheUsersOwn(Place));
		case EMoment::Pinned:
			return IsValid(Place.Body) && Place.Body != &User ? ACataclysmHookedSpear::SticksIn(User, *const_cast<AActor*>(Place.Body), Place.At + (Place.Toward - Place.At) * 200.0, IsTheUsersOwn(Place))
															  : nullptr;
		default:
			return nullptr;
		}
	}

	bool End(AActor& Shown)
	{
		const bool bMine = Shown.IsA<ACataclysmLanceTear>() || Shown.IsA<ACataclysmLooseSpear>() || Shown.IsA<ACataclysmLongDark>();
		if (bMine)
		{
			CastChecked<ACataclysmDaggerShown>(&Shown)->EndsSoon();
		}
		return bMine;
	}
}

const TCHAR* const FCataclysmVoidSpearLook::SupportRow = TEXT("Void_Spear_Support");
const TCHAR* const FCataclysmVoidSpearLook::HeavyRow = TEXT("Void_Spear_Heavy");
const TCHAR* const FCataclysmVoidSpearLook::UltimateRow = TEXT("Void_Spear_Ultimate");
const TCHAR* const FCataclysmVoidSpearLook::MovementRow = TEXT("Void_Spear_Movement");
const TCHAR* const FCataclysmVoidSpearLook::SpecialRow = TEXT("Void_Spear_Special");
const TCHAR* const FCataclysmVoidSpearLook::HooksModel = TEXT("/Game/Effects/Meshes/SM_Void_Hooks.SM_Void_Hooks");
const TCHAR* const FCataclysmVoidSpearLook::BoneMaterial = TEXT("/Game/Effects/Materials/M_Void_Bone.M_Void_Bone");
const TCHAR* const FCataclysmVoidSpearLook::ColumnModel = TEXT("/Game/Effects/Meshes/SM_Void_Column.SM_Void_Column");
const TCHAR* const FCataclysmVoidSpearLook::ColumnMaterial = TEXT("/Game/Effects/Materials/M_Void_Column.M_Void_Column");
const TCHAR* const FCataclysmVoidSpearLook::TurnsMaterial = TEXT("/Game/Effects/Materials/M_Void_Turns.M_Void_Turns");
const TCHAR* const FCataclysmVoidSpearLook::DarkMaterial = TEXT("/Game/Effects/Materials/M_Void_LongDark.M_Void_LongDark");
const TCHAR* const FCataclysmVoidSpearLook::FarEdgeMaterial = TEXT("/Game/Effects/Materials/M_Void_FarEdge.M_Void_FarEdge");
const TCHAR* const FCataclysmVoidSpearLook::PlainSpear = TEXT("/Game/Models/Weapons/Spear/SM_Weapon_Spear.SM_Weapon_Spear");

const FCataclysmOtherLook FCataclysmVoidSpearLook::Look = {&CataclysmVoidSpearLookFile::Has, &CataclysmVoidSpearLookFile::FilesOf, &CataclysmVoidSpearLookFile::Play,
														   &CataclysmVoidSpearLookFile::Begin, &CataclysmVoidSpearLookFile::End};

// ---------------------------------------------------------------- the lance

ACataclysmLanceTear::ACataclysmLanceTear()
{
	PrimaryActorTick.bCanEverTick = true;
	// AFTER THE SHOT HAS FLOWN and before it is drawn.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

ACataclysmLanceTear* ACataclysmLanceTear::Begin(const AActor& User, USceneComponent& Shot, bool bTurnsOver)
{
	using namespace CataclysmVoidSpearLookFile;
	ACataclysmLanceTear* const Made = Spawned<ACataclysmLanceTear>(User, Shot.GetComponentLocation());
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Shot = &Shot;
	Made->From = Made->To = Shot.GetComponentLocation();
	Made->BeganAt = Now(User);
	Made->bRolls = bTurnsOver;
	// ALONG THE WAY IT FLIES FROM THE START, though it is no longer than a hand yet: how it lies is never asked again.
	const FCataclysmVoidFormAsk Tear = Form(EForm::Tear, Made->From, Made->From + Shot.GetForwardVector() * 100.0, 20.0, FCataclysmVoidSpearLook::LanceWideCm, /*Seconds=*/0.0f);
	Made->Forms.Add(FCataclysmVoidForms::Show(User, MakeArrayView(&Tear, 1)));
	return Made;
}

void ACataclysmLanceTear::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Since = CataclysmVoidSpearLookFile::Now(*this) - BeganAt;
	if (const USceneComponent* const Its = Shot.Get())
	{
		To = Its->GetComponentLocation();
	}
	ACataclysmModelLook* const Tear = Forms.IsEmpty() ? nullptr : Forms[0].Get();
	if (Tear)
	{
		// ITS MIDDLE, AND AS LONG AS THE WAY SO FAR. Its first end stays where the shot left.
		Tear->MoveTo((From + To) * 0.5);
		Tear->SetLength(static_cast<float>(FMath::Max(20.0, FVector::Dist(From, To))));
		if (bRolls)
		{
			// IT TURNS OVER where it turned: half a turn about its own long way, in the first fifth of a second.
			constexpr float RollsSeconds = 0.2f;
			const float Left = 1.0f - FMath::SmoothStep(0.0f, RollsSeconds, static_cast<float>(Since));
			Tear->SetActorRotation(FQuat((To - From).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector), UE_PI * Left));
		}
	}
	// A WALL HAS STOPPED IT, it has struck its last, or it is as long as it may stay open.
	if (!bEnding && (!Shot.IsValid() || Since >= FCataclysmVoidSpearLook::LanceOpenSeconds || !ItsUserLives()))
	{
		EndsSoon();
	}
}

void ACataclysmLanceTear::EndsSoon()
{
	if (!bEnding)
	{
		Super::EndsSoon();
		// AS LONG AS THE FORM TAKES TO SHUT.
		SetLifeSpan(0.5f);
	}
}

// ---------------------------------------------------------------- a spear in nobody's hand

bool ACataclysmLooseSpear::TakesItsModel(const AActor& Whose, FName SkillRow, bool bWithHooks)
{
	const ACharacter* const Body = Cast<ACharacter>(&Whose);
	const UStaticMeshComponent* const Held = Body ? FCataclysmSkillBodies::WeaponInTheHand(*Body, SkillRow) : nullptr;
	UStaticMesh* const Model = Held && Held->GetStaticMesh() ? Held->GetStaticMesh().Get() : FCataclysmReadyAssets::Get<UStaticMesh>(FCataclysmVoidSpearLook::PlainSpear);
	Shaft = NewObject<UStaticMeshComponent>(this);
	Shaft->SetupAttachment(GetRootComponent());
	Shaft->SetUsingAbsoluteScale(true);
	Shaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shaft->SetCanEverAffectNavigation(false);
	Shaft->SetReceivesDecals(false);
	if (Model)
	{
		Shaft->SetStaticMesh(Model);
		for (int32 Slot = 0; Held && Slot < Held->GetNumMaterials(); ++Slot)
		{
			Shaft->SetMaterial(Slot, Held->GetMaterial(Slot));
		}
		// READ FROM THE MODEL: five spears differ in how long they are and what their heads are.
		const FBox Whole = Model->GetBoundingBox();
		End = !Held || FCataclysmSkillBodies::StrikingEndCm(*Held) >= 0.0f ? 1.0 : -1.0;
		Tip = FVector(Whole.GetCenter().X, Whole.GetCenter().Y, End > 0.0 ? Whole.Max.Z : Whole.Min.Z);
		Scale = Held ? Held->GetComponentScale() : FVector::OneVector;
		WholeCm = Whole.GetSize().Z * FMath::Abs(Scale.Z);
	}
	Shaft->RegisterComponent();
	if (UStaticMesh* const Barbs = bWithHooks ? FCataclysmReadyAssets::Get<UStaticMesh>(FCataclysmVoidSpearLook::HooksModel) : nullptr)
	{
		Hooks = NewObject<UStaticMeshComponent>(this);
		Hooks->SetStaticMesh(Barbs);
		Hooks->SetupAttachment(Shaft);
		Hooks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hooks->SetCanEverAffectNavigation(false);
		Hooks->SetReceivesDecals(false);
		// BEHIND THE HEAD, whatever that is, and pointing the way the point does.
		const double BehindCm = WholeCm * 0.24 / FMath::Max(FMath::Abs(Scale.Z), 0.01);
		Hooks->SetRelativeTransform(FTransform(FQuat::FindBetweenNormals(FVector::UpVector, FVector::UpVector * End), Tip - FVector::UpVector * End * BehindCm,
											   FVector::OneVector / Scale.GetAbs().ComponentMax(FVector(0.01))));
		Hooks->RegisterComponent();
	}
	return Model != nullptr;
}

void ACataclysmLooseSpear::PutThePointAt(const FVector& Point, const FVector& Way)
{
	const FQuat Turned = FQuat::FindBetweenNormals(FVector::UpVector * End, Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector));
	Shaft->SetWorldTransform(FTransform(Turned, Point - Turned.RotateVector(Tip * Scale), Scale));
}

FVector ACataclysmLooseSpear::PointNow() const
{
	return Shaft ? Shaft->GetComponentTransform().TransformPosition(Tip) : GetActorLocation();
}

void ACataclysmLooseSpear::EmptiesTheHandOf(const AActor& Whose, FName SkillRow) const
{
	const ACharacter* const Body = Cast<ACharacter>(&Whose);
	if (UStaticMeshComponent* const Held = Body ? FCataclysmSkillBodies::WeaponInTheHand(*Body, SkillRow) : nullptr)
	{
		FCataclysmEmptyHand::While(*Held, *this);
	}
}

void ACataclysmLooseSpear::EndPlay(const EEndPlayReason::Type Reason)
{
	FCataclysmEmptyHand::NoLonger(*this);
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- one that flies there and back

ACataclysmSpearOnItsWay::ACataclysmSpearOnItsWay()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

ACataclysmSpearOnItsWay* ACataclysmSpearOnItsWay::Begin(const AActor& User, FName SkillRow, const FVector& There, bool bToTheHand, float AfterSeconds, float Seconds, bool bIsTheHands)
{
	using namespace CataclysmVoidSpearLookFile;
	ACataclysmSpearOnItsWay* const Made = Spawned<ACataclysmSpearOnItsWay>(User, There);
	if (!Made || !Made->TakesItsModel(User, SkillRow, /*bWithHooks=*/false))
	{
		if (Made)
		{
			Made->Destroy();
		}
		return nullptr;
	}
	Made->User = &User;
	Made->Row = SkillRow;
	Made->There = There;
	Made->bBack = bToTheHand;
	Made->bHands = bIsTheHands;
	Made->BeganAt = Now(User) + AfterSeconds;
	Made->Within = FMath::Max(Seconds, 0.01f);
	Made->Shaft->SetVisibility(false);
	Made->SetLifeSpan(AfterSeconds + Made->Within + (bToTheHand ? 0.02f : 0.1f));
	Made->Tick(0.0f);
	return Made;
}

FVector ACataclysmSpearOnItsWay::HandOf() const
{
	const AActor* const Whose = User.Get();
	return Whose ? CataclysmVoidSpearLookFile::PartOf(*Whose, ECataclysmBodyPart::RightHand, /*bKeepsItsDirection=*/false).At : There;
}

void ACataclysmSpearOnItsWay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AActor* const Whose = User.Get();
	if (!Whose || !ItsUserLives())
	{
		Destroy();
		return;
	}
	const double Since = CataclysmVoidSpearLookFile::Now(*this) - BeganAt;
	if (Since < 0.0)
	{
		return;
	}
	if (!bFlies)
	{
		// IT LEAVES WHERE THE HAND IS AT THIS MOMENT.
		bFlies = true;
		Left = bBack ? There : HandOf();
		Shaft->SetVisibility(true);
		if (bHands)
		{
			EmptiesTheHandOf(*Whose, Row);
		}
	}
	const double Share = FMath::Clamp(Since / Within, 0.0, 1.0);
	const FVector Goal = bBack ? HandOf() : There;
	const FVector Way = (Goal - Left).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	// BACK IT COMES BUTT FIRST, as it is drawn by the threads that hang on its point; out it goes point first. What arrives is the hand's place on the shaft.
	const FVector At = FMath::Lerp(Left, Goal, bBack ? Share * Share : Share);
	PutThePointAt(bBack ? At - Way * WholeCm * 0.5 : At, bBack ? -Way : Way);
}

void ACataclysmSpearOnItsWay::EndsSoon()
{
	Destroy();
}

// ---------------------------------------------------------------- the spear with hooks

ACataclysmHookedSpear::ACataclysmHookedSpear()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

ACataclysmHookedSpear* ACataclysmHookedSpear::FliesWith(const AActor& User, USceneComponent& Shot, bool bIsTheHands)
{
	using namespace CataclysmVoidSpearLookFile;
	ACataclysmHookedSpear* const Made = Spawned<ACataclysmHookedSpear>(User, Shot.GetComponentLocation());
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Shot = &Shot;
	Made->bFlew = true;
	Made->bFromTheHand = bIsTheHands;
	Made->BeganAt = Now(User);
	Made->TakesItsModel(User, FName(FIts::SpecialRow), /*bWithHooks=*/true);
	Made->Way = Shot.GetForwardVector();
	Made->PutThePointAt(Shot.GetComponentLocation(), Made->Way);
	if (bIsTheHands)
	{
		Made->EmptiesTheHandOf(User, FName(FIts::SpecialRow));
	}
	return Made;
}

ACataclysmHookedSpear* ACataclysmHookedSpear::FliesOn(const AActor& User, const FVector& From, AActor& Next)
{
	using namespace CataclysmVoidSpearLookFile;
	// OUT OF THE DEAD ONE: what stuck in it is this one from now on, and its arms are left to fall.
	// THE ONE OF SEVERAL that is nearest to where the dead one lay.
	FVector Left = From;
	ACataclysmHookedSpear* Out = nullptr;
	for (TActorIterator<ACataclysmHookedSpear> It(User.GetWorld()); It; ++It)
	{
		if (It->User.Get() == &User && It->Struck.IsValid() && It->Struck.Get() != &Next && !It->bGoesOn
			&& (UCataclysmSkillEffects::IsDead(It->Struck.Get()) || FVector::DistSquared2D(It->PointNow(), From) < FMath::Square(250.0))
			&& (!Out || FVector::DistSquared2D(It->PointNow(), From) < FVector::DistSquared2D(Out->PointNow(), From)))
		{
			Out = *It;
		}
	}
	if (Out)
	{
		Left = Out->PointNow();
		Out->Shaft->SetVisibility(false, /*bPropagateToChildren=*/true);
		Out->EndsSoon();
	}
	ACataclysmHookedSpear* const Made = Spawned<ACataclysmHookedSpear>(User, Left);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Struck = &Next;
	Made->Left = Left;
	Made->bGoesOn = true;
	Made->BeganAt = Now(User);
	Made->TakesItsModel(User, FName(FIts::SpecialRow), /*bWithHooks=*/true);
	Made->SetLifeSpan(FIts::FliesOnSeconds + 0.02f);
	// WHAT IT TEARS OPEN AS IT LEAVES.
	const FVector Way = (Next.GetActorLocation() - Left).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FCataclysmVoidFormAsk Tear = Form(EForm::Tear, Left, Left + Way * 100.0, 95.0, 34.0, 0.4f);
	FCataclysmVoidForms::Show(User, MakeArrayView(&Tear, 1));
	Made->Tick(0.0f);
	return Made;
}

ACataclysmHookedSpear* ACataclysmHookedSpear::SticksIn(const AActor& User, AActor& Struck, const FVector& CameFrom, bool bIsTheHands)
{
	using namespace CataclysmVoidSpearLookFile;
	bool bIsOnItsWay = false;
	ACataclysmHookedSpear* FlewHere = nullptr;
	const auto FarFrom = [&Struck](const ACataclysmHookedSpear& One) { return FVector::DistSquared(One.PointNow(), Struck.GetActorLocation()); };
	TArray<ACataclysmHookedSpear*> InItAlready;
	for (TActorIterator<ACataclysmHookedSpear> It(User.GetWorld()); It; ++It)
	{
		if (It->User.Get() != &User || It->IsActorBeingDestroyed())
		{
			continue;
		}
		if (It->bGoesOn)
		{
			bIsOnItsWay |= It->Struck.Get() == &Struck;
		}
		else if (It->Struck.Get() == &Struck)
		{
			InItAlready.Add(*It);
		}
		else if (It->bFlew && FarFrom(**It) < FMath::Square(300.0 + Struck.GetSimpleCollisionRadius()) && (!FlewHere || FarFrom(**It) < FarFrom(*FlewHere)))
		{
			FlewHere = *It;
		}
	}
	// THE ONE THAT FLEW HERE IS THIS ONE NOW, and only that one: with more projectiles others are still on their way. Nobody has two in him.
	if (FlewHere && !bIsOnItsWay)
	{
		// WHOSE HAND THREW IT, that one knows: a figure's or a shadow's throw took nothing out of the user's.
		bIsTheHands &= FlewHere->bFromTheHand;
		FlewHere->Destroy();
	}
	for (ACataclysmHookedSpear* const One : InItAlready)
	{
		One->Destroy();
	}
	ACataclysmHookedSpear* const Made = Spawned<ACataclysmHookedSpear>(User, Struck.GetActorLocation());
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Struck = &Struck;
	Made->BeganAt = Now(User) + (bIsOnItsWay ? FIts::FliesOnSeconds : 0.0f);
	Made->bWaits = bIsOnItsWay;
	Made->TakesItsModel(User, FName(FIts::SpecialRow), /*bWithHooks=*/true);
	// NOT FOR ONE THAT HAS FLOWN ON: the hand has long swung again with the spear in it.
	if (bIsTheHands && !bIsOnItsWay)
	{
		Made->EmptiesTheHandOf(User, FName(FIts::SpecialRow));
	}
	// A FLAT THROW, its butt hanging up a little: seen from above a level shaft would lie on the floor for the eye.
	const FOnBody Chest = PartOf(Struck, EPart::Chest, /*bKeepsItsDirection=*/false);
	const FVector Level = (Chest.At - CameFrom).GetSafeNormal2D(UE_SMALL_NUMBER, -Struck.GetActorForwardVector());
	const double Round = RadiusOf(&Struck);
	const double High = HeightOf(&Struck);
	Made->Way = (Level - FVector::UpVector * 0.24).GetSafeNormal();
	Made->PutThePointAt(Chest.At + Made->Way * FMath::Min(30.0, Round * 0.8), Made->Way);
	if (Chest.Holds.On)
	{
		Made->Shaft->AttachToComponent(Chest.Holds.On, FAttachmentTransformRules::KeepWorldTransform, Chest.Holds.Bone);
	}
	if (Made->bWaits)
	{
		Made->Shaft->SetVisibility(false, /*bPropagateToChildren=*/true);
	}
	// ARMS GROW FROM ITS SHAFT AND WRAP IT. Two begin beside the shaft, a hand's width before the skin, and lie once and a third round the body; a third comes out of the
	// shaft further back and reaches down to the hip.
	const float Late = Made->bWaits ? FIts::FliesOnSeconds : 0.03f;
	const float Thick = static_cast<float>(FMath::Clamp(High * 0.088, 9.0, 40.0));
	const float Grips = static_cast<float>(Round * 0.62);
	const double FloorZ = Struck.GetActorLocation().Z - Struck.GetSimpleCollisionHalfHeight();
	TArray<FCataclysmVoidFormAsk, TInlineAllocator<2>> Round_;
	constexpr struct
	{
		double Degrees;
		double Lower;
		float Rises;
		float Thinner;
	} Loops[] = {{-16.0, 0.10, 0.10f, 1.0f}, {24.0, 0.24, 0.07f, 0.78f}};
	for (const auto& One : Loops)
	{
		const float Its = Thick * One.Thinner;
		const FVector Out = (-Level).RotateAngleAxis(One.Degrees, FVector::UpVector);
		FVector Middle = Chest.At;
		Middle.Z -= High * One.Lower;
		FCataclysmVoidFormAsk& Arm = Round_.Add_GetRef(
			Form(EForm::Arm, Middle + Out * FCataclysmVoidForms::GripsFromCm(Grips, Its), Middle, FMath::Max(High * One.Rises, 6.0), Its, /*Seconds=*/0.0f, Late + 0.05f * Round_.Num()));
		Arm.OverTheFloorCm = static_cast<float>(FMath::Max(5.0, Middle.Z - FloorZ));
		Arm.GripsCm = Grips;
		Arm.bGoesAlong = true;
	}
	FCataclysmModelHold Goes;
	Goes.On = FCataclysmBodySlide::HangsOn(Struck);
	Goes.bKeepsItsDirection = true;
	Made->Forms.Add(FCataclysmVoidForms::Show(User, Round_, Goes));
	const FVector OnTheShaft = Made->PointNow() - Made->Way * (FMath::Min(30.0, Round * 0.8) + Round + 30.0);
	const FVector Hip = PartOf(Struck, EPart::Hips, false).At + (Level ^ FVector::UpVector) * Round * 0.5;
	FCataclysmVoidFormAsk Reaches = Form(EForm::Arm, OnTheShaft, Hip, FVector::Dist(OnTheShaft, Hip) * 1.25, Thick * 0.8, /*Seconds=*/0.0f, Late + 0.08f);
	Reaches.bOutOfABody = true;
	Reaches.Bend = 1.3f;
	Made->Forms.Add(FCataclysmVoidForms::Show(User, MakeArrayView(&Reaches, 1), Goes));
	return Made;
}

void ACataclysmHookedSpear::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace CataclysmVoidSpearLookFile;
	const double T = Now(*this);
	if (bEnding)
	{
		// OUT OF IT, back the way it came, and thinner and thinner.
		const double Share = FMath::Clamp((T - EndsAt) / 0.3, 0.0, 1.0);
		FTransform Goes = Stood;
		Goes.AddToTranslation(-Way * 45.0 * Share);
		const double Thin = FMath::Max(1.0 - Share, 0.02);
		Goes.SetScale3D(Stood.GetScale3D() * FVector(Thin, Thin, 1.0));
		Shaft->SetWorldTransform(Goes);
		return;
	}
	if (bGoesOn)
	{
		const AActor* const Next = Struck.Get();
		if (!Next)
		{
			Destroy();
			return;
		}
		const FVector Goal = PartOf(*Next, EPart::Chest, false).At;
		PutThePointAt(FMath::Lerp(Left, Goal, FMath::Clamp((T - BeganAt) / FIts::FliesOnSeconds, 0.0, 1.0)), Goal - Left);
		return;
	}
	if (const USceneComponent* const Its = Shot.Get())
	{
		// A WALL TURNS NOTHING ROUND, but a glance does.
		Way = Its->GetForwardVector();
		PutThePointAt(Its->GetComponentLocation(), Way);
		return;
	}
	const AActor* const Whom = Struck.Get();
	if (!Whom || UCataclysmSkillEffects::IsDead(Whom) || !ItsUserLives())
	{
		// IT HAS STRUCK NOBODY, or whoever it held is dead.
		EndsSoon();
		return;
	}
	if (bWaits && T >= BeganAt)
	{
		bWaits = false;
		Shaft->SetVisibility(true, /*bPropagateToChildren=*/true);
	}
	Shaft->SetHiddenInGame(Whom->IsHidden(), /*bPropagateToChildren=*/true);
}

void ACataclysmHookedSpear::EndsSoon()
{
	if (bEnding)
	{
		return;
	}
	Super::EndsSoon();
	EndsAt = CataclysmVoidSpearLookFile::Now(*this);
	if (Shaft)
	{
		Shaft->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		Stood = Shaft->GetComponentTransform();
	}
	SetLifeSpan(0.5f);
}

// ---------------------------------------------------------------- the dark

ACataclysmLongDark::ACataclysmLongDark()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Dark = CreateDefaultSubobject<UDecalComponent>(TEXT("Dark"));
	Dark->SetupAttachment(GetRootComponent());
	// STRAIGHT DOWN, and turned by nobody.
	Dark->SetUsingAbsoluteRotation(true);
	Dark->SetUsingAbsoluteScale(true);
	Dark->SetWorldRotation(FRotator(-90.0, 0.0, 0.0));
	Dark->DecalSize = FVector(FCataclysmVoidSpearLook::DarkHalfHighCm, FCataclysmVoidSpearLook::DarkHalfCm, FCataclysmVoidSpearLook::DarkHalfCm);
	Dark->SortOrder = CataclysmVoidSpearLookFile::UnderAllOthers;
}

ACataclysmLongDark* ACataclysmLongDark::Of(const AActor& User)
{
	for (TActorIterator<ACataclysmLongDark> It(User.GetWorld()); It; ++It)
	{
		if (!It->bEnding && !It->IsActorBeingDestroyed() && It->User.Get() == &User)
		{
			return *It;
		}
	}
	return nullptr;
}

ACataclysmLongDark* ACataclysmLongDark::Begin(const AActor& User)
{
	using namespace CataclysmVoidSpearLookFile;
	if (ACataclysmLongDark* const Earlier = Of(User))
	{
		Earlier->Destroy();
	}
	ACataclysmLongDark* const Made = Spawned<ACataclysmLongDark>(User, User.GetActorLocation());
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::DarkMaterial);
#if !UE_BUILD_SHIPPING
	Material = LongDarkLeftOut.GetValueOnGameThread() == 0 ? Material : nullptr;
#endif
	Made->Dark->SetVisibility(Material != nullptr);
	if (Material)
	{
		Made->Dark->SetDecalMaterial(Material);
		Made->Paint = Made->Dark->CreateDynamicMaterialInstance();
		Made->Paint->SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(Now(User)));
		Made->Paint->SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Never);
		// THE SCRATCH STAYS WHERE THE POINT DREW IT: round the left foot, which the body turns on (`PM_Own_Spear_Circle`), and from the way the user looks.
		constexpr double LeftFootCm = 12.0;
		const FVector Round = User.GetActorLocation() - User.GetActorRightVector() * LeftFootCm;
		Made->Paint->SetVectorParameterValue(TEXT("DrawnAt"), FLinearColor(static_cast<float>(Round.X), static_cast<float>(Round.Y),
																			static_cast<float>(FMath::DegreesToRadians(User.GetActorRotation().Yaw)), 0.0f));
	}
	Made->GetWorldTimerManager().SetTimer(Made->Asking, Made, &ACataclysmLongDark::AskWhoIsOutThere, 0.1f, /*bLoop=*/true);
	Made->Tick(0.0f);
	Made->AskWhoIsOutThere();
	return Made;
}

void ACataclysmLongDark::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AActor* const Whose = User.Get();
	if (!Whose || !ItsUserLives())
	{
		EndsSoon();
		return;
	}
	if (!bEnding)
	{
		SetActorLocation(Whose->GetActorLocation());
		if (Paint)
		{
			Paint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(Whose->GetActorLocation()));
		}
	}
}

bool ACataclysmLongDark::IsOutlined(const AActor& Enemy)
{
	const USkeletalMeshComponent* const Skin = CataclysmVoidSpearLookFile::SkinOf(&Enemy);
	return Skin && UCataclysmBodyLayers::Has(*Skin, CataclysmVoidSpearLookFile::FarAway);
}

void ACataclysmLongDark::AskWhoIsOutThere()
{
	using namespace CataclysmVoidSpearLookFile;
	const AActor* const Whose = User.Get();
	UMaterialInterface* Edge = FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::FarEdgeMaterial);
#if !UE_BUILD_SHIPPING
	Edge = LongDarkLeftOut.GetValueOnGameThread() < 2 ? Edge : nullptr;
#endif
	if (!Whose || !Edge || bEnding)
	{
		return;
	}
	struct FOutThere
	{
		USkeletalMeshComponent* Skin;
		double Metres;
	};
	TArray<FOutThere> Asked;
	for (const AActor* const One : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Whose, Whose->GetActorLocation(), FIts::DarkHalfCm))
	{
		USkeletalMeshComponent* const Skin = SkinOf(One);
		const double Metres = UCataclysmTargeting::MetresBetween(Whose, One);
		// BY THE RULE'S OWN QUESTION: more than five meters, and not exactly five.
		if (!Skin || One->IsHidden() || Metres <= FIts::DarkFromMetres)
		{
			continue;
		}
		const bool bHasIt = UCataclysmBodyLayers::Has(*Skin, FarAway);
		// ONLY ONE THING SHOWS OVER A BODY: another skill's sign, or what the creature wears itself, stays.
		if (bHasIt || !Skin->GetOverlayMaterial())
		{
			// ONE THAT HAS IT KEEPS IT until another is a whole meter nearer, or two side by side would take it from each other ten times a second.
			Asked.Add({Skin, Metres - (bHasIt ? 1.0 : 0.0)});
		}
	}
	// THE TWELVE NEAREST TO THE LINE: whom the rule begins or ceases to touch is asked there.
	Asked.StableSort([](const FOutThere& One, const FOutThere& Other) { return One.Metres < Other.Metres; });
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> Out;
	for (const FOutThere& Each : MakeArrayView(Asked.GetData(), FMath::Min(Asked.Num(), FIts::MostOnEnemies)))
	{
		USkeletalMeshComponent* const Skin = Each.Skin;
		if (!UCataclysmBodyLayers::Has(*Skin, FarAway))
		{
			const FCataclysmLayerPaint Its = UCataclysmBodyLayers::PutOn(*Skin, *Edge, FarAway);
			Its.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(Now(*this)));
			Its.SetVectorParameterValue(TEXT("Violet"), Violet());
		}
		Out.Add(Skin);
	}
	for (const TWeakObjectPtr<USkeletalMeshComponent>& Was : Outlined)
	{
		if (Was.IsValid() && !Out.Contains(Was))
		{
			UCataclysmBodyLayers::TakeOff(*Was, FarAway);
		}
	}
	Outlined = MoveTemp(Out);
}

void ACataclysmLongDark::EndsSoon()
{
	if (bEnding)
	{
		return;
	}
	Super::EndsSoon();
	if (Paint)
	{
		Paint->SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(CataclysmVoidSpearLookFile::Now(*this)));
	}
	SetLifeSpan(0.45f);
}

void ACataclysmLongDark::EndPlay(const EEndPlayReason::Type Reason)
{
	// NOT WHAT A NEWER ONE HAS LAID ON by now: every one of them asks again within a tenth of a second.
	bool bAnotherIsThere = false;
	for (TActorIterator<ACataclysmLongDark> It(GetWorld()); It; ++It)
	{
		bAnotherIsThere |= *It != this && !It->bEnding;
	}
	for (const TWeakObjectPtr<USkeletalMeshComponent>& One : Outlined)
	{
		if (One.IsValid() && !bAnotherIsThere)
		{
			UCataclysmBodyLayers::TakeOff(*One, CataclysmVoidSpearLookFile::FarAway);
		}
	}
	Outlined.Reset();
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- the axis

ACataclysmStandingAxis::ACataclysmStandingAxis()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

ACataclysmStandingAxis* ACataclysmStandingAxis::Of(const AActor& User, const FVector& At)
{
	ACataclysmStandingAxis* Nearest = nullptr;
	for (TActorIterator<ACataclysmStandingAxis> It(User.GetWorld()); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && It->User.Get() == &User
			&& (!Nearest || FVector::DistSquared2D(It->Foot, At) < FVector::DistSquared2D(Nearest->Foot, At)))
		{
			Nearest = *It;
		}
	}
	return Nearest;
}

ACataclysmStandingAxis* ACataclysmStandingAxis::Begin(const AActor& User, const FVector& At, float RadiusCm, bool bIsTheHands)
{
	using namespace CataclysmVoidSpearLookFile;
	const UWorld& World = *User.GetWorld();
	const FVector Foot = CataclysmEffectPlacement::OnTheFloor(&World, At);
	ACataclysmStandingAxis* const Made = Spawned<ACataclysmStandingAxis>(User, Foot);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Foot = Foot;
	Made->RadiusCm = RadiusCm;
	Made->BeganAt = Now(User);
	Made->TakesItsModel(User, FName(FIts::UltimateRow), /*bWithHooks=*/false);
	// STEEPLY DOWN, as it was thrown: it leans back to the user a little, and so does what climbs on it.
	const FVector Away = (Foot - User.GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector());
	Made->Along = (FVector::UpVector - Away * 0.1).GetSafeNormal();
	Made->PutThePointAt(Foot - Made->Along * 26.0, -Made->Along);
	if (bIsTheHands)
	{
		Made->EmptiesTheHandOf(User, FName(FIts::UltimateRow));
	}
	// THE FLESH THAT CLIMBS UP.
	FCataclysmModelPiece Flesh;
	Flesh.Model = FIts::ColumnModel;
	Flesh.Material = FIts::ColumnMaterial;
	Flesh.Stands = FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Made->Along), Foot);
	Flesh.OverTheFloorCm = 0.0f;
	Flesh.LengthCm = FIts::ColumnHighCm;
	Flesh.SizeCm = FIts::ColumnFootCm;
	Flesh.bCastsShadow = true;
	Made->Column = ACataclysmModelLook::Show(User, MakeArrayView(&Flesh, 1));
	if (Made->Column.IsValid())
	{
		Made->Column->Paint(TEXT("Violet"), Violet());
		Made->Forms.Add(Made->Column);
	}
	// AND THE FLOOR, AS WIDE AS THE GROUND IS. It is drawn as the cloth of Collapse is: only the floor's own picture, under everything else that is see-through.
	FCataclysmModelPiece Turns;
	Turns.Model = FCataclysmVoidForms::ModelOf(EForm::Cloth);
	Turns.Material = FIts::TurnsMaterial;
	constexpr double ReadAtShare = 0.75;
	Turns.Stands = FTransform(FQuat::FindBetweenNormals(FVector::UpVector, FCataclysmVoidForms::FloorFaces(World, Foot, RadiusCm * ReadAtShare)), Foot);
	Turns.OverTheFloorCm = 0.0f;
	Turns.SizeCm = RadiusCm * 2.0f;
	Turns.Own = 0.37f;
	Made->Floor = ACataclysmModelLook::Show(User, MakeArrayView(&Turns, 1));
	if (Made->Floor.IsValid())
	{
		Made->Floor->SortAt(FCataclysmVoidForms::ClothOrder);
		Made->Floor->Paint(TEXT("Violet"), Violet());
		Made->Forms.Add(Made->Floor);
	}
	return Made;
}

void ACataclysmStandingAxis::OpenEyes()
{
	using namespace CataclysmVoidSpearLookFile;
	/** Where on it, in the order they open: how high, how far round from the way to the camera, how far out of its middle and how large. NO ROW AND NO RING. */
	static constexpr struct
	{
		double High;
		double Degrees;
		double OutCm;
		double WideCm;
		float AfterSeconds;
	} Spots[] = {{0.53, -22.0, 27.0, 34.0, 0.42f}, {0.83, 14.0, 34.0, 46.0, 0.56f}, {0.37, 38.0, 31.0, 25.0, 0.66f}, {0.66, 58.0, 29.0, 22.0, 0.80f}, {0.73, -52.0, 31.0, 27.0, 0.92f}};
	const AActor* const Whose = User.Get();
	if (!Whose || Eyes.Num() >= static_cast<int32>(UE_ARRAY_COUNT(Spots)) || Now(*this) - BeganAt < Spots[Eyes.Num()].AfterSeconds)
	{
		return;
	}
	const auto& Spot = Spots[Eyes.Num()];
	const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*GetWorld());
	const FVector At = Foot + Along * (Spot.High * FIts::ColumnHighCm) + Camera.RotateAngleAxis(Spot.Degrees, FVector::UpVector) * Spot.OutCm;
	FEye& Eye = Eyes.AddDefaulted_GetRef();
	USceneComponent* const Hinge = NewObject<USceneComponent>(this);
	Hinge->SetupAttachment(GetRootComponent());
	Hinge->RegisterComponent();
	Hinge->SetWorldLocation(At);
	Eye.At = Hinge;
	Eye.Looks = FCataclysmVoidForms::SeenByTheCamera(*GetWorld(), At);
	Eye.ElsewhereAt = Now(*this) + 0.3;
	Eye.Began = FCataclysmVoidForms::EyeLooks(*GetWorld(), At, Eye.Looks);
	FCataclysmModelHold Holds;
	Holds.On = Hinge;
	const FCataclysmVoidFormAsk Ask = Form(EForm::Eye, At, Eye.Looks, Spot.WideCm, Spot.WideCm, /*Seconds=*/0.0f);
	Forms.Add(FCataclysmVoidForms::Show(*Whose, MakeArrayView(&Ask, 1), Holds));
}

void ACataclysmStandingAxis::DrawThreads()
{
	using namespace CataclysmVoidSpearLookFile;
	constexpr float AgainEverySeconds = 0.5f;
	const AActor* const Whose = User.Get();
	TArray<AActor*> Drawn = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Whose, Foot, RadiusCm);
	Drawn = ACataclysmModelLook::NearestOf(Drawn, Foot);
	TArray<FCataclysmVoidFormAsk, TInlineAllocator<12>> Asks;
	for (const AActor* const One : Drawn)
	{
		const FVector From = FCataclysmBodySlide::SeenAt(*One);
		// TO ITS FLESH, a little over the height they come from. Not from one that is there already.
		const FVector To(Foot.X, Foot.Y, FMath::Max(From.Z, Foot.Z + 90.0) + 20.0);
		if (FVector::DistSquared2D(From, Foot) > FMath::Square(110.0))
		{
			Asks.Add(Form(EForm::Threads, From, To, 0.0, 8.0, AgainEverySeconds + 0.12f));
		}
	}
	if (!Asks.IsEmpty())
	{
		FCataclysmVoidForms::Show(*Whose, Asks);
	}
	ThreadsAt = Now(*this) + AgainEverySeconds;
}

void ACataclysmStandingAxis::AskWhatStandsBehind()
{
	using namespace CataclysmVoidSpearLookFile;
	// THE COLUMN IS 3.3 METERS HIGH and the camera looks down on it at sixty degrees: what stands up to two meters behind it is hidden by it.
	const FVector Behind = -FCataclysmVoidForms::TowardTheCamera(*GetWorld());
	const auto IsHiddenByIt = [&](const FVector& At, double Round)
	{
		const FVector Off = At - Foot;
		const double Back = Off | Behind;
		return Back > 20.0 && Back < 230.0 + Round && FMath::Abs(Off | (Behind ^ FVector::UpVector)) < 45.0 + Round;
	};
	bool bHides = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), User.Get(), Foot, 300.0f).ContainsByPredicate([&](const AActor* One)
	{ return IsHiddenByIt(One->GetActorLocation(), RadiusOf(One) * 0.5); });
	for (TActorIterator<ACataclysmTelegraphMarker> It(GetWorld()); It && !bHides; ++It)
	{
		bHides = IsHiddenByIt(It->GetActorLocation(), 120.0);
	}
	const float Wanted = bHides ? 0.6f : 0.0f;
	if (!FMath::IsNearlyEqual(SeenThrough, Wanted) && Column.IsValid())
	{
		SeenThrough = FMath::FInterpConstantTo(SeenThrough, Wanted, 0.05f, 4.0f);
		Column->SeeThrough(SeenThrough);
	}
}

void ACataclysmStandingAxis::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace CataclysmVoidSpearLookFile;
	const double T = Now(*this);
	if (bEnding)
	{
		// THE SPEAR SINKS as the flesh falls off it, and is thin before it is gone.
		const double Share = FMath::Clamp((T - EndsAt) / 0.4, 0.0, 1.0);
		FTransform Goes = Stood;
		Goes.AddToTranslation(FVector(0.0, 0.0, -WholeCm * 0.6 * Share * Share));
		const double Thin = FMath::Max(1.0 - Share, 0.02);
		Goes.SetScale3D(Stood.GetScale3D() * FVector(Thin, Thin, 1.0));
		Shaft->SetWorldTransform(Goes);
		return;
	}
	if (!ItsUserLives())
	{
		EndsSoon();
		return;
	}
	OpenEyes();
	if (T >= ThreadsAt && T - BeganAt > 0.15)
	{
		DrawThreads();
	}
	if (T >= AskedAt)
	{
		AskedAt = T + 0.05;
		AskWhatStandsBehind();
	}
	TArray<AActor*> Near;
	bool bAsked = false;
	for (FEye& Eye : Eyes)
	{
		USceneComponent* const Hinge = Eye.At.Get();
		if (!Hinge)
		{
			continue;
		}
		const FVector At = Hinge->GetComponentLocation();
		if (T > Eye.ElsewhereAt)
		{
			// AT ONE OF THOSE IT DRAWS, another one after a while.
			if (!bAsked)
			{
				bAsked = true;
				Near = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), User.Get(), Foot, RadiusCm);
			}
			Eye.ElsewhereAt = T + FMath::FRandRange(0.5, 1.3);
			Eye.Looks = Near.IsEmpty() ? FCataclysmVoidForms::SeenByTheCamera(*GetWorld(), At) : Near[FMath::RandHelper(Near.Num())]->GetActorLocation();
		}
		const FQuat Looks = FCataclysmVoidForms::EyeLooks(*GetWorld(), At, Eye.Looks) * Eye.Began.Inverse();
		Hinge->SetWorldRotation(FMath::QInterpTo(Hinge->GetComponentQuat(), Looks, DeltaSeconds, 9.0f));
	}
}

void ACataclysmStandingAxis::LosesItsSpear()
{
	if (Shaft)
	{
		Shaft->SetVisibility(false);
	}
	FCataclysmEmptyHand::NoLonger(*this);
	EndsSoon();
}

void ACataclysmStandingAxis::EndsSoon()
{
	if (bEnding)
	{
		return;
	}
	Super::EndsSoon();
	EndsAt = CataclysmVoidSpearLookFile::Now(*this);
	Stood = Shaft ? Shaft->GetComponentTransform() : FTransform::Identity;
	SetLifeSpan(0.5f);
}

// ---------------------------------------------------------------- the violet point

ACataclysmVioletPoint::ACataclysmVioletPoint()
{
	PrimaryActorTick.bCanEverTick = true;
}

ACataclysmVioletPoint* ACataclysmVioletPoint::Of(const AActor& User, bool bOpens)
{
	for (TActorIterator<ACataclysmVioletPoint> It(User.GetWorld()); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && It->User.Get() == &User && It->bOpening == bOpens)
		{
			return *It;
		}
	}
	return nullptr;
}

ACataclysmVioletPoint* ACataclysmVioletPoint::Begin(const AActor& User, const FVector& At, bool bWithTheBody, bool bOpens)
{
	using namespace CataclysmVoidSpearLookFile;
	if (ACataclysmVioletPoint* const Earlier = Of(User, bOpens))
	{
		Earlier->Destroy();
	}
	ACataclysmVioletPoint* const Made = Spawned<ACataclysmVioletPoint>(User, At);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Stood = At;
	// AT THE BREAST, where the arms are drawn in.
	Made->Point = At + FVector(0.0, 0.0, 0.14 * HeightOf(&User));
	Made->BeganAt = Now(User);
	Made->bOpening = bOpens;
	Made->SetActorRotation(FRotator(0.0, User.GetActorRotation().Yaw, 0.0));
	Made->SetLifeSpan(bOpens ? FIts::HiddenSeconds + 0.08f : FIts::PointSeconds);
	const ACharacter* const Body = Cast<ACharacter>(&User);
	USkeletalMeshComponent* const Theirs = bWithTheBody ? SkinOf(&User) : nullptr;
	if (Body && Theirs)
	{
		const FCataclysmSkillMovement* const Movement = FCataclysmSkillMovements::Find(FName(FIts::MovementRow), ECataclysmMovementPart::Otherwise, 0);
		UAnimSequence* const Clip = Movement && !bOpens ? FCataclysmSkillMovements::ClipAt(Movement->Path) : nullptr;
		USkeletalMeshComponent* Look = nullptr;
		if (CataclysmPlayerFigure::IsOurOwn(*Body, *Theirs))
		{
			// THE WHOLE PERSON, with what it wears and holds.
			CataclysmPlayerFigure::FCopyAs As;
			As.bStill = Clip == nullptr;
			As.bWhatItHolds = true;
			Look = CataclysmPlayerFigure::CopyOf(*Made, *Theirs, As).Body;
		}
		else
		{
			Look = NewObject<USkeletalMeshComponent>(Made);
			Look->SetupAttachment(Made->GetRootComponent());
			Look->SetRelativeTransform(Theirs->GetRelativeTransform());
			Look->SetSkeletalMeshAsset(Theirs->GetSkeletalMeshAsset());
			Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Look->SetCanEverAffectNavigation(false);
			Look->SetCastShadow(false);
			Look->SetReceivesDecals(false);
			Look->RegisterComponent();
		}
		Made->Copy = Look;
		if (Look)
		{
			FCataclysmVoidSlime::CoverAll(*Look, OfTheCopy);
		}
		if (Look && Clip)
		{
			UCataclysmCreatureAnimInstance::PlayOneShot(Look, Clip, FMath::Max(1.0f, Clip->GetPlayLength() / FIts::ShrinksSeconds), /*BlendInSeconds=*/0.0f, /*BlendOutSeconds=*/0.0f, 0.0f);
		}
	}
	if (!bOpens)
	{
		// WHAT GOES OUT WITH IT: a small black ball that falls into itself, and one ripple.
		constexpr float BallSeconds = 0.18f, Late = FIts::PointSeconds - BallSeconds - FCataclysmVoidFormAsk::EndsLongerSeconds + 0.02f;
		FCataclysmVoidFormAsk Asks[] = {Form(EForm::Ball, Made->Point, Made->Point, 18.0, 32.0, BallSeconds, Late),
										Form(EForm::Lens, Made->Point, Made->Point, 32.0, 260.0, BallSeconds + FCataclysmVoidFormAsk::EndsLongerSeconds, Late)};
		Asks[0].bEnds = Asks[1].bEnds = true;
		FCataclysmVoidForms::Show(User, Asks);
	}
	Made->Tick(0.0f);
	return Made;
}

void ACataclysmVioletPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace CataclysmVoidSpearLookFile;
	if (!ItsUserLives())
	{
		Destroy();
		return;
	}
	USkeletalMeshComponent* const Look = Copy.Get();
	const float Since = static_cast<float>(Now(*this) - BeganAt);
	// SO SMALL IT IS ONE POINT in the picture: a tenth of a meter high.
	constexpr double Least = 0.055;
	double Size = 1.0;
	float Shines = 0.0f;
	if (bOpening)
	{
		// A POINT FIRST, and the body out of it, which then stands there itself.
		const float Opens = FMath::SmoothStep(FIts::HiddenSeconds * 0.35f, FIts::HiddenSeconds + 0.05f, Since);
		Size = FMath::Lerp(Least * 1.3, 0.9, static_cast<double>(Opens));
		Shines = 1.0f - Opens;
	}
	else
	{
		const float Shrinks = FMath::Clamp(Since / FIts::ShrinksSeconds, 0.0f, 1.0f);
		const double Goes = FMath::SmoothStep(FIts::PointSeconds - 0.06f, FIts::PointSeconds, Since);
		Size = FMath::Lerp(1.0, Least, static_cast<double>(FMath::Pow(Shrinks, 1.7f))) * FMath::Lerp(1.0, 0.1, Goes);
		Shines = FMath::SmoothStep(0.45f, 0.95f, Shrinks);
	}
	SetActorLocation(Point + (Stood - Point) * Size);
	SetActorScale3D(FVector(Size));
	UMaterialInterface* const Edge = Look && Shines > 0.0f ? FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::FarEdgeMaterial) : nullptr;
	if (Edge)
	{
		// UNTIL THE WHOLE OF IT IS VIOLET. The layer that lies there is given back.
		const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Look, *Edge, ThePoint);
		Paint.SetVectorParameterValue(TEXT("Violet"), Violet());
		Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(BeganAt) - 1.0f);
		Paint.SetScalarParameterValue(TEXT("Fills"), Shines);
	}
}

void ACataclysmVioletPoint::EndsSoon()
{
	Destroy();
}

// ---------------------------------------------------------------- not yet there

ACataclysmNotYetThere* ACataclysmNotYetThere::Begin(const AActor& User)
{
	using namespace CataclysmVoidSpearLookFile;
	const ACharacter* const Body = Cast<ACharacter>(&User);
	if (!Body || !SkinOf(&User) || UCataclysmSkillEffects::IsDead(&User))
	{
		return nullptr;
	}
	// SEEN AGAIN FIRST: what is hidden now would be taken for what somebody else hid.
	IsSeenAgain(User);
	ACataclysmNotYetThere* const Made = Spawned<ACataclysmNotYetThere>(User, User.GetActorLocation());
	if (Made)
	{
		Made->User = &User;
		Made->Hidden = FCataclysmSkillBodies::Hide(*Body);
		Made->SetLifeSpan(FIts::HiddenSeconds);
	}
	return Made;
}

void ACataclysmNotYetThere::IsSeenAgain(const AActor& User)
{
	for (TActorIterator<ACataclysmNotYetThere> It(User.GetWorld()); It; ++It)
	{
		if (It->User.Get() == &User)
		{
			It->Destroy();
		}
	}
}

void ACataclysmNotYetThere::EndsSoon()
{
	Destroy();
}

void ACataclysmNotYetThere::EndPlay(const EEndPlayReason::Type Reason)
{
	FCataclysmSkillBodies::Show(Hidden);
	Super::EndPlay(Reason);
}
