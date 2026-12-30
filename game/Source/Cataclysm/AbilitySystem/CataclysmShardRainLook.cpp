// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmShardRainLook.h"

#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Algo/Count.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

const TCHAR* const FCataclysmShardRainLook::SkillRow = TEXT("Void_Staff_Special");
const TCHAR* const FCataclysmShardRainLook::Model = TEXT("/Game/Effects/Meshes/SM_Void_Glass.SM_Void_Glass");
const TCHAR* const FCataclysmShardRainLook::Material = TEXT("/Game/Effects/Materials/M_Void_Glass.M_Void_Glass");

namespace CataclysmShardRainLookFile
{
	using EMoment = ECataclysmVisualMoment;
	using EPart = ECataclysmBodyPart;

	/** WHERE THEY STICK, one after another, so that three in one enemy stand apart. How far the skin is from the bone, as a share of the body's radius. */
	struct FSticks
	{
		EPart Part;
		double SkinShare;
	};
	constexpr FSticks Parts[] = {{EPart::Chest, 0.32}, {EPart::LeftUpperArm, 0.20}, {EPart::Hips, 0.34}, {EPart::RightUpperArm, 0.20}, {EPart::LeftThigh, 0.24}, {EPart::RightThigh, 0.24}};

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		return SkillRow == FName(FCataclysmShardRainLook::SkillRow)
			&& (!Moment.IsSet() || *Moment == EMoment::Shoulders || *Moment == EMoment::Flight || *Moment == EMoment::Hit);
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		return Has(SkillRow, {}) ? TArray<FString>{FCataclysmShardRainLook::Model, FCataclysmShardRainLook::Material} : TArray<FString>();
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (Moment != EMoment::Hit || !Has(SkillRow, Moment) || !Place.Body)
		{
			return;
		}
		if (ACataclysmShardRain* Its = ACataclysmShardRain::Of(User))
		{
			Its->Strikes(*const_cast<AActor*>(Place.Body), Place.Toward - Place.At);
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		const bool bAsked = Has(SkillRow, Moment) && (Moment == EMoment::Shoulders || (Moment == EMoment::Flight && On));
		ACataclysmShardRain* Its = bAsked ? ACataclysmShardRain::Of(User) : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		if (Moment == EMoment::Shoulders)
		{
			Its->BeginRising();
			return Its;
		}
		// WHAT IS LOOSED BESIDE THE USER, out of the ring its enchantment gathers, or by a trap or a gadget, sets off from there.
		constexpr double AtTheUserCm = 40.0;
		Its->Flies(*On, !Place.bFromADevice && FVector::DistSquared2D(On->GetComponentLocation(), User.GetActorLocation()) < FMath::Square(AtTheUserCm));
		return Its;
	}

	bool End(AActor& Shown)
	{
		// WHAT FLIES ENDS WITH ITS SHOT, so this is only ever the end of those that come up.
		ACataclysmShardRain* Its = Cast<ACataclysmShardRain>(&Shown);
		if (Its)
		{
			Its->StopRising();
		}
		return Its != nullptr;
	}

	/** Its +X along this way, rolled about it. */
	FQuat Along(const FVector& Way, float RolledDegrees)
	{
		return Way.ToOrientationQuat() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(RolledDegrees));
	}
}

const FCataclysmOtherLook FCataclysmShardRainLook::Look = {&CataclysmShardRainLookFile::Has, &CataclysmShardRainLookFile::FilesOf, &CataclysmShardRainLookFile::Play,
														   &CataclysmShardRainLookFile::Begin, &CataclysmShardRainLookFile::End};

FCataclysmShardRainLook::FRoom FCataclysmShardRainLook::RoomFor(TConstArrayView<float> AgesInSeconds)
{
	if (AgesInSeconds.ContainsByPredicate([](float Age) { return Age < 0.001f; }))
	{
		return {false, INDEX_NONE};
	}
	if (AgesInSeconds.Num() < MostInOne)
	{
		return {};
	}
	int32 Oldest = 0;
	for (int32 Index = 1; Index < AgesInSeconds.Num(); ++Index)
	{
		Oldest = AgesInSeconds[Index] > AgesInSeconds[Oldest] ? Index : Oldest;
	}
	return AgesInSeconds[Oldest] >= StaysAtLeastSeconds ? FRoom{true, Oldest} : FRoom{false, INDEX_NONE};
}

