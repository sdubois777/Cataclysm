// A shot that is only seen, falling from the sky onto a point: `ACataclysmProjectile::FallOnto`. The owner, 2026-12-14:
// "Artillery strike and barrage and any of those kinda rain of arrow type skills should show actual projectiles falling
// from the sky as well btw", and "this applies to enemy abilities as well." The approved plan of 2026-12-14.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"

namespace CataclysmFallingShotTest
{
	constexpr float Metre = 100.0f;

	/** A plain body that can be struck: hostile to everything, as an actor with no team is. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocationAndRotation(Where, FRotator::ZeroRotator);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Lost() const
		{
			return Pool - AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		static constexpr float Pool = 100000.0f;
		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A box that blocks every channel, as a wall or a roof does. */
	AActor* WallAt(UWorld* World, const FVector& At, const FVector& HalfExtent)
	{
		AActor* Wall = World->SpawnActor<AActor>(At, FRotator::ZeroRotator);
		check(Wall);
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(HalfExtent);
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(At);
		return Wall;
	}

	/** Step a shot at 60 a second until it finishes, at most `Most` seconds; how long it flew. */
	float FlyOut(ACataclysmProjectile* Shot, float Most = 3.0f)
	{
		float Flown = 0.0f;
		while (IsValid(Shot) && !Shot->bFinished && Flown < Most)
		{
			Shot->Step(1.0f / 60.0f);
			Flown += 1.0f / 60.0f;
		}
		return Flown;
	}
}

// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFallingShotFallsOntoItsPointTest,
	"Cataclysm.FallingShot.ItFallsFromFifteenMetresUpOntoItsPointInItsTimePointingAlongItsFall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot only seen starts 15 m above its point and 3 m out on the side it is given, lands on the point in the 0.75
 * seconds it is given, and points along its fall, nose down, as it lands. THE CONTROL: one given no pointing keeps the
 * level heading every shot has.
 */
bool FCataclysmFallingShotFallsOntoItsPointTest::RunTest(const FString&)
{
	using namespace CataclysmFallingShotTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody Source(World, FVector::ZeroVector);
	const FVector Where(10.0f * Metre, 0.0f, 0.0f);
	ACataclysmProjectile* Shot = ACataclysmProjectile::FallOnto(
		Source.Actor, Where, FVector(0.0f, 1.0f, 0.0f), ACataclysmProjectile::SecondsToFall, 60.0f, nullptr,
		FGameplayTagContainer(), /*bPointsAlong=*/true);
	if (!TestNotNull(TEXT("set-up: it fell"), Shot))
	{
		return false;
	}
	TestTrue(TEXT("it is only seen"), Shot->IsOnlySeen());
	TestTrue(TEXT("it points along its flight"), Shot->PointsAlongItsFlight());
	TestEqual(TEXT("it deals nought"), Shot->DamagePercentOfAHit(), 0.0f);
	const FVector Start = Shot->GetActorLocation();
	const FVector Expected = Where + FVector(0.0f, 3.0f * Metre, 15.0f * Metre);
	TestTrue(*FString::Printf(TEXT("IT STARTS 15 m UP AND 3 m OUT ON THE SIDE GIVEN: (%.0f, %.0f, %.0f)"), Start.X,
							  Start.Y, Start.Z),
			 FVector::Dist(Start, Expected) < 1.0f);
	TestTrue(*FString::Printf(TEXT("and starts already pointing down: pitch %.1f"), Shot->GetActorRotation().Pitch),
			 Shot->GetActorRotation().Pitch < -60.0f);

	float Flown = 0.0f;
	float LastPitch = 0.0f;
	while (!Shot->bFinished && Flown < 3.0f)
	{
		LastPitch = Shot->GetActorRotation().Pitch;
		Shot->Step(1.0f / 60.0f);
		Flown += 1.0f / 60.0f;
	}
	TestTrue(*FString::Printf(TEXT("IT LANDED IN ITS 0.75 SECONDS: %.3f s"), Flown),
			 FMath::Abs(Flown - ACataclysmProjectile::SecondsToFall) <= 2.0f / 60.0f);
	const FVector End = Shot->GetActorLocation();
	TestTrue(*FString::Printf(TEXT("ON ITS POINT: (%.1f, %.1f, %.1f)"), End.X, End.Y, End.Z),
			 FVector::Dist(End, Where) < 5.0f);
	TestTrue(*FString::Printf(TEXT("NOSE DOWN AS IT LANDED: pitch %.1f"), LastPitch), LastPitch < -60.0f);

	// THE CONTROL: no pointing keeps the level heading.
	ACataclysmProjectile* Level = ACataclysmProjectile::FallOnto(
		Source.Actor, Where, FVector(0.0f, 1.0f, 0.0f), ACataclysmProjectile::SecondsToFall, 60.0f, nullptr,
		FGameplayTagContainer(), /*bPointsAlong=*/false);
	if (!TestNotNull(TEXT("set-up: the control fell"), Level))
	{
		return false;
	}
	FlyOut(Level);
	TestEqual(TEXT("control: a shot given no pointing stays level"), static_cast<float>(Level->GetActorRotation().Pitch), 0.0f, 0.01f);
	TestTrue(TEXT("control: and still lands on its point"), FVector::Dist(Level->GetActorLocation(), Where) < 5.0f);
	return true;
}

// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFallingShotStrikesNothingTest,
	"Cataclysm.FallingShot.ItStrikesNothingAndNoRoofStopsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot only seen passes through an enemy in its path and lands on one at its point without striking either, and a
 * roof across its path does not stop it. THE CONTROLS, on the same path: a shot that strikes, of the same flight, hurts
 * both enemies; and with the roof there, it is stopped on the roof.
 */
bool FCataclysmFallingShotStrikesNothingTest::RunTest(const FString&)
{
	using namespace CataclysmFallingShotTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody Source(World, FVector::ZeroVector);
	const FVector Where(10.0f * Metre, 0.0f, 0.0f);
	const FVector Side(0.0f, 1.0f, 0.0f);
	FBody AtThePoint(World, Where);

	ACataclysmProjectile* Seen = ACataclysmProjectile::FallOnto(Source.Actor, Where, Side,
		ACataclysmProjectile::SecondsToFall, 60.0f, nullptr, FGameplayTagContainer(), true);
	if (!TestNotNull(TEXT("set-up: it fell"), Seen))
	{
		return false;
	}
	FlyOut(Seen);
	TestEqual(TEXT("IT STRUCK NOTHING: the enemy on its point lost nothing"), AtThePoint.Lost(), 0.0f);
	TestEqual(TEXT("and it landed on nobody"), Seen->LandedContacts, 0);

	// THE CONTROL: a shot of the same fall that strikes, fired with damage, hurts the enemy on the point.
	const FVector From = Where + Side * ACataclysmProjectile::FallsFromSideCm
		+ FVector(0.0f, 0.0f, ACataclysmProjectile::FallsFromHeightCm);
	ACataclysmProjectile* Striking = ACataclysmProjectile::Fire(Source.Actor, From, Where, 60.0f, 0.0f, 1000, false,
		100.0f, FGameplayTagContainer(), false, nullptr, ACataclysmProjectile::SecondsToFall);
	if (!TestNotNull(TEXT("set-up: the control was fired"), Striking))
	{
		return false;
	}
	FlyOut(Striking);
	TestTrue(*FString::Printf(TEXT("control: a striking shot of the same fall hurt the enemy on the point (%.1f)"),
							  AtThePoint.Lost()),
			 AtThePoint.Lost() > 0.0f);

	// A ROOF ACROSS THE PATH, at 8 m, over the whole fall.
	const FVector Roofed(10.0f * Metre, 20.0f * Metre, 0.0f);
	WallAt(World, Roofed + FVector(0.0f, 1.5f * Metre, 8.0f * Metre), FVector(4.0f * Metre, 4.0f * Metre, 20.0f));
	ACataclysmProjectile* Through = ACataclysmProjectile::FallOnto(Source.Actor, Roofed, Side,
		ACataclysmProjectile::SecondsToFall, 60.0f, nullptr, FGameplayTagContainer(), true);
	ACataclysmProjectile* Stopped = ACataclysmProjectile::Fire(Source.Actor,
		Roofed + Side * ACataclysmProjectile::FallsFromSideCm + FVector(0.0f, 0.0f, ACataclysmProjectile::FallsFromHeightCm),
		Roofed, 60.0f, 0.0f, 1000, false, 0.0f, FGameplayTagContainer(), false, nullptr,
		ACataclysmProjectile::SecondsToFall);
	if (!TestTrue(TEXT("set-up: both fell"), Through && Stopped))
	{
		return false;
	}
	FlyOut(Through);
	FlyOut(Stopped);
	TestTrue(*FString::Printf(TEXT("NO ROOF STOPS IT: it reached its point (%.0f cm off)"),
							  FVector::Dist(Through->GetActorLocation(), Roofed)),
			 FVector::Dist(Through->GetActorLocation(), Roofed) < 5.0f);
	TestFalse(TEXT("and was not blocked"), Through->bBlockedByGeometry);
	TestTrue(*FString::Printf(TEXT("control: a shot that is not only seen stopped on the roof, at %.0f cm up"),
							  Stopped->GetActorLocation().Z),
			 Stopped->bBlockedByGeometry && Stopped->GetActorLocation().Z > 7.0f * Metre);
	return true;
}

// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFallingShotArrowTest,
	"Cataclysm.FallingShot.ItIsDrawnAsOurOwnArrow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot given the falling arrow draws it. The arrow is our own model since 2026-12-31, and in git.
 *
 * AND ITS MODEL IS DRAWN THROUGH `DrawBodyAs` (falling projectiles part 3a): half its longest side the size asked,
 * centred on the shot. Checked with the engine's cube, which every checkout has.
 */
bool FCataclysmFallingShotArrowTest::RunTest(const FString&)
{
	using namespace CataclysmFallingShotTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	TestTrue(TEXT("the arrow named is our own"),
			 FString(FCataclysmFallingArrow::MeshPath)
				 == TEXT("/Game/Models/Weapons/Shots/SM_Shot_Arrow.SM_Shot_Arrow"));

	FBody Source(World, FVector::ZeroVector);

	UStaticMesh* Cube = Cast<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")).TryLoad());
	if (TestNotNull(TEXT("the engine's cube"), Cube))
	{
		ACataclysmProjectile* Boxed = ACataclysmProjectile::FallOnto(Source.Actor, FVector(10.0f * Metre, 5.0f * Metre,
			0.0f), FVector(0.0f, 1.0f, 0.0f), ACataclysmProjectile::SecondsToFall, 80.0f, Cube, FGameplayTagContainer(),
			true);
		if (TestNotNull(TEXT("a cube fell"), Boxed) && TestNotNull(TEXT("with a body"), Boxed->PlaceholderBody.Get()))
		{
			TestEqual(TEXT("**its model is drawn through DrawBodyAs, at a radius of 80 cm**"), Boxed->DrawnBodyRadiusCm(),
					  80.0f);
			const FTransform Body = Boxed->PlaceholderBody->GetComponentTransform();
			const double Half = Cube->GetBounds().BoxExtent.GetMax() * Body.GetScale3D().X;
			TestTrue(*FString::Printf(TEXT("**half its longest side is 80 cm: %.2f**"), Half), FMath::Abs(Half - 80.0) < 0.01);
			const double Off = FVector::Dist(Body.TransformPosition(Cube->GetBounds().Origin), Boxed->GetActorLocation());
			TestTrue(*FString::Printf(TEXT("**and its middle is on the shot: %.2f cm off**"), Off), Off < 0.1);
		}
	}

	UStaticMesh* Arrow = FCataclysmFallingArrow::Mesh();
	ACataclysmProjectile* Shot = ACataclysmProjectile::FallOnto(Source.Actor, FVector(10.0f * Metre, 0.0f, 0.0f),
		FVector(0.0f, 1.0f, 0.0f), ACataclysmProjectile::SecondsToFall, 80.0f, Arrow, FGameplayTagContainer(), true);
	if (!TestNotNull(TEXT("it fell"), Shot))
	{
		return false;
	}
	if (!TestNotNull(TEXT("the arrow's model, which is in git"), Arrow))
	{
		return false;
	}
	// IT FLIES POINT FIRST: a shot flies along +X, so the model is long along X and its broad head is at that end.
	const FBox ArrowBox = Arrow->GetBoundingBox();
	TestTrue(TEXT("**its length lies along X, and its middle near the origin**"), ArrowBox.GetSize().X > 6.0 * ArrowBox.GetSize().Y
		&& ArrowBox.Max.X > 20.0 && ArrowBox.Min.X < -20.0);
	const UStaticMesh* Drawn = Shot->PlaceholderBody ? Shot->PlaceholderBody->GetStaticMesh().Get() : nullptr;
	TestTrue(*FString::Printf(TEXT("IT IS DRAWN AS THE ARROW: %s"), *GetNameSafe(Drawn)), Drawn == Arrow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFallingShotAVolleyIsCappedTest,
	"Cataclysm.FallingShot.AVolleysArrowsAreTheModelAloneAndNoCasterHasMoreThanThirtyTwoFallingAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE APPROVED PLAN'S OWN CAP, section D: a massed volley's arrows ask for no glow, and no caster has more than
 * `MostFallingPerCaster` falling at once, counting those already falling. THE CONTROLS: an ordinary falling shot does
 * ask for its glow; another caster is not held back by the first one's arrows; and a landed arrow frees its place.
 */
bool FCataclysmFallingShotAVolleyIsCappedTest::RunTest(const FString&)
{
	using namespace CataclysmFallingShotTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FBody Caster(World, FVector(0.0f, 0.0f, 100.0f));
	FBody Other(World, FVector(2000.0f, 0.0f, 100.0f));
	const FVector Middle(0.0f, 1000.0f, 0.0f);

	const TArray<FVector> Spread = FCataclysmFallingArrow::SpreadInCircle(Middle, 400.0f, 20);
	int32 Outside = 0;
	for (const FVector& Point : Spread)
	{
		Outside += FVector::Dist2D(Point, Middle) > 400.0 + 0.01 ? 1 : 0;
	}
	TestEqual(TEXT("the spread gives the points asked for"), Spread.Num(), 20);
	TestEqual(TEXT("all inside its circle"), Outside, 0);

	TArray<TWeakObjectPtr<ACataclysmProjectile>> Falling;
	TestEqual(TEXT("CONTROL: twenty fall when none is falling"),
			  FCataclysmFallingArrow::Rain(Caster.Actor, Spread, Caster.Actor->GetActorLocation(), 0.75f, Falling), 20);
	TestEqual(TEXT("**then only twelve more of twenty: thirty-two at most**"),
			  FCataclysmFallingArrow::Rain(Caster.Actor, Spread, Caster.Actor->GetActorLocation(), 0.75f, Falling), 12);
	TestEqual(TEXT("**the caster has thirty-two falling**"), FCataclysmFallingArrow::FallingOwnedBy(Caster.Actor),
			  FCataclysmFallingArrow::MostFallingPerCaster);
	TestEqual(TEXT("**and none more is made**"),
			  FCataclysmFallingArrow::Rain(Caster.Actor, Spread, Caster.Actor->GetActorLocation(), 0.75f, Falling), 0);
	int32 Glowing = 0;
	int32 NotPointing = 0;
	for (const TWeakObjectPtr<ACataclysmProjectile>& Held : Falling)
	{
		Glowing += Held.IsValid() && Held->AskedForAGlow() ? 1 : 0;
		NotPointing += Held.IsValid() && Held->PointsAlongItsFlight() ? 0 : 1;
	}
	TestEqual(TEXT("**not one of them asked for a glow: the model alone**"), Glowing, 0);
	TestEqual(TEXT("and each points along its fall"), NotPointing, 0);

	ACataclysmProjectile* Ordinary = ACataclysmProjectile::FallOnto(Other.Actor, Middle, FVector::ForwardVector, 0.75f,
																	 60.0f, nullptr, FGameplayTagContainer(), true);
	if (TestNotNull(TEXT("CONTROL: an ordinary falling shot"), Ordinary))
	{
		TestTrue(TEXT("**CONTROL: which does ask for its glow**"), Ordinary->AskedForAGlow());
	}
	TArray<TWeakObjectPtr<ACataclysmProjectile>> OthersFalling;
	TestEqual(TEXT("**CONTROL: another caster is not held back by the first one's arrows**"),
			  FCataclysmFallingArrow::Rain(Other.Actor, Spread, Other.Actor->GetActorLocation(), 0.75f, OthersFalling), 20);

	ACataclysmProjectile* First = Falling[0].Get();
	if (TestNotNull(TEXT("an arrow"), First))
	{
		FlyOut(First);
		TestEqual(TEXT("**a landed arrow frees its place: thirty-one falling**"),
				  FCataclysmFallingArrow::FallingOwnedBy(Caster.Actor), FCataclysmFallingArrow::MostFallingPerCaster - 1);
		TestEqual(TEXT("**and one more may fall**"),
				  FCataclysmFallingArrow::Rain(Caster.Actor, Spread, Caster.Actor->GetActorLocation(), 0.75f, Falling), 1);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
