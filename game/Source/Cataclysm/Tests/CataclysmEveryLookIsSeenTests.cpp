// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Components/BoxComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * NO LOOK STANDS IN THE TABLES WITHOUT EVER BEING ASKED FOR. Blood Pyre had a row for its splash that was written and read twice, and no use of
 * the skill ever asked for it (found 2026-12-24). So every skill with a look of its own, of all four Cataclysms, is used here in the ways a
 * player uses it, and whatever a row names must have been asked for by one of them.
 *
 * EACH ENCHANTMENT THAT BELONGS TO A SKILL IS WORN ALONE, for one use on enemies and one that kills (2026-12-24), so what an enchantment adds has to be
 * asked for as well. Those that ask for nothing the bare skill does not show already are named in the log.
 *
 * WHAT THESE USES CANNOT REACH STANDS IN `NotReachedHere` WITH THE REASON. An entry whose looks are all asked for after all is reported too, so
 * that the list cannot grow old. `tools/tests/test_every_look_is_seen.py` holds each entry to a test of its own that names it.
 */
namespace CataclysmEveryLookIsSeenTest
{
	using namespace CataclysmWarLooksStage;

	struct FNotReached
	{
		/** The end of the names it is for: a whole row's name, or what several end with. */
		const TCHAR* Row;
		EMoment Moment;
		const TCHAR* MomentsName;
		const TCHAR* Why;
	};

