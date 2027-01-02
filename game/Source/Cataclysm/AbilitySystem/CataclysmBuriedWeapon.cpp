// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBuriedWeapon.h"
// For the ailment a throwing row states, laid on each new host. Issue #2885.
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmSeenBody.h"
#include "AbilitySystem/CataclysmAilments.h"
// For the colour of what the throwing skill shows on it, and those looks. 2026-12-23.
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
// For what a blow resolved to, so a burn is refused on an evaded one.
// Issue #1156.
#include "AbilitySystem/CataclysmDamageCalculation.h"
// For the Fervour the axe's next landing earns its thrower. Issue #1515.
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
// For whether a host's death is its thrower's kill. 2026-12-21.
#include "AbilitySystem/CataclysmKillFervour.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Cataclysm.h"
#include "Character/CataclysmBodySlide.h"
// For drawing the weapon in the creature it is buried in. Issue #2872.
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameplayTagsManager.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/ScopeExit.h"
// For counting the buried weapons of one skill and thrower, Hungering Soul's limit. 2026-12-10.
#include "UObject/UObjectIterator.h"

const TCHAR* const UCataclysmBuriedWeapon::LogPrefix = TEXT("BURIED WEAPON: ");

namespace CataclysmBuriedWeaponLeap
{
	/**
	 * Every creature whose death is tearing a buried weapon free at this moment, outermost first. Issue #2872.
	 *
	 * NONE OF THEM IS RECORDED DEAD YET: `UCataclysmSkillEffects::MarkDead` tags a creature after its hooks, and this
	 * runs inside them. So each is left out of every search by name, and a death already here is not torn again. Raw
	 * pointers, because every entry is added and removed inside one call of `LeapFromDying` on the stack, in which
	 * nothing is collected.
	 */
	TArray<const AActor*>& TearingFree()
	{
		static TArray<const AActor*> Each;
		return Each;
	}

	/** What a weapon carries from one host to the next, copied out of its component before anything can change it. */
	struct FCarried
	{
		float RangeCm = 0.0f;
		float DamagePercent = 0.0f;
		bool bBurns = false;
		FGameplayTagContainer SkillTags;
		TWeakObjectPtr<AActor> Caster;
		TWeakObjectPtr<AActor> CastBy;
		FName SkillRow;
		FName Base;
		float Kept = 0.6f;
		FString SkillName;
		int32 Leaps = 0;
		/** What each host left dead pays, and the ailment each new host is given. Issue #2885, N6. */
		float KillFervour = 0.0f;
		FString StatedAilment;
		/** The split, ruled 2026-12-10: hosts it goes into, how much less each split deals, the most at once. */
		int32 SplitHosts = 1;
		float SplitLessPercent = 0.0f;
		int32 MostAtOnce = 0;
		/** Whether, finding nobody in reach, it returns to its thrower (DTH-WND-H-4, 2026-12-14). */
		bool bReturnsWhenNothingInReach = false;
	};

	/** The skill's name for a log line, or "A buried" weapon's when it was buried by no skill. */
	FString WhoseWeapon(const FString& SkillName)
	{
		return SkillName.IsEmpty() ? FString(TEXT("A buried")) : FString::Printf(TEXT("%s's"), *SkillName);
	}

	/** The damage type its looks are drawn as: the thrower's own, or the throwing skill's, as every look of that skill's. */
	FName TypeDrawnAs(const AActor* Thrower, const FGameplayTagContainer& SkillTags)
	{
		static const FGameplayTag Element =
			UGameplayTagsManager::Get().RequestGameplayTag(FName(TEXT("Element")), /*ErrorIfNotFound=*/false);
		for (const FGameplayTag& Tag : SkillTags)
		{
			if (Element.IsValid() && Tag != Element && Tag.MatchesTag(Element))
			{
				return UCataclysmCastEffect::DamageTypeFor(Thrower, Tag);
			}
		}
		return UCataclysmCastEffect::DamageTypeFor(Thrower, FGameplayTag());
	}

	/** Shows it tearing from one body to the next, along the line between them, and its blow on that one. A leap has no skill to ask. */
	void ShowTheLeap(const AActor* Thrower, FName SkillRow, const FGameplayTagContainer& SkillTags, const FVector& From, const AActor& Next,
					 bool bLanded)
	{
		if (!Thrower || SkillRow.IsNone())
		{
			return;
		}
		const FName Type = TypeDrawnAs(Thrower, SkillTags);
		FCataclysmVisualPlace Place;
		Place.At = From;
		Place.Toward = FCataclysmBodySlide::SeenAt(Next);
		Place.Body = &Next;
		FCataclysmSkillVisuals::Play(Thrower, SkillRow, ECataclysmVisualMoment::TornFree, Type, Place);
		if (!bLanded)
		{
			return;
		}
		Place.At = FCataclysmBodySlide::SeenAt(Next);
		Place.Toward = Place.At + (Place.At - From).GetSafeNormal2D() * 100.0;
		FCataclysmSkillVisuals::Play(Thrower, SkillRow, ECataclysmVisualMoment::Hit, Type, Place);
	}
}

namespace CataclysmBuriedWeaponOrder
{
	/** The lodged order the last `BuryIn` gave; the next is one more. Ruled 2026-12-10. */
	int64 LastLodged = 0;
}