ACataclysmShardRain::ACataclysmShardRain()
{
	PrimaryActorTick.bCanEverTick = true;
	// AFTER THE BODIES HAVE MOVED, or a piece would lag behind the one it is in.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Glass = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Glass"));
	Glass->SetupAttachment(GetRootComponent());
	// ONLY A LOOK, as `UCataclysmModelLookStore::Make` says it.
	Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glass->SetGenerateOverlapEvents(false);
	Glass->SetCanEverAffectNavigation(false);
	Glass->SetCastShadow(false);
	Glass->SetAffectDistanceFieldLighting(false);
	Glass->SetAffectDynamicIndirectLighting(false);
	Glass->SetNumCustomDataFloats(NumbersEach);
	Glass->SetHasPerInstancePrevTransforms(true);
}

ACataclysmShardRain* ACataclysmShardRain::Of(const AActor& User)
{
	static TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmShardRain>> All;
	for (auto It = All.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (const TWeakObjectPtr<ACataclysmShardRain>* Known = All.Find(&User); Known && !Known->Get()->IsActorBeingDestroyed())
	{
		return Known->Get();
	}
	UWorld* World = User.GetWorld();
	UStaticMesh* Mesh = FCataclysmReadyAssets::Get<UStaticMesh>(FCataclysmShardRainLook::Model);
	UMaterialInterface* Look = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmShardRainLook::Material);
	if (!World || !Mesh || !Look)
	{
		return nullptr;
	}
	FActorSpawnParameters Asked;
	Asked.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Asked.ObjectFlags |= RF_Transient;
	ACataclysmShardRain* Made = World->SpawnActor<ACataclysmShardRain>(User.GetActorLocation(), FRotator::ZeroRotator, Asked);
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Glass->SetStaticMesh(Mesh);
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Look, Made->Glass);
	FLinearColor Primary;
	FLinearColor Secondary;
	if (Paint && UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
	{
		Paint->SetVectorParameterValue(TEXT("Violet"), Primary);
	}
	Made->Glass->SetMaterial(0, Paint);
	All.Add(&User, Made);
	return Made;
}

int32 ACataclysmShardRain::StuckIn(const AActor& Body) const
{
	return static_cast<int32>(Algo::CountIf(Stuck, [&Body](const FStuck& One) { return One.Body == &Body; }));
}

TOptional<FVector> ACataclysmShardRain::FirstFlyingAt() const
{
	return Flying.IsEmpty() ? TOptional<FVector>() : TOptional<FVector>(Flying[0].Was);
}

void ACataclysmShardRain::BeginRising()
{
	bRises = true;
	RisesFrom = GetWorld()->GetTimeSeconds();
	ThrewAt = -1.0;
	EverySeconds = FirstEverySeconds;
}

void ACataclysmShardRain::StopRising()
{
	FTransform Waits;
	// THE ONE THAT HAD COME UP FALLS, when it is far enough out to be seen.
	if (bRises && BehindTheShoulder(Waits) && GetWorld()->GetTimeSeconds() - RisesFrom > 0.5 * EverySeconds)
	{
		Break(Waits.GetLocation(), FVector::DownVector, 1);
	}
	bRises = false;
}

bool ACataclysmShardRain::BehindTheShoulder(FTransform& Out) const
{
	const AActor* Whose = User.Get();
	if (!Whose)
	{
		return false;
	}
	const FVector Ahead = Whose->GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Side = FVector::UpVector ^ Ahead;
	// THE LEFT ONE, over which the free hand sends them.
	FVector Shoulder = FCataclysmBodySlide::SeenAt(*Whose) + FVector(0.0, 0.0, Whose->GetSimpleCollisionHalfHeight() * 0.55) - Side * 18.0;
	const ACharacter* Body = Cast<ACharacter>(Whose);
	const USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	if (const FName Bone = FCataclysmBodyBones::Find(Mesh, ECataclysmBodyPart::LeftUpperArm); !Bone.IsNone())
	{
		Shoulder = Mesh->GetSocketLocation(Bone);
	}
	// NOT ONE BEHIND THE OTHER ON THE SAME SPOT.
	const double In = 12.0 * (Threw % 3 - 1);
	const FVector At = Shoulder - Ahead * (34.0 + FMath::Abs(In) * 0.6) - Side * (6.0 - 1.6 * In) + FVector(0.0, 0.0, 30.0 + 0.8 * In);
	Out = FTransform(CataclysmShardRainLookFile::Along(Ahead * 0.55 + FVector::UpVector - Side * 0.02 * In, Threw * 97.0f), At);
	return true;
}

