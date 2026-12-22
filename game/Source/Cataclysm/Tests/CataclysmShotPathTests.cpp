// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Issue #3250: what a finished shot leaves burning, and the caster's own minions it sets off, lie along the way the shot
 * flew. Until 2026-12-21 both lay along the straight line from where it was fired to the furthest it got, which a shot
 * bent by a Singularity Well or turned by a glance never flew (`ACataclysmProjectile::PathFlown`). The trail of Cinder
 * Rush sent ahead as a wave, which is a shot too, was found still straight the same day.
 *
 * EACH CASE HAS A WORLD OF ITS OWN, the user at the origin facing +X. Every projectile is stepped a sixtieth of a second at
 * a time. The points looked at are read off the flight as it happens, and not worked out beforehand, except the minions'
 * places, which have to stand before it.
 */
namespace CataclysmShotPathTest
{
	constexpr float M = 100.0f;
	constexpr float Sixtieth = 1.0f / 60.0f;

	/**
	 * Emberhurl, the Demonic Greataxe's special, thrown and not coming back: its cell without `Returns=1`, because its way
	 * back is the straight line these tests ask about, and without its burn, so what an enemy loses is the ground's.
	 */
	constexpr const TCHAR* ThrownOutCell =
		TEXT("Range=12; Radius=1.5; Pierce=99; Speed=1800; GroundRadius=1.5; GroundDuration=4; GroundPercent=25.0");
	constexpr const TCHAR* ThrownTags = TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.Projectile, "
											 "Type.AOE.Persistent, Type.Ranged, Slot.Special");
	/** The same, coming back, as its own cell states. */
	constexpr const TCHAR* ThrownOutAndBackCell = TEXT(
		"Range=12; Radius=1.5; Pierce=99; Returns=1; Speed=1800; GroundRadius=1.5; GroundDuration=4; GroundPercent=25.0");

	/** Carom, the Demonic Axe's heavy, without its burn, and with the key that sets off the caster's own minions. */
	constexpr const TCHAR* GlancingCell = TEXT("Range=11; Radius=1.2; Bounces=3; Speed=2000; Detonates=1");
	constexpr const TCHAR* GlancingAndBackCell =
		TEXT("Range=11; Radius=1.2; Bounces=3; Returns=1; Speed=2000; Detonates=1");
	constexpr const TCHAR* GlancingTags =
		TEXT("Item.Weapon.Axe, Element.Demonic, Type.Projectile, Type.Ranged, Slot.Heavy");

	/** Cinder Rush, the Demonic Fist's movement, without its burn, and the tags its skill enchantment's row names. */
	constexpr const TCHAR* RushCell = TEXT("Mode=Charge; Range=10; Radius=2; Duration=1.1; Knockback=2; GroundRadius=2; "
										   "GroundDuration=5; GroundPercent=20.0; Immune=CrowdControl");
	constexpr const TCHAR* RushTags = TEXT("Item.Weapon.Fist, Element.Demonic, Type.Strike, Type.Melee, Keyword.Charge, "
										   "Type.AOE.Persistent, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* RushRowTags = TEXT("Item.Weapon.Fist, Element.Demonic, Slot.Movement");

	/** A character on `Team`'s side at `Where`, facing +X, with 1000 health. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(1000.0f);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			}
		}
		return Made;
	}

	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** A minion of `Summoner`'s at `Where`, told a 3 m explosion radius as Summon Imp states. */
	ACataclysmMinion* ImpOf(AActor* Summoner, const FVector& Where)
	{
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Summoner, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, FString(TEXT("Imp")));
		if (Imp)
		{
			Imp->RecordExplosionRadius(3.0f * M);
		}
		return Imp;
	}

	/** Give `User` a skill of class `T` with this cell, aimed at `Point`, and use it. The skill, or null if it was not used. */
	template <typename T>
	T* UseToward(ACataclysmEnemyCharacter* User, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags,
				 const FVector& Point)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(User));
		ATargetPoint* There = User ? User->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!System || !There)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, User);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			return nullptr;
		}
		Skill->SkillName = TEXT("Shot path");
		Skill->Params = UCataclysmSkillShapes::ParseParams(Cell);
		Skill->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		Skill->DamagePercentOverride = 100.0f;
		Skill->ClickedTarget = There;
		return System->TryActivateAbility(Handle) ? Skill : nullptr;
	}

	/** Fire a shot of this cell from `User` toward `Point`, and return it in the air, or null. */
	ACataclysmProjectile* Throw(ACataclysmEnemyCharacter* User, ECataclysmAbilitySlot Slot, const TCHAR* Cell,
								const TCHAR* Tags, const FVector& Point)
	{
		const UCataclysmProjectileSkill* Skill = UseToward<UCataclysmProjectileSkill>(User, Slot, Cell, Tags, Point);
		return Skill ? Skill->InFlight.Get() : nullptr;
	}

	/** Give `User` the line of Cinder Rush's skill enchantment, send the rush ahead along +X, and return the wave, or null. */
	ACataclysmProjectile* SendCinderRushAhead(ACataclysmEnemyCharacter* User)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(User));
		if (!System)
		{
			return nullptr;
		}
		FCataclysmStatModifier Line;
		Line.Bucket = ECataclysmStatBucket::Flat;
		Line.Source = ECataclysmModifierSource::Enchantment;
		Line.Value = 1.0f;
		Line.RequiredTags = UCataclysmSkillShapes::TagsFromCell(RushRowTags);
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.Add(FName(UCataclysmMovementSkill::MovementSendsAWaveStat)).Modifiers.Add(Line);
		System->SetStatInputs(MoveTemp(Inputs));
		const UCataclysmMovementSkill* Rush = UseToward<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, RushCell, RushTags, FVector(20.0f * M, 0.0f, 0.0f));
		return Rush ? Rush->LastWave.Get() : nullptr;
	}

	/** Step `Shot` until it ends, and answer everywhere it was, its start first. */
	TArray<FVector> Fly(ACataclysmProjectile* Shot)
	{
		TArray<FVector> Places = {Shot->GetActorLocation()};
		for (int32 Steps = 0; Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(Sixtieth);
			Places.Add(Shot->GetActorLocation());
		}
		return Places;
	}

	/** How far `Point` stands from the line between `A` and `B`, along the ground. */
	float OffTheLine(const FVector& Point, const FVector& A, const FVector& B)
	{
		return static_cast<float>(FMath::PointDistToSegment(FVector(Point.X, Point.Y, 0.0f), FVector(A.X, A.Y, 0.0f),
															FVector(B.X, B.Y, 0.0f)));
	}

	/** Every zone `Owner` left. */
	TArray<ACataclysmGroundZone*> ZonesOf(UWorld* World, const AActor* Owner)
	{
		TArray<ACataclysmGroundZone*> Found;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** How many of `Zones` cover `Point`. */
	int32 Covering(const TArray<ACataclysmGroundZone*>& Zones, const FVector& Point)
	{
		return Zones.FilterByPredicate([&Point](const ACataclysmGroundZone* Zone) { return Zone->Covers(Point); }).Num();
	}

	/**
	 * A zone that bends shots, beside a throw along +X: a Singularity Well's 3 metres, turning a shot by TWICE the well's
	 * 120 degrees a second. At the well's own figure the bent way stands at most 1.6 m from the straight line, and the
	 * ground is 1.5 m either side of the shot, so little of the one lies clear of the other; at twice, about 3 m. Another
	 * place and figure for a slower shot, worked out in a copy of the turning rule: see the wave's test.
	 */
	ACataclysmGroundZone* BendingZone(UWorld* World, const FVector& Where = FVector(5.25f * M, 1.75f * M, 0.0f),
									  float DegreesPerSecond = 240.0f)
	{
		ATargetPoint* Owner = World->SpawnActor<ATargetPoint>(Where, FRotator::ZeroRotator);
		ACataclysmGroundZone* Zone =
			Owner ? ACataclysmGroundZone::Spawn(Owner, Where, 3.0f * M, /*Duration=*/60.0f, /*DamagePerTick=*/0.0f) : nullptr;
		if (Zone)
		{
			Zone->SetProjectilePull(DegreesPerSecond);
		}
		return Zone;
	}

	/**
	 * What a shot stepped through `Places` left burning, `HalfWidthCm` either side of its way. EVERYWHERE IT FLEW BURNS. Of a
	 * way a zone bent (`bBent`), the place furthest from the line between its two ends has ground, and the place on that line
	 * furthest from the way has none. Of a straight one, one patch. False when the bend was too small to tell the two apart.
	 */
	bool GroundLiesAlongTheWay(FAutomationTestBase& Test, const TCHAR* Which, const ACataclysmProjectile* Shot,
							   const TArray<FVector>& Places, const TArray<ACataclysmGroundZone*>& Ground, bool bBent,
							   float HalfWidthCm)
	{
		const FVector First = Places[0];
		const FVector Last = Places.Last();
		FVector FurthestFlown = First;
		for (const FVector& Place : Places)
		{
			if (OffTheLine(Place, First, Last) > OffTheLine(FurthestFlown, First, Last))
			{
				FurthestFlown = Place;
			}
		}
		const auto OffTheWay = [&Places](const FVector& Point)
		{
			float Nearest = TNumericLimits<float>::Max();
			for (int32 Index = 1; Index < Places.Num(); ++Index)
			{
				Nearest = FMath::Min(Nearest, OffTheLine(Point, Places[Index - 1], Places[Index]));
			}
			return Nearest;
		};
		FVector FurthestOnTheLine = First;
		for (int32 Part = 0; Part <= 50; ++Part)
		{
			const FVector Point = FMath::Lerp(First, Last, Part / 50.0f);
			if (OffTheWay(Point) > OffTheWay(FurthestOnTheLine))
			{
				FurthestOnTheLine = Point;
			}
		}
		const int32 Unburned =
			Places.FilterByPredicate([&Ground](const FVector& Place) { return Covering(Ground, Place) == 0; }).Num();
		Test.AddInfo(FString::Printf(TEXT("%s: ended at (%.0f, %.0f) (%s); furthest it flew from the straight line %.0f cm; the "
										  "straight line's furthest from it %.0f cm; %d patches; %d of %d places unburned"),
									 Which, Last.X, Last.Y, Shot->WhyItStopped(), OffTheLine(FurthestFlown, First, Last),
									 OffTheWay(FurthestOnTheLine), Ground.Num(), Unburned, Places.Num()));

		Test.TestEqual(FString::Printf(TEXT("everywhere it flew burns, %s"), Which), Unburned, 0);
		if (!bBent)
		{
			Test.TestEqual(TEXT("control: a straight shot leaves one patch"), Ground.Num(), 1);
			return true;
		}
		const float WideCm = HalfWidthCm + 0.5f * M;
		if (!Test.TestTrue(TEXT("set-up: the bend takes the shot further from the straight line than the ground is wide, and the "
								"line from the shot"),
						   OffTheLine(FurthestFlown, First, Last) > WideCm && OffTheWay(FurthestOnTheLine) > WideCm))
		{
			return false;
		}
		Test.TestTrue(TEXT("**THE GROUND BURNS WHERE THE SHOT FLEW, AT ITS BEND**"), Covering(Ground, FurthestFlown) > 0);
		Test.TestEqual(TEXT("**AND NOT ON THE STRAIGHT LINE IT NEVER FLEW**"), Covering(Ground, FurthestOnTheLine), 0);
		Test.TestTrue(FString::Printf(TEXT("and one bend does not leave a patch for every step: %d"), Ground.Num()),
					  Ground.Num() <= 8);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotPathBentGroundTest,
	"Cataclysm.ShotPath.APiercingShotBentByAWellBurnsTheWayItFlewAndNotTheLineBetweenItsEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot that pierces and burns its path is thrown 12 m along +X past a zone that bends it. Of the places it flew, the one
 * furthest from the line between its two ends has ground; the place on that line furthest from where it flew has none. So
 * does everywhere it flew. CONTROL, no zone: one patch along the straight line, as before.
 */
bool FCataclysmShotPathBentGroundTest::RunTest(const FString&)
{
	using namespace CataclysmShotPathTest;

	for (const bool bBent : {true, false})
	{
		const TCHAR* Which = bBent ? TEXT("bent") : TEXT("control, straight");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		if (!TestNotNull(TEXT("set-up: a user"), User) || (bBent && !TestNotNull(TEXT("set-up: a zone"), BendingZone(World))))
		{
			return false;
		}
		ACataclysmProjectile* Shot =
			Throw(User, ECataclysmAbilitySlot::Special, ThrownOutCell, ThrownTags, FVector(20.0f * M, 0.0f, 0.0f));
		if (!TestNotNull(FString::Printf(TEXT("set-up: the shot is in the air, %s"), Which), Shot))
		{
			return false;
		}
		const TArray<FVector> Places = Fly(Shot);
		if (!GroundLiesAlongTheWay(*this, Which, Shot, Places, ZonesOf(World, User), bBent, 1.5f * M))
		{
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotPathBentWaveTest,
	"Cataclysm.ShotPath.CinderRushsWaveBentByAWellLeavesItsTrailAlongTheWayItFlew",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Cinder Rush's skill enchantment sends the rush ahead as a wave that "leaves the same trail" (DEM-FST-M-4). Past a zone that
 * bends it, the trail lies along the way it flew, as the ground of the shot above does; until 2026-12-21 it was one straight
 * patch. The wave is half as fast as that shot and its ground is 2 m either side, so its zone stands at (4, 2) m and turns
 * it by 180 degrees a second: worked out before the run, the way bends 3.2 m off the straight line. CONTROL, no zone: one
 * patch along the straight line, as before.
 */
bool FCataclysmShotPathBentWaveTest::RunTest(const FString&)
{
	using namespace CataclysmShotPathTest;

	for (const bool bBent : {true, false})
	{
		const TCHAR* Which = bBent ? TEXT("the wave, bent") : TEXT("control, the wave straight");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		if (!TestNotNull(TEXT("set-up: a user"), User)
			|| (bBent && !TestNotNull(TEXT("set-up: a zone"), BendingZone(World, FVector(4.0f * M, 2.0f * M, 0.0f), 180.0f))))
		{
			return false;
		}
		ACataclysmProjectile* Wave = SendCinderRushAhead(User);
		if (!TestNotNull(FString::Printf(TEXT("set-up: the rush was sent ahead as a wave, %s"), Which), Wave))
		{
			return false;
		}
		const TArray<FVector> Places = Fly(Wave);
		if (!GroundLiesAlongTheWay(*this, Which, Wave, Places, ZonesOf(World, User), bBent, 2.0f * M))
		{
			return false;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotPathGlancedMinionsTest,
	"Cataclysm.ShotPath.AShotThatGlancesSetsOffTheMinionsOnTheWayItFlewAndNoOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot is thrown at an enemy 6 m along +X and glances from it to another 6 m to the side. The user has three minions: on
 * the first leg, on the second, and on the straight line between where it was thrown from and where it ended, 2 m or more
 * from either leg. The shot is 1.2 m wide either side. The two on the legs explode and the third stands. THE SAME THROW
 * COMING BACK flies home over that third minion, and all three explode.
 */
bool FCataclysmShotPathGlancedMinionsTest::RunTest(const FString&)
{
	using namespace CataclysmShotPathTest;

	for (const bool bComesBack : {false, true})
	{
		const TCHAR* Which = bComesBack ? TEXT("and back") : TEXT("out only");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Near = BodyAt(World, FVector(6.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* Aside = BodyAt(World, FVector(6.0f * M, 6.0f * M, 0.0f), ECataclysmTeam::Monsters);
		const FVector BetweenTheEnds(2.4f * M, 2.9f * M, 0.0f);
		// THE SHOT TURNS WHERE IT TOUCHES THE FIRST ENEMY, at most 40 cm short of its centre, so its second leg runs from about
		// 5.7 m along +X to the second enemy at 6 m, and the minion beside it stands at 5 m, 0.8 m from that leg.
		ACataclysmMinion* OnTheFirstLeg = User ? ImpOf(User, FVector(3.0f * M, 0.0f, 0.0f)) : nullptr;
		ACataclysmMinion* OnTheSecondLeg = User ? ImpOf(User, FVector(5.0f * M, 3.0f * M, 0.0f)) : nullptr;
		ACataclysmMinion* OnTheLineBetween = User ? ImpOf(User, BetweenTheEnds) : nullptr;
		if (!TestTrue(FString::Printf(TEXT("set-up: a user, two enemies and three minions, %s"), Which),
					  User && Near && Aside && OnTheFirstLeg && OnTheSecondLeg && OnTheLineBetween))
		{
			return false;
		}
		ACataclysmProjectile* Shot =
			Throw(User, ECataclysmAbilitySlot::Heavy, bComesBack ? GlancingAndBackCell : GlancingCell, GlancingTags,
				  Near->GetActorLocation());
		if (!TestNotNull(FString::Printf(TEXT("set-up: the shot is in the air, %s"), Which), Shot))
		{
			return false;
		}
		const TArray<FVector> Places = Fly(Shot);
		const FVector Turned = Shot->FurthestReached;
		AddInfo(FString::Printf(TEXT("%s: furthest out (%.0f, %.0f), ended at (%.0f, %.0f) (%s); the third minion "
									 "is %.0f cm from the line between its ends"),
								Which, Turned.X, Turned.Y, Places.Last().X, Places.Last().Y,
								Shot->WhyItStopped(), OffTheLine(BetweenTheEnds, Places[0], Turned)));
		if (!TestTrue(FString::Printf(TEXT("set-up: it glanced: both enemies are struck, %s"), Which),
					  LostBy(Near) > 0.0f && LostBy(Aside) > 0.0f)
			|| !TestTrue(FString::Printf(TEXT("set-up: the third minion stood on the line between its ends, %s"), Which),
						 OffTheLine(BetweenTheEnds, Places[0], Turned) < 0.6f * M))
		{
			return false;
		}
		TestFalse(FString::Printf(TEXT("**THE MINION ON THE FIRST LEG EXPLODES**, %s"), Which), IsValid(OnTheFirstLeg));
		TestFalse(FString::Printf(TEXT("**AND THE ONE ON THE LEG AFTER THE GLANCE**, %s"), Which), IsValid(OnTheSecondLeg));
		if (bComesBack)
		{
			TestFalse(TEXT("and, coming back over it, the third"), IsValid(OnTheLineBetween));
		}
		else
		{
			TestTrue(TEXT("**THE ONE ON THE LINE IT NEVER FLEW STANDS**"), IsValid(OnTheLineBetween));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotPathCornerOnceTest,
	"Cataclysm.ShotPath.AnEnemyWhereTwoStretchesOfOneShotsGroundMeetIsBurnedOnceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The bent shot's ground is several patches, which overlap where they meet. After the throw an enemy is put where two of
 * them meet and another where one lies alone. One sweep later both have lost the same.
 */
bool FCataclysmShotPathCornerOnceTest::RunTest(const FString&)
{
	using namespace CataclysmShotPathTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	if (!TestNotNull(TEXT("set-up: a user"), User) || !TestNotNull(TEXT("set-up: a zone"), BendingZone(World)))
	{
		return false;
	}
	ACataclysmProjectile* Shot =
		Throw(User, ECataclysmAbilitySlot::Special, ThrownOutCell, ThrownTags, FVector(20.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: the shot is in the air"), Shot))
	{
		return false;
	}
	Fly(Shot);
	const TArray<FVector> Path = Shot->PathFlown();
	const TArray<ACataclysmGroundZone*> Ground = ZonesOf(World, User);
	if (!TestTrue(FString::Printf(TEXT("set-up: its way has a corner: %d points"), Path.Num()), Path.Num() > 2))
	{
		return false;
	}
	TestEqual(TEXT("a patch for each stretch of its way"), Ground.Num(), Path.Num() - 1);
	const FVector Corner = Path[1];
	const FVector Alone = Path[0] + FVector(0.5f * M, 0.0f, 0.0f);
	if (!TestTrue(FString::Printf(TEXT("set-up: %d patches meet at the corner"), Covering(Ground, Corner)),
				  Covering(Ground, Corner) >= 2)
		|| !TestEqual(TEXT("set-up: one patch lies alone near its start"), Covering(Ground, Alone), 1))
	{
		return false;
	}
	ACataclysmEnemyCharacter* AtTheCorner = BodyAt(World, Corner, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* OnOne = BodyAt(World, Alone, ECataclysmTeam::Monsters);
	if (!TestTrue(TEXT("set-up: two enemies"), AtTheCorner && OnOne))
	{
		return false;
	}
	// NONE OF THE THREE THINKS: each is possessed by its AI as it spawns, and would walk and swing while the clock runs.
	for (ACataclysmEnemyCharacter* Body : {User, AtTheCorner, OnOne})
	{
		Body->DetachFromControllerPendingDestroy();
	}
	CataclysmTestWorld::RunClock(World, ACataclysmGroundZone::TickSeconds + 0.1f);
	AddInfo(FString::Printf(TEXT("after one sweep: at the corner %.2f, on one patch %.2f"), LostBy(AtTheCorner),
							LostBy(OnOne)));
	TestTrue(TEXT("control: the enemy on one patch is burned"), LostBy(OnOne) > 0.0f);
	TestEqual(TEXT("**THE ENEMY WHERE TWO MEET IS BURNED ONCE, NOT TWICE**"), LostBy(AtTheCorner), LostBy(OnOne), 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotPathPastItsTurnTest,
	"Cataclysm.ShotPath.AShotThatFliesOnPastWhereItTurnedToReachItsThrowerBurnsThatPartToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot that comes back is thrown 12 m along +X, and its thrower gets ahead of it on the same line, 18 m along. It turns
 * round at 12 m and goes on the way it was going. What it flew over after 12 m burns. CONTROL, a thrower who stood still:
 * one patch, and nothing burns past where it turned.
 */
bool FCataclysmShotPathPastItsTurnTest::RunTest(const FString&)
{
	using namespace CataclysmShotPathTest;

	for (const bool bAhead : {true, false})
	{
		const TCHAR* Which = bAhead ? TEXT("the thrower ahead of it") : TEXT("control, the thrower where it was");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		ACataclysmProjectile* Shot =
			Throw(User, ECataclysmAbilitySlot::Special, ThrownOutAndBackCell, ThrownTags, FVector(20.0f * M, 0.0f, 0.0f));
		if (!TestNotNull(FString::Printf(TEXT("set-up: the shot is in the air, %s"), Which), Shot))
		{
			return false;
		}
		Shot->Step(Sixtieth);
		if (bAhead)
		{
			User->SetActorLocation(User->GetActorLocation() + FVector(18.0f * M, 0.0f, 0.0f));
		}
		const TArray<FVector> Places = Fly(Shot);
		const FVector Turned = Shot->FurthestReached;
		const FVector PastIt = Turned + FVector(3.0f * M, 0.0f, 0.0f);
		const TArray<ACataclysmGroundZone*> Ground = ZonesOf(World, User);
		AddInfo(FString::Printf(TEXT("%s: turned at %.0f cm, ended at %.0f cm (%s); %d patches, %d of them 3 m past the turn"),
								Which, Turned.X, Places.Last().X, Shot->WhyItStopped(), Ground.Num(),
								Covering(Ground, PastIt)));
		if (!TestEqual(FString::Printf(TEXT("set-up: it turned round, %s"), Which), Shot->LegsFlown(), 2))
		{
			return false;
		}
		if (!bAhead)
		{
			TestEqual(TEXT("control: out and straight back is one patch"), Ground.Num(), 1);
			TestEqual(TEXT("control: and nothing burns past where it turned"), Covering(Ground, PastIt), 0);
			continue;
		}
		if (!TestTrue(TEXT("set-up: it flew on more than 4 m past where it turned"),
					  Places.Last().X - Turned.X > 4.0f * M))
		{
			return false;
		}
		TestTrue(TEXT("**WHAT IT FLEW OVER AFTER IT TURNED BURNS TOO**"), Covering(Ground, PastIt) > 0);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
