// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmFeedingDarkLook.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Algo/Count.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

const TCHAR* const FCataclysmFeedingDarkLook::SkillRow = TEXT("Void_All_Aura");
const TCHAR* const FCataclysmFeedingDarkLook::JawsModel = TEXT("/Game/Effects/Meshes/SM_Void_Jaws.SM_Void_Jaws");
const TCHAR* const FCataclysmFeedingDarkLook::JawsMaterial = TEXT("/Game/Effects/Materials/M_Void_Jaws.M_Void_Jaws");
const TCHAR* const FCataclysmFeedingDarkLook::BreakModel = TEXT("/Game/Effects/Meshes/SM_Void_Break.SM_Void_Break");
const TCHAR* const FCataclysmFeedingDarkLook::BreakMaterial = TEXT("/Game/Effects/Materials/M_Void_Break.M_Void_Break");
const TCHAR* const FCataclysmFeedingDarkLook::BodyMaterial = TEXT("/Game/Effects/Materials/M_Void_Swims.M_Void_Swims");
const TCHAR* const FCataclysmFeedingDarkLook::RunsMaterial = TEXT("/Game/Effects/Materials/M_Void_Runs.M_Void_Runs");

namespace CataclysmFeedingDarkLookFile
{
	using EMoment = ECataclysmVisualMoment;

	/** Over a low step, and the feet that stand on it stay as they are. */
	constexpr float HalfThicknessCm = 12.0f;
	/** Under every other mark on the floor. A warning is see-through and drawn after every decal, so above it in any case. */
	constexpr int32 UnderAllOthers = -10;

	/** What runs or opens in the floor, by the number its material knows it by (`RUNS` in `tools/feeding_dark_texts.py`). */
	enum class ERuns : uint8
	{
		Lump = 0,
		Slabs = 1,
		Sags = 2,
	};

	float RoundOf(const AActor* Body)
	{
		return Body ? FMath::Max(Body->GetSimpleCollisionRadius(), 30.0f) : 45.0f;
	}

	FVector OnTheFloor(const UWorld& World, FVector At)
	{
		float FloorZ = 0.0f;
		if (CataclysmEffectPlacement::FloorSurfaceUnder(&World, At, FloorZ))
		{
			At.Z = FloorZ;
		}
		return At;
	}

	/** One that looks straight down, `Along` of it lying on the way it faces. */
	void LayDecal(UDecalComponent& Dark, const FVector& Middle, const FVector& Way, float LongCm, float WideCm)
	{
		Dark.SetWorldLocationAndRotation(Middle, FRotator(-90.0, Way.ToOrientationRotator().Yaw, 0.0));
		Dark.DecalSize = FVector(HalfThicknessCm, WideCm * 0.5f, LongCm * 0.5f);
		Dark.MarkRenderStateDirty();
		if (UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Dark.GetDecalMaterial()))
		{
			Paint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(Middle));
			Paint->SetVectorParameterValue(TEXT("Way"), FLinearColor(Way.X, Way.Y, 0.0));
			Paint->SetScalarParameterValue(TEXT("Long"), LongCm);
			Paint->SetScalarParameterValue(TEXT("Wide"), WideCm);
		}
	}

	UDecalComponent* RunsInTheFloor(UWorld& World, ERuns Kind, const FVector& Middle, const FVector& Way, float LongCm, float WideCm, float Seconds)
	{
		UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmFeedingDarkLook::RunsMaterial);
		UDecalComponent* Made = Material ? UGameplayStatics::SpawnDecalAtLocation(&World, Material, FVector(HalfThicknessCm, WideCm * 0.5f, LongCm * 0.5f), Middle,
																				  FRotator(-90.0, 0.0, 0.0), Seconds + 0.1f) : nullptr;
		UMaterialInstanceDynamic* Paint = Made ? Made->CreateDynamicMaterialInstance() : nullptr;
		if (!Paint)
		{
			return nullptr;
		}
		Made->SortOrder = UnderAllOthers + 1;
		Paint->SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(World.GetTimeSeconds()));
		Paint->SetScalarParameterValue(TEXT("Lasts"), Seconds);
		Paint->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(Kind));
		LayDecal(*Made, Middle, Way, LongCm, WideCm);
		return Made;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		return SkillRow == FName(FCataclysmFeedingDarkLook::SkillRow) && (!Moment.IsSet() || *Moment == EMoment::While || *Moment == EMoment::Eaten);
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		using FIts = FCataclysmFeedingDarkLook;
		return Has(SkillRow, {}) ? TArray<FString>{FIts::JawsModel, FIts::JawsMaterial, FIts::BreakModel, FIts::BreakMaterial, FIts::BodyMaterial, FIts::RunsMaterial}
								 : TArray<FString>();
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		ACataclysmDarkFeast* Feast = Moment == EMoment::Eaten && Has(SkillRow, Moment) ? ACataclysmDarkFeast::Of(User) : nullptr;
		if (!Feast)
		{
			return;
		}
		if (Place.Body && !UCataclysmSkillEffects::IsDead(Place.Body))
		{
			Feast->SnapsAt(*Place.Body, Place.Toward);
			return;
		}
		Feast->Eats(Place.At, const_cast<AActor*>(Place.Body));
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		UWorld* World = User.GetWorld();
		if (!World || Moment != EMoment::While || !Has(SkillRow, Moment))
		{
			return nullptr;
		}
		// A SMALLER ONE ROUND A MINION OR A GADGET that carries it.
		const bool bThePlayer = On && Cast<ACataclysmPlayerCharacter>(On->GetOwner()) && !Place.bFromADevice && !Place.bFromACopy;
		return ACataclysmDarkSwimmer::Begin(*World, On, Place.At, bThePlayer ? ACataclysmDarkSwimmer::LongCm : ACataclysmDarkSwimmer::SmallLongCm);
	}

	bool End(AActor& Shown)
	{
		ACataclysmDarkSwimmer* Its = Cast<ACataclysmDarkSwimmer>(&Shown);
		if (Its)
		{
			Its->Dive();
		}
		return Its != nullptr;
	}
}