UCataclysmBuriedWeapon* UCataclysmBuriedWeapon::BuryIn(
	AActor* Target, AActor* Caster, float RangeCm, float InDamagePercent,
	const FGameplayTagContainer& InSkillTags, bool bInBurns, const TWeakObjectPtr<AActor>& InCastBy, FName InSkillRow)
{
	if (!IsValid(Target) || RangeCm <= 0.0f)
	{
		return nullptr;
	}

	// REFRESHED RATHER THAN ADDED TO. Two Harrowers in one creature are one
	// buried axe, which matches the one-stack rule the design states for
	// ailments and damage over time.
	UCataclysmBuriedWeapon* Buried =
		Target->FindComponentByClass<UCataclysmBuriedWeapon>();
	if (!Buried)
	{
		Buried = NewObject<UCataclysmBuriedWeapon>(Target);
		if (!Buried)
		{
			return nullptr;
		}
		Buried->RegisterComponent();
	}

	// WHEN IT WAS LODGED: now, a refresh included, since a refresh is a weapon lodged again. Ruled 2026-12-10.
	Buried->LodgedOrder = ++CataclysmBuriedWeaponOrder::LastLodged;
	Buried->RangeCm = RangeCm;
	Buried->DamagePercent = InDamagePercent;
	Buried->SkillTags = InSkillTags;
	Buried->bBurns = bInBurns;
	Buried->Caster = Caster;
	Buried->CastBy = InCastBy;
	Buried->SkillRow = InSkillRow;
	Buried->Base = UCataclysmWeaponMeshes::WornAs(Caster, WeaponBaseFor(InSkillTags), InSkillRow);
	Buried->Kept = UCataclysmWeaponMeshes::WornKept(Caster, WeaponBaseFor(InSkillTags), InSkillRow);

	// AND NOTHING IT WOULD PAY OR LAY, until the caller says otherwise. Issue #2885, N6: a throw whose row states
	// `KillFervour` or `Ailment` writes them back after this call, and a leap carries them on; a refresh by any other
	// weapon -- a Harrower in a creature a Hungering Soul lodged in -- leaves a weapon that pays and lays nothing.
	Buried->KillFervour = 0.0f;
	Buried->StatedAilment.Reset();
	// AND NO SPLIT, written back as they are (ruled 2026-12-10).
	Buried->SplitHosts = 1;
	Buried->SplitLessPercent = 0.0f;
	Buried->MostAtOnce = 0;
	return Buried;
}

FName UCataclysmBuriedWeapon::WeaponBaseFor(const FGameplayTagContainer& InSkillTags)
{
	static const FString WeaponTagStem = TEXT("Item.Weapon.");
	for (const FGameplayTag& Tag : InSkillTags)
	{
		const FString Name = Tag.GetTagName().ToString();
		if (Name.StartsWith(WeaponTagStem) && Name.Len() > WeaponTagStem.Len())
		{
			return FName(*FString::Printf(TEXT("Weapon_%s"), *Name.RightChop(WeaponTagStem.Len())));
		}
	}
	return NAME_None;
}

bool UCataclysmBuriedWeapon::DrawIn(const FVector& CameFrom)
{
	// A SKILL WHOSE OWN FIGURE IS WHAT LODGES has no weapon in the body beside it (Hungering Soul's starved face).
	const bool bOwnFigure = FCataclysmSkillBodies::BuriesItsOwnFigure(SkillRow);
	if (bOwnFigure && DrawnWeapon)
	{
		// ONE THAT ANOTHER SKILL LODGED HERE BEFORE IT.
		DrawnWeapon->DestroyComponent();
		DrawnWeapon = nullptr;
	}
	const bool bDrawn = !bOwnFigure && DrawWeaponIn(GetOwner(), Base, CameFrom, DrawnWeapon, Kept);

	// WHAT THE THROWING SKILL SHOWS ON IT, begun again where it now is. The looks are the thrower's, so nothing without one.
	FCataclysmSkillVisuals::EndLasting(Looks);
	AActor* const Thrower = Caster.Get();
	const AActor* const Host = GetOwner();
	if (Thrower && Host && !SkillRow.IsNone())
	{
		FName Bone = NAME_None;
		USceneComponent* On = bDrawn ? DrawnWeapon.Get() : PartNearest(*Host, Host->GetActorLocation(), Bone);
		if (On)
		{
			// AT THE HEAD, WHICH IS IN THE BODY, and not at the grip.
			const FVector Head = bDrawn ? UCataclysmWeaponMeshes::StrikingPart(UCataclysmWeaponMeshes::LoadTable(), Base,
																				 DrawnWeapon->GetStaticMesh()->GetBounds())
										: FVector::ZeroVector;
			Looks = FCataclysmSkillVisuals::BeginLasting(Thrower, SkillRow, CataclysmBuriedWeaponLeap::TypeDrawnAs(Thrower, SkillTags),
														 ECataclysmVisualMoment::Buried, On, Bone, Head);
		}
	}
	return bDrawn;
}

USceneComponent* UCataclysmBuriedWeapon::PartNearest(const AActor& Host, const FVector& Where, FName& OutBone)
{
	OutBone = NAME_None;
	const ACharacter* const Body = Cast<ACharacter>(&Host);
	USkeletalMeshComponent* const Drawn = Body ? Body->GetMesh() : nullptr;
	if (Drawn && Drawn->GetSkeletalMeshAsset())
	{
		// A BONE THAT CARRIES A PART OF THE BODY, where the model says which those are: the bones a hand is aimed with lie in the air.
		OutBone = Drawn->FindClosestBone(Where, nullptr, 0.0f, /*bRequirePhysicsAsset=*/true);
		if (OutBone.IsNone())
		{
			OutBone = Drawn->FindClosestBone(Where);
		}
		return Drawn;
	}
	return FCataclysmBodySlide::HangsOn(Host);
}

FName UCataclysmBuriedWeapon::BaseOf(const ACataclysmProjectile& Shot, const FGameplayTagContainer& InSkillTags, FName InSkillRow)
{
	return Shot.ThrownBase.IsNone() ? UCataclysmWeaponMeshes::WornAs(Shot.GetOwner(), WeaponBaseFor(InSkillTags), InSkillRow) : Shot.ThrownBase;
}

float UCataclysmBuriedWeapon::KeptOf(const ACataclysmProjectile& Shot, const FGameplayTagContainer& InSkillTags, FName InSkillRow)
{
	return Shot.ThrownBase.IsNone() ? UCataclysmWeaponMeshes::WornKept(Shot.GetOwner(), WeaponBaseFor(InSkillTags), InSkillRow) : Shot.ThrownKept;
}