void ACataclysmShardRain::Flies(USceneComponent& Shot, bool bFromTheUser)
{
	const double Now = GetWorld()->GetTimeSeconds();
	FFlying& One = Flying.AddDefaulted_GetRef();
	One.Shot = &Shot;
	One.At = Now;
	One.Was = Shot.GetComponentLocation();
	One.Own = FMath::Frac(Threw * 0.381966f);
	const ACataclysmProjectile* Its = Cast<ACataclysmProjectile>(Shot.GetOwner());
	One.Way = (Its ? Its->TravelDirection() : Shot.GetForwardVector()).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	FTransform Waited;
	if (bFromTheUser && BehindTheShoulder(Waited))
	{
		One.bSetsOff = true;
		One.From = Waited.GetLocation();
		One.Lay = Waited.GetRotation();
		One.Was = One.From;
	}
	++Threw;
	// THE NEXT ONE COMES UP IN THE TIME THERE IS UNTIL IT GOES. Several loosed together say nothing about that.
	if (ThrewAt >= 0.0 && Now - ThrewAt > 0.01)
	{
		EverySeconds = FMath::Clamp(static_cast<float>(Now - ThrewAt), 0.04f, 0.5f);
	}
	ThrewAt = Now;
	RisesFrom = Now;
}

void ACataclysmShardRain::Strikes(AActor& Body, const FVector& Way)
{
	using namespace CataclysmShardRainLookFile;
	const double Now = GetWorld()->GetTimeSeconds();
	FVector Flew = Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Middle = FCataclysmBodySlide::SeenAt(Body);
	// THE ONE THAT STRUCK IS THE NEAREST IN THE AIR. It does not break when its shot ends here, and one that pierces flies on.
	FFlying* Nearest = nullptr;
	for (FFlying& One : Flying)
	{
		const USceneComponent* Shot = One.Shot.Get();
		const double Off = FVector::Dist2D(Shot ? Shot->GetComponentLocation() : One.Was, Middle);
		const USceneComponent* Best = Nearest ? Nearest->Shot.Get() : nullptr;
		if (Off < Body.GetSimpleCollisionRadius() + 250.0 && (!Nearest || Off < FVector::Dist2D(Best ? Best->GetComponentLocation() : Nearest->Was, Middle)))
		{
			Nearest = &One;
		}
	}
	if (Nearest)
	{
		Nearest->bStruck = true;
		Flew = Nearest->Way;
	}

	const double Radius = FMath::Max(20.0, static_cast<double>(Body.GetSimpleCollisionRadius()));
	const double Height = FMath::Max(80.0, 2.0 * Body.GetSimpleCollisionHalfHeight());
	TArray<float> Ages;
	TArray<int32> Its;
	for (int32 Index = 0; Index < Stuck.Num(); ++Index)
	{
		if (Stuck[Index].Body == &Body)
		{
			Its.Add(Index);
			Ages.Add(static_cast<float>(Now - Stuck[Index].At));
		}
	}
	const FCataclysmShardRainLook::FRoom Room = FCataclysmShardRainLook::RoomFor(Ages);
	if (!Room.bSticks)
	{
		Break(Middle - Flew * Radius * 0.6 + FVector(0.0, 0.0, Height * 0.15), -Flew, 2);
		return;
	}
	// WHERE NONE OF THE OTHERS IS.
	TArray<int32> Taken;
	for (int32 Index = 0; Index < Its.Num(); ++Index)
	{
		if (Index != Room.FallsOut)
		{
			Taken.Add(Stuck[Its[Index]].Part);
		}
	}
	int32 Part = Struck++ % UE_ARRAY_COUNT(Parts);
	while (Taken.Contains(Part))
	{
		Part = (Part + 1) % UE_ARRAY_COUNT(Parts);
	}
	if (Room.FallsOut != INDEX_NONE)
	{
		const int32 Oldest = Its[Room.FallsOut];
		FallOut(Stuck[Oldest]);
		Stuck.RemoveAt(Oldest);
	}
	else if (Stuck.Num() >= FCataclysmShardRainLook::MostStuck)
	{
		// THEY LIE IN THE ORDER THEY CAME.
		FallOut(Stuck[0]);
		Stuck.RemoveAt(0);
	}

	FStuck One;
	One.Body = &Body;
	One.At = Now;
	One.Part = Part;
	One.Own = FMath::Frac(Struck * 0.618034f);
	One.Big = static_cast<float>(FMath::Clamp(Height / 180.0, 0.75, 2.0));
	// THE WAY IT CAME, from a little above, and each a little its own way. One that struck the side the camera does not see is moved round until it is seen.
	FVector In = Flew.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).RotateAngleAxis(FMath::FRandRange(-20.0f, 20.0f), FVector::UpVector);
	const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*GetWorld());
	if (const double Seen = -(In | Camera); Seen < 0.25)
	{
		In = (In - Camera * (0.35 - Seen)).GetSafeNormal2D(UE_SMALL_NUMBER, -Camera);
	}
	double High = FMath::FRandRange(0.35f, 0.75f);
	const ACharacter* Character = Cast<ACharacter>(&Body);
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const FName Bone = FCataclysmBodyBones::Find(Mesh, Parts[Part].Part);
	FVector Joint = Middle + FVector(0.0, 0.0, Height * (0.24 - 0.07 * Part));
	double SkinCm = Radius * 0.7;
	if (!Bone.IsNone())
	{
		One.On = Mesh;
		One.Bone = Bone;
		Joint = Mesh->GetSocketLocation(Bone);
		SkinCm = Radius * Parts[Part].SkinShare;
		if (const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(Body); Trunk && Trunk->bLevel && Parts[Part].Part == EPart::Chest)
		{
			// INTO THE BACK of one that goes on four legs, which is on top.
			High = 2.0;
			SkinCm = 0.24 * Trunk->LongCm;
		}
	}
	else
	{
		One.On = FCataclysmBodySlide::HangsOn(Body);
	}
	USceneComponent* On = One.On.Get();
	if (!On)
	{
		return;
	}
	In = (In - FVector::UpVector * High).GetSafeNormal();
	const FVector Skin = Joint - In * SkinCm;
	const FQuat Lay = Along(In, FMath::FRand() * 360.0f);
	One.Seen = FTransform(Lay, Skin - In * SkinAtCm * StuckLong * One.Big);
	const FTransform Bones = On->GetSocketTransform(One.Bone);
	One.Place = Bones.InverseTransformPosition(One.Seen.GetLocation());
	One.Lay = Bones.GetRotation().Inverse() * Lay;
	Stuck.Add(One);
	Break(Skin, -In, 2);
}