const FCataclysmOtherLook FCataclysmFeedingDarkLook::Look = {&CataclysmFeedingDarkLookFile::Has, &CataclysmFeedingDarkLookFile::FilesOf, &CataclysmFeedingDarkLookFile::Play,
															 &CataclysmFeedingDarkLookFile::Begin, &CataclysmFeedingDarkLookFile::End};

TArray<int32> FCataclysmFeedingDarkLook::ShareOut(TConstArrayView<FVector> Dead, int32 Free, TArray<FCataclysmDarkBite>& OutBites)
{
	TArray<int32> Left;
	for (int32 Index = 0; Index < Dead.Num(); ++Index)
	{
		Left.Add(Index);
	}
	const auto Near = [&](const FVector& Middle)
	{
		return Left.FilterByPredicate([&](int32 One) { return FVector::Dist2D(Dead[One], Middle) <= TakesWithinCm; });
	};
	for (; Free > 0 && !Left.IsEmpty(); --Free)
	{
		TArray<int32> Most;
		for (const int32 One : Left)
		{
			TArray<int32> Its = Near(Dead[One]);
			if (Its.Num() > Most.Num())
			{
				Most = MoveTemp(Its);
			}
		}
		FCataclysmDarkBite& Bite = OutBites.AddDefaulted_GetRef();
		for (const int32 One : Most)
		{
			Bite.Middle += Dead[One] / Most.Num();
		}
		// ROUND THE MIDDLE OF THEM ALL. One that this leaves out is for the next pair.
		Bite.Takes = Near(Bite.Middle);
		if (Bite.Takes.IsEmpty())
		{
			Bite.Middle = Dead[Most[0]];
			Bite.Takes = {Most[0]};
		}
		Left.RemoveAll([&Bite](int32 One) { return Bite.Takes.Contains(One); });
	}
	return Left;
}

// ---------------------------------------------------------------- the body under the stone

ACataclysmDarkSwimmer::ACataclysmDarkSwimmer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Middle")));
	Dark = CreateDefaultSubobject<UDecalComponent>(TEXT("Dark"));
	Dark->SetupAttachment(GetRootComponent());
	// IT LIES WHERE THE BODY IS, and is as large as it is, whatever is done to the actor.
	Dark->SetUsingAbsoluteLocation(true);
	Dark->SetUsingAbsoluteRotation(true);
	Dark->SetUsingAbsoluteScale(true);
	Dark->SortOrder = CataclysmFeedingDarkLookFile::UnderAllOthers;
}

