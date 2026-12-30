// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A LEAP, A BLINK, A RETURN AND A CHARGE THAT A WALL STOPS SHORT STRIKE WHERE THEY REALLY END. A fault corrected on
 * 2026-12-21 by order of the coordinating session. The move is swept, so a wall stops it; until that day who it struck
 * was searched for round the point AIMED AT, so an enemy behind the wall was struck and one beside the character was
 * not.
 *
 * All under `Cataclysm.MoveStoppedByAWall.`. THE SKILL IS THE REAL ONE, `UCataclysmMovementSkill`, given a cell as the
 * table of weapon skills writes it, and the move is the game's own swept one, so every body here is a real character.
 * Each use is made in a lane of its own, along +X from the lane's origin. The wall is 40 cm thick and its near face is
 * 6 m along; the user's capsule is 48 cm in radius, so the user stops about 5.5 m along.
 */
namespace CataclysmMovesAtAWallTest
{
	constexpr float M = 100.0f;
	constexpr float LaneApart = 80.0f * M;

	/** How far along its lane the wall's near face stands, and how far the user is at least, once the wall stops it. */
	constexpr float WallFaceCm = 6.0f * M;
	constexpr float StoppedAtLeastCm = 5.3f * M;

	/** The tags of every skill here and of every row that is meant for it. */
	constexpr const TCHAR* MoveTags = TEXT("Slot.Movement");