	const TCHAR* const AnotherSkillsStrike = TEXT("a sweep or a strike that something else adds to a skill");
	const TCHAR* const AnEchoOrABurst = TEXT("the echo of a blow, or what bursts at an end or a death, from a passive or an item");
	/** THE ONE LOOK HERE THAT THE GAME DOES NOT ASK FOR TODAY: a gadget holds a buff round itself only when the buff's row states what it requires. */
	const TCHAR* const NoBuffIsHeldRoundAGadget = TEXT("no skill of this damage type is one that a gadget holds round itself");

#define CATACLYSM_NOT_REACHED(Row, Moment, Why) FNotReached{Row, EMoment::Moment, TEXT(#Moment), Why}
	const FNotReached NotReachedHere[] = {
		CATACLYSM_NOT_REACHED(TEXT("Death_Device"), DeviceHolds, NoBuffIsHeldRoundAGadget),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_AnyStrike"), HalfRound, AnotherSkillsStrike),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_AnyStrike"), Phantom, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_AnyStrike"), Blast, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("Death_AnyStrike"), HalfRound, AnotherSkillsStrike),
		CATACLYSM_NOT_REACHED(TEXT("Death_AnyStrike"), AllRound, AnotherSkillsStrike),
		CATACLYSM_NOT_REACHED(TEXT("Death_AnyStrike"), Phantom, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("Death_AnyStrike"), Blast, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("Void_AnyStrike"), HalfRound, AnotherSkillsStrike),
		CATACLYSM_NOT_REACHED(TEXT("Void_AnyStrike"), AllRound, AnotherSkillsStrike),
		// NOT ITS `Blast`: Gravity Well closes with it, with the enchantment that closes it.
		CATACLYSM_NOT_REACHED(TEXT("Void_AnyStrike"), Phantom, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("War_AnyStrike"), HalfRound, AnotherSkillsStrike),
		CATACLYSM_NOT_REACHED(TEXT("War_AnyStrike"), AllRound, AnotherSkillsStrike),
		CATACLYSM_NOT_REACHED(TEXT("War_AnyStrike"), Phantom, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("War_AnyStrike"), Blast, AnEchoOrABurst),
		CATACLYSM_NOT_REACHED(TEXT("War_Device"), DeviceHolds, NoBuffIsHeldRoundAGadget),
		CATACLYSM_NOT_REACHED(TEXT("Void_Device"), DeviceHolds, NoBuffIsHeldRoundAGadget),
		CATACLYSM_NOT_REACHED(TEXT("Death_Dagger_Heavy"), TornFree, TEXT("the thrown dagger stands in its enemy for 4 seconds, longer than a use here is watched")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Dagger_Special"), Leave, TEXT("the second press has to come while the knife flies")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Dagger_Special"), Arrive, TEXT("the second press has to come while the knife flies")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Fist_Heavy"), Fester, TEXT("the drops fall where the wounded enemy walks, and nobody here walks")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Fist_Movement"), Under, TEXT("the drops fall where the wounded enemy walks, and nobody here walks")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Fist_Special"), Rupture, TEXT("the slow lasts longer than a use here is watched")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Fist_Ultimate"), FireLeaps, TEXT("the dust comes from others whose wounds are cashed in, which only its enchantment does")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Greataxe_Movement"), Back, TEXT("the way back is asked for by a key pressed anew after the landing")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Greataxe_Support"), Rupture, TEXT("the slow lasts 8 seconds, longer than a use here is watched")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Greatsword_Special"), Crossed, TEXT("a shade that passes through enemies has to walk, and nobody here walks")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Greatsword_Ultimate"), Crossed, TEXT("a guard that charges has to walk, and nobody here walks")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Spear_Support"), Rupture, TEXT("the slow lasts longer than a use here is watched")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Wand_Support"), TornFree, TEXT("the wisps have to be held before a second use lets them go")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Wand_Ultimate"), Rupture, TEXT("the slow lasts longer than a use here is watched")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Whip_Support"), ThrownInto, TEXT("the thrown enemy has to be stopped by a wall")),
		CATACLYSM_NOT_REACHED(TEXT("Death_Whip_Ultimate"), Rupture, TEXT("somebody has to die of it")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_All_Aura"), FireLeaps, TEXT("one that burns has to die beside another inside the aura")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Axe_Movement"), AtAPlace, TEXT("the axe is thrown at a place only where nobody is in reach")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Dagger_Support"), Arrive, TEXT("a movement skill has to end while the buff runs")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Fist_Heavy"), Step, TEXT("somebody has to have struck the user before the use")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Fist_Support"), Spent, TEXT("its store has to hold something when a blow lands")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Fist_Support"), Step, TEXT("its store has to hold something when a blow lands")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Greataxe_Ultimate"), Step, TEXT("the nearest enemy has to stand farther off than a step is long")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Greatsword_Heavy"), Answers, TEXT("somebody has to strike the user while the key is held")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Greatsword_Special"), Way, TEXT("the sword is pulled out by a key pressed anew")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Greatsword_Special"), Arrive, TEXT("the sword is pulled out by a key pressed anew")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Greatsword_Special"), Hit, TEXT("the sword is pulled out by a key pressed anew")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Greatsword_Support"), Finish, TEXT("it has to run out by itself after its 10 seconds")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Staff_Heavy"), Ordered, TEXT("a creature that obeys has to stand where it can strike whom the lance hits")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Sword_Support"), FireTaken, TEXT("it takes three blows on one that burns")),
		CATACLYSM_NOT_REACHED(TEXT("Demonic_Warhammer_Heavy"), ThrownInto, TEXT("whoever is knocked back has to be thrown into another")),
		CATACLYSM_NOT_REACHED(TEXT("Void_All_Aura"), Fed, TEXT("the look of the bite asks for it once the lump has run to the user, and here it is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Dagger_Heavy"), AlsoCut, TEXT("another enemy than the one it stabs has to be splintered already, and a stab strikes one")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Dagger_Movement"), Fed, TEXT("the smear asks for it once it has taken in a dead one, and here it is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Greatsword_Heavy"), Phantom, TEXT("an enemy has to walk into the cut that stays, and nobody here walks")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Greatsword_Movement"), ReadyAgain, TEXT("its landing has to drag at least four enemies")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Greatsword_Support"), StoreBursts, TEXT("something has to be left in its store as it ends, and the blows here spend it")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Spear_Ultimate"), Dragged, TEXT("the spear is pulled back by a key pressed anew")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Spear_Ultimate"), Recalled, TEXT("the spear is pulled back by a key pressed anew")),
		CATACLYSM_NOT_REACHED(TEXT("Void_Staff_Support"), Follows, TEXT("the well follows the cursor of the game's own player controller, and the player here has the engine's plain one")),
		CATACLYSM_NOT_REACHED(TEXT("War_Axe_Support"), Way, TEXT("the buff is ended by a key pressed anew beside an enemy")),
		CATACLYSM_NOT_REACHED(TEXT("War_Axe_Support"), Spent, TEXT("the buff is ended by a key pressed anew beside an enemy")),
		CATACLYSM_NOT_REACHED(TEXT("War_Greataxe_Heavy"), Recalled, TEXT("another skill, the thrown axe, has to be in the air")),
		CATACLYSM_NOT_REACHED(TEXT("War_Greatsword_Special"), Between, TEXT("the sword on its chain asks for it, and here that is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Greatsword_Ultimate"), Between, TEXT("the sword on its chain asks for it, and here that is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Shield_Heavy"), LineAhead, TEXT("its shockwave is a share of the blow, and the blow of a shield alone deals nothing here")),
		CATACLYSM_NOT_REACHED(TEXT("War_Shield_Support"), Spent, TEXT("it is spent by the next attack while its store holds something")),
		CATACLYSM_NOT_REACHED(TEXT("War_Shield_Ultimate"), AllRound, TEXT("its enchantment strikes with what its user lost shortly before it ended")),
		CATACLYSM_NOT_REACHED(TEXT("War_Spear_Support"), Rises, TEXT("the dust under a plank shield that claps up: the shields are models, and here those are only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Spear_Ultimate"), Between, TEXT("the rope to a machine that is called back, which is drawn by a model that is only noted here")),
		CATACLYSM_NOT_REACHED(TEXT("War_Spear_Basic"), StruckNobody, TEXT("the thrust's own look asks for it the frame after a thrust that struck nobody, and here that look is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Spear_Basic"), IntoFlesh, TEXT("the thrust's own look asks for it on a body without heavy armor, and here that look is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Spear_Heavy"), StakesBreakOut, TEXT("the waiting stakes of a trap that grew ask for it as they come out: they are models, and here those are only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Spear_Ultimate"), MachineDragged, TEXT("the dust behind a machine that is dragged, which a machine's shown body asks for, and here that is only noted")),
		CATACLYSM_NOT_REACHED(TEXT("War_Sword_Heavy"), LineAhead, TEXT("its enchantment asks for a critical strike")),
		CATACLYSM_NOT_REACHED(TEXT("War_Whip_Heavy"), Rupture, TEXT("its enchantment asks for a critical strike on one that bleeds")),
		CATACLYSM_NOT_REACHED(TEXT("War_Whip_Ultimate"), ReachesOut, TEXT("its enchantment asks for a critical strike")),
	};