bool UCataclysmBuriedWeapon::DrawWeaponIn(AActor* Host, FName InBase, const FVector& CameFrom, TObjectPtr<UStaticMeshComponent>& InOutDrawn, const float InKept)
{
	if (!IsValid(Host) || !Host->GetRootComponent())
	{
		return false;
	}

	// THE MESH THE HAND DRAWS FOR THE THROWING SKILL'S WEAPON, through the same table and lookup the player character
	// uses. A BASE WHOSE MESH DID NOT LOAD IS NOT ASKED AGAIN IN THIS RUN: `MeshFor` warns each time, which is each
	// time in a worktree without the art pack, and a throw buries a weapon every few seconds; once says it.
	static TSet<FName> BasesWithNoMesh;
	if (InBase.IsNone() || BasesWithNoMesh.Contains(InBase))
	{
		return false;
	}
	float Scale = 1.0f;
	UStaticMesh* Mesh = UCataclysmWeaponMeshes::MeshFor(UCataclysmWeaponMeshes::LoadTable(), InBase, Scale);
	if (!Mesh)
	{
		BasesWithNoMesh.Add(InBase);
		return false;
	}

	if (!InOutDrawn)
	{
		InOutDrawn = NewObject<UStaticMeshComponent>(Host, NAME_None);
		if (!InOutDrawn)
		{
			return false;
		}
		// NO COLLISION. It is a picture of an axe: a static mesh blocks the visibility channel by default, which would
		// catch the cursor's aim and a shot's line of sight on the creature it is buried in.
		InOutDrawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		InOutDrawn->SetGenerateOverlapEvents(false);
		InOutDrawn->SetCanEverAffectNavigation(false);
		InOutDrawn->SetupAttachment(Host->GetRootComponent());
		InOutDrawn->RegisterComponent();
	}
	InOutDrawn->SetStaticMesh(Mesh);
	CataclysmPlayerFigure::KeptAs(*InOutDrawn, InKept);

	// IN THE SIDE IT CAME FROM, two thirds of the body's radius out and a third of the way up from its middle, WITH ITS STRIKING PART
	// THERE (2026-12-23) and not its grip: an axe's edge in the body and its haft leaning back out of it, a blade's point in it.
	// OF THE BODY THAT IS SEEN (2026-12-30): it hung 12 cm over a hound's back and 5 over an Imp's head.
	const FVector Middle = FCataclysmSeenBody::OnTheSeen(*Host, Host->GetActorLocation());
	FVector Toward = Middle - CameFrom;
	Toward.Z = 0.0f;
	if (!Toward.Normalize())
	{
		Toward = Host->GetActorForwardVector() * -1.0f;
	}
	float BodyRadius = 0.0f;
	float BodyHalfHeight = 0.0f;
	Host->GetSimpleCollisionCylinder(BodyRadius, BodyHalfHeight);
	const FVector Where = Middle - Toward * BodyRadius * (2.0f / 3.0f) + FVector(0.0f, 0.0f, FCataclysmSeenBody::HeightCm(*Host) / 6.0f);
	// ON THE PART OF THE BODY IT IS IN, and not on the creature's middle, which stays upright while the body is thrown down.
	FName Bone = NAME_None;
	if (USceneComponent* const Part = PartNearest(*Host, Where, Bone))
	{
		InOutDrawn->AttachToComponent(Part, FAttachmentTransformRules::KeepWorldTransform, Bone);
	}
	const FTransform Sits = UCataclysmWeaponMeshes::LodgedFor(UCataclysmWeaponMeshes::LoadTable(), InBase, Mesh->GetBounds(), Scale, Where, Toward);
	InOutDrawn->SetWorldLocationAndRotation(Sits.GetLocation(), Sits.GetRotation());
	InOutDrawn->SetWorldScale3D(Sits.GetScale3D());
	return true;
}

const TCHAR* const UCataclysmBuriedWeapon::SplitHostsStat = TEXT("buried_weapon_split_hosts");
const TCHAR* const UCataclysmBuriedWeapon::SplitLessPercentStat = TEXT("buried_weapon_split_less_percent");
const TCHAR* const UCataclysmBuriedWeapon::MostAtOnceStat = TEXT("buried_weapon_most_at_once");

namespace CataclysmBuriedWeaponOrder
{
	/**
	 * Every buried weapon of this skill row and this thrower in a living creature in `World`, leaving out any in
	 * `Leaving`. A few at a time exist, and this is asked only for a weapon with a limit, so walking them all is cheap.
	 * Hungering Soul's "up to 4 souls at once", ruled 2026-12-10 (S4).
	 */
	TArray<UCataclysmBuriedWeapon*> HeldBy(const UWorld* World, const AActor* Thrower, FName Row,
										   const TArray<const AActor*>& Leaving)
	{
		TArray<UCataclysmBuriedWeapon*> Held;
		if (!World || !Thrower)
		{
			return Held;
		}
		for (TObjectIterator<UCataclysmBuriedWeapon> It; It; ++It)
		{
			UCataclysmBuriedWeapon* One = *It;
			const AActor* Host = One ? One->GetOwner() : nullptr;
			if (!IsValid(One) || !IsValid(Host) || Host->GetWorld() != World || One->RangeCm <= 0.0f
				|| One->Caster.Get() != Thrower || One->SkillRow != Row || Leaving.Contains(Host)
				|| UCataclysmSkillEffects::IsDead(Host))
			{
				continue;
			}
			Held.Add(One);
		}
		return Held;
	}
}

int32 UCataclysmBuriedWeapon::HeldAtOnce(const UWorld* World, const AActor* Thrower, FName Row,
										 const TArray<const AActor*>& Leaving)
{
	return CataclysmBuriedWeaponOrder::HeldBy(World, Thrower, Row, Leaving).Num();
}