ACataclysmDarkSwimmer* ACataclysmDarkSwimmer::Begin(UWorld& World, USceneComponent* On, const FVector& At, float BodyLongCm)
{
	using namespace CataclysmFeedingDarkLookFile;
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmFeedingDarkLook::BodyMaterial);
	if (!Material)
	{
		return nullptr;
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmDarkSwimmer* Made = World.SpawnActor<ACataclysmDarkSwimmer>(On ? On->GetComponentLocation() : At, FRotator::ZeroRotator, Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->GoesWith = On;
	Made->bGoesWithABody = On != nullptr;
	Made->Own = FMath::FRand();
	Made->Was = Made->Middle();
	Made->Its.Emplace(BodyLongCm, Made->Own, FVector2D(Made->Was));
	Made->Dark->SetDecalMaterial(Material);
	Made->Paint = Made->Dark->CreateDynamicMaterialInstance();
	// AS WIDE AS IT CAN LIE AWAY FROM ITS OWN MIDDLE, stretched out straight, with its fins.
	const float Across = BodyLongCm * 1.3f;
	Made->Dark->DecalSize = FVector(HalfThicknessCm, Across * 0.5f, Across * 0.5f);
	if (Made->Paint)
	{
		Made->Paint->SetScalarParameterValue(TEXT("Long"), BodyLongCm);
		Made->Paint->SetScalarParameterValue(TEXT("Seed"), Made->Own);
	}
	// THE FLOOR SAGS UNDER THE CARRIER as it comes.
	const FVector Floor = OnTheFloor(World, Made->Was);
	RunsInTheFloor(World, ERuns::Sags, Floor, FVector::ForwardVector, BodyLongCm * 0.6f, BodyLongCm * 0.6f, SagsSeconds);
	Made->Tick(0.0f);
	return Made;
}

FVector ACataclysmDarkSwimmer::Middle() const
{
	const USceneComponent* On = GoesWith.Get();
	return On ? On->GetComponentLocation() : GetActorLocation();
}

void ACataclysmDarkSwimmer::Dive()
{
	bDiving = true;
}

void ACataclysmDarkSwimmer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	const USceneComponent* On = GoesWith.Get();
	// WHOEVER CARRIED IT IS GONE.
	bDiving |= bGoesWithABody && (!On || UCataclysmSkillEffects::IsDead(On->GetOwner()));
	const FVector Now = bDiving && !On ? Was : Middle();
	if (!World || !Its.IsSet())
	{
		return;
	}
	bGoesThere |= FVector::Dist2D(Now, Was) > PutElsewhereCm + 1500.0f * DeltaSeconds;
	if (bGoesThere && ShownShare <= 0.0f)
	{
		bGoesThere = false;
		Its.Emplace(Its->LongCm(), Own, FVector2D(Now));
		FloorAskedAt = -1.0;
	}
	// WHILE IT DIVES FROM THERE it swims on where it was.
	if (!bGoesThere)
	{
		Its->Go(FVector2D(Now), DeltaSeconds);
	}
	Was = Now;
	const bool bGoes = bDiving || bGoesThere;
	ShownShare = FMath::Clamp(ShownShare + DeltaSeconds / (bDiving ? -DivesSeconds : bGoesThere ? -0.2f : ComesUpSeconds), 0.0f, 1.0f);
	if (bDiving && ShownShare <= 0.0f)
	{
		Destroy();
		return;
	}
	// A CARRIER IN THE AIR leaves it in the floor. Asked ten times a second.
	if (!bGoesThere && (FloorAskedAt < 0.0 || World->GetTimeSeconds() > FloorAskedAt + 0.1))
	{
		FloorAskedAt = World->GetTimeSeconds();
		FloorZ = CataclysmFeedingDarkLookFile::OnTheFloor(*World, Now).Z;
	}

	FVector2D Back[FCataclysmSwimmersWay::Places];
	Its->Back(Back);
	FVector2D Among = FVector2D::ZeroVector;
	for (const FVector2D& Place : Back)
	{
		Among += Place / FCataclysmSwimmersWay::Places;
	}
	const FVector Lies(Among, FloorZ);
	Dark->SetWorldLocationAndRotation(Lies, FRotator(-90.0, 0.0, 0.0));
	// SEEN ONLY WHILE ITS CARRIER IS.
	Dark->SetVisibility(ShownShare > 0.0f && !(On && On->GetOwner() && On->GetOwner()->IsHidden()));
	if (!Paint)
	{
		return;
	}
	static const FName Pairs[] = {TEXT("P0"), TEXT("P1"), TEXT("P2"), TEXT("P3"), TEXT("P4"), TEXT("P5"), TEXT("P6"), TEXT("P7")};
	static_assert(UE_ARRAY_COUNT(Pairs) * 2 == FCataclysmSwimmersWay::Places);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Pairs); ++Index)
	{
		const FVector2D One = Back[2 * Index] - Among;
		const FVector2D Next = Back[2 * Index + 1] - Among;
		Paint->SetVectorParameterValue(Pairs[Index], FLinearColor(One.X, One.Y, Next.X, Next.Y));
	}
	Paint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(Lies));
	// ITS EYES ARE ON WHOEVER CARRIES IT.
	Paint->SetVectorParameterValue(TEXT("Looks"), FLinearColor(Now.X - Among.X, Now.Y - Among.Y, 0.0));
	Paint->SetScalarParameterValue(TEXT("Shown"), ShownShare);
	// THINNER THE DEEPER IT IS.
	Paint->SetScalarParameterValue(TEXT("Wide"), Its->LongCm() * 0.095f * FMath::Lerp(bGoes ? 0.45f : 0.7f, 1.0f, ShownShare));
}