#undef CATACLYSM_NOT_REACHED

	/** The last moment there is. A row with a later one is reported, so that this is moved with the list. */
	constexpr EMoment LastMoment = EMoment::SetsOnIt;

	enum class EUse { OnEnemies, OnNobody, Kills, TheyLive, AgainstAWall, OutOfATrap, OutOfAGadget };

	/** A slow of a skill no longer than this is watched to its end on an enemy that lives (`TheyLive`); the longer ones stand in the list above. */
	constexpr float LongestSlowWatched = 3.0f;

	/** Every enemy is made with this much health, so that a share of it can be left. */
	void LeaveItHealth(const AActor* Enemy, float Health)
	{
		if (UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(Enemy))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	}

	struct FSceneOfUses
	{
		FSceneOfUses(const FString& Weapon, const FString& Type, const FVector& InAim, EUse Use, FName Enchantment = NAME_None)
			: Stage(*Weapon, *Type), NeverEvaded(99.9f), AlwaysAiled(0.0f), Aim(InAim)
		{
			if (!Stage.System)
			{
				return;
			}
			if (Type == TEXT("Death"))
			{
				// ITS LOOKS MADE OF MODELS ARE PLAYED AND NOT ONLY NOTED: some of them ask for the next one as they end.
				Stage.Answer.InPlaceOfTheOtherLooks.Append(FCataclysmOtherLook::All());
			}
			if (!Enchantment.IsNone())
			{
				Wear(Enchantment);
			}
			// SOMETHING IN THE HAND: a weapon's own model is a bought pack's, and what is laid on a weapon asks for one.
			TInlineComponentArray<UStaticMeshComponent*> Held(Stage.Player);
			for (UStaticMeshComponent* const One : Held)
			{
				if (One->GetFName() == TEXT("RightHandWeapon") && !One->GetStaticMesh())
				{
					One->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				}
			}
			if (Use == EUse::OnNobody)
			{
				return;
			}
			if (Use == EUse::AgainstAWall)
			{
				Enemies.Add(Stage.EnemyAt(Aim));
				WallAcross(4.0f * M);
				return;
			}
			// ONE WHERE THE SKILL IS AIMED, in heavy armor, one beside it, one farther on and one behind the user.
			for (const FVector& At : {Aim, Aim + FVector(0.6f * M, 1.6f * M, 0.0f), Aim + FVector(2.5f * M, 0.0f, 0.0f), FVector(-1.5f * M, 0.0f, 0.0f)})
			{
				ACataclysmEnemyCharacter* const One = Stage.EnemyAt(At);
				Enemies.Add(One);
				if (One && Use == EUse::Kills)
				{
					LeaveItHealth(One, 1.0f);
				}
			}
			if (Enemies[0] && Use != EUse::Kills)
			{
				Enemies[0]->ArchetypeRow = FName(TEXT("Brute"));
			}
		}

		/** This one enchantment on a helm, by the walk the game takes. */
		void Wear(FName Enchantment)
		{
			UCataclysmEquipmentComponent* const Equipment = Stage.Player->GetEquipment();
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = Enchantment;
			FCataclysmItem Helm, Off, AlsoOff;
			Helm.Base = FName(TEXT("Head_Helm"));
			Helm.Enchantments.Add(Rolled);
			Helm.EnchantmentCount = 1;
			ECataclysmGearSlot Into = ECataclysmGearSlot::Head;
			Equipment->Equip(Helm, Off, AlsoOff, Into);
			Equipment->RefreshAttributes(Stage.System);
			Stage.Fill();
		}

		void WallAcross(float FaceX)
		{
			const FVector Middle(FaceX + 20.0f, 0.0f, 0.0f);
			AActor* const Wall = Stage.World->SpawnActor<AActor>(Middle, FRotator::ZeroRotator);
			UBoxComponent* const Solid = Wall ? NewObject<UBoxComponent>(Wall) : nullptr;
			if (Solid)
			{
				Solid->InitBoxExtent(FVector(20.0f, 20.0f * M, 5.0f * M));
				Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Solid->SetCollisionObjectType(ECC_WorldStatic);
				Solid->SetCollisionResponseToAllChannels(ECR_Block);
				Wall->SetRootComponent(Solid);
				Solid->RegisterComponent();
				Wall->SetActorLocation(Middle);
			}
		}

		/** What some skills ask for: enemies that burn and carry a curse, one that is pinned, and creatures of the user's near the aim. */
		void Prepare(const UCataclysmSkillTemplate& Skill, EUse Use)
		{
			for (ACataclysmEnemyCharacter* const One : Enemies)
			{
				if (One && (Use == EUse::OnEnemies || Skill.Params.Requires.Contains(TEXT("Burning"))))
				{
					UCataclysmSkillEffects::ApplyBurn(Stage.Player, One, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
					UCataclysmSkillEffects::ApplyNamedEffect(Stage.Player, One, UCataclysmSkillShapes::StatusTagFor(TEXT("Shred")), 20.0f, 20.0f, TEXT("Demonic"));
				}
			}
			ACataclysmMinion::Spawn(Stage.Player, Aim - FVector(0.0f, 1.2f * M, 0.0f), /*Lifetime=*/20.0f, /*bBurns=*/false);
			if (Use == EUse::Kills)
			{
				UCataclysmSkillEffects::ApplyPin(Stage.Player, Enemies[0], 8.0f);
				// AND ONE OF THE ENEMY'S THAT OBEYS THE USER.
				if (ACataclysmEnemyCharacter* const Mine = Stage.EnemyAt(FVector(0.0f, 5.0f * M, 0.0f)))
				{
					Mine->SetAttackDamage(50.0f);
					UCataclysmCommand::Subjugate(Stage.Player, Mine);
				}
			}
		}

		/** Timers, whatever flies, and a user that a charge carries: the test world's clock moves no body. */
		void Run(float Seconds, const FCataclysmSkillShapeParams* Charge = nullptr)
		{
			constexpr float Step = 0.05f;
			const float Lasts = Charge && Charge->MovementMode == ECataclysmMovementMode::Charge ? Charge->Duration : 0.0f;
			for (float Gone = 0.0f; Gone < Seconds; Gone += Step)
			{
				if (Gone < Lasts)
				{
					Stage.Player->SetActorLocation(Stage.Player->GetActorLocation() + Aim.GetSafeNormal2D() * (Charge->RangeCm / Lasts * Step));
				}
				Stage.Wait(Step);
				Stage.Fly(Step);
			}
		}

		/** WHAT ENEMIES DO WHILE A SKILL LASTS: they are struck and strike, shoot, are blocked, stagger the user, and two of them die. Then the skill runs to its end. */
		void Fight(UCataclysmSkillTemplate& Skill)
		{
			if (Enemies.Num() < 4 || !IsValid(Enemies[0]) || !IsValid(Enemies[2]))
			{
				return;
			}
			ACataclysmEnemyCharacter* const First = Enemies[0];
			// A SHOT AT THE USER, from beyond whatever stands where the skill was aimed.
			ACataclysmProjectile::Fire(Enemies[2], Aim + FVector(4.0f * M, 0.0f, 0.0f), Stage.Player->GetActorLocation(), 20.0f, 2000.0f, /*InPierce=*/0,
									   /*bInReturns=*/false, 10.0f, FGameplayTagContainer(), /*bInBurns=*/false);
			if (UCataclysmSelfBuffSkill* const Buff = Cast<UCataclysmSelfBuffSkill>(&Skill))
			{
				Buff->NoteBlowLanded(First, First->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
				Buff->NoteBlowLanded(First, First->GetActorLocation(), /*bFromBehind=*/true, /*bCritical=*/true);
				Stage.System->NoteBlocked(First, FMath::Max(100.0f, Buff->StoreCeiling() / 2.0f));
				UCataclysmSkillEffects::ApplyHit(First, Stage.Player, 100.0f);
				UCataclysmSkillEffects::ApplyStagger(First, Stage.Player, 0.1f);
				Run(0.4f);
				// THE STORE IS SPENT ON THE NEXT ATTACK.
				if (IsValid(First))
				{
					// A CRITICAL STRIKE where the buff waits for one (Carrion Crows).
					TOptional<CataclysmTestWorld::FScopedCritRoll> Critical;
					if (Buff->Params.bStrikesOnCritical)
					{
						Critical.Emplace(0.0f);
						LeaveItHealth(First, 100000.0f);
					}
					First->SetActorLocation(Stage.Player->GetActorLocation() + FVector(1.2f * M, 0.0f, 0.0f));
					UCataclysmBasicAttack::Swing(Stage.System, First);
					Run(0.8f);
					Critical.Reset();
					Stage.Uses(Stage.Learn(TEXT("War_Sword_Heavy")), First->GetActorLocation());
				}
				if (IsValid(Enemies[1]))
				{
					LeaveItHealth(Enemies[1], 100000.0f);
					Buff->NoteBlowLanded(Enemies[1], Enemies[1]->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
				}
			}
			Run(1.0f);
			for (ACataclysmEnemyCharacter* const Dies : {Enemies[0], Enemies[1]})
			{
				if (IsValid(Dies))
				{
					LeaveItHealth(Dies, 1.0f);
					UCataclysmSkillEffects::ApplyHit(Stage.Player, Dies, 1000.0f);
				}
			}
			Run(FMath::Clamp(Skill.Params.Duration, 1.0f, 12.0f));
		}

		FStage Stage;
		const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded;
		const CataclysmTestWorld::FScopedAilmentRoll AlwaysAiled;
		FVector Aim;
		TArray<ACataclysmEnemyCharacter*> Enemies;
	};

	using FSeen = TSet<TPair<FName, EMoment>>;

	void Note(const FSceneOfUses& Scene, FSeen& Seen)
	{
		for (const FCataclysmSkillVisuals::FAsked& One : Scene.Stage.Answer.Asked)
		{
			Seen.Add({One.SkillRow, One.Moment});
		}
	}

	/** Out of a trap or a gadget, for a skill one may hold. */
	void UseFromADevice(const FString& Weapon, const FString& Type, FName Row, EUse Use, FSeen& Seen, FName Enchantment = NAME_None)
	{
		const FVector DeviceAt(0.0f, 6.0f * M, 0.0f);
		FSceneOfUses Scene(Weapon, Type, DeviceAt + FVector(1.2f * M, 0.0f, 0.0f), Use, Enchantment);
		UCataclysmWeaponSlotsComponent* const Slots = Scene.Stage.Player ? Scene.Stage.Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		if (!Slots || !Scene.Stage.System)
		{
			return;
		}
		Slots->SetDamageType(Type);
		Slots->EquipWeaponType(Weapon);
		const FCataclysmWeaponSkill* const Skill = Slots->GetAvailableSkills().FindByPredicate(
			[Row](const FCataclysmWeaponSkill& One) { return (One.RowName.IsNone() ? One.LooksName : One.RowName) == Row; });
		if (!Skill || !ACataclysmMinion::SkillGadgetMayCast(*Skill))
		{
			return;
		}
		if (!Enchantment.IsNone())
		{
			for (const ACataclysmEnemyCharacter* const One : Scene.Enemies)
			{
				LeaveItHealth(One, 1.0f);
			}
		}
		const bool bTrap = Use == EUse::OutOfATrap;
		const ECataclysmAbilitySlot Slot = Skill->Slot;
		const bool bBuff = Skill->Shape == ECataclysmSkillShape::SelfBuff;
		// AND A TRAP DRAWS ENEMIES IN, and its shockwave arms a second one.
		Scene.Stage.Wears({{bTrap ? UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat : UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, 1.0f},
						   {ACataclysmMinion::TrapPullRadiusStat, bTrap ? 4.0f : 0.0f}});
		ACataclysmMinion* const Device = bTrap ? ACataclysmMinion::PlaceSkillTrap(Scene.Stage.Player, Slot, DeviceAt)
											   : ACataclysmMinion::PlaceSkillGadget(Scene.Stage.Player, Slot, DeviceAt);
		if (Device && bTrap)
		{
			ACataclysmMinion::PlaceSkillTrap(Scene.Stage.Player, Slot, DeviceAt - FVector(3.0f * M, 0.0f, 0.0f));
			ACataclysmMinion::ArmSkillTrapsNear(Scene.Stage.Player, DeviceAt, 5.0f * M, /*bNearestOnly=*/false, Device);
			Device->TriggerSkillTrap(Scene.Enemies[0], /*bEvenForADeadPlayer=*/false, /*bEvenWhileItWaits=*/true);
		}
		else if (Device)
		{
			// A BUFF IT HOLDS ROUND ITSELF AS LONG AS IT STANDS, and does not cast.
			Device->StepSkillGadget();
			Device->CastPlayersSkillFromHere(/*bEvenForADeadPlayer=*/false, bBuff ? nullptr : Scene.Enemies[0]);
		}
		Scene.Run(1.5f);
		Note(Scene, Seen);
	}

	/** By the player: once, then a second press of the same key, then a blow each way for what waits for one. */
	bool UseByThePlayer(const FString& Weapon, const FString& Type, FName Row, EUse Use, FSeen& Seen, FName Enchantment = NAME_None,
						const TCHAR* Stat = nullptr, float Value = 0.0f)
	{
		const bool bBasic = Row.ToString().EndsWith(TEXT("_Basic"));
		FCataclysmWeaponSkill Known;
		const bool bKnown = bBasic || UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Row, Known);
		const bool bNear = bBasic || Known.Shape == ECataclysmSkillShape::Strike;
		FSceneOfUses Scene(Weapon, Type, FVector((bNear ? 1.3f : Use == EUse::AgainstAWall ? 9.0f : 5.0f) * M, 0.0f, 0.0f), Use, Enchantment);
		if (!bKnown || !Scene.Stage.System)
		{
			return false;
		}
		if (Stat)
		{
			const TArray<TPair<const TCHAR*, float>> Worn = {TPair<const TCHAR*, float>(Stat, Value)};
			Scene.Stage.Wears(Worn);
		}
		bool bUsed = false;
		if (bBasic)
		{
			// THREE IN TURN, because the swings alternate.
			for (int32 Swing = 0; Swing < 3; ++Swing)
			{
				bUsed |= UCataclysmBasicAttack::Swing(Scene.Stage.System, Scene.Enemies.IsEmpty() ? nullptr : Scene.Enemies[0]);
				Scene.Run(1.0f);
			}
			Note(Scene, Seen);
			return bUsed;
		}
		UCataclysmSkillTemplate* const Skill = Scene.Stage.Learn(*Row.ToString());
		if (!Skill)
		{
			return false;
		}
		Scene.Prepare(*Skill, Use);
		bUsed = Scene.Stage.Uses(Skill, Scene.Aim);
		if (Use == EUse::AgainstAWall)
		{
			// A CHARGE IS WALKED BY THE CHARACTER ITSELF, which stops at the wall as in the game. A player whose controller is not this machine's own is not moved.
			if (APlayerController* const Controller = Cast<APlayerController>(Scene.Stage.Player->GetController()))
			{
				Controller->SetAsLocalPlayerController();
			}
			UCharacterMovementComponent* const Moves = Scene.Stage.Player->GetCharacterMovement();
			constexpr float Step = 1.0f / 60.0f;
			for (float Gone = 0.0f; Gone < 3.0f; Gone += Step)
			{
				Moves->TickComponent(Step, LEVELTICK_All, &Moves->PrimaryComponentTick);
				CataclysmTestWorld::RunClock(Scene.Stage.World, Step, Step);
			}
			Note(Scene, Seen);
			return bUsed;
		}
		Scene.Run(Skill->Params.ChargeTime + 1.2f, &Skill->Params);
		if (Use == EUse::TheyLive)
		{
			// NOBODY IS STRUCK AGAIN AND NOBODY DIES, so what the blow laid on its enemy runs out.
			Scene.Run(Skill->Params.EffectDuration);
			Note(Scene, Seen);
			return bUsed;
		}
		if (Use == EUse::OnNobody)
		{
			// THE SECOND PRESS FROM ELSEWHERE, as whoever goes back to an image does it.
			Scene.Stage.Player->SetActorLocation(Scene.Stage.Player->GetActorLocation() + FVector(0.0f, 3.0f * M, 0.0f));
		}
		Scene.Stage.Uses(Skill, Scene.Aim);
		Scene.Run(0.6f);
		if (Use == EUse::OnEnemies)
		{
			Scene.Fight(*Skill);
			// GROUND THAT IS SEEN TO CLOSE is watched until it does (Gravity Well).
			if (Skill->Params.GroundDuration > 0.0f && FCataclysmSkillVisuals::HasFor(Row, EMoment::Finish))
			{
				Scene.Run(Skill->Params.GroundDuration);
			}
		}
		Scene.Run(1.0f);
		Note(Scene, Seen);
		return bUsed;
	}

	/** WHOSE ENCHANTMENTS THESE ARE: what one does is told by the tags of its rows (weapon, damage type and key), or by the skill's name in its sentence. */
	TArray<FName> EnchantmentsOf(const FString& Weapon, const FString& Type, const FCataclysmWeaponSkill& Skill, const FString& Key)
	{
		TArray<FName> Its;
		if (const UDataTable* const Effects = UCataclysmItemModifiers::LoadEnchantmentEffectTable())
		{
			for (const TPair<FName, uint8*>& Each : Effects->GetRowMap())
			{
				const FCataclysmEnchantmentEffectRow& Row = *reinterpret_cast<const FCataclysmEnchantmentEffectRow*>(Each.Value);
				const FString& Tags = Row.RequiredTags;
				if (Row.Enchantment.StartsWith(TEXT("Positive_")) && Tags.Contains(TEXT("Element.") + Type) && Tags.Contains(TEXT("Slot.") + Key)
					&& (Weapon == TEXT("All") || Tags.Contains(TEXT("Item.Weapon.") + Weapon)))
				{
					Its.AddUnique(FName(*Row.Enchantment));
				}
			}
		}
		if (const UDataTable* const Sentences = UCataclysmDropRoll::LoadPositiveEnchantmentTable(); Sentences && !Skill.Name.IsEmpty())
		{
			for (const TPair<FName, uint8*>& Each : Sentences->GetRowMap())
			{
				if (reinterpret_cast<const FCataclysmEnchantmentRow*>(Each.Value)->Effect.Contains(Skill.Name, ESearchCase::CaseSensitive))
				{
					Its.AddUnique(Each.Key);
				}
			}
		}
		return Its;
	}

	/** WHAT BELONGS TO NO SKILL: madness, and what an enemy that a trap killed bursts with. */
	void UseWhatIsNoSkills(const FString& Weapon, const FString& Type, FName Row, FSeen& Seen)
	{
		{
			FSceneOfUses Scene(Weapon, Type, FVector(3.0f * M, 0.0f, 0.0f), EUse::OnEnemies);
			const FCataclysmMadnessCause Because(Row);
			UCataclysmSkillEffects::ApplyNamedEffect(Scene.Stage.Player, Scene.Enemies[0], UCataclysmTeams::MadnessTag(), 4.0f, 0.0f, NAME_None);
			Scene.Run(0.5f);
			Note(Scene, Seen);
		}
		UseFromADevice(Weapon, Type, Row, EUse::OutOfATrap, Seen, FName(TEXT("Positive_Enemies_killed_by_traps_explode_dealing_50_100")));
	}

	bool EveryLookOf(FAutomationTestBase& Test, const FString& Type)
	{
		// EVERY NAME A LOOK CAN STAND UNDER: the effects' table, and the skills, for those made of models only.
		TSet<FName> Rows;
		TMap<FName, FCataclysmWeaponSkill> Skills;
		for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
		{
			const FString Name(Visual.SkillRow);
			if (Name.StartsWith(Type + TEXT("_")))
			{
				Rows.Add(FName(*Name));
				Test.TestTrue(*(Name + TEXT(": its moment is one this test knows")), Visual.Moment <= LastMoment);
			}
		}
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), Type))
		{
			Rows.Add(Skill.RowName);
			Skills.Add(Skill.RowName, Skill);
		}

		TArray<TPair<FName, EMoment>> Due;
		FSeen Seen;
		int32 Used = 0, Worn = 0, DeviceKills = 0;
		TArray<FString> ShowNothingNew;
		const double Began = FPlatformTime::Seconds();
		for (const FName Row : Rows)
		{
			const int32 Before = Due.Num();
			{
				FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
				for (int32 Moment = 0; Moment <= static_cast<int32>(LastMoment); ++Moment)
				{
					if (FCataclysmSkillVisuals::HasFor(Row, static_cast<EMoment>(Moment)))
					{
						Due.Add({Row, static_cast<EMoment>(Moment)});
					}
				}
			}
			TArray<FString> Parts;
			Row.ToString().ParseIntoArray(Parts, TEXT("_"));
			if (Due.Num() == Before || Parts.Num() < 3)
			{
				continue;
			}
			// AN AURA IS HELD WITH ANY WEAPON.
			const FString Named = FString::Join(MakeArrayView(Parts).Slice(1, Parts.Num() - 2), TEXT("_"));
			const FString Weapon = Named == TEXT("All") ? FString(TEXT("Fist")) : Named;
			bool bUsed = false;
			FSeen Bare;
			for (const EUse Use : {EUse::OnEnemies, EUse::OnNobody, EUse::Kills})
			{
				bUsed |= UseByThePlayer(Weapon, Type, Row, Use, Bare);
			}
			bool bAtAWall = false;
			bool bShowsAnEnd = false;
			{
				FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
				bAtAWall = FCataclysmSkillVisuals::HasFor(Row, EMoment::AtTheWall);
				bShowsAnEnd = FCataclysmSkillVisuals::HasFor(Row, EMoment::Rupture);
			}
			// RIME CRACKS OFF WHOEVER OUTLIVES THE SLOW. A skill that strikes only the enemy it is aimed at strikes one that dies in the use above.
			const FCataclysmWeaponSkill* const Slows = bShowsAnEnd ? Skills.Find(Row) : nullptr;
			if (Slows && Slows->Params.EffectDuration > 0.0f && Slows->Params.EffectDuration <= LongestSlowWatched)
			{
				UseByThePlayer(Weapon, Type, Row, EUse::TheyLive, Bare);
			}
			if (bAtAWall)
			{
				UseByThePlayer(Weapon, Type, Row, EUse::AgainstAWall, Bare);
			}
			Seen.Append(Bare);
			if (const FCataclysmWeaponSkill* const Skill = Skills.Find(Row))
			{
				for (const FName Enchantment : EnchantmentsOf(Named, Type, *Skill, Parts.Last()))
				{
					FSeen WithIt;
					UseByThePlayer(Weapon, Type, Row, EUse::OnEnemies, WithIt, Enchantment);
					UseByThePlayer(Weapon, Type, Row, EUse::Kills, WithIt, Enchantment);
					if (bAtAWall)
					{
						UseByThePlayer(Weapon, Type, Row, EUse::AgainstAWall, WithIt, Enchantment);
					}
					++Worn;
					if (WithIt.Difference(Bare).IsEmpty())
					{
						ShowNothingNew.Add(Enchantment.ToString());
					}
					Seen.Append(WithIt);
				}
			}
			// A BLOW WIDENED BY A ROW THAT NAMES NO SKILL: "Your heavy attack hits all enemies in a 180 degree arc", and a full circle for every melee arc.
			for (const TTuple<EMoment, const TCHAR*, float>& Wide : {MakeTuple(EMoment::HalfRound, UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 180.0f),
																	 MakeTuple(EMoment::AllRound, UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f)})
			{
				const TPair<FName, EMoment> Look(Row, Wide.Get<0>());
				if (Due.Contains(Look) && !Seen.Contains(Look) && Skills.Contains(Row) && Skills[Row].Shape == ECataclysmSkillShape::Strike)
				{
					UseByThePlayer(Weapon, Type, Row, EUse::OnEnemies, Seen, NAME_None, Wide.Get<1>(), Wide.Get<2>());
				}
			}
			if (Parts.Last() == TEXT("Heavy") && DeviceKills < 3)
			{
				++DeviceKills;
				UseWhatIsNoSkills(Weapon, Type, Row, Seen);
			}
			for (const EUse Use : {EUse::OutOfATrap, EUse::OutOfAGadget})
			{
				UseFromADevice(Weapon, Type, Row, Use, Seen);
			}
			Test.TestTrue(*FString::Printf(TEXT("%s: set-up: it is used"), *Row.ToString()), bUsed);
			++Used;
		}

		const auto IsFor = [](const FNotReached& Entry, const TPair<FName, EMoment>& Look)
		{
			return Entry.Moment == Look.Value && Look.Key.ToString().EndsWith(Entry.Row);
		};
		int32 Shown = 0;
		TArray<FString> Excused;
		for (const TPair<FName, EMoment>& Look : Due)
		{
			if (Seen.Contains(Look))
			{
				++Shown;
				continue;
			}
			if (const FNotReached* const Entry = MakeArrayView(NotReachedHere).FindByPredicate([&](const FNotReached& One) { return IsFor(One, Look); }))
			{
				Excused.Add(FString::Printf(TEXT("%s %s (%s)"), *Look.Key.ToString(), Entry->MomentsName, Entry->Why));
			}
			else
			{
				Test.AddError(FString::Printf(TEXT("%s HAS A LOOK THAT NO USE ASKED FOR: moment %d of ECataclysmVisualMoment, counted from 0"),
											  *Look.Key.ToString(), static_cast<int32>(Look.Value)));
			}
		}
		for (const FNotReached& Entry : NotReachedHere)
		{
			const TArray<TPair<FName, EMoment>> Its = Due.FilterByPredicate([&](const TPair<FName, EMoment>& Look) { return IsFor(Entry, Look); });
			const bool bAllSeen = !Its.IsEmpty() && !Its.ContainsByPredicate([&](const TPair<FName, EMoment>& Look) { return !Seen.Contains(Look); });
			Test.TestFalse(*FString::Printf(TEXT("the list of what is not reached names '%s' at moment %s (%s), and a use asked for each of them"), Entry.Row,
											Entry.MomentsName, Entry.Why), bAllSeen);
		}
		// NAMED, BECAUSE ONE WHOSE MOMENT ORDINARY USES ASK FOR AS WELL COULD STAND HERE UNSEEN. A reader decides which of them needs a use of its own.
		Test.AddInfo(FString::Printf(TEXT("%s, excused by the list alone, %d: %s"), *Type, Excused.Num(), *FString::Join(Excused, TEXT("; "))));
		Test.AddInfo(FString::Printf(TEXT("%s: %d enchantments worn alone, one by one; %d of them ask for no moment the bare skill does not: %s"), *Type, Worn,
									 ShowNothingNew.Num(), *FString::Join(ShowNothingNew, TEXT("; "))));
		Test.AddInfo(FString::Printf(TEXT("%s: %d skills used, %d looks, %d of them asked for, in %.1f seconds."), *Type, Used, Due.Num(), Shown,
									 FPlatformTime::Seconds() - Began));
		return Test.TestTrue(TEXT("control: most of the looks were asked for"), Used >= 5 && Worn >= 5 && Shown * 2 > Due.Num());
	}
}

// ONE TEST FOR EACH CATACLYSM, so that the editors of a whole run share them.
#define CATACLYSM_EVERY_LOOK_TEST(Class, Name, Type) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool Class::RunTest(const FString&) { return CataclysmEveryLookIsSeenTest::EveryLookOf(*this, TEXT(Type)); }

CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryDemonicLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfTheDemonicSkillsIsAskedForByAUse", "Demonic")
CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryDeathLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfDeathsSkillsIsAskedForByAUse", "Death")
CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryVoidLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfTheVoidsSkillsIsAskedForByAUse", "Void")
CATACLYSM_EVERY_LOOK_TEST(FCataclysmEveryWarLookTest, "Cataclysm.EveryLookIsSeen.EveryLookOfWarsSkillsIsAskedForByAUse", "War")

#undef CATACLYSM_EVERY_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
