// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE SKELETAL MAGE THROWS TRAVELLING BOLTS, 2026-12-16. Bone Choir's sentence: "They fight for you until they are
 * destroyed and keep their distance, and the burst and every bolt they throw Cripple what they hit, 20% slower for 2
 * seconds." Until this the mage's attack was a blow that landed at once. Its Minion Types row now states a bolt speed of
 * 1400 cm/s, a judgement of the coordinating session matched to the Psyker's and the Corrupted Sentinel's bolts, and the
 * attack its brain chooses (`ACataclysmMinion::AttackChosenByItsBrain`) throws a bolt, as the Ballista's and the Bolt
 * Turret's do. The bolt lands through `ACataclysmMinion::DeliverBlowTo`, the function an instant blow goes through, so
 * it deals the same blow and lays the same Cripple.
 *
 * A summoner on the players' side with Bone Choir granted from its generated row raises one mage at the origin.
 * Creatures on the monsters' side, with no armour, evasion, block or resistance, stand around it. Critical strikes are
 * silenced by the test world. ONE BLOW is the mage's direct blow (`AttackTarget`) on a creature, measured in the test.
 *
 * Registered under `Cataclysm.MinionBolt.`, which no other group's name begins with. Helper names carry `MinionBolt` so
 * no unity build meets two of one name.
 */
namespace CataclysmMinionBoltTest
{
	constexpr float MinionBoltMetre = 100.0f;
	constexpr float MinionBoltSixtieth = 1.0f / 60.0f;
	constexpr float MinionBoltMageSpeed = 1400.0f;