int32 UCataclysmBuriedWeapon::KeepAtMost(const UWorld* World, const AActor* Thrower, FName Row, int32 Most)
{
	if (Most <= 0)
	{
		return 0;
	}
	TArray<UCataclysmBuriedWeapon*> Held =
		CataclysmBuriedWeaponOrder::HeldBy(World, Thrower, Row, TArray<const AActor*>());
	// THE OLDEST FIRST: the lowest lodged order.
	Held.Sort([](const UCataclysmBuriedWeapon& A, const UCataclysmBuriedWeapon& B)
	{
		return A.LodgedOrder < B.LodgedOrder;
	});
	int32 TakenOut = 0;
	for (int32 Each = 0; Held.Num() - TakenOut > Most; ++Each)
	{
		UCataclysmBuriedWeapon* Oldest = Held[Each];
		UE_LOG(LogCataclysm, Display,
			TEXT("%s%s weapon is taken out of %s, the oldest of %d held where %d at once is the most."),
			LogPrefix, *CataclysmBuriedWeaponLeap::WhoseWeapon(Oldest->SkillName), *GetNameSafe(Oldest->GetOwner()),
			Held.Num(), Most);
		Oldest->TakeOut();
		++TakenOut;
	}
	return TakenOut;
}

void UCataclysmBuriedWeapon::TakeOut()
{
	DestroyComponent();
}

void UCataclysmBuriedWeapon::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	FCataclysmSkillVisuals::EndLasting(Looks);
	if (DrawnWeapon)
	{
		DrawnWeapon->DestroyComponent();
		DrawnWeapon = nullptr;
	}
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