void ACataclysmShardRain::Break(const FVector& At, const FVector& Way, int32 Pieces)
{
	const FVector Out = Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	for (int32 Index = 0; Index < Pieces && Loose.Num() < FCataclysmShardRainLook::MostLoose; ++Index)
	{
		FLoose& One = Loose.AddDefaulted_GetRef();
		One.At = At;
		One.Speed = FMath::VRandCone(Out, 0.9f) * FMath::FRandRange(140.0f, 320.0f) + FVector(0.0, 0.0, 120.0);
		One.Lay = FQuat(FMath::VRand(), FMath::FRand() * UE_TWO_PI);
		One.About = FMath::VRand();
		One.Long = FMath::FRandRange(0.14f, 0.24f);
		One.Wide = FMath::FRandRange(0.3f, 0.5f);
		One.Own = FMath::FRand();
		One.From = GetWorld()->GetTimeSeconds();
	}
}

void ACataclysmShardRain::FallOut(const FStuck& One)
{
	if (Loose.Num() >= FCataclysmShardRainLook::MostLoose)
	{
		return;
	}
	FLoose& Falls = Loose.AddDefaulted_GetRef();
	Falls.At = One.Seen.GetLocation();
	Falls.Lay = One.Seen.GetRotation();
	// BACK THE WAY IT CAME IN.
	Falls.Speed = One.Seen.GetRotation().GetForwardVector() * -90.0;
	Falls.About = One.Seen.GetRotation().GetRightVector();
	Falls.Long = StuckLong * One.Big;
	Falls.Wide = StuckWide * One.Big;
	Falls.Own = One.Own;
	Falls.From = GetWorld()->GetTimeSeconds();
}

void ACataclysmShardRain::Write(const FVector& At, const FVector& Moved, const FQuat& Lay, float Long, float Wide, float Own, float Stick, float Flash, float SeeThrough)
{
	Places.Add(FTransform(Lay, At));
	PlacesBefore.Add(FTransform(Lay, At - Moved));
	Numbers.Append({Long, Wide, Own, Stick, Flash, 0.0f, SeeThrough});
}