	/** A creature on `Team`'s side at `Where`, with 100,000 health and no defences. */
	ACataclysmEnemyCharacter* MinionBoltCreatureAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		return Made;
	}

	float MinionBoltHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** The longest time left on any running effect granting `Granted` on `Actor`, in seconds. */
	float MinionBoltSecondsLeft(const AActor* Actor, const FGameplayTag& Granted)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		float Longest = 0.0f;
		if (System && Granted.IsValid())
		{
			for (const float Seconds : System->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Granted))))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
		}
		return Longest;
	}

	/** Bone Choir's generated row: the Death Staff's Ultimate. Empty if the table does not hold it. */
	FCataclysmWeaponSkill MinionBoltChoirRow()
	{
		for (const FCataclysmWeaponSkill& Skill :
			 UCataclysmWeaponSkills::SkillsFor(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("Staff"), TEXT("Death")))
		{
			if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) == ECataclysmAbilitySlot::Ultimate)
			{
				return Skill;
			}
		}
		return FCataclysmWeaponSkill();
	}

	/** Every projectile `Firer` fired that still stands. */
	TArray<ACataclysmProjectile*> MinionBoltProjectilesOf(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Found;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMinionBoltMageTest,
	"Cataclysm.MinionBolt.ASkeletalMageThrowsABoltThatLandsItsBlowAndItsCrippleWhenItArrives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A mage raised by Bone Choir's row attacks a creature 8 m east, as its brain does. ONE BOLT LEAVES IT AT 1400 CM/S; the
 * creature takes nothing and is not Crippled when it is thrown; the bolt is stepped a sixtieth of a second at a time, and
 * it lands between the time it takes to reach the creature's body and the time it takes to reach its centre, within a
 * frame; it deals ONE BLOW, the mage's direct blow, and lays Cripple at 20 for 2 s. THE CONTROL: an Imp, whose row states
 * no bolt speed, struck by the same call, loses health at once and fires nothing.
 */
bool FCataclysmMinionBoltMageTest::RunTest(const FString&)
{
	using namespace CataclysmMinionBoltTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmWeaponSkill Row = MinionBoltChoirRow();
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	if (!TestEqual(TEXT("set-up: the Death Staff's Ultimate row is Bone Choir. If empty, DT_WeaponSkills is older than "
						"the CSV"), Row.Name, FString(TEXT("Bone Choir")))
		|| !TestTrue(TEXT("set-up: the Cripple curse"), Cripple.IsValid()))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Summoner =
		MinionBoltCreatureAt(World, FVector(0.0f, -10.0f * MinionBoltMetre, 0.0f), ECataclysmTeam::Players);
	UCataclysmAbilitySystemComponent* System =
		Summoner ? Cast<UCataclysmAbilitySystemComponent>(Summoner->GetAbilitySystemComponent()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a summoner"), System))
	{
		return false;
	}
	if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
	{
		System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Summoner));
	}
	System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
	System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
	System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);

	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmSummonSkill::StaticClass(), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Summoner);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmSummonSkill* Choir = Spec ? Cast<UCataclysmSummonSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: Bone Choir is granted"), Choir))
	{
		return false;
	}
	UCataclysmWeaponSkills::StampOnto(*Choir, Row);

	ACataclysmMinion* Mage = Choir->SummonOne();
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Summoner, FVector(0.0f, 10.0f * MinionBoltMetre, 0.0f), 60.0f,
													/*bBurns=*/false, FString(TEXT("Imp")));
	ON_SCOPE_EXIT
	{
		for (ACataclysmMinion* Each : {Mage, Imp})
		{
			if (IsValid(Each))
			{
				Each->Destroy();
			}
		}
	};
	if (!TestNotNull(TEXT("set-up: a mage rose"), Mage) || !TestNotNull(TEXT("set-up: an imp"), Imp))
	{
		return false;
	}
	Mage->SetActorLocation(FVector::ZeroVector, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	if (!TestEqual(TEXT("set-up: of the SkeletalMage kind"), Mage->TypeName, FString(TEXT("SkeletalMage")))
		|| !TestEqual(TEXT("set-up: THE MAGE'S ROW STATES 1400 CM/S. If 0, DT_MinionTypes is older than "
						   "game/Data/MinionTypes.csv: run tools/generate_datatable_assets.py"),
					  Mage->BoltSpeedCmPerSecond, MinionBoltMageSpeed, 0.01f)
		|| !TestEqual(TEXT("set-up: CONTROL: the Imp's row states none"), Imp->BoltSpeedCmPerSecond, 0.0f, 0.01f))
	{
		return false;
	}

	// ONE BLOW: the mage's direct blow on a creature 5 m north, which then leaves.
	float OneBlow = 0.0f;
	if (ACataclysmEnemyCharacter* Measure =
			MinionBoltCreatureAt(World, FVector(0.0f, 5.0f * MinionBoltMetre, 0.0f), ECataclysmTeam::Monsters))
	{
		const float Before = MinionBoltHealthOf(Measure);
		Mage->AttackTarget(Measure);
		OneBlow = Before - MinionBoltHealthOf(Measure);
		Measure->Destroy();
	}
	if (!TestTrue(TEXT("set-up: the mage's direct blow took something"), OneBlow > 0.0f))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Target =
		MinionBoltCreatureAt(World, FVector(8.0f * MinionBoltMetre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	if (!TestNotNull(TEXT("set-up: a creature 8 m east"), Target))
	{
		return false;
	}
	const float Before = MinionBoltHealthOf(Target);
	Mage->AttackChosenByItsBrain(Target);
	const float AtThrow = Before - MinionBoltHealthOf(Target);
	const bool bCrippledAtThrow = UCataclysmTargeting::AbilitySystemOf(Target)->HasMatchingGameplayTag(Cripple);
	const TArray<TWeakObjectPtr<ACataclysmProjectile>> Bolts = Mage->BoltsOfTheLastShot;
	if (!TestEqual(TEXT("THE MAGE'S ATTACK IS ONE BOLT"), Bolts.Num(), 1) || !Bolts[0].IsValid())
	{
		return false;
	}
	TestEqual(TEXT("at 1400 cm/s"), Bolts[0]->SpeedCmPerSecond, MinionBoltMageSpeed, 0.01f);
	TestEqual(TEXT("IT TRAVELS: the creature took nothing when it was thrown"), AtThrow, 0.0f, 0.001f);
	TestFalse(TEXT("and was not Crippled then"), bCrippledAtThrow);

	int32 Steps = 0;
	for (; Steps < 600; ++Steps)
	{
		bool bAnyFlew = false;
		for (ACataclysmProjectile* Shot : MinionBoltProjectilesOf(World, Mage))
		{
			if (!Shot->bFinished)
			{
				Shot->Step(MinionBoltSixtieth);
				bAnyFlew = true;
			}
		}
		if (!bAnyFlew)
		{
			break;
		}
	}
	const float Seconds = Steps * MinionBoltSixtieth;
	const float Distance = FVector::Dist2D(Mage->GetActorLocation(), Target->GetActorLocation());
	const float ToItsBody = (Distance - UCataclysmTargeting::BodyRadiusOf(Target) - ACataclysmProjectile::DefaultBodyRadiusCm)
		/ MinionBoltMageSpeed;
	const float ToItsCentre = Distance / MinionBoltMageSpeed;
	const float Landed = Before - MinionBoltHealthOf(Target);
	AddInfo(FString::Printf(TEXT("MAGE BOLT: %d steps, %.3f s, for %.1f cm; to its body %.3f s, to its centre %.3f s; "
								 "took %.3f at the throw and %.3f once it landed; one blow %.3f"),
							Steps, Seconds, Distance, ToItsBody, ToItsCentre, AtThrow, Landed, OneBlow));
	TestTrue(TEXT("IT ARRIVES IN ITS TIME AT 1400 CM/S: between reaching the creature's body and its centre, within a frame"),
			 Seconds >= ToItsBody - MinionBoltSixtieth && Seconds <= ToItsCentre + MinionBoltSixtieth);
	TestEqual(TEXT("AND LANDS ONE BLOW, the mage's direct blow"), Landed, OneBlow, 0.001f * OneBlow);
	TestTrue(TEXT("AND CRIPPLES THE CREATURE"), UCataclysmTargeting::AbilitySystemOf(Target)->HasMatchingGameplayTag(Cripple));
	TestEqual(TEXT("at 20"), UCataclysmSkillEffects::StatedStrengthOn(Target, Cripple), 20.0f, 0.01f);
	TestEqual(TEXT("for 2 seconds"), MinionBoltSecondsLeft(Target, Cripple), 2.0f, 0.01f);

	// THE CONTROL: the same call on an Imp strikes at once and fires nothing.
	ACataclysmEnemyCharacter* ImpTarget =
		MinionBoltCreatureAt(World, FVector(0.0f, 11.0f * MinionBoltMetre, 0.0f), ECataclysmTeam::Monsters);
	if (!TestNotNull(TEXT("set-up: a creature beside the imp"), ImpTarget))
	{
		return false;
	}
	const float ImpBefore = MinionBoltHealthOf(ImpTarget);
	Imp->AttackChosenByItsBrain(ImpTarget);
	TestTrue(TEXT("CONTROL: an Imp's attack strikes at once"), MinionBoltHealthOf(ImpTarget) < ImpBefore);
	TestEqual(TEXT("CONTROL: and fires nothing"), MinionBoltProjectilesOf(World, Imp).Num(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
