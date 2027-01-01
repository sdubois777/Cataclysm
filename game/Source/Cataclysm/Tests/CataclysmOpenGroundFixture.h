// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "Dungeon/CataclysmGroundSolid.h"
#include "Engine/World.h"
#include "Items/CataclysmDroppedItem.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * What the tests of a floor with an open edge share: the Void's town (`CataclysmVoidTownTests.cpp`), War's field
 * (`CataclysmWarFieldTests.cpp`) and Demonic's islands (`CataclysmLavaIslandsTests.cpp`).
 */
namespace CataclysmOpenGroundFixture
{
	inline FCataclysmFloorPlan Made(ECataclysmFloorLayout Layout, int32 Seed, int32 FloorNumber = 1, bool bBossRoom = false)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = FloorNumber;
		Request.Layout = Layout;
		Request.bBossRoom = bBossRoom;
		Request.bExitAlongTheWalk = true;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	/**
	 * At how many places the wagon of Supply Lines would stand in something solid, for it rolls itself and waits before what is solid: three balls of 80 cm along its
	 * 3.5 m, as `ACataclysmSupplyWagon::IsFreeAt` asks. `Left` is the plan with the cells closed that are stood on, `Ways` the ways it may take.
	 */
	inline int32 PlacesWhereAWagonStops(const FCataclysmFloorPlan& Left, TConstArrayView<FCataclysmWayFound> Ways, TConstArrayView<const FCataclysmGroundSolid*> Solids, FString& First)
	{
		constexpr double Cell = FCataclysmFloorGenerator::CellSizeCm;
		const FVector2D Corner(Left.Width * Cell * 0.5, Left.Height * Cell * 0.5);
		int32 Stops = 0;
		for (const FCataclysmWayFound& Way : Ways)
		{
			for (int32 Index = 1; Index < Way.Points.Num(); ++Index)
			{
				const FVector2D From = (Way.Points[Index - 1] + FVector2D(0.5, 0.5)) * Cell - Corner, To = (Way.Points[Index] + FVector2D(0.5, 0.5)) * Cell - Corner;
				const double Long = (To - From).Size();
				const FVector2D Ahead = (To - From) * (1.0 / FMath::Max(Long, 1.0));
				for (double At = 0.0; At < Long; At += 50.0)
				{
					for (const double Off : {-95.0, 0.0, 135.0})
					{
						const FVector2D Ball = From + Ahead * (At + Off);
						for (const FCataclysmGroundSolid* const Solid : Solids)
						{
							const FVector In = FRotator(0.0, -Solid->YawDegrees, 0.0).RotateVector(FVector(Ball.X - Solid->Foot.X, Ball.Y - Solid->Foot.Y, 0.0));
							if (Solid->Size.Z > 15.0 && FMath::Abs(In.X) < Solid->Size.X * 0.5 + 80.0 && FMath::Abs(In.Y) < Solid->Size.Y * 0.5 + 80.0)
							{
								++Stops;
								First = First.IsEmpty() ? FString::Printf(TEXT("at cell (%d, %d)"), FMath::FloorToInt32((Ball.X + Corner.X) / Cell), FMath::FloorToInt32((Ball.Y + Corner.Y) / Cell)) : First;
							}
						}
					}
				}
			}
		}
		return Stops;
	}

	/** Whether there are such ways and each of them ends at the stairs. */
	inline bool ReachesTheStairs(const FCataclysmFloorPlan& Left, TConstArrayView<FCataclysmWayFound> Ways)
	{
		bool bAll = !Ways.IsEmpty();
		for (const FCataclysmWayFound& Way : Ways)
		{
			bAll = bAll && !Way.Points.IsEmpty() && (Way.Points.Last() - FVector2D(Left.Exit.X, Left.Exit.Y)).Size() <= 1.5;
		}
		return bAll;
	}