void ACataclysmShardRain::ShowTheNext(double Now)
{
	FTransform Waits;
	const AActor* Whose = User.Get();
	if (!bRises || !Whose || Whose->IsHidden() || !BehindTheShoulder(Waits))
	{
		WaitedAt.Reset();
		return;
	}
	// OUT OF THE DARK BEHIND THE BACK, and there a little before it goes.
	const float Up = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(static_cast<float>(Now - RisesFrom) / (EverySeconds * 0.75f), 0.0f, 1.0f), 2.0f);
	const float Sways = static_cast<float>(FMath::Sin(Now * 5.0)) * 2.0f * Up;
	const FVector At = Waits.GetLocation() - FVector(0.0, 0.0, 55.0 * (1.0 - Up) - Sways);
	// A NEW ONE BEGINS LOW, and has not come down from where the last one was.
	const FVector Moved = WaitedAt && Now > RisesFrom ? At - *WaitedAt : FVector::ZeroVector;
	WaitedAt = At;
	Write(At, Moved, Waits.GetRotation(), FliesLong * Up, FliesWide * Up, FMath::Frac(Threw * 0.381966f));
}

void ACataclysmShardRain::ShowTheFlying(double Now)
{
	using namespace CataclysmShardRainLookFile;
	for (auto It = Flying.CreateIterator(); It; ++It)
	{
		const USceneComponent* Shot = It->Shot.Get();
		if (!Shot || !Shot->GetOwner() || Shot->GetOwner()->IsActorBeingDestroyed())
		{
			if (!It->bStruck)
			{
				// AT THE END OF ITS WAY OR ON A WALL.
				Break(It->Was, -It->Way, 3);
			}
			It.RemoveCurrent();
			continue;
		}
		const ACataclysmProjectile* Its = Cast<ACataclysmProjectile>(Shot->GetOwner());
		It->Way = (Its ? Its->TravelDirection() : It->Way).GetSafeNormal(UE_SMALL_NUMBER, It->Way);
		const float Gone = static_cast<float>(Now - It->At);
		const float On = It->bSetsOff ? FMath::SmoothStep(0.0f, 1.0f, Gone / SetsOffSeconds) : 1.0f;
		const FVector Before = It->Was;
		It->Was = FMath::Lerp(It->From, Shot->GetComponentLocation(), static_cast<double>(On));
		if (!It->bSetsOff)
		{
			It->Was = Shot->GetComponentLocation();
		}
		// ONCE ABOUT ITS OWN WAY as far as it flies, so that its one bright edge comes round to the camera.
		const FQuat Flies = Along(It->Way, It->Own * 360.0f + Gone * 540.0f);
		const FVector Moved = It->Was - Before;
		Write(It->Was, Moved, FQuat::Slerp(It->Lay, Flies, On), FliesLong, FliesWide, It->Own, /*Stick=*/0.0f, /*Flash=*/On);
		if (Flying.Num() > FCataclysmShardRainLook::MostWithATail || On < 1.0f)
		{
			continue;
		}
		for (int32 Piece = 1; Piece <= 2; ++Piece)
		{
			// SMALL PIECES THAT CAME OFF IT, close behind and beside its way.
			const float Turned = It->Own * 360.0f + Piece * 150.0f + Gone * 300.0f;
			const FVector Beside = Along(It->Way, Turned).GetRightVector() * (7.0 + 4.0 * Piece);
			Write(It->Was - It->Way * (34.0 + 36.0 * Piece) + Beside, Moved, Along(It->Way, Turned * 3.0f), 0.26f - 0.06f * Piece, 0.42f - 0.08f * Piece,
				  FMath::Frac(It->Own + 0.37f * Piece), 0.0f, 1.0f);
		}
	}
}