// ---------------------------------------------------------------- what it eats

ACataclysmDarkFeast::ACataclysmDarkFeast()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ACataclysmDarkFeast* ACataclysmDarkFeast::Of(const AActor& User)
{
	static TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmDarkFeast>> All;
	for (auto It = All.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (const TWeakObjectPtr<ACataclysmDarkFeast>* Known = All.Find(&User); Known && !Known->Get()->IsActorBeingDestroyed())
	{
		return Known->Get();
	}
	UWorld* World = User.GetWorld();
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmDarkFeast* Made = World ? World->SpawnActor<ACataclysmDarkFeast>(User.GetActorLocation(), FRotator::ZeroRotator, Asked) : nullptr;
	if (Made)
	{
		Made->User = &User;
		All.Add(&User, Made);
	}
	return Made;
}

int32 ACataclysmDarkFeast::BitesNow() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return Algo::CountIf(Bites, [Now](const FBite& One) { return Now < One.BeganAt + BiteSeconds; });
}

void ACataclysmDarkFeast::Eats(const FVector& At, AActor* Body)
{
	JustDied.Add({Body ? Body->GetActorLocation() : At, Body, CataclysmFeedingDarkLookFile::RoundOf(Body)});
}

void ACataclysmDarkFeast::SnapsAt(const AActor& Body, const FVector& TowardTheUser)
{
	if (BitesNow() >= FCataclysmFeedingDarkLook::MostBites)
	{
		return;
	}
	const FVector Way = (TowardTheUser - Body.GetActorLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::BackwardVector);
	Bite(Body.GetActorLocation() + Way * (CataclysmFeedingDarkLookFile::RoundOf(&Body) + SnapWideCm * 0.35f), SnapWideCm * 0.5f, SnapWideCm * 0.6f);
}

void ACataclysmDarkFeast::Bite(const FVector& Middle, float RoundCm, float LumpWideCm)
{
	const AActor* Whose = User.Get();
	UWorld* World = GetWorld();
	if (!Whose || !World)
	{
		return;
	}
	const FVector At = CataclysmFeedingDarkLookFile::OnTheFloor(*World, Middle);
	// ITS HINGE LIES ASLANT TO THE CAMERA, one way or the other, so that both rows of teeth are seen.
	const FRotator Faces(0.0, (FMath::RandBool() ? 1.0 : -1.0) * FMath::FRandRange(20.0f, 50.0f), 0.0);
	FCataclysmModelPiece Jaws;
	Jaws.Model = FCataclysmFeedingDarkLook::JawsModel;
	Jaws.Material = FCataclysmFeedingDarkLook::JawsMaterial;
	Jaws.Stands = FTransform(Faces, At);
	Jaws.OverTheFloorCm = 0.0f;
	Jaws.Seconds = BiteSeconds;
	Jaws.LengthCm = Jaws.SizeCm = RoundCm;
	Jaws.bCastsShadow = true;
	FCataclysmModelPiece Break = Jaws;
	Break.Model = FCataclysmFeedingDarkLook::BreakModel;
	Break.Material = FCataclysmFeedingDarkLook::BreakMaterial;
	Break.Stands = FTransform(FRotator(0.0, FMath::FRandRange(0.0f, 360.0f), 0.0), At);
	Break.Seconds = BreakSeconds;
	Break.bCastsShadow = false;
	ACataclysmModelLook::Show(*Whose, {Jaws, Break});
	Bites.Add({At, World->GetTimeSeconds(), LumpWideCm});
}