	/** Whether the cell and the eight round it are all walked on: a circle of 12 m. */
	inline bool HasRoomForAFight(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				if (!Plan.IsFloor(Cell + FIntPoint(X, Y)))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** Whether a body two cells wide can stand with its corner here. */
	inline bool TwoWideAt(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		return Plan.IsFloor(Cell) && Plan.IsFloor(Cell + FIntPoint(1, 0)) && Plan.IsFloor(Cell + FIntPoint(0, 1))
			&& Plan.IsFloor(Cell + FIntPoint(1, 1));
	}

	/** How many of the places where a body two cells wide can stand it cannot walk to from the first of them. */
	inline int32 TwoWideCutOff(const FCataclysmFloorPlan& Plan)
	{
		TSet<FIntPoint> All;
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (TwoWideAt(Plan, Plan.CellAt(Index)))
			{
				All.Add(Plan.CellAt(Index));
			}
		}
		if (All.IsEmpty())
		{
			return 1;
		}
		TArray<FIntPoint> Open = {*All.CreateConstIterator()};
		TSet<FIntPoint> Reached(Open);
		while (!Open.IsEmpty())
		{
			const FIntPoint Here = Open.Pop();
			for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
			{
				if (All.Contains(Here + Step) && !Reached.Contains(Here + Step))
				{
					Reached.Add(Here + Step);
					Open.Add(Here + Step);
				}
			}
		}
		return All.Num() - Reached.Num();
	}

	/** Whether a cell is past an open edge: a town's depth, a trench, or the plain below a War field. */
	inline bool Deep(const FCataclysmFloorPlan& Plan, FIntPoint Cell)
	{
		return Plan.IndexOf(Cell) != INDEX_NONE && !Plan.IsFloor(Cell) && !Plan.HasASolidOn(Cell);
	}

	/**
	 * A floor with an open edge built in a world, and a break in its ground: walked ground, `DeepCells` cells with nothing
	 * on them, walked ground. Two cells for a town and for islands, one for a War field, whose trenches are one cell wide.
	 */
	struct FBrokenGround
	{
		int32 DeepCells = 2;
		UWorld* World = nullptr;
		ACataclysmDungeonFloor* Floor = nullptr;
		FIntPoint Near = FIntPoint(-1, -1);
		FIntPoint Over = FIntPoint(-1, -1);
		FIntPoint Far = FIntPoint(-1, -1);
		bool bFound = false;

		explicit FBrokenGround(ECataclysmFloorLayout Layout)
			: DeepCells(Layout == ECataclysmFloorLayout::WarField ? 1 : 2)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			Floor = World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
			for (int32 Seed = 1; Floor && Seed <= 40 && !bFound; ++Seed)
			{
				const FCataclysmFloorPlan Plan = Made(Layout, Seed);
				Find(Plan);
				if (bFound)
				{
					Floor->Build(Plan);
				}
			}
		}

		~FBrokenGround()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		/** The cell and the one on each side of it across the line, so a body's width has room. */
		static bool Wide(const FCataclysmFloorPlan& Plan, FIntPoint Cell, FIntPoint Across)
		{
			return Plan.IsFloor(Cell) && Plan.IsFloor(Cell + Across) && Plan.IsFloor(Cell - Across);
		}

		void Find(const FCataclysmFloorPlan& Plan)
		{
			for (int32 Index = 0; Index < Plan.Cells.Num() && !bFound; ++Index)
			{
				const FIntPoint Cell = Plan.CellAt(Index);
				for (const FIntPoint& Step : {FIntPoint(1, 0), FIntPoint(0, 1)})
				{
					const FIntPoint Across(Step.Y, Step.X);
					// NO WALKED GROUND BESIDE THE FIRST CELL OF DEPTH: it would be as near to its middle as the ground before
					// it, and a leap aimed there would rightly go to it.
					if (bFound || !Wide(Plan, Cell, Across) || !Deep(Plan, Cell + Step) || !Deep(Plan, Cell + Step * DeepCells)
						|| Plan.IsFloor(Cell + Step + Across) || Plan.IsFloor(Cell + Step - Across)
						|| !Wide(Plan, Cell + Step * (DeepCells + 1), Across))
					{
						continue;
					}
					Near = Cell;
					Over = Cell + Step;
					Far = Cell + Step * (DeepCells + 1);
					bFound = true;
				}
			}
		}