bool UCataclysmBuriedWeapon::LeapFromDying(AActor* Dying)
{
	using namespace CataclysmBuriedWeaponLeap;

	if (!IsValid(Dying))
	{
		return false;
	}

	UCataclysmBuriedWeapon* Buried =
		Dying->FindComponentByClass<UCataclysmBuriedWeapon>();
	if (!Buried || Buried->RangeCm <= 0.0f)
	{
		// The ordinary case. Nothing but Harrower buries a weapon.
		return false;
	}

	// A DEATH ALREADY TEARING A WEAPON FREE IS NOT TORN AGAIN. Issue #2872: a second axe in a host this one's leap
	// killed leaps from inside that blow, and the creature this one left is still dying further up the stack, not yet
	// recorded dead; struck again at nought health it would come back here.
	TArray<const AActor*>& Tearing = TearingFree();
	if (Tearing.Contains(Dying))
	{
		return false;
	}
	const int32 TearingBefore = Tearing.Num();
	Tearing.Add(Dying);
	ON_SCOPE_EXIT
	{
		TearingFree().SetNum(TearingBefore);
	};

	// EVERYTHING IT CARRIES, copied before any blow, because a blow can reach this component again.
	FCarried Carried;
	Carried.RangeCm = Buried->RangeCm;
	Carried.DamagePercent = Buried->DamagePercent;
	Carried.bBurns = Buried->bBurns;
	Carried.SkillTags = Buried->SkillTags;
	Carried.Caster = Buried->Caster;
	Carried.CastBy = Buried->CastBy;
	Carried.SkillRow = Buried->SkillRow;
	Carried.Base = Buried->Base;
	Carried.Kept = Buried->Kept;
	Carried.SkillName = Buried->SkillName;
	Carried.Leaps = Buried->Leaps;
	Carried.KillFervour = Buried->KillFervour;
	Carried.StatedAilment = Buried->StatedAilment;
	Carried.SplitHosts = FMath::Max(1, Buried->SplitHosts);
	Carried.SplitLessPercent = FMath::Clamp(Buried->SplitLessPercent, 0.0f, 100.0f);
	Carried.MostAtOnce = FMath::Max(0, Buried->MostAtOnce);
	Carried.bReturnsWhenNothingInReach = Buried->bReturnsWhenNothingInReach;
	const FString Whose = WhoseWeapon(Carried.SkillName);

	// THE HOST IT TEARS FREE OF IS A HOST IT LEAVES DEAD, WHOEVER KILLED IT. Issue #2885, the Death draft's N6, slice
	// DS3: Hungering Soul, "every host it leaves dead gives you 2 Fervour". Paid before the leap, and whether or not a
	// living enemy is in reach to leap to. ONLY WHILE THE THROWER IS HERE: a thrower gone has no pool to fill. Said to be a
	// kill's payment only when the kill is credited to the thrower, so Cold Blood's "your kills give no Fervour" takes no
	// other (2026-12-21).
	if (Carried.KillFervour > 0.0f && Carried.Caster.IsValid())
	{
		UCataclysmFervour::GainStated(UCataclysmTargeting::AbilitySystemOf(Carried.Caster.Get()), Carried.KillFervour,
										 /*bForAKill=*/UCataclysmKillFervour::IsCreditedTo(Dying, Carried.Caster.Get()));
	}

	// THE BODIES THE WEAPON GOES ON FROM, the one it tears free of first. A WEAPON THAT SPLITS GOES INTO SEVERAL HOSTS
	// (ruled 2026-12-10 for the Harrower and Hungering Soul), and each split its blow kills goes on from that body, as
	// the one weapon always has, so this is a list worked through in order rather than one chain. A weapon with no
	// split row takes one host, and the list never holds more than one body at a time: the leap it made before.
	struct FGoingOnFrom
	{
		AActor* From = nullptr;
		/** Where the weapon came into `From` from, once it has leapt: the side it is drawn in, if it stops there. */
		FVector CameIntoFromWhere = FVector::ZeroVector;
		/** What this weapon deals: the thrown figure, less for each split it came out of (S2). */
		float DamagePercent = 0.0f;
		int32 Leaps = 0;
		TWeakObjectPtr<AActor> Caster;
	};
	TArray<FGoingOnFrom> GoingOn;
	GoingOn.Add({Dying, FVector::ZeroVector, Carried.DamagePercent, Carried.Leaps, Carried.Caster});

	// NO BODY IS STRUCK TWICE BY ONE DEATH. A split that survives its blow is not dying, so `Tearing` does not hold it;
	// a second split from another body of the same death would otherwise strike it again.
	TArray<const AActor*> StruckThisDeath;

	// THE LIMIT ON WEAPONS AT ONCE, counted without the one tearing free (S4). Only when a row sets one.
	int32 Held = 0;
	if (Carried.MostAtOnce > 0)
	{
		Held = HeldAtOnce(Dying->GetWorld(), Carried.Caster.Get(), Carried.SkillRow, Tearing);
	}

	int32 LeapsMade = 0;
	int32 Returned = 0;
	for (int32 Next = 0; Next < GoingOn.Num(); ++Next)
	{
		const FGoingOnFrom Going = GoingOn[Next];
		AActor* From = Going.From;
		// THE CASTER IS CREDITED, AND THE DYING CREATURE STANDS IN FOR IT WHEN IT IS
		// GONE. A player who threw the axe and then left, or died, should not stop
		// the axe already in the field from moving on. `FindEnemiesInSphere` needs
		// somebody to decide sides from, and the dying creature knows its own.
		const bool bThrowerIsHere = Going.Caster.IsValid();
		AActor* Credited = bThrowerIsHere ? Going.Caster.Get() : From;
		const FVector FromWhere = From->GetActorLocation();

		TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(
			From->GetWorld(), Credited, FromWhere, Carried.RangeCm);

		// NOT BACK INTO THE CORPSE, NOR INTO ANY BODY THIS CHAIN HAS LEFT. None of them is recorded dead yet, so the
		// search still finds them, and each is dropped by name. NOR INTO ONE THIS DEATH HAS ALREADY STRUCK.
		Nearby.RemoveAll([&Tearing, &StruckThisDeath](const AActor* One)
		{
			return Tearing.Contains(One) || StruckThisDeath.Contains(One);
		});

		// HOW MANY HOSTS: the split's count, nearest first, and no more than the limit leaves room for.
		int32 Hosts = Carried.SplitHosts;
		if (Carried.MostAtOnce > 0)
		{
			Hosts = FMath::Min(Hosts, Carried.MostAtOnce - Held);
		}
		// "WITH NO ENEMY IN REACH, YOUR HUNGERING SOUL RETURNS TO YOU" (DTH-WND-H-4, 2026-12-14): a weapon its thrower's
		// rows send back goes back to the thrower, from this body, instead of staying in it. Only while the thrower is
		// here, and only for nobody in reach: a weapon held back by the limit on weapons at once still stays.
		if (Nearby.IsEmpty() && Carried.bReturnsWhenNothingInReach && Going.Caster.IsValid())
		{
			FCataclysmReturningWeapon Back;
			Back.RangeCm = Carried.RangeCm;
			Back.DamagePercent = Going.DamagePercent;
			Back.bBurns = Carried.bBurns;
			Back.SkillTags = Carried.SkillTags;
			Back.CastBy = Carried.CastBy;
			Back.SkillRow = Carried.SkillRow;
			Back.Base = Carried.Base;
			Back.Kept = Carried.Kept;
			Back.SkillName = Carried.SkillName;
			Back.KillFervour = Carried.KillFervour;
			Back.StatedAilment = Carried.StatedAilment;
			Back.SplitHosts = Carried.SplitHosts;
			Back.SplitLessPercent = Carried.SplitLessPercent;
			Back.MostAtOnce = Carried.MostAtOnce;
			UCataclysmWaitingWeapon::ReturnTo(Going.Caster.Get(), FromWhere, Back);
			++Returned;
			continue;
		}

		if (Nearby.IsEmpty() || Hosts <= 0)
		{
			// "Until nothing is left in reach." The axe stops here, in the body it
			// was already in, which is destroyed with it. Issue #2872: a body this
			// chain's own blow killed holds it too, drawn there.
			if (From != Dying)
			{
				if (UCataclysmBuriedWeapon* Rests = BuryIn(From, Going.Caster.Get(), Carried.RangeCm,
														   Going.DamagePercent, Carried.SkillTags, Carried.bBurns,
														   Carried.CastBy, Carried.SkillRow))
				{
					Rests->Leaps = Going.Leaps;
					Rests->Base = Carried.Base;
					Rests->Kept = Carried.Kept;
					Rests->SkillName = Carried.SkillName;
					Rests->KillFervour = Carried.KillFervour;
					Rests->StatedAilment = Carried.StatedAilment;
					Rests->SplitHosts = Carried.SplitHosts;
					Rests->SplitLessPercent = Carried.SplitLessPercent;
					Rests->MostAtOnce = Carried.MostAtOnce;
					Rests->bReturnsWhenNothingInReach = Carried.bReturnsWhenNothingInReach;
					Rests->DrawIn(Going.CameIntoFromWhere);
				}
			}
			UE_LOG(LogCataclysm, Display,
				TEXT("%s%s weapon stays in %s: %s. %d leap%s in all."),
				LogPrefix, *Whose, *GetNameSafe(From),
				Nearby.IsEmpty()
					? *FString::Printf(TEXT("no living enemy within %.1f m of it"), Carried.RangeCm / 100.0f)
					: *FString::Printf(TEXT("%d of its skill are buried already, the most at once"), Held),
				Going.Leaps, Going.Leaps == 1 ? TEXT("") : TEXT("s"));
			continue;
		}

		// THE NEAREST ONES, which is what the rows say and which `FindEnemiesInSphere` answers first.
		// "EACH OF YOUR SKILLS HITS AT MOST ONE ENEMY PER USE" (D1-1): EACH LEAP IS A USE OF ITS OWN AND GOES INTO ONE
		// HOST, the nearest (`Nearby` is nearest first), however many a split row would send it into. Ruled by the
		// coordinating session on 2026-12-18 for what a use leaves behind, as aura pulses were (Q4).
		if (UCataclysmAbilitySystemComponent::StrikesOneEnemyAtATime(Credited, Carried.SkillTags))
		{
			Hosts = FMath::Min(Hosts, 1);
		}
		Nearby.SetNum(FMath::Min(Hosts, Nearby.Num()));

		// EACH SPLIT DEALS LESS THAN THE WEAPON IT SPLIT FROM, compounding down a chain of splits (ruled 2026-12-10, S2).
		// ONLY WHEN IT SPLIT, into more than one host: a weapon that found one enemy in reach leapt as it always has.
		const bool bSplit = Nearby.Num() > 1;
		const float DamagePercent = bSplit
			? Going.DamagePercent * (1.0f - Carried.SplitLessPercent / 100.0f)
			: Going.DamagePercent;

		for (AActor* NextHost : Nearby)
		{
			StruckThisDeath.Add(NextHost);
			const FVector NextWhere = NextHost->GetActorLocation();

			// WHICH SIDE, ASKED BEFORE THE HIT as a fired contact asks it. Issue #1938.
			const bool bFromBehind = UCataclysmSkillEffects::IsBehind(Credited, NextHost);

			// AND WHO THE THROWING USE WAS CAST FROM, so a skill gadget's axe is still priced as the gadget's while the
			// gadget stands. Empty for every axe a player threw by hand, which is the delivery this always sent. Stack 2
			// (P5). AND ONLY WHILE THE THROWER IS HERE: when it has gone the dying creature is credited, and its blow is
			// no gadget's. AND AS IT WAS KEPT, NOT THROUGH `Get`, so a skill trap used up before this leap is still named
			// by its identity and the leap is priced and announced as the trap's (ruled 2026-10-21, #2462). A gadget gone
			// still answers null to `SkillGadgetCasting`, so its axe is the player's then, as before (P5).
			FCataclysmHitDelivery Delivery;
			Delivery.CastBy = bThrowerIsHere ? Carried.CastBy : TWeakObjectPtr<AActor>();
			// AND THE THROWING SKILL'S TAGS, AS THE BLOW OF THAT SKILL IT IS, so a kill this leap makes carries them as a
			// cast's blow's kill carries its skill's, and a `kill` row requiring a tag answers it. Ruled 2026-10-22
			// (#2465, N1 (a), N2 (a)). The skill object may be long gone, so the tags kept here are named rather than the
			// skill. A player's own axe and a trap's alike; melee or ranged was already read from these tags by
			// `ApplyHit` (N3 (a)).
			Delivery.SkillTagsWithNoSkill = &Carried.SkillTags;
			// AND THE THROWING SKILL'S ROW, so the leap scales by that skill's level and credits it. Issue #2764, 2a.
			Delivery.SkillRowWithNoSkill = Carried.SkillRow;
			// AND WHAT IS LAID BELOW BY THE THROWING ROW'S OWN SENTENCE, which this blow does not roll as well.
			Delivery.AilmentsItsSkillLays =
				UCataclysmSkillTemplate::AilmentsABlowLays(Credited, Carried.bBurns, Carried.StatedAilment);

			// AND ITS BLOW IS SEEN AS THE SKILL'S (`ShowTheLeap`), so not as the general burst too: it names no skill that would say so.
			const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(
				!Carried.SkillRow.IsNone() && FCataclysmSkillVisuals::HasFor(Carried.SkillRow, ECataclysmVisualMoment::Hit), NextHost);
			FCataclysmDamageResult Resolved;
			const float Dealt = UCataclysmSkillEffects::ApplyHit(
				Credited, NextHost, DamagePercent, Carried.SkillTags,
				Delivery, &Resolved);

			// A DESIGNED BURN, because `bBurns` was copied from the throwing row's own `Burn=1`. Issue #917: a skill that
			// states an ailment applies it whether or not the blow hurt. AN EVADED BLOW SETS NOTHING ALIGHT (issue #1156,
			// 2026-09-04): evasion says the blow never connected. `Dealt` cannot be used to ask this -- it is the figure
			// that was SENT, and it is positive for an evaded blow. AND THE THROWING SKILL'S TAGS, AS THE LEAP'S HIT
			// CARRIES THEM, identity only (issue #2683, ruled 2026-11-01, J1). AND NOT ON A HOST THE BLOW ALREADY KILLED
			// (issue #2872). Each host is set alight, split or not (ruled 2026-12-10, S6).
			const bool bKilledIt = UCataclysmSkillEffects::IsDead(NextHost);
			// "NON-CRITICAL HITS CANNOT INFLICT AILMENTS" (D2-4) REACHES THE LEAP'S BLOW, which is a hit of the thrower's
			// as the throw was: the coordinating session ruled 2026-12-18 (Q6, and the owner's consistency rule). Its burn
			// and the ailment its row states both ask the leap's own blow whether it was a critical strike.
			const bool bMayInflictAilments =
				CataclysmChanceRolls::HitMayInflictAilments(Credited, Resolved.bWasCritical);
			const bool bSetAlight = Carried.bBurns && !Resolved.bEvaded && !bKilledIt && bMayInflictAilments;
			if (bSetAlight)
			{
				UCataclysmSkillEffects::ApplyBurn(Credited, NextHost, Dealt,
												  /*bScalesWithInstigator=*/true,
												  /*bBurnIsDesigned=*/true,
												  /*DealtBy=*/nullptr,
												  /*Skill=*/nullptr,
												  /*SkillTagsWithNoSkill=*/&Carried.SkillTags,
												  /*SkillRowWithNoSkill=*/Carried.SkillRow);
			}

			// AND THE AILMENT THE THROWING ROW STATES, BY THE BURN'S OWN RULE ABOVE: on a blow that landed, carrying
			// damage, on a host that lives. Issue #2885, slice DS3: Hungering Soul's soul "lodges in it, giving it
			// Necrosis", in each host in turn, split or not (S6). Nothing for a weapon whose row states none.
			if (!Carried.StatedAilment.IsEmpty() && Dealt > 0.0f && !Resolved.bEvaded && !bKilledIt
				&& bMayInflictAilments)
			{
				const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Carried.StatedAilment);
				// A STATED BLEED STILL NEEDS HEALTH (the owner, 2026-11-26), as `ApplyStatedAilmentTo` asks.
				if (Kind && (!UCataclysmAilments::IsBleed(*Kind)
							 || UCataclysmAilments::BlowCanCarryABleed(NextHost, Resolved.DealtToHealth)))
				{
					FCataclysmStatedAilment Stated;
					Stated.ChancePercent += UCataclysmSkillTemplate::EveryBlowChanceOf(Credited, *Kind);
					Stated.SkillTags = &Carried.SkillTags;
					Stated.bCritical = Resolved.bWasCritical;
					Stated.SkillTagsWithNoSkill = &Carried.SkillTags;
					Stated.SkillRowWithNoSkill = Carried.SkillRow;
					UCataclysmAilments::LayStated(Credited, NextHost, *Kind, Stated);
				}
			}

			// AND A HOST THIS LEAP'S OWN BLOW KILLED IS A HOST IT LEAVES DEAD TOO, paid now: its death was recorded
			// inside the blow, before the weapon was in it, so nothing else pays for it. Issue #2885, N6. Each, split or
			// not (S6).
			if (bKilledIt && bThrowerIsHere && Carried.KillFervour > 0.0f)
			{
				UCataclysmFervour::GainStated(UCataclysmTargeting::AbilitySystemOf(Credited), Carried.KillFervour,
												 /*bForAKill=*/true);
			}

			// AND THE FERVOUR THE LANDING EARNS WHOEVER THREW THE AXE. Issue #1515, the Ravager's starting node: "1 for
			// each enemy your attacks hit". This blow never passes through `UCataclysmSkillTemplate::HitTargets`, so it
			// pays here, by the same test: it landed and it carried damage. ONLY WHILE THE THROWER IS STILL HERE. And the
			// thrower's running buffs are told, by the same test (issue #1938, ruled 2026-09-24).
			if (bThrowerIsHere && Dealt > 0.0f && !Resolved.bEvaded)
			{
				UCataclysmFervour::GainForEnemiesHit(
					UCataclysmTargeting::AbilitySystemOf(Credited), Carried.SkillTags,
					/*EnemiesHit=*/1);
				UCataclysmSkillTemplate::NoteBlowLanded(
					Credited, NextHost, NextWhere, bFromBehind, Resolved.bWasCritical, /*BySkill=*/nullptr, /*ByUse=*/0,
					Carried.StatedAilment);
			}

			// THE WEAPON IS NOW THE NEXT HOST'S, credited to whoever this blow was, which is what makes it go on. Copied
			// from what it carried rather than from the skill, because the skill ended long ago.
			const int32 Leaps = Going.Leaps + 1;
			++LeapsMade;
			CataclysmBuriedWeaponLeap::ShowTheLeap(Credited, Carried.SkillRow, Carried.SkillTags, FromWhere, *NextHost, !Resolved.bEvaded);

			UE_LOG(LogCataclysm, Display,
				TEXT("%s%s weapon tore free of %s and struck %s, %.1f m away and %s living enemy within %.1f m: "
					 "sent %.0f%s%s. Leap %d."),
				LogPrefix, *Whose, *GetNameSafe(From), *GetNameSafe(NextHost),
				FVector::Dist2D(FromWhere, NextWhere) / 100.0f,
				bSplit ? TEXT("one of the nearest") : TEXT("the nearest"), Carried.RangeCm / 100.0f, Dealt,
				Resolved.bEvaded ? TEXT(", evaded") : (bSetAlight ? TEXT(", setting it alight") : TEXT("")),
				bKilledIt ? TEXT("; the blow killed it, so the weapon tears free again") : TEXT(""),
				Leaps);

			if (!bKilledIt)
			{
				// A HOST ALREADY HOLDING A STRONGER WEAPON OF THE SAME SKILL KEEPS IT (ruled 2026-12-10, S3). A host holds
				// one buried weapon (`BuryIn` refreshes rather than adds), and a weaker split must not replace a stronger
				// axe already there. A weapon of another skill is replaced, as a refresh always did.
				UCataclysmBuriedWeapon* Already = NextHost->FindComponentByClass<UCataclysmBuriedWeapon>();
				const bool bAlreadyOfThisSkill = Already && Already->RangeCm > 0.0f
					&& Already->SkillRow == Carried.SkillRow && Already->Caster.Get() == Credited;
				if (bAlreadyOfThisSkill && Already->DamagePercent >= DamagePercent)
				{
					UE_LOG(LogCataclysm, Display,
						TEXT("%s%s keeps the stronger weapon of %s it already held (%.0f%%, against this one's %.0f%%)."),
						LogPrefix, *GetNameSafe(NextHost), *Whose, Already->DamagePercent, DamagePercent);
					continue;
				}
				// IT LIVES, SO THE WEAPON STAYS IN IT until it dies, drawn there.
				if (UCataclysmBuriedWeapon* Moved = BuryIn(NextHost, Credited, Carried.RangeCm, DamagePercent,
														   Carried.SkillTags, Carried.bBurns, Carried.CastBy,
														   Carried.SkillRow))
				{
					Moved->Leaps = Leaps;
					Moved->Base = Carried.Base;
					Moved->Kept = Carried.Kept;
					Moved->SkillName = Carried.SkillName;
					Moved->KillFervour = Carried.KillFervour;
					Moved->StatedAilment = Carried.StatedAilment;
					// AND THE SPLIT, CARRIED ON, so a split splits again when its host dies (S1).
					Moved->SplitHosts = Carried.SplitHosts;
					Moved->SplitLessPercent = Carried.SplitLessPercent;
					Moved->MostAtOnce = Carried.MostAtOnce;
					// AND WHETHER IT RETURNS, CARRIED ON (DTH-WND-H-4).
					Moved->bReturnsWhenNothingInReach = Carried.bReturnsWhenNothingInReach;
					Moved->DrawIn(FromWhere);
					if (!bAlreadyOfThisSkill)
					{
						++Held;
					}
				}
				continue;
			}

			// THE LEAP'S OWN BLOW KILLED IT. Its death was recorded inside that blow, before the weapon was in it, so it
			// tore nothing free; the weapon goes on from it, and it joins the bodies every later search leaves out.
			Tearing.Add(NextHost);
			GoingOn.Add({NextHost, FromWhere, DamagePercent, Leaps, Credited});
		}
	}

	// AND IT IS OUT OF THE BODY IT TORE FREE OF, picture and all, when it went anywhere, its thrower included
	// (DTH-WND-H-4). Where it found nobody it stays, which is what "the axe stays where it lands" is until something
	// kills that body.
	if (LeapsMade > 0 || Returned > 0)
	{
		Buried->TakeOut();
	}
	return LeapsMade > 0 || Returned > 0;
}