void ACataclysmDarkFeast::TakeDown(const FDead& One, const FVector& Toward, float After, float Within)
{
	const AActor* Body = One.Body.Get();
	if (!Body)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	FGoesDown& Its = Bodies.AddDefaulted_GetRef();
	Its.Body = One.Body;
	Its.By = FVector((Toward - Body->GetActorLocation()) * FVector(0.8, 0.8, 0.0)) - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight() * 1.7);
	Its.From = Now + After;
	Its.Until = Its.From + Within;
}

bool ACataclysmDarkFeast::LiesStill(FDead& One, float DeltaSeconds)
{
	const AActor* Body = One.Body.Get();
	const FVector Now = Body ? Body->GetActorLocation() : One.At;
	One.Since += DeltaSeconds;
	// UNDER 60 CM A SECOND is still. For 0.03 seconds, because a pull begins a frame after the blow that killed.
	One.Rests = FVector::Dist2D(Now, One.At) > 60.0f * DeltaSeconds ? 0.0f : One.Rests + DeltaSeconds;
	One.At = Now;
	return !Body || One.Rests >= 0.03f || One.Since >= WaitsAtMostSeconds;
}

float FCataclysmFeedingDarkLook::KeepOffTheUser(FVector& Middle, float RoundCm, const FVector& User)
{
	const float Off = static_cast<float>(FVector::Dist2D(Middle, User));
	const float Round = FMath::Clamp(Off - OffTheUserCm, FMath::Min(RoundCm, SmallestRoundCm), RoundCm);
	if (Off < Round + OffTheUserCm)
	{
		// UP IN THE PICTURE for one who died on the very spot, so that the jaws do not stand before the user.
		const FVector Way = (Middle - User).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		Middle = FVector(User.X, User.Y, Middle.Z) + Way * (Round + OffTheUserCm);
	}
	return Round;
}

void ACataclysmDarkFeast::ShareOutTheDead(TArray<FDead> Dead)
{
	using namespace CataclysmFeedingDarkLookFile;
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	TArray<FDead> Others;
	for (const FDead& One : Dead)
	{
		// INTO JAWS THAT ARE STILL OPEN.
		const FBite* Open = Bites.FindByPredicate([&](const FBite& Its)
		{ return Now < Its.BeganAt + TakesFromSeconds && Its.LumpWideCm > SnapWideCm && FVector::Dist2D(Its.Middle, One.At) <= FCataclysmFeedingDarkLook::TakesWithinCm; });
		if (Open)
		{
			TakeDown(One, Open->Middle, static_cast<float>(Open->BeganAt + TakesFromSeconds - Now), ShutsAfterSeconds - TakesFromSeconds);
			continue;
		}
		Others.Add(One);
	}
	TArray<FVector> Places;
	for (const FDead& One : Others)
	{
		Places.Add(One.At);
	}
	TArray<FCataclysmDarkBite> Shared;
	const TArray<int32> Left = FCataclysmFeedingDarkLook::ShareOut(Places, FCataclysmFeedingDarkLook::MostBites - BitesNow(), Shared);
	for (FCataclysmDarkBite& Its : Shared)
	{
		float Round = 100.0f;
		for (const int32 One : Its.Takes)
		{
			// 1 TO 1.5 METRES ROUND THE BODIES, and wider only for one that is larger than that itself.
			const float Asks = static_cast<float>(FVector::Dist2D(Places[One], Its.Middle)) + Others[One].RoundCm * 1.6f;
			Round = FMath::Max(Round, FMath::Min(Asks, FMath::Max(150.0f, FMath::Min(Others[One].RoundCm * 1.6f, 280.0f))));
		}
		if (const AActor* Whose = User.Get())
		{
			Round = FCataclysmFeedingDarkLook::KeepOffTheUser(Its.Middle, Round, Whose->GetActorLocation());
		}
		for (const int32 One : Its.Takes)
		{
			TakeDown(Others[One], Its.Middle, TakesFromSeconds, ShutsAfterSeconds - TakesFromSeconds);
		}
		Bite(Its.Middle, Round, /*LumpWideCm=*/100.0f);
	}
	for (const int32 One : Left)
	{
		TakeDown(Others[One], Others[One].At, 0.05f, SinksSeconds);
		const float Wide = FMath::Clamp(Others[One].RoundCm * 3.6f, 130.0f, 500.0f);
		RunsInTheFloor(*World, ERuns::Slabs, OnTheFloor(*World, Others[One].At), FVector::ForwardVector, Wide, Wide, SinksSeconds + 0.2f);
	}
}