		/** The middle of a cell, `Height` above the ground. */
		FVector At(FIntPoint Cell, float Height) const
		{
			return Floor->WorldOfCell(Cell) + FVector(0.0f, 0.0f, Height);
		}

		/** `Cm` from the middle of the first cell past the edge toward the ground beyond, or back when below nought. */
		FVector Past(float Cm, float Height) const
		{
			const FIntPoint Step = Over - Near;
			return At(Over, Height) + FVector(Step.X, Step.Y, 0.0) * Cm;
		}

		/** Puts a character on a cell and gives where it stands. */
		FVector Stand(ACharacter* Who, FIntPoint Cell) const
		{
			// 2 CM CLEAR OF THE GROUND, so no sweep begins inside it.
			const FVector Place = At(Cell, Who->GetSimpleCollisionHalfHeight() + 2.0f);
			Who->SetActorLocation(Place, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
			return Place;
		}
	};

	/**
	 * A player with the game's own controller, 1,000 mana, and a leap of 10 m that costs mana and has a cooldown. The
	 * player state is the controller's, as in the game: without that the skill finds no cursor.
	 */
	struct FLeapingPlayer
	{
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Body = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmMovementSkill* Leap = nullptr;

		FLeapingPlayer(UWorld* World, const FVector& Place)
		{
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters Owned;
			Owned.Owner = Controller;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(Owned);
			Body = World->SpawnActor<ACataclysmPlayerCharacter>(Place, FRotator::ZeroRotator);
			if (!Controller || !State || !Body)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Body);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/1, Body);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			Leap = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Leap)
			{
				Leap->SkillName = TEXT("A leap");
				Leap->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Leap; Range=10; Radius=3"));
				Leap->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Movement"));
				Leap->ManaCostOverride = 40.0f;
				Leap->CooldownOverride = 4.0f;
			}
		}

		/** THE LEAP IS REMOVED BEFORE ITS WORLD IS DESTROYED, or the engine reports a skill still in use as that world goes: with
		 *  the player state owned by its controller the skill counts as in use after it has ended, and ending it once more
		 *  changes nothing. `ObserveEachSwingThenRemoveTheStrikes` (CataclysmWhipAimTests.cpp) says what is known of it. */
		~FLeapingPlayer()
		{
			if (System && Leap)
			{
				System->ClearAbility(Leap->GetCurrentAbilitySpecHandle());
			}
		}
		FLeapingPlayer(const FLeapingPlayer&) = delete;
		FLeapingPlayer& operator=(const FLeapingPlayer&) = delete;

		bool IsUsable() const { return Leap && Body->GetController() == Controller; }
		float Mana() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()); }
		bool IsOnCooldown() const
		{
			return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Movement));
		}

		/** The movement key pressed with the cursor at `Point`. */
		void PressAt(const FVector& Point) const
		{
			Controller->PointCursorForTest(nullptr, Point);
			System->TryActivateAbility(Leap->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}
	};

	/**
	 * Across a break, for the player's character and for a creature: the move a dash, a push, a pull and a drag all make
	 * stops at the edge with the body on ground; the same distance as a leap lands on the ground beyond; a leap aimed past
	 * the edge lands on ground; and a leap whose reach holds no ground but where its user stands is not one. A line drawn as
	 * a shot flies crosses the break, and the cursor over it finds a place at the ground's height. Prints "EDGE".
	 */
	inline void TheEdgeHolds(FAutomationTestBase& Test, const FBrokenGround& Break)
	{
		ACataclysmPlayerCharacter* Player = Break.World->SpawnActor<ACataclysmPlayerCharacter>(
			Break.At(Break.Near, 100.0f), FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Creature = Break.World->SpawnActor<ACataclysmEnemyCharacter>(
			Break.At(Break.Far, 100.0f), FRotator::ZeroRotator);
		if (!Test.TestTrue(TEXT("set-up: a player and a creature"), Player && Creature))
		{
			return;
		}
		ACharacter* const Both[] = {Player, Creature};
		for (ACharacter* Who : Both)
		{
			// THE OTHER OUT OF THE WAY, so nothing but the edge can stop the move.
			ACharacter* Other = Who == Player ? static_cast<ACharacter*>(Creature) : Player;
			Other->SetActorLocation(Break.Floor->EntranceWorld() + FVector(0.0f, 0.0f, 200.0f), false, nullptr,
									ETeleportType::TeleportPhysics);
			const TCHAR* Name = Who == Player ? TEXT("the player") : TEXT("a creature");
			const float Radius = UCataclysmTargeting::BodyRadiusOf(Who);

			const FVector From = Break.Stand(Who, Break.Near);
			const FVector Across = Break.At(Break.Far, From.Z - Break.Floor->GetActorLocation().Z) - From;
			const bool bStopped = UCataclysmMovement::MoveWithoutSticking(Who, Across);
			const FVector Walked = Who->GetActorLocation();
			Test.TestTrue(FString::Printf(TEXT("**%s, moved over the ground, is stopped**"), Name), bStopped);
			Test.TestTrue(FString::Printf(TEXT("**and its whole body is on ground**, %s"), *Walked.ToCompactString()),
					 Break.Floor->HasGroundUnder(Walked, Radius - 5.0f));
			Test.TestTrue(TEXT("after going as far as the edge"), FVector::Dist2D(From, Walked) > 50.0f);

			Break.Stand(Who, Break.Near);
			UCataclysmMovement::LeapWithoutSticking(Who, Across);
			const FVector Leapt = Who->GetActorLocation();
			Test.TestTrue(FString::Printf(TEXT("**the same distance as a leap takes %s to the ground beyond** (%.1f cm short)"), Name,
									 FVector::Dist2D(Leapt, From + Across)),
					 FVector::Dist2D(Leapt, From + Across) < 5.0f);

			Break.Stand(Who, Break.Near);
			UCataclysmMovement::LeapWithoutSticking(Who, Break.At(Break.Over, 0.0f) - Break.At(Break.Near, 0.0f));
			Test.TestTrue(FString::Printf(TEXT("**a leap of %s that ends over the depth ends on ground**"), Name),
					 Break.Floor->HasGroundUnder(Who->GetActorLocation(), Radius));

			Break.Stand(Who, Break.Near);
			Who->SetActorLocation(Break.At(Break.Over, From.Z), false, nullptr, ETeleportType::TeleportPhysics);
			UCataclysmMovement::NoteRelocatedInstantly(Who, From);
			Test.TestTrue(FString::Printf(TEXT("**%s put over the depth by any other move is brought to ground**"), Name),
					 Break.Floor->HasGroundUnder(Who->GetActorLocation(), Radius));
		}

		// PAST THE MIDDLE OF THE BREAK, so the ground beyond is the nearest: the second cell of two, or a metre on over one.
		const float BeyondCm = Break.DeepCells > 1 ? 400.0f : 100.0f;

		// THE LANDING ASKED BEFORE A SKILL IS PAID FOR. The user stands as near the edge as a body can.
		const FVector Middle = Break.Stand(Player, Break.Near);
		UCataclysmMovement::MoveWithoutSticking(Player, Break.At(Break.Far, 0.0f) - Break.At(Break.Near, 0.0f));
		const FVector AtTheEdge = Player->GetActorLocation();
		// NEARER TO THE GROUND IT STANDS ON than to the ground beyond, which over a trench of one cell its middle is not.
		FVector Lands = Break.Past(-50.0f, AtTheEdge.Z);
		Test.TestFalse(TEXT("**with no ground in reach but its own, a leap does not happen**"),
				  UCataclysmMovement::LandingInReach(Player, AtTheEdge, 20.0f, Lands));
		Lands = Break.At(Break.Far, AtTheEdge.Z);
		const FVector Asked = Lands;
		Test.TestTrue(TEXT("aimed at ground it lands where it was aimed"),
				 UCataclysmMovement::LandingInReach(Player, AtTheEdge, 2000.0f, Lands) && Lands.Equals(Asked, 0.1));
		Lands = Break.Past(BeyondCm, AtTheEdge.Z);
		Test.TestTrue(TEXT("aimed at the depth it lands on the ground nearest to that"),
				 UCataclysmMovement::LandingInReach(Player, AtTheEdge, 2000.0f, Lands)
					 && Break.Floor->HasGroundUnder(Lands, UCataclysmTargeting::BodyRadiusOf(Player))
					 // HALF A CELL TO THE NEAREST GROUND, and a body's width into it.
					 && FVector::Dist2D(Lands, Break.Past(BeyondCm, 0.0f)) < 300.0);
		Test.TestFalse(TEXT("a move the player did not choose may not end over the depth"),
				  UCataclysmMovement::AutomaticMoveMayEndAt(Player, Break.At(Break.Over, AtTheEdge.Z)));
		Test.TestTrue(TEXT("and may end on ground"), UCataclysmMovement::AutomaticMoveMayEndAt(Player, Middle));

		// BOTH OUT OF THE LINE, so nothing but the edge could stop the shot.
		for (ACharacter* Who : Both)
		{
			Who->SetActorLocation(Break.Floor->EntranceWorld() + FVector(0.0f, 0.0f, 200.0f), false, nullptr,
								  ETeleportType::TeleportPhysics);
		}
		FHitResult Hit;
		Test.TestFalse(TEXT("**a shot crosses the break**"),
				  Break.World->LineTraceSingleByChannel(Hit, Break.At(Break.Near, 90.0f), Break.At(Break.Far, 90.0f),
														ECC_Visibility));
		const bool bFound = Break.World->LineTraceSingleByChannel(Hit, Break.At(Break.Over, 1000.0f),
																  Break.At(Break.Over, -1000.0f), ECC_Visibility);
		Test.AddInfo(FString::Printf(TEXT("EDGE: near %s, over %s, far %s; at the edge %.1f cm from the cell's middle; the cursor over "
									 "the depth finds %.1f cm"),
								*Break.Near.ToString(), *Break.Over.ToString(), *Break.Far.ToString(),
								FVector::Dist2D(Middle, AtTheEdge), Hit.ImpactPoint.Z));
		Test.TestTrue(TEXT("**the cursor over the depth finds a place at the ground's height**"),
				 bFound && FMath::Abs(Hit.ImpactPoint.Z - Break.Floor->GetActorLocation().Z) < 5.0f);
	}

	/**
	 * THROUGH A REAL PRESS: aimed past the edge before the player's feet, with no ground nearer than their own, the leap
	 * spends no mana, starts no cooldown and moves nobody; the same press aimed over the break pays and lands beyond it. AND A
	 * SHORT CLICK past the edge sends the character to the ground nearest to the click, while a click on ground sends it
	 * exactly there.
	 */
	inline void ALeapWithNoGroundCostsNothing(FAutomationTestBase& Test, const FBrokenGround& Break)
	{
		const FLeapingPlayer Player(Break.World, Break.At(Break.Near, 100.0f));
		if (!Test.TestTrue(TEXT("set-up: a player with a leap"), Player.IsUsable()))
		{
			return;
		}
		Break.Stand(Player.Body, Break.Near);
		UCataclysmMovement::MoveWithoutSticking(Player.Body, Break.At(Break.Far, 0.0f) - Break.At(Break.Near, 0.0f));
		const FVector AtTheEdge = Player.Body->GetActorLocation();
		const float ManaWas = Player.Mana();

		// NEARER TO THE GROUND THEY STAND ON than to the ground beyond, which over a trench of one cell its middle is not.
		Player.PressAt(Break.Past(Break.DeepCells > 1 ? 0.0f : -50.0f, 0.0f));
		Test.AddInfo(FString::Printf(TEXT("REFUSED LEAP: from %s on %s, aimed over %s: ended on %s, %.1f cm away"),
								*AtTheEdge.ToCompactString(), *Break.Near.ToString(), *Break.Over.ToString(),
								*Break.Floor->CellOfWorld(Player.Body->GetActorLocation()).ToString(),
								FVector::Dist2D(AtTheEdge, Player.Body->GetActorLocation())));
		Test.TestEqual(TEXT("**a leap with no ground in reach but its user's own spends no mana**"), Player.Mana(), ManaWas);
		Test.TestFalse(TEXT("**and starts no cooldown**"), Player.IsOnCooldown());
		Test.TestTrue(TEXT("and moves nobody"), Player.Body->GetActorLocation().Equals(AtTheEdge, 0.1));

		// THE CONTROL: the same press, aimed at ground.
		Player.PressAt(Break.At(Break.Far, 0.0f));
		Test.TestTrue(TEXT("the same press aimed at the ground beyond spends mana"), Player.Mana() < ManaWas);
		Test.TestTrue(TEXT("starts the cooldown"), Player.IsOnCooldown());
		Test.TestTrue(TEXT("and lands there"), Break.Floor->CellOfWorld(Player.Body->GetActorLocation()) == Break.Far);

		// THE CLICK. The button let go of at once, with the cursor where it is given.
		const auto Click = [&Player](const FVector& Point)
		{
			Player.Controller->SetCachedDestinationForTest(Point);
			Player.Controller->ReleaseTheButtonForTest();
			return Player.Controller->LastClickWalkDestinationForTest();
		};
		const FVector OverTheDepth = Break.At(Break.Over, 0.0f);
		const FVector Ordered = Click(OverTheDepth);
		Test.TestTrue(FString::Printf(TEXT("**a short click over the depth orders a walk to ground**, %s"), *Ordered.ToCompactString()),
				 Break.Floor->HasGroundUnder(Ordered, UCataclysmTargeting::BodyRadiusOf(Player.Body) - 1.0f));
		Test.TestTrue(TEXT("and to the ground nearest to the click"), FVector::Dist2D(Ordered, OverTheDepth) < 300.0);
		const FVector OnGround = Break.At(Break.Near, 0.0f);
		Test.TestTrue(TEXT("a click on ground orders a walk exactly there"), Click(OnGround).Equals(OnGround, 0.1));
	}

	/** Gold dropped, a minion and a creature called past the edge are on the nearest ground; on ground each is where asked. */
	inline void WhatIsDroppedLiesOnGround(FAutomationTestBase& Test, const FBrokenGround& Break)
	{
		ACataclysmPlayerCharacter* Player = Break.World->SpawnActor<ACataclysmPlayerCharacter>(
			Break.At(Break.Near, 100.0f), FRotator::ZeroRotator);
		if (!Test.TestNotNull(TEXT("set-up: a player"), Player))
		{
			return;
		}
		for (const FIntPoint& Cell : {Break.Over, Break.Far})
		{
			const bool bOver = Cell == Break.Over;
			const FVector Asked = Break.At(Cell, 60.0f);
			const ACataclysmDroppedItem* Gold =
				UCataclysmDropSpawner::PutOnTheFloor(Break.World, Asked, FCataclysmItem(), NAME_None, 0, /*Gold=*/10);
			const ACataclysmMinion* Minion = ACataclysmMinion::Spawn(Player, Asked, 30.0f, false);
			FActorSpawnParameters Always;
			Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const ACataclysmEnemyCharacter* Creature = Break.World->SpawnActor<ACataclysmEnemyCharacter>(
				ACataclysmEnemyCharacter::StaticClass(), Break.At(Cell, 100.0f), FRotator::ZeroRotator, Always);
			if (!Test.TestTrue(TEXT("a pile of gold, a minion and a creature"), Gold && Minion && Creature))
			{
				return;
			}
			Test.TestTrue(FString::Printf(TEXT("**gold dropped %s lies on ground**"), bOver ? TEXT("over the depth") : TEXT("on it")),
					 Break.Floor->HasGroundUnder(Gold->GetActorLocation()));
			Test.TestTrue(FString::Printf(TEXT("**a minion called %s stands on ground**"), bOver ? TEXT("over the depth") : TEXT("on it")),
					 Break.Floor->HasGroundUnder(Minion->GetActorLocation()));
			Test.TestTrue(FString::Printf(TEXT("**a creature called %s stands on ground**"), bOver ? TEXT("over the depth") : TEXT("on it")),
					 Break.Floor->HasGroundUnder(Creature->GetActorLocation()));
			if (!bOver)
			{
				Test.TestTrue(TEXT("control: on ground the gold lies where it was dropped"),
						 FVector::Dist2D(Gold->GetActorLocation(), Asked) < 1.0f);
			}
		}
	}
}

#endif // WITH_AUTOMATION_TESTS