	/** One flat stat line a user carries. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
	};

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character of `Team` at `Where`, facing +X, with 1000 health and mana; a player's has 100 attack damage. */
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

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
	}

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters);
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** Every row in `Rows` on `Who`, at once, each for `MoveTags`' skill alone. */
	void Carry(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FRow& Each : Rows)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(MoveTags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A movement skill of `Cell` on `Who` at 100% of its weapon's damage, or null. */
	UCataclysmMovementSkill* Grant(const AActor* Who, const TCHAR* Cell, const TCHAR* Name)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement,
									  /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmMovementSkill* Granted = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(MoveTags);
			Granted->DamagePercentOverride = 100.0f;
		}
		return Granted;
	}

	/** Use `Skill` aimed at `Point`: a test body has no cursor, so the skill is told an `ATargetPoint` was clicked. */
	bool UseAimedAt(const AActor* Who, UCataclysmMovementSkill* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!System || !Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Run the clock until `Skill` has gone on `Times` times or ended, for half a second at most. */
	void RunUntilItHasGoneOn(UWorld* World, const UCataclysmMovementSkill* Skill, int32 Times)
	{
		for (float Spent = 0.0f; Spent < 0.5f && Skill->IsActive() && Skill->LeapsChained < Times; Spent += 0.05f)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
	}

	/** The lane's wall: 40 cm thick, 16 m wide and 10 m tall, its near face `WallFaceCm` along +X from `Origin`. */
	AActor* WallIn(UWorld* World, const FVector& Origin)
	{
		const FVector Centre = Origin + FVector(WallFaceCm + 20.0f, 0.0f, 0.0f);
		AActor* Wall = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(20.0f, 8.0f * M, 5.0f * M));
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(Centre);
		return Wall;
	}

	/** How far along its lane `Who` stands, in centimetres. */
	float Along(const AActor* Who, const FVector& Origin)
	{
		return static_cast<float>(Who->GetActorLocation().X - Origin.X);
	}

	bool StoppedAtTheWall(float AlongCm)
	{
		return AlongCm > StoppedAtLeastCm && AlongCm < WallFaceCm;
	}

	/**
	 * The first press of a return: it leaves its mark where `User` stands, and then the user is put at `Origin`, as if
	 * it had walked there.
	 */
	bool MarkThenGoTo(AActor* User, UCataclysmMovementSkill* Skill, const FVector& Origin)
	{
		if (!UseAimedAt(User, Skill, User->GetActorLocation()) || !Skill->HasMark())
		{
			return false;
		}
		User->SetActorLocation(Origin, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMoveStrikesWhereItReallyEndsTest,
	"Cataclysm.MoveStoppedByAWall.ALeapABlinkAReturnAndAChargeStrikeWhereTheyReallyEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each move goes 10 m along, past the wall. One enemy stands 1.6 m beside the start, one 1.5 m beside the way and 5 m
 * along, near where the wall stops the user, and one 10 m along, 1.5 m beside the point aimed at, behind the wall. WITH
 * THE WALL the enemy near the user is struck and the one behind the wall is not. WHAT BELONGS TO THE START STAYS THERE:
 * a blink strikes round the point it left as well, and a leap that a row sends backward strikes there alone, wall or
 * none. CONTROL, the same with no wall: the user arrives 10 m along and strikes the enemy there.
 */
bool FCataclysmMoveStrikesWhereItReallyEndsTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FMove
	{
		const TCHAR* Name;
		const TCHAR* Cell;
		bool bReturn;
		bool bBackward;
		bool bStrikesAtTheStart;
		bool bStrikesAtTheEnd;
	};
	const FMove Moves[] = {
		{TEXT("a leap"), TEXT("Mode=Leap; Range=10; Radius=2.5"), false, false, false, true},
		{TEXT("a blink"), TEXT("Mode=Blink; Range=10; Radius=2.5"), false, false, true, true},
		{TEXT("a return"), TEXT("Mode=Recall; Range=14; Radius=2.5; EffectDuration=8"), true, false, false, true},
		{TEXT("a charge"), TEXT("Mode=Charge; Range=10; Radius=2; PassesThroughEnemies=1"), false, false, true, true},
		{TEXT("a backward leap"), TEXT("Mode=Leap; Range=10; Radius=2.5"), false, true, true, false},
	};
	int32 Lane = 0;
	for (const FMove& Move : Moves)
	{
		for (const bool bWall : {true, false})
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			const FVector TenAlong = Origin + FVector(10.0f * M, 0.0f, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Move.bReturn ? TenAlong : Origin);
			ACataclysmEnemyCharacter* AtTheStart = EnemyAt(World, Origin + FVector(0.0f, 1.6f * M, 0.0f));
			ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(5.0f * M, 1.5f * M, 0.0f));
			ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(10.0f * M, 1.5f * M, 0.0f));
			if (!TestTrue(TEXT("set-up: a user and three enemies"), User && AtTheStart && Beside && Behind))
			{
				return false;
			}
			if (Move.bBackward)
			{
				Carry(User, {{UCataclysmMovementSkill::MovementLeapsBackwardStat, 1.0f}});
			}
			UCataclysmMovementSkill* Skill = Grant(User, Move.Cell, Move.Name);
			if (!TestNotNull(TEXT("set-up: the skill"), Skill)
				|| (Move.bReturn
					&& !TestTrue(TEXT("set-up: it holds a mark 10 m along"), MarkThenGoTo(User, Skill, Origin)))
				|| (bWall && !TestNotNull(TEXT("set-up: a wall"), WallIn(World, Origin))))
			{
				return false;
			}
			// A BACKWARD LEAP GOES AWAY FROM THE AIM, so it is aimed the other way to go the same way.
			const FVector Aim = Move.bBackward ? Origin - FVector(10.0f * M, 0.0f, 0.0f) : TenAlong;
			if (!TestTrue(FString::Printf(TEXT("set-up: %s is used"), Move.Name), UseAimedAt(User, Skill, Aim)))
			{
				return false;
			}
			const float AlongCm = Along(User, Origin);
			AddInfo(FString::Printf(TEXT("%s, %s: the user ends %.1f cm along; the enemy at the start lost %.1f, the "
										 "one 5 m along %.1f, the one 10 m along %.1f"),
									Move.Name, bWall ? TEXT("with the wall") : TEXT("with no wall"), AlongCm,
									LostBy(AtTheStart), LostBy(Beside), LostBy(Behind)));
			TestEqual(FString::Printf(TEXT("%s strikes round its start, or not, as it does with no wall"), Move.Name),
					  LostBy(AtTheStart) > 0.0f, Move.bStrikesAtTheStart);
			if (bWall)
			{
				TestTrue(FString::Printf(TEXT("%s stops on the near side of the wall"), Move.Name),
						 StoppedAtTheWall(AlongCm));
				TestEqual(FString::Printf(TEXT("%s: THE ENEMY BESIDE WHERE IT STOPPED IS STRUCK (backward: is not)"),
										  Move.Name),
						  LostBy(Beside) > 0.0f, Move.bStrikesAtTheEnd);
				TestEqual(FString::Printf(TEXT("%s: THE ENEMY BEHIND THE WALL IS NOT"), Move.Name), LostBy(Behind),
						  0.0f);
			}
			else
			{
				TestEqual(FString::Printf(TEXT("control: with no wall %s arrives 10 m along"), Move.Name), AlongCm,
						  10.0f * M, 5.0f);
				TestEqual(FString::Printf(TEXT("control: and %s strikes the enemy there (not a backward one)"),
										  Move.Name),
						  LostBy(Behind) > 0.0f, Move.bStrikesAtTheEnd);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCarriedEnemiesAtAWallTest,
	"Cataclysm.MoveStoppedByAWall.EnemiesALeapOrAReturnCarriesAreSetDownWhereItReallyEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Soul Herd with its row (it takes the enemies within 6 m of where it leaves along) aimed 12 m along, and Grave Return
 * with its row (4 m) going back to a mark 10 m along; one enemy stands 3 m beside the start. WITH THE WALL the enemy is
 * carried, ends on the user's side of the wall near the user, and is struck. CONTROL, the same with no wall: it is
 * carried past where the wall stood, and struck there.
 */
bool FCataclysmCarriedEnemiesAtAWallTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FCarry
	{
		const TCHAR* Name;
		const TCHAR* Cell;
		const TCHAR* Row;
		float RowMetres;
		float GoesMetres;
		bool bReturn;
		// IT IS SET DOWN 2 m FROM THE USER. Soul Herd's own pull leaves it there (`StaysWhereARowPutIt`); Grave
		// Return's blow knocks it 3 m off.
		float EndsWithinMetres;
	};
	const FCarry Carries[] = {
		{TEXT("Soul Herd"), TEXT("Mode=Leap; Range=12; Radius=6; ForcedMovement=Pull; ForcedMovementDistance=3"),
		 UCataclysmMovementSkill::MovementLeapCarriesMetresStat, 6.0f, 12.0f, false, 2.2f},
		{TEXT("Grave Return"), TEXT("Mode=Recall; Range=14; Radius=3; EffectDuration=8; Knockback=3; Detonates=1"),
		 UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f, 10.0f, true, 5.2f},
	};
	int32 Lane = 0;
	for (const FCarry& Each : Carries)
	{
		for (const bool bWall : {true, false})
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			const FVector Goal = Origin + FVector(Each.GoesMetres * M, 0.0f, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Each.bReturn ? Goal : Origin);
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Origin + FVector(0.0f, 3.0f * M, 0.0f));
			if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Enemy))
			{
				return false;
			}
			Carry(User, {{Each.Row, Each.RowMetres}});
			UCataclysmMovementSkill* Skill = Grant(User, Each.Cell, Each.Name);
			if (!TestNotNull(TEXT("set-up: the skill"), Skill)
				|| (Each.bReturn && !TestTrue(TEXT("set-up: it holds a mark"), MarkThenGoTo(User, Skill, Origin)))
				|| (bWall && !TestNotNull(TEXT("set-up: a wall"), WallIn(World, Origin)))
				|| !TestTrue(FString::Printf(TEXT("set-up: %s is used"), Each.Name), UseAimedAt(User, Skill, Goal)))
			{
				return false;
			}
			const float UserCm = Along(User, Origin);
			const float EnemyCm = Along(Enemy, Origin);
			const float ApartCm =
				static_cast<float>(FVector::Dist2D(User->GetActorLocation(), Enemy->GetActorLocation()));
			AddInfo(FString::Printf(TEXT("%s, %s: the user ends %.1f cm along, the enemy %.1f cm along and %.1f cm "
										 "from the user; it lost %.1f"),
									Each.Name, bWall ? TEXT("with the wall") : TEXT("with no wall"), UserCm, EnemyCm,
									ApartCm, LostBy(Enemy)));
			TestTrue(FString::Printf(TEXT("%s carries the enemy, wall or none"), Each.Name),
					 Skill->EnemiesCarried.Num() == 1 && Skill->EnemiesCarried[0].Get() == Enemy);
			TestTrue(FString::Printf(TEXT("%s strikes the enemy it carried, wall or none"), Each.Name),
					 LostBy(Enemy) > 0.0f);
			if (bWall)
			{
				TestTrue(FString::Printf(TEXT("set-up: %s stops on the near side of the wall"), Each.Name),
						 StoppedAtTheWall(UserCm));
				TestTrue(FString::Printf(TEXT("%s: THE ENEMY IT CARRIED ENDS ON THE USER'S SIDE OF THE WALL"),
										 Each.Name),
						 EnemyCm < WallFaceCm);
				TestTrue(FString::Printf(TEXT("%s: AND WAS SET DOWN BESIDE THE USER"), Each.Name),
						 ApartCm < Each.EndsWithinMetres * M);
			}
			else
			{
				TestTrue(FString::Printf(TEXT("control: with no wall %s carries it past where the wall stood"),
										 Each.Name),
						 EnemyCm > 8.0f * M);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNotReachedBehindAWallTest,
	"Cataclysm.MoveStoppedByAWall.AnEnemyBehindTheWallIsNotStruckByAMoveThatWasToReachIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Three moves that strike the enemy they go to whether or not their circle reaches it, each with that enemy behind the
 * wall, 9.2 to 9.8 m along. A VAULT (Pale Vault's row, 3 m past the enemy) goes over nobody and strikes who stands
 * beside where it stopped. A LEAP THAT GOES ON (Savage Leap's rows) and A CHARGE THAT GOES ON (Flashpoint's cell and
 * rows) do not go on to that enemy at all: the game chooses it, and it passes over one behind a wall (2026-12-22; for a
 * day before that each made its second move and stopped at the wall). CONTROL, the same with no wall: each strikes that
 * enemy, and the charge strikes who stands by the way it covered.
 *
 * AND A VAULT AT AN ENEMY RIGHT BEHIND THE WALL, 7 m along, inside the circle where the vault stops. A circle asks for
 * no wall, so that enemy is struck, by the landing's own blow and without the vault's 50% more: it was not gone over.
 */
bool FCataclysmNotReachedBehindAWallTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	int32 Lane = 0;
	// WHAT THE VAULT'S LANDING DEALS WITH NOTHING ADDED, read in the lanes with the wall, which come first.
	float OwnBlow = 0.0f;
	for (const bool bWall : {true, false})
	{
		const TCHAR* Which = bWall ? TEXT("with the wall") : TEXT("with no wall");

		// THE VAULT, at an enemy well behind the wall and at one right behind it.
		for (const float AimedMetres : {9.8f, 7.0f})
		{
			const bool bRightBehind = AimedMetres < 8.0f;
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(5.0f * M, 1.5f * M, 0.0f));
			ACataclysmEnemyCharacter* Aimed = EnemyAt(World, Origin + FVector(AimedMetres * M, 0.0f, 0.0f));
			if (!TestTrue(TEXT("set-up: the vault's user and two enemies"), User && Beside && Aimed))
			{
				return false;
			}
			Carry(User, {{UCataclysmMovementSkill::MovementVaultsOverMetresStat, 3.0f}});
			UCataclysmMovementSkill* Skill = Grant(User, TEXT("Mode=Leap; Range=10; Radius=3"), TEXT("a vault"));
			if ((bWall && !TestNotNull(TEXT("set-up: the vault's wall"), WallIn(World, Origin)))
				|| !TestTrue(TEXT("set-up: the vault is used"), UseAimedAt(User, Skill, Aimed->GetActorLocation())))
			{
				return false;
			}
			const float AlongCm = Along(User, Origin);
			AddInfo(FString::Printf(TEXT("a vault, %s: the user ends %.1f cm along; the enemy aimed at, %.1f m along, "
										 "lost %.1f, the one 5 m along %.1f"),
									Which, AlongCm, AimedMetres, LostBy(Aimed), LostBy(Beside)));
			if (bWall)
			{
				TestTrue(TEXT("set-up: the vault stops on the near side of the wall"), StoppedAtTheWall(AlongCm));
				TestFalse(TEXT("THE VAULT GOES OVER NOBODY"), Skill->VaultedOver.IsValid());
				TestTrue(TEXT("AND STRIKES THE ONE BESIDE WHERE IT STOPPED"), LostBy(Beside) > 0.0f);
				OwnBlow = LostBy(Beside);
				if (bRightBehind)
				{
					TestEqual(TEXT("THE ENEMY RIGHT BEHIND THE WALL TAKES THE LANDING'S OWN BLOW"), LostBy(Aimed),
							  OwnBlow, 0.1f);
				}
				else
				{
					TestEqual(TEXT("THE VAULT DOES NOT STRIKE THE ENEMY BEHIND THE WALL"), LostBy(Aimed), 0.0f);
				}
			}
			else
			{
				TestTrue(TEXT("control: with no wall the vault goes over the enemy aimed at"),
						 Skill->VaultedOver.Get() == Aimed);
				TestEqual(TEXT("control: and strikes it for half as much again"), LostBy(Aimed), 1.5f * OwnBlow,
						  0.5f);
			}
		}

		// THE LEAP THAT GOES ON. It lands 2 m along and slams the enemy there; the next is 7.8 m from the landing.
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(2.0f * M, 1.5f * M, 0.0f));
			ACataclysmEnemyCharacter* Next = EnemyAt(World, Origin + FVector(9.8f * M, 0.0f, 0.0f));
			if (!TestTrue(TEXT("set-up: the leap's user and two enemies"), User && First && Next))
			{
				return false;
			}
			Carry(User, {{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f},
						 {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 2.0f}});
			UCataclysmMovementSkill* Skill =
				Grant(User, TEXT("Mode=Leap; Range=10; Radius=2.5"), TEXT("a leap that goes on"));
			if ((bWall && !TestNotNull(TEXT("set-up: the leap's wall"), WallIn(World, Origin)))
				|| !TestTrue(TEXT("set-up: the leap is used"),
							 UseAimedAt(User, Skill, Origin + FVector(2.0f * M, 0.0f, 0.0f)))
				|| !TestTrue(TEXT("set-up: it strikes the enemy where it lands and nobody else"),
							 LostBy(First) > 0.0f && LostBy(Next) == 0.0f))
			{
				return false;
			}
			RunUntilItHasGoneOn(World, Skill, 1);
			const float AlongCm = Along(User, Origin);
			AddInfo(FString::Printf(TEXT("a leap that goes on, %s: %d leaps on; the user ends %.1f cm along; the next "
										 "enemy lost %.1f"),
									Which, Skill->LeapsChained, AlongCm, LostBy(Next)));
			if (bWall)
			{
				TestEqual(TEXT("IT DOES NOT GO ON TO THE ENEMY BEHIND THE WALL"), Skill->LeapsChained, 0);
				TestEqual(TEXT("and stays where it landed"), AlongCm, 2.0f * M, 5.0f);
				TestEqual(TEXT("THE ENEMY BEHIND THE WALL IS NOT STRUCK"), LostBy(Next), 0.0f);
			}
			else
			{
				TestEqual(TEXT("control: with no wall it goes on once"), Skill->LeapsChained, 1);
				TestTrue(TEXT("control: with no wall the second leap strikes the enemy it goes to"),
						 LostBy(Next) > 0.0f);
			}
		}

		// THE CHARGE THAT GOES ON, from burning enemy to burning enemy. The one by the way does not burn, so it is not
		// gone to, and the first burst, 3 m round the way to the first enemy, ends short of it. READ BEFORE ANY FIRE
		// TICKS, a second after it was lit: the charge goes on 0.3 s after its first burst.
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(2.5f * M, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* ByTheWay = EnemyAt(World, Origin + FVector(5.3f * M, 1.5f * M, 0.0f));
			ACataclysmEnemyCharacter* Next = EnemyAt(World, Origin + FVector(9.2f * M, 0.0f, 0.0f));
			if (!TestTrue(TEXT("set-up: the charge's user and three enemies"), User && First && ByTheWay && Next))
			{
				return false;
			}
			Carry(User, {{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f},
						 {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 2.0f}});
			UCataclysmMovementSkill* Skill = Grant(
				User, TEXT("Mode=Charge; Range=14; Radius=3; Burn=1; Requires=Burning; ConsumeBurn=1"),
				TEXT("a charge that goes on"));
			const bool bAlight = UCataclysmSkillEffects::ApplyBurn(User, First, 100.0f, /*bScalesWithInstigator=*/true,
																   /*bBurnIsDesigned=*/true)
				&& UCataclysmSkillEffects::ApplyBurn(User, Next, 100.0f, /*bScalesWithInstigator=*/true,
													 /*bBurnIsDesigned=*/true);
			if (!TestTrue(TEXT("set-up: two enemies burn"), bAlight)
				|| (bWall && !TestNotNull(TEXT("set-up: the charge's wall"), WallIn(World, Origin)))
				|| !TestTrue(TEXT("set-up: the charge is used"), UseAimedAt(User, Skill, First->GetActorLocation()))
				|| !TestTrue(TEXT("set-up: its first burst strikes the first enemy alone"),
							 LostBy(First) > 0.0f && LostBy(ByTheWay) == 0.0f && LostBy(Next) == 0.0f))
			{
				return false;
			}
			RunUntilItHasGoneOn(World, Skill, 1);
			const float AlongCm = Along(User, Origin);
			AddInfo(FString::Printf(TEXT("a charge that goes on, %s: %d more; the user ends %.1f cm along; the enemy "
										 "by the way lost %.1f, the next one %.1f"),
									Which, Skill->LeapsChained, AlongCm, LostBy(ByTheWay), LostBy(Next)));
			if (bWall)
			{
				TestEqual(TEXT("THE CHARGE DOES NOT GO ON TO THE ENEMY BEHIND THE WALL"), Skill->LeapsChained, 0);
				TestEqual(TEXT("so nobody by the way is struck"), LostBy(ByTheWay), 0.0f);
				TestEqual(TEXT("NOR THE ENEMY BEHIND THE WALL"), LostBy(Next), 0.0f);
			}
			else
			{
				TestEqual(TEXT("control: with no wall the charge goes on once"), Skill->LeapsChained, 1);
				TestTrue(TEXT("control: its second burst strikes who stands by the way it covered"),
						 LostBy(ByTheWay) > 0.0f);
				TestTrue(TEXT("control: with no wall the second charge strikes the enemy it goes to"),
						 LostBy(Next) > 0.0f);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNailDownRunsOnTest,
	"Cataclysm.MoveStoppedByAWall.NailDownCarriesItsEnemyPastAnotherToTheEndOfTheRunOrToTheWallAndABossStopsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Impale the first enemy you reach, carrying them to the end of the run and nailing them to the ground where you stop."
 * THE ROW'S OWN CELL, out of the imported table. Its enemy stands 4 m along, and another 9 m along on the same line.
 *
 * IN THE OPEN the user ends 12 m along, the enemy lies at their feet and is pinned, and the other was passed: not moved,
 * not struck, not pinned. WITH THE WALL, whose near face is 6 m along, both stop there. A BOSS stops the run and is nailed
 * where it stands. CONTROL: the cell without `PassesThroughEnemies=1` stops at its enemy, as the row did until 2026-12-23.
 */
bool FCataclysmNailDownRunsOnTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(TEXT("Demonic_Spear_Movement"), TEXT("Nail Down")) : nullptr;
	if (!TestNotNull(TEXT("set-up: Nail Down's row"), Row))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class ECase : uint8 { Open, Wall, Boss, WithoutTheKey };
	int32 Lane = 0;
	for (const ECase Case : {ECase::Open, ECase::Wall, ECase::Boss, ECase::WithoutTheKey})
	{
		const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, Origin + FVector(9.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && First && Beyond)
			|| (Case == ECase::Wall && !TestNotNull(TEXT("set-up: the wall"), WallIn(World, Origin))))
		{
			return false;
		}
		if (Case == ECase::Boss)
		{
			First->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
			if (!TestTrue(TEXT("set-up: the first is a Boss"), First->IsBoss()))
			{
				return false;
			}
		}
		const float BossStood = Along(First, Origin);
		const FString Cell = Case == ECase::WithoutTheKey
			? Row->ShapeParams.Replace(TEXT("PassesThroughEnemies=1; "), TEXT(""))
			: Row->ShapeParams;
		UCataclysmMovementSkill* Skill = Grant(User, *Cell, TEXT("Nail Down"));
		if (!TestTrue(TEXT("set-up: Nail Down is used"), UseAimedAt(User, Skill, First->GetActorLocation())))
		{
			return false;
		}
		const float UserAlong = Along(User, Origin);
		const float FirstAlong = Along(First, Origin);
		const float Touching = User->GetSimpleCollisionRadius() + First->GetSimpleCollisionRadius();
		AddInfo(FString::Printf(TEXT("case %d: the user ends %.1f cm along and the enemy %.1f; it lost %.1f, the other %.1f"),
								static_cast<int32>(Case), UserAlong, FirstAlong, LostBy(First), LostBy(Beyond)));
		// NOT ASKED OF THE BOSS, whose modifiers are drawn and may take a blow away.
		TestTrue(TEXT("its enemy is struck"), Case == ECase::Boss || LostBy(First) > 0.0f);
		TestEqual(TEXT("THE ONE BEYOND IS NOT STRUCK"), LostBy(Beyond), 0.0f);
		TestFalse(TEXT("nor pinned"), UCataclysmSkillEffects::IsPinned(Beyond));
		TestEqual(TEXT("nor moved"), Along(Beyond, Origin), 9.0f * M, 1.0f);
		switch (Case)
		{
		case ECase::Open:
			TestEqual(TEXT("THE USER RUNS THE FULL 12 M. If not, DT_WeaponSkills may be older than the CSV"), UserAlong,
					  12.0f * M, 10.0f);
			// AHEAD, at the spear's point: ruled 2026-12-24. At a wall there is no room there, and it lies at the user's feet as before.
			TestTrue(TEXT("AND THE ENEMY LIES AHEAD OF THEM, INSIDE THE BLOW'S 1.5 M"),
					 FirstAlong - UserAlong > Touching - 5.0f && FirstAlong - UserAlong < 1.5f * M);
			TestTrue(TEXT("and is pinned"), UCataclysmSkillEffects::IsPinned(First));
			break;
		case ECase::Wall:
			TestTrue(TEXT("THE WALL STOPS THE USER"), StoppedAtTheWall(UserAlong));
			TestTrue(TEXT("and the enemy lies at their feet"),
					 FirstAlong > 4.0f * M && FMath::Abs(UserAlong - FirstAlong) < Touching + 20.0f);
			TestTrue(TEXT("and is pinned there"), UCataclysmSkillEffects::IsPinned(First));
			break;
		case ECase::Boss:
			TestTrue(TEXT("A BOSS STOPS THE USER"), UserAlong < 4.0f * M);
			TestEqual(TEXT("AND STAYS WHERE IT STOOD"), FirstAlong, BossStood, 10.0f);
			break;
		case ECase::WithoutTheKey:
			TestTrue(TEXT("control: without the key the user stops at the enemy"), UserAlong < 4.0f * M);
			TestEqual(TEXT("control: and the enemy is where it stood"), FirstAlong, 4.0f * M, 10.0f);
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCavalryChargeRunsOnTest,
	"Cataclysm.MoveStoppedByAWall.CavalryChargeCarriesTheFirstEnemyInItsPathToTheAimAndABossStopsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Sprint forward at high speed for up to 8 meters, impaling the first enemy in your path and carrying them with you." THE
 * ROW'S OWN CELL, aimed 8 m along. Its first enemy stands 3 m along and another 4 m along, on the same line.
 *
 * The user ends 8 m along, the first enemy lies at their feet past the other, which was neither struck nor moved, and the
 * traps are asked for round the carried enemy. WITH THE WALL, whose near face is 6 m along, both stop there. A BOSS stops the
 * run and stays. WITH NOBODY IN ITS PATH it runs the 8 m, and the traps are asked for where it ends. CONTROL: the cell
 * without `PassesThroughEnemies=1` stops at the first enemy, as the row did until 2026-12-23.
 */
bool FCataclysmCavalryChargeRunsOnTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(TEXT("War_Spear_Movement"), TEXT("Cavalry Charge")) : nullptr;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: Cavalry Charge's row"), Row) || !TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class ECase : uint8 { Open, Wall, Boss, Nobody, WithoutTheKey };
	int32 Lane = 0;
	for (const ECase Case : {ECase::Open, ECase::Wall, ECase::Boss, ECase::Nobody, ECase::WithoutTheKey})
	{
		const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
		// NOBODY IN ITS PATH: both stand 4 m to the side of it.
		const float Aside = Case == ECase::Nobody ? 4.0f * M : 0.0f;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(3.0f * M, Aside, 0.0f));
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, Origin + FVector(4.0f * M, Aside, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and two enemies"), User && First && Beyond)
			|| (Case == ECase::Wall && !TestNotNull(TEXT("set-up: the wall"), WallIn(World, Origin))))
		{
			return false;
		}
		if (Case == ECase::Boss)
		{
			First->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
			if (!TestTrue(TEXT("set-up: the first is a Boss"), First->IsBoss()))
			{
				return false;
			}
		}
		const FString Cell = Case == ECase::WithoutTheKey
			? Row->ShapeParams.Replace(TEXT("PassesThroughEnemies=1; "), TEXT(""))
			: Row->ShapeParams;
		UCataclysmMovementSkill* Skill = Grant(User, *Cell, TEXT("Cavalry Charge"));
		if (!TestTrue(TEXT("set-up: Cavalry Charge is used"),
					  UseAimedAt(User, Skill, Origin + FVector(8.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		const float UserAlong = Along(User, Origin);
		const float FirstAlong = Along(First, Origin);
		const float Touching = User->GetSimpleCollisionRadius() + First->GetSimpleCollisionRadius();
		AddInfo(FString::Printf(TEXT("case %d: the user ends %.1f cm along and the enemy %.1f; it lost %.1f, the other %.1f"),
								static_cast<int32>(Case), UserAlong, FirstAlong, LostBy(First), LostBy(Beyond)));
		TestEqual(TEXT("THE ONE BEYOND IS NOT STRUCK"), LostBy(Beyond), 0.0f);
		TestEqual(TEXT("nor moved"), Along(Beyond, Origin), 4.0f * M, 1.0f);
		if (Case != ECase::Nobody)
		{
			TestEqual(TEXT("THE TRAPS ARE ASKED FOR ROUND THE FIRST ENEMY, WHERE IT LIES"),
					  static_cast<float>(FVector::Dist2D(Skill->TrapSetOffCentre, First->GetActorLocation())), 0.0f, 1.0f);
		}
		switch (Case)
		{
		case ECase::Open:
			TestTrue(TEXT("the first is struck"), LostBy(First) > 0.0f);
			TestEqual(TEXT("THE USER RUNS THE FULL 8 M. If not, DT_WeaponSkills may be older than the CSV"), UserAlong,
					  8.0f * M, 10.0f);
			TestTrue(TEXT("AND THE FIRST LIES AHEAD OF THEM, INSIDE THE BLOW'S 1.5 M"),
					 FirstAlong - UserAlong > Touching - 5.0f && FirstAlong - UserAlong < 1.5f * M);
			break;
		case ECase::Wall:
			TestTrue(TEXT("THE WALL STOPS THE USER"), StoppedAtTheWall(UserAlong));
			TestTrue(TEXT("and the first was carried on from where it stood"), FirstAlong > 3.5f * M);
			break;
		case ECase::Boss:
			TestTrue(TEXT("A BOSS STOPS THE USER"), UserAlong < 3.0f * M);
			TestEqual(TEXT("AND STAYS WHERE IT STOOD"), FirstAlong, 3.0f * M, 10.0f);
			break;
		case ECase::Nobody:
			TestEqual(TEXT("with nobody in its path the user runs the 8 m"), UserAlong, 8.0f * M, 10.0f);
			TestEqual(TEXT("and the traps are asked for where they end"),
					  static_cast<float>(FVector::Dist2D(Skill->TrapSetOffCentre, User->GetActorLocation())), 0.0f, 1.0f);
			TestEqual(TEXT("and nobody is struck"), LostBy(First), 0.0f);
			break;
		case ECase::WithoutTheKey:
			TestTrue(TEXT("control: without the key the user stops at the first enemy"), UserAlong < 3.0f * M);
			TestEqual(TEXT("control: which is where it stood"), FirstAlong, 3.0f * M, 10.0f);
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFirstEnemyInThePathTest,
	"Cataclysm.MoveStoppedByAWall.LungeAndEmberhaulStrikeTheFirstEnemyInTheirPathAndNotTheOneBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Driving your sword into the first enemy in your path", "Bury your axe in the enemy nearest your cursor". EACH ROW'S
 * OWN CELL, out of the imported table: one enemy 4 m along and one 5.2 m along, both on the line (Emberhaul's ends at the
 * first, where its user points, and reaches 1.5 m further), and the first alone is struck by the blow. CONTROL: the cell without `MaxTargets=1` strikes both, as the two rows did until 2026-12-23. No clock
 * runs, so the ground Emberhaul leaves has burnt nobody yet.
 */
bool FCataclysmFirstEnemyInThePathTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("the table of skills"), Skills) || !TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	int32 Lane = 0;
	for (const TCHAR* RowName : {TEXT("War_Sword_Movement"), TEXT("Demonic_Axe_Movement")})
	{
		const FCataclysmWeaponSkillRow* Row = Skills->FindRow<FCataclysmWeaponSkillRow>(RowName, TEXT("the first enemy"));
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s"), RowName), Row))
		{
			return false;
		}
		for (const bool bOwnCell : {true, false})
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(5.2f * M, 0.0f, 0.0f));
			if (!TestTrue(TEXT("set-up: a user and two enemies"), User && First && Behind))
			{
				return false;
			}
			const FString Cell =
				bOwnCell ? Row->ShapeParams : Row->ShapeParams.Replace(TEXT("MaxTargets=1; "), TEXT(""));
			UCataclysmMovementSkill* Skill = Grant(User, *Cell, *Row->SkillName);
			if (!TestTrue(TEXT("set-up: it is used"), UseAimedAt(User, Skill, Row->SkillName == TEXT("Emberhaul") ? First->GetActorLocation()
																														: Origin + FVector(8.0f * M, 0.0f, 0.0f))))
			{
				return false;
			}
			const FString What = FString::Printf(TEXT("%s, %s: "), *Row->SkillName,
												 bOwnCell ? TEXT("its own cell") : TEXT("without MaxTargets=1"));
			TestTrue(*(What + TEXT("the first enemy is struck")), LostBy(First) > 0.0f);
			TestEqual(*(What + TEXT("THE ONE BEHIND IT ONLY WITHOUT THE KEY. If not, DT_WeaponSkills may be older than "
									"the CSV")),
					  LostBy(Behind) > 0.0f, !bOwnCell);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGameChoosesInSightTest,
	"Cataclysm.ChosenInSight.AMoveThatPicksItsOwnEnemyPassesOverOneBehindAWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHEN THE GAME CHOOSES THE ENEMY A MOVE GOES TO, ONE BEHIND A WALL IS PASSED OVER (the coordinating session,
 * 2026-12-21). The nearest enemy stands 7 m along +X, right behind the wall, and another 9 m the other way.
 *
 * TWO CELLS: Pale Stride's, Emberhaul's and Nail Down's `Requires=Target`, and Flashpoint's `Requires=Burning`, both
 * enemies burning. With the wall each goes to the other enemy and strikes it. WITH NOBODY ELSE IN REACH the use is refused
 * and moves nobody. AND A FLICKER THAT GOES FROM ENEMY TO ENEMY (Veilstep's enchantment) starts at an enemy 3 m along
 * and steps to the one it can see, 5 m to the side, not to the nearer one behind the wall. CONTROL, the same with no
 * wall: each goes to the nearest.
 */
bool FCataclysmGameChoosesInSightTest::RunTest(const FString&)
{
	using namespace CataclysmMovesAtAWallTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FCell
	{
		const TCHAR* Cell;
		const TCHAR* Name;
		bool bBurning;
	};
	const FCell Cells[] = {
		{TEXT("Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Requires=Target"), TEXT("a lunge at the first enemy"), false},
		{TEXT("Mode=Charge; Range=14; Radius=1.5; Requires=Burning"), TEXT("a dart to a burning enemy"), true}};

	int32 Lane = 0;
	for (const bool bWall : {true, false})
	{
		const TCHAR* Which = bWall ? TEXT("with the wall") : TEXT("with no wall");
		for (const FCell& Each : Cells)
		{
			for (const bool bAnother : {true, false})
			{
				const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
				ACataclysmEnemyCharacter* User = UserAt(World, Origin);
				ACataclysmEnemyCharacter* Near = EnemyAt(World, Origin + FVector(7.0f * M, 0.0f, 0.0f));
				ACataclysmEnemyCharacter* Other =
					bAnother ? EnemyAt(World, Origin + FVector(-9.0f * M, 0.0f, 0.0f)) : nullptr;
				if (!TestTrue(TEXT("set-up: a user and its enemies"), User && Near && (Other || !bAnother))
					|| (bWall && !TestNotNull(TEXT("set-up: the wall"), WallIn(World, Origin))))
				{
					return false;
				}
				for (ACataclysmEnemyCharacter* One : {Near, Other})
				{
					if (One && Each.bBurning
						&& !TestTrue(TEXT("set-up: it burns"),
									 UCataclysmSkillEffects::ApplyBurn(User, One, 100.0f, /*bScalesWithInstigator=*/true,
																	   /*bBurnIsDesigned=*/true)))
					{
						return false;
					}
				}
				UCataclysmMovementSkill* Skill = Grant(User, Each.Cell, Each.Name);
				const bool bUsed = UseAimedAt(User, Skill, Near->GetActorLocation());
				const float AlongCm = Along(User, Origin);
				const FString What = FString::Printf(TEXT("%s, %s, %s: "), Each.Name, Which,
													 bAnother ? TEXT("another in reach") : TEXT("nobody else in reach"));
				AddInfo(FString::Printf(TEXT("%sused %d, the user ends %.1f cm along; the near enemy lost %.1f, the "
											 "other %.1f"),
										*What, bUsed ? 1 : 0, AlongCm, LostBy(Near), Other ? LostBy(Other) : 0.0f));
				if (bWall && !bAnother)
				{
					TestFalse(*(What + TEXT("THE USE IS REFUSED")), bUsed);
					TestEqual(*(What + TEXT("and nobody moves")), AlongCm, 0.0f, 0.1f);
					TestEqual(*(What + TEXT("and the enemy behind the wall loses nothing")), LostBy(Near), 0.0f);
				}
				else if (bWall)
				{
					TestTrue(*(What + TEXT("IT GOES TO THE ENEMY IT CAN SEE")), AlongCm < -7.0f * M);
					TestTrue(*(What + TEXT("and strikes it")), LostBy(Other) > 0.0f);
					TestEqual(*(What + TEXT("and not the one behind the wall")), LostBy(Near), 0.0f);
				}
				else
				{
					TestTrue(*(What + TEXT("control: it goes to the one aimed at, the nearest")), AlongCm > 5.0f * M);
					TestTrue(*(What + TEXT("control: and strikes it")), LostBy(Near) > 0.0f);
				}
			}
		}

		// THE FLICKER FROM ENEMY TO ENEMY. The next is looked for within 6 m of the one just struck.
		{
			const FVector Origin(0.0f, LaneApart * Lane++, 0.0f);
			ACataclysmEnemyCharacter* User = UserAt(World, Origin);
			ACataclysmEnemyCharacter* First = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* Behind = EnemyAt(World, Origin + FVector(7.0f * M, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* Seen = EnemyAt(World, Origin + FVector(3.0f * M, 5.0f * M, 0.0f));
			if (!TestTrue(TEXT("set-up: the flicker's user and three enemies"), User && First && Behind && Seen)
				|| (bWall && !TestNotNull(TEXT("set-up: the flicker's wall"), WallIn(World, Origin))))
			{
				return false;
			}
			Carry(User, {{UCataclysmMovementSkill::FlickerChainReachMetresStat, 6.0f},
						 {UCataclysmMovementSkill::FlickerChainStepsStat, 2.0f}});
			UCataclysmMovementSkill* Skill = Grant(User, TEXT("Mode=Flicker; Range=12; Radius=2"),
												   TEXT("a flicker from enemy to enemy"));
			if (!TestTrue(TEXT("set-up: the flicker is used"), UseAimedAt(User, Skill, First->GetActorLocation())))
			{
				return false;
			}
			CataclysmTestWorld::RunClock(World, 1.0f);
			AddInfo(FString::Printf(TEXT("a flicker, %s: the first lost %.1f, the one behind the wall %.1f, the one to "
										 "the side %.1f"),
									Which, LostBy(First), LostBy(Behind), LostBy(Seen)));
			TestTrue(TEXT("the flicker strikes the first enemy, wall or none"), LostBy(First) > 0.0f);
			TestEqual(TEXT("THE FLICKER STEPS TO THE ENEMY BEHIND THE WALL ONLY WHEN THERE IS NO WALL"),
					  LostBy(Behind) > 0.0f, !bWall);
			TestEqual(TEXT("and with the wall to the one it can see"), LostBy(Seen) > 0.0f, bWall);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