void ACataclysmShardRain::ShowTheStuck(double Now)
{
	for (auto It = Stuck.CreateIterator(); It; ++It)
	{
		const AActor* Body = It->Body.Get();
		const USceneComponent* On = It->On.Get();
		const bool bHere = Body && On && !Body->IsActorBeingDestroyed();
		const bool bDead = bHere && UCataclysmSkillEffects::IsDead(Body);
		if (bDead && It->DiedAt < 0.0)
		{
			It->DiedAt = Now;
		}
		const float Age = static_cast<float>(Now - It->At);
		// FOR AS LONG AS IT HAS THE VOID SPLINTER, whoever laid that anew.
		const bool bLost = bDead ? Now > It->DiedAt + StaysInTheDeadSeconds
								 : Age > NotAskedForSeconds && !UCataclysmSkillEffects::HasTag(Body, UCataclysmDebuffs::VoidSplinterTag());
		if (!bHere || bLost)
		{
			// OUT OF THE LIVING it falls; in the dead it is gone by now.
			if (!bDead)
			{
				FallOut(*It);
			}
			It.RemoveCurrent();
			continue;
		}
		const FTransform Bones = On->GetSocketTransform(It->Bone);
		// IT QUIVERS as it goes in.
		const float Quivers = Age < 0.25f ? 0.10f * FMath::Sin(Age * 90.0f) * (1.0f - Age / 0.25f) : 0.0f;
		const FVector Before = It->Seen.GetLocation();
		It->Seen = FTransform(Bones.GetRotation() * It->Lay * FQuat(FVector::UpVector, Quivers), Bones.TransformPosition(It->Place));
		if (Body->IsHidden())
		{
			continue;
		}
		Write(It->Seen.GetLocation(), It->Seen.GetLocation() - Before, It->Seen.GetRotation(), StuckLong * It->Big, StuckWide * It->Big, It->Own, FMath::Min(1.0f, Age / 0.06f), FMath::Max(0.0f, 1.0f - Age / 0.2f),
			  bDead ? FMath::Clamp(static_cast<float>(Now - It->DiedAt) / StaysInTheDeadSeconds * 2.0f - 1.0f, 0.0f, 1.0f) : 0.0f);
	}
}

void ACataclysmShardRain::ShowTheLoose(double Now, float DeltaSeconds)
{
	for (auto It = Loose.CreateIterator(); It; ++It)
	{
		const float Share = static_cast<float>(Now - It->From) / FallsSeconds;
		if (Share >= 1.0f)
		{
			It.RemoveCurrentSwap();
			continue;
		}
		It->Speed.Z -= 980.0 * DeltaSeconds;
		It->At += It->Speed * DeltaSeconds;
		It->Lay = FQuat(It->About, 9.0f * DeltaSeconds) * It->Lay;
		// IT IS GONE IN FINE DOTS before it could be seen to sink into the floor.
		Write(It->At, It->Speed * DeltaSeconds, It->Lay, It->Long, It->Wide, It->Own, 0.0f, 0.0f, FMath::Clamp((Share - 0.4f) / 0.6f, 0.0f, 1.0f));
	}
}

void ACataclysmShardRain::Draw()
{
	const int32 Shown = Places.Num();
	if (Shown == 0)
	{
		if (Glass->GetInstanceCount() > 0)
		{
			Glass->ClearInstances();
		}
		return;
	}
	// THOSE THAT ARE LEFT OVER from the frame before lie in the first, as large as nothing: to take one away builds all anew.
	for (int32 Index = Shown; Index < Glass->GetInstanceCount(); ++Index)
	{
		const FTransform First = Places[0];
		Places.Add(First);
		PlacesBefore.Add(First);
		Numbers.Append({0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f});
	}
	for (int32 Index = Glass->GetInstanceCount(); Index < Places.Num(); ++Index)
	{
		Glass->AddInstance(Places[Index], /*bWorldSpace=*/true);
	}
	Glass->BatchUpdateInstancesTransforms(0, Places, PlacesBefore, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/false, /*bTeleport=*/false);
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		Glass->SetCustomData(Index, MakeArrayView(Numbers.GetData() + Index * NumbersEach, NumbersEach), /*bMarkRenderStateDirty=*/false);
	}
	Glass->MarkRenderInstancesDirty();
}

void ACataclysmShardRain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const AActor* Whose = User.Get();
	bRises &= Whose && !UCataclysmSkillEffects::IsDead(Whose);
	Places.Reset();
	PlacesBefore.Reset();
	Numbers.Reset();
	ShowTheNext(Now);
	ShowTheFlying(Now);
	ShowTheStuck(Now);
	ShowTheLoose(Now, DeltaSeconds);
	Draw();
	if (!bRises && Flying.IsEmpty() && Stuck.IsEmpty() && Loose.IsEmpty())
	{
		Destroy();
	}
}