void ACataclysmDarkFeast::MoveTheBody(FGoesDown& One, float Share)
{
	const ACharacter* Body = Cast<ACharacter>(One.Body.Get());
	USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	// A HEAP OF LOOSE BONES is moved by nobody but itself. What others moved the body by stays, as `FCataclysmBodySlide` does it.
	if (Mesh && !Mesh->IsSimulatingPhysics())
	{
		const FVector Now = Body->GetActorTransform().InverseTransformVector(One.By * Share);
		Mesh->SetRelativeLocation(Mesh->GetRelativeLocation() - One.Moved + Now);
		One.Moved = Now;
	}
}

void ACataclysmDarkFeast::Lay(FLump& Lump, const FVector& To)
{
	if (UDecalComponent* Dark = Lump.Dark.Get())
	{
		const FVector Way = (To - Lump.From) * FVector(1.0, 1.0, 0.0);
		CataclysmFeedingDarkLookFile::LayDecal(*Dark, Lump.From + Way * 0.5, Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector),
											   static_cast<float>(FMath::Max(Way.Size(), Lump.WideCm)), Lump.WideCm);
	}
}

void ACataclysmDarkFeast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* World = GetWorld();
	const AActor* Whose = User.Get();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (!JustDied.IsEmpty())
	{
		TArray<FDead> Still;
		for (auto It = JustDied.CreateIterator(); It; ++It)
		{
			if (LiesStill(*It, DeltaSeconds))
			{
				Still.Add(*It);
				It.RemoveCurrent();
			}
		}
		if (!Still.IsEmpty())
		{
			ShareOutTheDead(MoveTemp(Still));
		}
	}
	for (auto It = Bodies.CreateIterator(); It; ++It)
	{
		const float Share = static_cast<float>(FMath::GetRangePct(It->From, It->Until, Now));
		if (Share < 1.0f && It->Body.IsValid())
		{
			MoveTheBody(*It, FMath::Square(FMath::Max(Share, 0.0f)));
			continue;
		}
		// GONE, AND ITS BODY WHERE IT WAS, for whoever raises the dead. One that lives after all is not hidden.
		MoveTheBody(*It, 0.0f);
		if (AActor* Eaten = It->Body.Get(); Eaten && UCataclysmSkillEffects::IsDead(Eaten))
		{
			Eaten->SetActorHiddenInGame(true);
		}
		It.RemoveCurrent();
	}
	for (FBite& One : Bites)
	{
		if (!One.bLumpWent && Now >= One.BeganAt + ShutsAfterSeconds)
		{
			One.bLumpWent = true;
			FLump& Lump = Lumps.Add_GetRef({nullptr, One.Middle, Now, One.LumpWideCm});
			Lump.Dark = CataclysmFeedingDarkLookFile::RunsInTheFloor(*World, CataclysmFeedingDarkLookFile::ERuns::Lump, One.Middle, FVector::ForwardVector,
																	 One.LumpWideCm, One.LumpWideCm, LumpSeconds);
		}
	}
	Bites.RemoveAll([Now](const FBite& One) { return Now >= One.BeganAt + BiteSeconds; });
	for (auto It = Lumps.CreateIterator(); It; ++It)
	{
		if (Whose && Now < It->BeganAt + LumpSeconds)
		{
			// TO WHERE THE USER IS BY NOW.
			Lay(*It, Whose->GetActorLocation());
			continue;
		}
		if (Whose)
		{
			// AND A DULL LIGHT CLIMBS THE USER'S LEGS.
			FCataclysmVisualPlace Place;
			Place.At = Place.Toward = Whose->GetActorLocation();
			Place.Body = Whose;
			FCataclysmSkillVisuals::Play(Whose, FCataclysmFeedingDarkLook::SkillRow, ECataclysmVisualMoment::Fed, FName(TEXT("Void")), Place);
		}
		It.RemoveCurrent();
	}
	if (JustDied.IsEmpty() && Bites.IsEmpty() && Bodies.IsEmpty() && Lumps.IsEmpty())
	{
		Destroy();
	}
}

void ACataclysmDarkFeast::EndPlay(const EEndPlayReason::Type Reason)
{
	// NO BODY STAYS HALF IN THE FLOOR.
	for (FGoesDown& One : Bodies)
	{
		MoveTheBody(One, 0.0f);
	}
	Bodies.Reset();
	Super::EndPlay(Reason);
}