UCataclysmWaitingWeapon* UCataclysmWaitingWeapon::ReturnTo(AActor* Thrower, const FVector& From,
															 const FCataclysmReturningWeapon& Carried)
{
	if (!IsValid(Thrower) || !Thrower->GetWorld())
	{
		return nullptr;
	}

	// ONE AT A TIME: a second coming back replaces the first. A judgement of the building session.
	UCataclysmWaitingWeapon* Waiting = Thrower->FindComponentByClass<UCataclysmWaitingWeapon>();
	if (!Waiting)
	{
		Waiting = NewObject<UCataclysmWaitingWeapon>(Thrower);
		if (!Waiting)
		{
			return nullptr;
		}
		Waiting->RegisterComponent();
	}
	Waiting->Carried = Carried;

	// BACK AFTER THE FLIGHT ITS DISTANCE TAKES, then waiting `WaitsSeconds`.
	const double Now = Thrower->GetWorld()->GetTimeSeconds();
	const float DistanceCm = static_cast<float>(FVector::Dist2D(From, Thrower->GetActorLocation()));
	Waiting->ArrivesAtSeconds = Now + DistanceCm / ReturnSpeedCmPerSecond;
	Waiting->GoneAtSeconds = Waiting->ArrivesAtSeconds + WaitsSeconds;
	UE_LOG(LogCataclysm, Display,
		TEXT("%s%s weapon returns to %s from %.1f m away, back in %.2f s and waiting %.0f s for the next blow it lands."),
		UCataclysmBuriedWeapon::LogPrefix, *CataclysmBuriedWeaponLeap::WhoseWeapon(Carried.SkillName), *GetNameSafe(Thrower),
		DistanceCm / 100.0f, Waiting->ArrivesAtSeconds - Now, WaitsSeconds);
	FCataclysmDeathLooks::SoulComesBackTo(*Thrower, Carried.SkillRow);
	return Waiting;
}

UCataclysmWaitingWeapon* UCataclysmWaitingWeapon::On(const AActor* Thrower)
{
	return IsValid(Thrower) ? Thrower->FindComponentByClass<UCataclysmWaitingWeapon>() : nullptr;
}

bool UCataclysmWaitingWeapon::IsWaiting() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	return Now >= ArrivesAtSeconds && Now < GoneAtSeconds;
}

bool UCataclysmWaitingWeapon::LodgeOnBlow(AActor* Attacker, AActor* Target, bool bCritical)
{
	UCataclysmWaitingWeapon* Waiting = On(Attacker);
	if (!Waiting || !IsValid(Target) || UCataclysmSkillEffects::IsDead(Target) || !Attacker->GetWorld())
	{
		return false;
	}

	// GONE ONCE ITS WAIT IS OVER, with nothing lodged: "then it is gone" (Q3).
	if (Attacker->GetWorld()->GetTimeSeconds() >= Waiting->GoneAtSeconds)
	{
		Waiting->DestroyComponent();
		return false;
	}

	// NOT YET BACK: a blow landed while it is still on its way lodges nothing.
	if (!Waiting->IsWaiting())
	{
		return false;
	}

	// TAKEN OFF THE THROWER FIRST, so the burying below cannot reach it again.
	const FCataclysmReturningWeapon Carried = Waiting->Carried;
	Waiting->DestroyComponent();

	UCataclysmBuriedWeapon* Lodged = UCataclysmBuriedWeapon::BuryIn(Target, Attacker, Carried.RangeCm,
																	 Carried.DamagePercent, Carried.SkillTags,
																	 Carried.bBurns, Carried.CastBy, Carried.SkillRow);
	if (!Lodged)
	{
		return false;
	}
	Lodged->SkillName = Carried.SkillName;
	Lodged->Base = Carried.Base;
	Lodged->Kept = Carried.Kept;
	Lodged->KillFervour = Carried.KillFervour;
	Lodged->StatedAilment = Carried.StatedAilment;
	Lodged->SplitHosts = Carried.SplitHosts;
	Lodged->SplitLessPercent = Carried.SplitLessPercent;
	Lodged->MostAtOnce = Carried.MostAtOnce;
	Lodged->bReturnsWhenNothingInReach = true;
	Lodged->DrawIn(Attacker->GetActorLocation());

	// "LODGES IN IT, GIVING IT NECROSIS": the row's ailment, as each new host of a leap is given it. Not on a
	// non-critical blow of a holder of "Non-critical hits cannot inflict ailments" (D2-4, the new-code drawbacks' slice 5).
	if (!Carried.StatedAilment.IsEmpty() && CataclysmChanceRolls::HitMayInflictAilments(Attacker, bCritical))
	{
		if (const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Carried.StatedAilment))
		{
			FCataclysmStatedAilment Stated;
			Stated.SkillTags = &Carried.SkillTags;
			Stated.bCritical = bCritical;
			Stated.SkillTagsWithNoSkill = &Carried.SkillTags;
			Stated.SkillRowWithNoSkill = Carried.SkillRow;
			UCataclysmAilments::LayStated(Attacker, Target, *Kind, Stated);
		}
	}
	UE_LOG(LogCataclysm, Display, TEXT("%s%s weapon, waiting on %s, lodges in %s, struck by its blow."),
		UCataclysmBuriedWeapon::LogPrefix, *CataclysmBuriedWeaponLeap::WhoseWeapon(Carried.SkillName), *GetNameSafe(Attacker),
		*GetNameSafe(Target));
	return true;
}
