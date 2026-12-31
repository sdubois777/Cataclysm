// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmBurntRing.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmCurseSpread.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillModel.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT A SUMMON, AN AURA AND A CURSE DRAW, 2026-12-23. None of them strikes with a blade, so each has moments of its own. No skill with such
 * a shape had a look when this was written, so each test gives rows in place of the table and reads what is asked for.
 */
namespace CataclysmSkillLooksShapesTest
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	constexpr float M = 100.0f;

	struct FUser
	{
		FUser(UWorld* World, const FString& Weapon)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(*Weapon), FName(TEXT("Demonic")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			if (!System || !Equipment)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(TEXT("Weapon_") + Weapon));
			Held.DamageTypes = {FName(TEXT("Demonic"))};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			// ROOM FOR WHAT A SUMMON RESERVES.
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		/** The skill with this row, as a weapon grants it. */
		UCataclysmSkillTemplate* Learn(FName SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		/** For a row that names a slot: the Demonic skill the weapon put on that key would be the one it means. Before `Learn`. */
		void ForgetsItsWeaponsSkills() const
		{
			if (System)
			{
				System->ClearAllAbilities();
			}
		}

		bool UseAimedAt(UCataclysmSkillTemplate& Skill, const FVector& Point) const
		{
			Skill.ClickedTarget = Character->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator);
			return System->TryActivateAbility(Skill.GetCurrentAbilitySpecHandle());
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** The whole of what this user wears: a flat row for each of these stats, for every skill. */
	void Wears(const FUser& User, const TArray<TPair<const TCHAR*, float>>& Rows)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<const TCHAR*, float>& Row : Rows)
		{
			FCataclysmStatModifier Worn;
			Worn.Bucket = ECataclysmStatBucket::Flat;
			Worn.Source = ECataclysmModifierSource::Enchantment;
			Worn.Value = Row.Value;
			Lines.FindOrAdd(FName(Row.Key)).Modifiers.Add(Worn);
		}
		User.System->SetStatInputs(MoveTemp(Lines));
	}

	/**
	 * This benefit on the weapon in the hand itself, by the walk the game takes. FOR A SKILL THAT PLANTS THAT WEAPON: the game reads everything worn
	 * again as it goes and as it comes back, and rows of `Wears` are gone from then on. Before `Learn`.
	 */
	bool CarriesOnItsWeapon(const FUser& User, const TCHAR* Weapon, const TCHAR* Benefit)
	{
		UCataclysmEquipmentComponent* const Equipment = User.Character ? User.Character->GetEquipment() : nullptr;
		if (!Equipment || !User.System)
		{
			return false;
		}
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Benefit);
		Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
		FCataclysmItem Held;
		Held.Base = FName(*(FString(TEXT("Weapon_")) + Weapon));
		Held.DamageTypes = {FName(TEXT("Demonic"))};
		Held.Enchantments.Add(Rolled);
		Held.EnchantmentCount = 1;
		FCataclysmItem Off, AlsoOff;
		Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
		Equipment->RefreshAttributes(User.System);
		// THAT SET THE MANA BACK to the character's own.
		User.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
		User.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
		return true;
	}

	/** A row for each of these moments of one skill. */
	void Give(FCataclysmSkillVisuals::FScopedTestAnswer& Answer, const TCHAR* Skill, std::initializer_list<EMoment> Moments, ESize Size)
	{
		for (const EMoment Moment : Moments)
		{
			Answer.InPlaceOfTheTable.Add({Skill, Moment, TEXT("/Game/None.None"), Size, 100.0f, 12});
		}
	}

	TArray<FCataclysmSkillVisuals::FAsked> AskedAt(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, EMoment Moment)
	{
		return Answer.Asked.FilterByPredicate([Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	}

	/** Without the game's own looks that are no effects, such as Death's signs, which are noted beside a test's rows and have no path. */
	TArray<FCataclysmSkillVisuals::FAsked> EffectsOf(const TArray<FCataclysmSkillVisuals::FAsked>& Asked)
	{
		return Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path != nullptr; });
	}
}

#define CATACLYSM_LOOKS_SHAPES_TEST(Class, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksDraggedAndEatenTest,
							"Cataclysm.SkillLooksShapes.AnEnemyASkillPullsIsDrawnFromWhereItStoodAndOneItsBlowFinishesIsEaten")

/** Crack Together drags the nearer of two to the farther. Swallow kills an enemy with a fifth of its health and not one with all of it. */
bool FCataclysmLooksDraggedAndEatenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Drags = TEXT("Void_Whip_Heavy");
	const TCHAR* const Eats = TEXT("Void_Fist_Ultimate");
	Give(Answer, Drags, {EMoment::Dragged}, ESize::Length);
	Give(Answer, Eats, {EMoment::Eaten}, ESize::Body);
	FUser User(World, TEXT("Whip"));
	UCataclysmSkillTemplate* Lash = User.System ? User.Learn(Drags) : nullptr;
	UCataclysmSkillTemplate* Swallow = User.System ? User.Learn(Eats) : nullptr;
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(4.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up"), Lash && Swallow && Near && Far)
		|| !TestTrue(TEXT("set-up: Crack Together is used"), User.UseAimedAt(*Lash, Far->GetActorLocation())))
	{
		return false;
	}
	const FVector Stood = Near->GetActorLocation();
	CataclysmTestWorld::RunClock(World, 1.5f);
	// THE ROW'S ALONE: the Void has looks made of models at these moments too, and each is noted.
	const auto OfTheRow = [&Answer](EMoment Moment)
	{ return AskedAt(Answer, Moment).FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path != nullptr; }); };
	const auto Dragged = OfTheRow(EMoment::Dragged);
	if (TestEqual(TEXT("**ONE IS DRAGGED**, the farthest is not"), Dragged.Num(), 1))
	{
		TestEqual(TEXT("from where it stood"), Dragged[0].At, Stood, 1.0f);
		TestEqual(TEXT("to where it stands"), Dragged[0].Toward, Near->GetActorLocation(), 1.0f);
		TestTrue(TEXT("CONTROL: it has moved"), FVector::Dist2D(Stood, Near->GetActorLocation()) > M);
	}

	Far->Destroy();
	Near->SetActorLocation(FVector(1.5f * M, 0.0f, 0.0f));
	UAbilitySystemComponent* const Theirs = UCataclysmTargeting::AbilitySystemOf(Near);
	for (const bool bWeak : {false, true})
	{
		Swallow->CooldownOverride = 0.01f;
		if (bWeak)
		{
			Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 2000000.0f);
		}
		TestTrue(TEXT("set-up: Swallow is used"), User.UseAimedAt(*Swallow, Near->GetActorLocation()));
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestEqual(TEXT("set-up: whether it died"), UCataclysmSkillEffects::IsDead(Near), bWeak);
		TestEqual(bWeak ? TEXT("**ONE IT FINISHES IS EATEN**") : TEXT("one that lives is not"), OfTheRow(EMoment::Eaten).Num(), bWeak ? 1 : 0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksLayersTest,
							"Cataclysm.SkillLooksShapes.OverABodyAFlashIsSeenFirstThenWhatWasPutOnLastAndWhatItWearsItselfComesBack")

bool FCataclysmLooksLayersTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	using FLayers = UCataclysmBodyLayers;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector::ZeroVector);
	UMaterialInterface* Plain = UMaterial::GetDefaultMaterial(MD_Surface);
	if (!TestTrue(TEXT("set-up"), Enemy && Plain))
	{
		return false;
	}
	// A BODY WITH A PART: an enemy without a model has none, and the engine lays nothing over a part that is not there.
	UStaticMeshComponent* const Body = NewObject<UStaticMeshComponent>(Enemy);
	Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Body->RegisterComponent();
	if (!TestEqual(TEXT("set-up: the body has one part"), Body->GetNumMaterials(), 1))
	{
		return false;
	}
	UMeshComponent& Mesh = *Body;
	UMaterialInterface* Outline = UMaterialInstanceDynamic::Create(Plain, Enemy);
	UMaterialInterface* OfAPart = UMaterialInstanceDynamic::Create(Plain, Enemy);
	Mesh.SetOverlayMaterial(Outline);
	Mesh.MaterialSlotsOverlayMaterial = {OfAPart};
	const auto Seen = [&Mesh]() { return Mesh.GetOverlayMaterial(); };

	// THE BODY'S OWN INSTANCE OF A LAYER: on one mesh, as here, the layer has no other.
	const auto Bodys = [](const FCataclysmLayerPaint& Layer) -> UMaterialInterface*
	{
		const TArray<UMaterialInstanceDynamic*> All = Layer.Instances();
		return All.Num() > 0 ? All[0] : nullptr;
	};
	UMaterialInterface* Stripe = Bodys(FLayers::PutOn(Mesh, *Plain, TEXT("Stripe")));
	TestTrue(TEXT("the first is seen"), Stripe && Seen() == Stripe);
	TestTrue(TEXT("and no part's own hides it"), Mesh.MaterialSlotsOverlayMaterial.IsEmpty());
	UMaterialInterface* Rime = Bodys(FLayers::PutOn(Mesh, *Plain, TEXT("Rime")));
	TestTrue(TEXT("**THEN THE ONE PUT ON LAST**"), Rime != Stripe && Seen() == Rime);
	UMaterialInterface* Flash = Bodys(FLayers::PutOn(Mesh, *Plain, TEXT("Flash"), 0.2f));
	TestTrue(TEXT("**A FLASH WINS**"), Seen() == Flash);
	TestTrue(TEXT("put on again, the first keeps its layer"), Bodys(FLayers::PutOn(Mesh, *Plain, TEXT("Stripe"))) == Stripe);
	TestTrue(TEXT("and does not hide the flash"), Seen() == Flash);
	CataclysmTestWorld::RunClock(World, 0.1f);
	FLayers::PutOn(Mesh, *Plain, TEXT("Flash"), 0.2f);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("a second hit's flash lasts its own time"), Seen() == Flash);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestTrue(TEXT("**when it ends, what was put on last comes back**"), Seen() == Stripe);
	FLayers::TakeOff(Mesh, TEXT("Stripe"));
	TestTrue(TEXT("**and under that the other**"), Seen() == Rime && FLayers::Has(Mesh, TEXT("Rime")) && !FLayers::Has(Mesh, TEXT("Stripe")));
	FLayers::TakeOff(Mesh, TEXT("Rime"));
	TestTrue(TEXT("**and last what it wears itself**"), Seen() == Outline);
	TestTrue(TEXT("on its parts too"), Mesh.MaterialSlotsOverlayMaterial.Num() == 1 && Mesh.MaterialSlotsOverlayMaterial[0] == OfAPart);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSummonTest,
							"Cataclysm.SkillLooksShapes.ASummonStrikesAndRaisesWhenTheBodyDoesAndIsDrawnWhereItRises")

/** Barrow Guard, "strike the ground ... every enemy within 5 meters": nothing at the press, and at the blow the ring, the struck and both guards. */
bool FCataclysmLooksSummonTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Greatsword_Ultimate");
	Give(Answer, Row, {EMoment::Cast, EMoment::Rises, EMoment::Stands, EMoment::Hit}, ESize::Body);
	Give(Answer, Row, {EMoment::Arrive}, ESize::Radius);
	FUser User(World, TEXT("Greatsword"));
	UCataclysmSummonSkill* Skill = User.System ? Cast<UCataclysmSummonSkill>(User.Learn(Row)) : nullptr;
	const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	TestTrue(TEXT("set-up: its body makes a gesture to wait for"), Skill->IsWaitingForTheSwingToConnect());
	TestEqual(TEXT("**at the press nothing has risen**"), Skill->LivingMinionCount(), 0);
	TestEqual(TEXT("and nothing is drawn"), Answer.Asked.Num(), 0);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**at the blow both guards rise**"), Skill->LivingMinionCount(), 2);
	TestEqual(TEXT("the gesture, once"), AskedAt(Answer, EMoment::Cast).Num(), 1);
	TestEqual(TEXT("each guard's arrival"), EffectsOf(AskedAt(Answer, EMoment::Rises)).Num(), 2);
	TestEqual(TEXT("and what each wears while it stands"), AskedAt(Answer, EMoment::Stands).Num(), 2);
	TestEqual(TEXT("the enemy struck"), EffectsOf(AskedAt(Answer, EMoment::Hit)).Num(), 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Ring = EffectsOf(AskedAt(Answer, EMoment::Arrive));
	if (TestEqual(TEXT("the ring, once"), Ring.Num(), 1))
	{
		TestEqual(TEXT("as wide as it strikes"), Ring[0].DrawnCm, Skill->ScaledRadiusCm(), 0.1f);
	}
	TestFalse(TEXT("and the use is over"), Skill->IsActive());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAuraTest,
							"Cataclysm.SkillLooksShapes.AnAuraDrawsItsRingOnceForAsLongAsItRunsAsWideAsItReaches")

bool FCataclysmLooksAuraTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Dagger_Support");
	Give(Answer, Row, {EMoment::Cast}, ESize::Body);
	Give(Answer, Row, {EMoment::While}, ESize::Radius);
	FUser User(World, TEXT("Dagger"));
	UCataclysmAuraSkill* Skill = User.System ? Cast<UCataclysmAuraSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Grave Shroud"), Skill) || !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: it has pulsed three times and still runs"), Skill->Pulses >= 3 && Skill->IsActive());
	TestEqual(TEXT("the gesture, once"), AskedAt(Answer, EMoment::Cast).Num(), 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Ring = EffectsOf(AskedAt(Answer, EMoment::While));
	if (TestEqual(TEXT("**one ring and not one for every pulse**"), Ring.Num(), 1))
	{
		TestEqual(TEXT("as wide as it reaches"), Ring[0].DrawnCm, Skill->ScaledRadiusCm(), 0.1f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksFollowersRingsTest,
							"Cataclysm.SkillLooksShapes.OfManyFollowersOnlyAsManyWearARingAsAreSeenAndAlwaysTheSame")

/** Five imps carry the player's aura, and its row lets three rings be seen at once. */
bool FCataclysmLooksFollowersRingsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Dagger_Support");
	Answer.InPlaceOfTheTable.Add({Row, EMoment::While, TEXT("/Game/None.None"), ESize::Radius, 100.0f, 3});
	FUser User(World, TEXT("Dagger"));
	UCataclysmAuraSkill* Skill = User.System ? Cast<UCataclysmAuraSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Grave Shroud"), Skill))
	{
		return false;
	}
	for (int32 Index = 0; Index < 5; ++Index)
	{
		ACataclysmMinion* const Imp = ACataclysmMinion::Spawn(User.Character, FVector(0.0f, (Index + 1) * M, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false,
															  TEXT("Imp"));
		if (!TestNotNull(TEXT("set-up: an imp"), Imp))
		{
			return false;
		}
		Imp->SetOwner(User.Character);
	}
	Wears(User, {{UCataclysmAuraSkill::MinionsReplicateYourAurasStat, 1.0f}});
	if (!TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestEqual(TEXT("set-up: every one of the five strikes round itself"), Skill->ReplicatedRingsLastPulse, 5);
	const auto Rings = EffectsOf(AskedAt(Answer, EMoment::While));
	if (TestEqual(TEXT("**THREE RINGS, AND NONE BEGUN AGAIN AT A LATER PULSE**"), Rings.Num(), 3))
	{
		TestTrue(TEXT("the player's own first"), Rings[0].Body.Get() == User.Character);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksReflectedBlockTest,
							"Cataclysm.SkillLooksShapes.ABlowThatFortressReflectsIsSeenAsItsBlockAlone")

bool FCataclysmLooksReflectedBlockTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Row = TEXT("War_Shield_Ultimate");
	for (const bool bHasALook : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, bHasALook ? Row : TEXT("War_Sword_Heavy"), {EMoment::Blocked}, ESize::Body);
		FUser User(World, TEXT("Shield"));
		UCataclysmSelfBuffSkill* const Skill = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Row)) : nullptr;
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Fortress and an enemy"), Skill && Enemy)
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		const int32 Before = UCataclysmImpactEffect::TimesAsked;
		UCataclysmSelfBuffSkill::NoteBlockedByHolder(User.System, Enemy, 100.0f);
		TestTrue(TEXT("set-up: it reflects"), Skill->BlockedDamageReflected > 0.0f);
		TestEqual(bHasALook ? TEXT("its block is seen") : TEXT("CONTROL: it has no look"), AskedAt(Answer, EMoment::Blocked).Num(), bHasALook ? 1 : 0);
		TestEqual(bHasALook ? TEXT("**AND NO GENERAL BURST BESIDES**") : TEXT("CONTROL: and then the general burst"),
				  UCataclysmImpactEffect::TimesAsked - Before, bHasALook ? 0 : 1);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksCurseTest,
							"Cataclysm.SkillLooksShapes.ACurseIsSeenOnTheEnemyThatCarriesItAndOnTheOneItPassesTo")

/** Death Warrant: one enemy, and at its death "the warrant passes to the nearest enemy within 10 meters". */
bool FCataclysmLooksCurseTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Sword_Special");
	Give(Answer, Row, {EMoment::Cast, EMoment::Cursed}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	ACataclysmEnemyCharacter* First = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Second = EnemyAt(World, FVector(4.0f * M, 5.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and two enemies"), Skill && First && Second)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, First->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("the gesture, once"), AskedAt(Answer, EMoment::Cast).Num(), 1);
	TArray<FCataclysmSkillVisuals::FAsked> On = EffectsOf(AskedAt(Answer, EMoment::Cursed));
	if (!TestEqual(TEXT("**the curse on the one enemy it takes**"), On.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("the first"), FVector::Dist2D(On[0].At, First->GetActorLocation()) < 1.0);
	TestTrue(TEXT("set-up: it passes on"), UCataclysmCurseSpread::SpreadFromDying(First) > 0);
	On = EffectsOf(AskedAt(Answer, EMoment::Cursed));
	if (TestEqual(TEXT("**and on the one it passes to**"), On.Num(), 2))
	{
		TestTrue(TEXT("the second"), FVector::Dist2D(On[1].At, Second->GetActorLocation()) < 1.0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWoundTest, "Cataclysm.SkillLooksShapes.AWoundIsKeptByWhateverItsSkillLeavesAndNotOnlyByABurn")

/** THE HARNESS MAKES NO EFFECT, so this reads what keeps one: Reaping Hour lays Necrosis and Weaken, and the enemy must carry just those tags. */
bool FCataclysmLooksWoundTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Dagger"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(TEXT("Death_Dagger_Ultimate")) : nullptr;
	const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const TArray<FGameplayTag> Left = Skill->WhatItsBlowsLeave();
	TestEqual(TEXT("two things are left"), Left.Num(), 2);
	TestFalse(TEXT("and no burn"), Left.Contains(UCataclysmSkillEffects::BurnTag()));
	for (const FGameplayTag& One : Left)
	{
		TestFalse(*(One.ToString() + TEXT(": not before the blow")), UCataclysmSkillEffects::HasTag(Enemy, One));
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	for (const FGameplayTag& One : Left)
	{
		TestTrue(*(One.ToString() + TEXT(": on the enemy after it")), UCataclysmSkillEffects::HasTag(Enemy, One));
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksDeviceTypeTest, "Cataclysm.SkillLooksShapes.ATrapShowsItsOwnDamageTypesLookAndNeverAnothers")

bool FCataclysmLooksDeviceTypeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Dagger"));
	for (const TCHAR* const Type : {TEXT("Demonic"), TEXT("Death")})
	{
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, TEXT("Demonic_Device"), {EMoment::DeviceStrikes}, ESize::Body);
		FCataclysmSkillVisuals::PlayForADevice(User.Character, EMoment::DeviceStrikes, FVector::ZeroVector, FVector(M, 0.0f, 0.0f), 0.0f, 1.0f, nullptr,
											   FName(Type));
		TestEqual(*FString::Printf(TEXT("%s with only Demonic's look made"), Type), EffectsOf(Answer.Asked).Num(), FString(Type) == TEXT("Demonic") ? 1 : 0);
	}
	return true;
}

namespace CataclysmSkillLooksShapesTest
{
	/** A look that is no effect: an empty actor for each time it is asked. */
	struct FSigns
	{
		TArray<TWeakObjectPtr<AActor>> Lasting;
		TArray<AActor*> Ended;
		int32 Once = 0;
	};
	FSigns Signs;
	const FName TheSkill(TEXT("Death_Sword_Special"));

	AActor* MakeOne(const AActor& User, FName, EMoment, FName, const FCataclysmVisualPlace& Place, USceneComponent*)
	{
		AActor* One = User.GetWorld()->SpawnActor<ATargetPoint>(Place.At, FRotator::ZeroRotator);
		Signs.Lasting.Add(One);
		return One;
	}

	bool EndOne(AActor& Shown)
	{
		if (!Signs.Lasting.Contains(&Shown))
		{
			return false;
		}
		Signs.Ended.Add(&Shown);
		Shown.Destroy();
		return true;
	}

	const FCataclysmOtherLook SignsLook = {
		[](FName Row, TOptional<EMoment> Moment) { return Row == TheSkill && (!Moment.IsSet() || *Moment == EMoment::Cast || *Moment == EMoment::Cursed); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Sign")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) { ++Signs.Once; }, &MakeOne, &EndOne};
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksOtherTest, "Cataclysm.SkillLooksShapes.ALookMadeOfModelsIsShownAndEndedAsAnEffectIs")

/** Death Warrant with a sign and no effect of its own at its curse: it counts as the skill's own look, is loaded ahead, is worn once and ends with the curse. */
bool FCataclysmLooksOtherTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	ON_SCOPE_EXIT { Signs = FSigns(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&SignsLook);
	TestTrue(TEXT("a skill with only that has a look of its own"), FCataclysmSkillVisuals::HasOwn(TheSkill));
	TestTrue(TEXT("at that moment"), FCataclysmSkillVisuals::HasFor(TheSkill, EMoment::Cursed));
	TestFalse(TEXT("and at no other"), FCataclysmSkillVisuals::HasFor(TheSkill, EMoment::Hit));
	TestTrue(TEXT("its file is loaded ahead"), FCataclysmSkillVisuals::FilesOf({TheSkill}).Contains(TEXT("/Game/None.Sign")));

	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(TheSkill) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**shown once for the gesture**"), Signs.Once, 1);
	TestEqual(TEXT("**and one is on the enemy**"), Signs.Lasting.Num(), 1);
	TestEqual(TEXT("where it stays while the curse does"), Signs.Ended.Num(), 0);
	Skill->DrawItsCurseOn(Enemy);
	TestEqual(TEXT("cursed again, it wears a new one"), Signs.Lasting.Num(), 2);
	TestEqual(TEXT("and the first ends"), Signs.Ended.Num(), 1);
	Enemy->Destroy();
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**and when the enemy is gone the second**"), Signs.Ended.Num(), 2);

	TArray<TWeakObjectPtr<UObject>> Held = FCataclysmSkillVisuals::BeginStanding(*User.Character, TheSkill, TEXT("Death"), EMoment::Cursed,
																				  FVector::ZeroVector, 100.0f);
	TestEqual(TEXT("one that a skill holds"), Held.Num(), 1);
	FCataclysmSkillVisuals::EndLasting(Held);
	TestTrue(TEXT("ends when the skill ends it"), Signs.Ended.Num() == 3 && Held.IsEmpty());
	return true;
}

// WHAT DEATH'S AND WAR'S SKILLS NEEDED, 2026-12-23.

namespace CataclysmSkillLooksShapesTest
{
	/** Lets every shot in the air fly for so long. The test world's clock moves timers and no actor. */
	void Fly(UWorld* World, float Seconds)
	{
		for (float Flown = 0.0f; Flown < Seconds; Flown += 0.02f)
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				It->Step(0.02f);
			}
		}
	}

	TArray<FCataclysmSkillVisuals::FAsked> AskedOf(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, FName Skill, EMoment Moment)
	{
		return AskedAt(Answer, Moment).FilterByPredicate([Skill](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == Skill; });
	}

	/** A look that stands until its strike falls. */
	const FCataclysmOtherLook StandsLook = {
		[](FName Row, TOptional<EMoment> Moment) { return Row == FName(TEXT("War_Sword_Heavy")) && (!Moment.IsSet() || *Moment == EMoment::Cast); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Stands")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) { ++Signs.Once; }, &MakeOne, &EndOne};
}

namespace CataclysmSkillLooksShapesTest
{
	/** The skills and moments `WornLook` shows something of, for as long as a test names them. */
	TArray<TPair<FName, EMoment>> WornAt;

	/** An empty actor that hangs on what it is given. */
	AActor* MakeWorn(const AActor& User, FName Row, EMoment Moment, FName Type, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		AActor* const One = MakeOne(User, Row, Moment, Type, Place, On);
		if (One && On)
		{
			One->AttachToComponent(On, FAttachmentTransformRules::KeepWorldTransform);
		}
		return One;
	}

	const FCataclysmOtherLook WornLook = {
		[](FName Row, TOptional<EMoment> Moment)
		{
			return WornAt.ContainsByPredicate([&](const TPair<FName, EMoment>& One) { return One.Key == Row && (!Moment.IsSet() || One.Value == *Moment); });
		},
		[](FName) { return TArray<FString>{TEXT("/Game/None.Worn")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) { ++Signs.Once; }, &MakeWorn, &EndOne};
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksRunsTest, "Cataclysm.SkillLooksShapes.WhatAChargeCarriesHangsOnTheBodyThatRunsAndEndsAsItArrives")

/** Lunge takes 0.3 s: the character stands at the end at once, and its body is still where it began. */
bool FCataclysmLooksRunsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	const FName Lunge(TEXT("War_Sword_Movement"));
	WornAt = {{Lunge, EMoment::Carried}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	FUser User(World, TEXT("Sword"));
	UCataclysmMovementSkill* Skill = User.System ? Cast<UCataclysmMovementSkill>(User.Learn(Lunge)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Lunge"), Skill))
	{
		return false;
	}
	const FVector Began = User.Character->GetActorLocation();
	if (!TestTrue(TEXT("set-up: it is under way"), User.UseAimedAt(*Skill, Began + FVector(7.0f * M, 0.0f, 0.0f)) && Skill->bInTheAir)
		|| !TestEqual(TEXT("**ONE GOES ALONG**"), Signs.Lasting.Num(), 1) || !TestTrue(TEXT("set-up: it is there"), Signs.Lasting[0].IsValid()))
	{
		return false;
	}
	const AActor* const Worn = Signs.Lasting[0].Get();
	TestTrue(TEXT("**ON THE BODY THAT RUNS**"), Worn->GetRootComponent()->GetAttachParent() == User.Character->GetMesh());
	TestTrue(TEXT("CONTROL: the character is at the end already"), FVector::Dist2D(User.Character->GetActorLocation(), Began) > 6.0f * M);
	TestTrue(TEXT("and it is seen where the body is"), FVector::Dist2D(Worn->GetActorLocation(), Began) < 0.5f * M);
	TestEqual(TEXT("it is not ended on the way"), Signs.Ended.Num(), 0);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**AND ENDS AS IT ARRIVES**"), Signs.Ended.Num(), 1);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksGroundAgainTest, "Cataclysm.SkillLooksShapes.GroundWhoseLookWasEndedForAnotherBurnsWithItsFlamesAgain")

/** Ground that hurts is always seen. */
bool FCataclysmLooksGroundAgainTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Sword"));
	ACataclysmGroundZone* Ground = User.Character
		? ACataclysmGroundZone::Spawn(User.Character, FVector(3.0f * M, 0.0f, 0.0f), 2.0f * M, /*Duration=*/20.0f, /*DamagePerTick=*/10.0f) : nullptr;
	AActor* Shown = World->SpawnActor<ATargetPoint>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: ground and a look for it"), Ground && Shown))
	{
		return false;
	}
	Ground->ShowAs({Shown});
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestFalse(TEXT("CONTROL: no flames while its look is there, pulse after pulse"), Ground->bIsDrawn);
	Shown->Destroy();
	CataclysmTestWorld::RunClock(World, 2.5f);
	TestTrue(TEXT("**ITS FLAMES AGAIN**"), Ground->bIsDrawn && Ground->ShownAs.IsEmpty());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksTwelveAtOnceTest, "Cataclysm.SkillLooksShapes.WhatIsWornByManyMayBeWornByTwelveAtOnce")

/**
 * A row whose effect may be there fewer than twelve times, on a moment that is shown on up to twelve bodies at once, would take the look from
 * one body for the next at every pulse.
 */
bool FCataclysmLooksTwelveAtOnceTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const auto TooFew = []()
	{
		TArray<FString> Rows;
		for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
		{
			if ((Visual.Moment == EMoment::Cursed || Visual.Moment == EMoment::Sheltered) && Visual.MostAtOnce < CataclysmSkillVisualRows::StruckAtOnce)
			{
				Rows.Add(FString::Printf(TEXT("%s, %s: %d"), Visual.SkillRow, Visual.Path, Visual.MostAtOnce));
			}
		}
		return Rows;
	};
	TestEqual(TEXT("**THE GAME'S TABLE HAS NONE**"), FString::Join(TooFew(), TEXT("; ")), FString());
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheTable.Add({TEXT("Made_Up"), EMoment::Cursed, TEXT("/Game/None.None"), ESize::Body, 100.0f, 6});
	TestEqual(TEXT("CONTROL: one that may be there six times is found"), TooFew().Num(), 1);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksShotsTwelveTest, "Cataclysm.SkillLooksShapes.AShotsBlastIsShownOnAtMostTwelve")

bool FCataclysmLooksShotsTwelveTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Greataxe_Special");
	Give(Answer, Row, {EMoment::Hit}, ESize::Body);
	FUser User(World, TEXT("Greataxe"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy))
	{
		return false;
	}
	for (int32 Struck = 0; Struck < 15; ++Struck)
	{
		Skill->DrawWhatAShotStruck(Enemy, FVector::ZeroVector, /*bFromADevice=*/false);
	}
	TestEqual(TEXT("**TWELVE OF FIFTEEN IN ONE FRAME**"), AskedAt(Answer, EMoment::Hit).Num(), 12);
	TestEqual(TEXT("**AND AT ITS FULL STRENGTH**, for a shot that cannot glance"), Answer.Asked.Last().Strength, 1.0f);
	CataclysmTestWorld::RunClock(World, 0.1f);
	Skill->DrawWhatAShotStruck(Enemy, FVector::ZeroVector, /*bFromADevice=*/false);
	TestEqual(TEXT("and the next shot is seen again"), AskedAt(Answer, EMoment::Hit).Num(), 13);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksShotTest, "Cataclysm.SkillLooksShapes.AShotShowsItsBlowOnWhatItLandsOnTheWayItFlew")

/** Emberhurl goes through an enemy, and once more as it comes back. */
bool FCataclysmLooksShotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Greataxe_Special");
	Give(Answer, Row, {EMoment::Hit, EMoment::Wound}, ESize::Body);
	FUser User(World, TEXT("Greataxe"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is thrown"), User.UseAimedAt(*Skill, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("CONTROL: nothing before it has flown there"), AskedAt(Answer, EMoment::Hit).Num(), 0);
	Fly(World, 3.0f);
	const auto Hits = AskedAt(Answer, EMoment::Hit);
	if (TestEqual(TEXT("**ITS BLOW SHOWS, OUT AND BACK**"), Hits.Num(), 2))
	{
		TestEqual(TEXT("on the enemy"), Hits[0].At, Enemy->GetActorLocation(), 1.0f);
		TestTrue(TEXT("away from the user as it goes out"), Hits[0].Toward.X > Hits[0].At.X + 50.0);
		TestTrue(TEXT("**and toward the user as it comes back**"), Hits[1].Toward.X < Hits[1].At.X - 50.0);
	}
	TestTrue(TEXT("and it leaves its wound"), AskedAt(Answer, EMoment::Wound).Num() > 0);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksStoreTest, "Cataclysm.SkillLooksShapes.ALookThatLastsIsAsStrongAsWhatTheSkillHoldsOrCounts")

/** Martyr's Ember stores 40% of what its user takes, up to 200% weapon damage. Living Pyre burns hotter with every blow taken, with no cap. */
bool FCataclysmLooksStoreTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Ember = TEXT("Demonic_Fist_Support");
	const TCHAR* const Pyre = TEXT("Demonic_Fist_Ultimate");
	Give(Answer, Ember, {EMoment::While}, ESize::Body);
	Give(Answer, Pyre, {EMoment::While}, ESize::Radius);
	FUser User(World, TEXT("Fist"));
	UCataclysmSelfBuffSkill* Holds = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Ember)) : nullptr;
	UCataclysmAuraSkill* Burns = User.System ? Cast<UCataclysmAuraSkill>(User.Learn(Pyre)) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(20.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: both skills and an enemy"), Holds && Burns && Enemy)
		|| !TestTrue(TEXT("set-up: Martyr's Ember is used"), User.UseAimedAt(*Holds, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	const float Most = UCataclysmSkillEffects::WeaponDamageOf(User.System) * 2.0f;
	if (!TestTrue(TEXT("set-up: it may hold something"), Most > 0.0f)
		|| !TestTrue(TEXT("set-up: its look was told how full it is"), !Answer.Strengths.IsEmpty()))
	{
		return false;
	}
	TestEqual(TEXT("**AN EMPTY STORE IS SHOWN EMPTY**"), Answer.Strengths.Last(), 0.0f, 0.001f);
	Holds->NoteBlowTaken(Enemy, /*bWasMelee=*/true, /*bWasDamageOverTime=*/false, Most * 0.5f / 0.4f);
	TestEqual(TEXT("**HALF FULL, HALF AS STRONG**"), Answer.Strengths.Last(), 0.5f, 0.01f);
	Holds->NoteBlowTaken(Enemy, true, false, Most * 10.0f);
	TestEqual(TEXT("full, and no more than that"), Answer.Strengths.Last(), 1.0f, 0.001f);

	Answer.Strengths.Reset();
	if (!TestTrue(TEXT("set-up: Living Pyre is used"), User.UseAimedAt(*Burns, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.2f);
	if (TestTrue(TEXT("the ring was told too"), !Answer.Strengths.IsEmpty()))
	{
		TestEqual(TEXT("**THE PYRE BEGINS LOW**"), Answer.Strengths.Last(), 0.0f, 0.001f);
		for (int32 Blow = 0; Blow < 8; ++Blow)
		{
			Burns->NoteBlowTaken(10.0f);
		}
		TestEqual(TEXT("**AND IS HALF AS HIGH AS IT GETS AFTER EIGHT BLOWS**"), Answer.Strengths.Last(), 0.5f, 0.001f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksBounceTest, "Cataclysm.SkillLooksShapes.AShotsBlowIsLargerWithEachGlance")

/** Carom glances three times. */
bool FCataclysmLooksBounceTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Axe_Heavy");
	Give(Answer, Row, {EMoment::Hit}, ESize::Radius);
	FUser User(World, TEXT("Axe"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	const ACataclysmEnemyCharacter* First = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	for (const FVector& Where : {FVector(8.0f, 3.0f, 0.0f), FVector(8.0f, 7.0f, 0.0f), FVector(4.0f, 8.0f, 0.0f)})
	{
		EnemyAt(World, Where * M);
	}
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && First)
		|| !TestTrue(TEXT("set-up: it is thrown"), User.UseAimedAt(*Skill, First->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	Fly(World, 3.0f);
	const auto Hits = AskedAt(Answer, EMoment::Hit);
	if (!TestTrue(*FString::Printf(TEXT("set-up: it struck four: %d"), Hits.Num()), Hits.Num() >= 4))
	{
		return false;
	}
	TestEqual(TEXT("the first as made"), Hits[0].Strength, 0.0f, 0.001f);
	for (int32 Glance = 1; Glance < 4; ++Glance)
	{
		TestEqual(TEXT("**EACH IS TOLD HOW OFTEN IT HAS GLANCED**"), Hits[Glance].Strength, Glance / 4.0f, 0.001f);
	}
	TestEqual(TEXT("**a fourth larger and more after three**"), FCataclysmSkillVisuals::BounceTimesAsLarge(3), 1.45f, 0.001f);
	TestEqual(TEXT("and no larger after ten than after four"), FCataclysmSkillVisuals::BounceTimesAsLarge(10), FCataclysmSkillVisuals::BounceTimesAsLarge(4));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksBuriedTest, "Cataclysm.SkillLooksShapes.AWeaponInAnEnemyIsSeenInItAndTearsFreeToTheNext")

/** Harrower's axe, and the part of a body it hangs on. */
bool FCataclysmLooksBuriedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Axe_Special");
	Give(Answer, Row, {EMoment::Buried, EMoment::Hit}, ESize::Body);
	Give(Answer, Row, {EMoment::TornFree}, ESize::Length);
	FUser User(World, TEXT("Axe"));
	UCataclysmProjectileSkill* Skill = User.System ? Cast<UCataclysmProjectileSkill>(User.Learn(Row)) : nullptr;
	ACataclysmEnemyCharacter* Host = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Next = EnemyAt(World, FVector(5.0f * M, 6.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and two enemies"), Skill && Host && Next)
		|| !TestEqual(TEXT("set-up: the axe is in the first"), Skill->BuryInStruck(TArray<AActor*>{static_cast<AActor*>(Host)}), 1))
	{
		return false;
	}
	auto In = AskedAt(Answer, EMoment::Buried);
	if (TestEqual(TEXT("**SEEN IN THE ONE IT STRUCK**"), In.Num(), 1))
	{
		TestTrue(TEXT("at its body"), FVector::Dist2D(In[0].At, Host->GetActorLocation()) < M);
	}
	TestEqual(TEXT("CONTROL: it has torn free of nobody"), AskedAt(Answer, EMoment::TornFree).Num(), 0);
	const int32 Bursts = UCataclysmImpactEffect::TimesAsked;
	TestTrue(TEXT("set-up: the first dies"), UCataclysmSkillEffects::MarkDead(Host));
	const auto Torn = AskedAt(Answer, EMoment::TornFree);
	if (TestEqual(TEXT("**IT TEARS FREE ALONG THE LINE TO THE NEXT**"), Torn.Num(), 1))
	{
		TestEqual(TEXT("from the first"), Torn[0].At, Host->GetActorLocation(), 1.0f);
		TestEqual(TEXT("to the second"), Torn[0].Toward, Next->GetActorLocation(), 1.0f);
	}
	const auto Hits = AskedAt(Answer, EMoment::Hit);
	TestTrue(TEXT("its blow is seen on the second"), Hits.Num() == 1 && Hits[0].Body.Get() == Next);
	TestEqual(TEXT("**AND NOT AS THE GENERAL BURST TOO**"), UCataclysmImpactEffect::TimesAsked, Bursts);
	In = AskedAt(Answer, EMoment::Buried);
	if (TestEqual(TEXT("**AND IT IS SEEN IN THE SECOND**"), In.Num(), 2))
	{
		TestTrue(TEXT("at its body"), FVector::Dist2D(In[1].At, Next->GetActorLocation()) < M);
	}

	// THE PART OF THE BODY. An enemy without a model has only its middle.
	FName Bone = NAME_None;
	TestTrue(TEXT("CONTROL: without a body, its middle"),
			 UCataclysmBuriedWeapon::PartNearest(*Next, Next->GetActorLocation(), Bone) == FCataclysmBodySlide::HangsOn(*Next) && Bone.IsNone());
	USkeletalMesh* const Body = LoadObject<USkeletalMesh>(nullptr, ACataclysmPlayerCharacter::BodyMeshPath);
	if (!Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's body is not here, so no bone is looked for"));
		return true;
	}
	USkeletalMeshComponent* const Drawn = Next->GetMesh();
	Drawn->SetSkeletalMesh(Body);
	for (const TCHAR* Part : {TEXT("head"), TEXT("calf_l")})
	{
		TestTrue(TEXT("**THE BODY THAT IS DRAWN**"),
				 UCataclysmBuriedWeapon::PartNearest(*Next, Drawn->GetSocketLocation(Part), Bone) == Drawn);
		TestEqual(TEXT("**AND THE BONE THAT IS NEAREST**"), Bone, FName(Part));
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksGoToTheShotTest, "Cataclysm.SkillLooksShapes.GoingToAThrownWeaponIsSeenAtBothEndsAsLargeAsTheBody")

bool FCataclysmLooksGoToTheShotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Greataxe_Special");
	Give(Answer, Row, {EMoment::Leave, EMoment::Arrive}, ESize::Body);
	FUser User(World, TEXT("Greataxe"));
	UCataclysmProjectileSkill* Skill = User.System ? Cast<UCataclysmProjectileSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: the skill"), Skill))
	{
		return false;
	}
	// WITH THE ROW THAT GIVES THE SECOND PRESS ITS MEANING: only then does a player's throw wait for what it threw, and
	// only a use that waits can be taken to its shot (the owner's rule of 2026-12-30).
	Wears(User, {{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f}});
	if (!TestTrue(TEXT("set-up: it is thrown"), User.UseAimedAt(*Skill, FVector(8.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	Fly(World, 0.2f);
	if (!TestTrue(TEXT("set-up: its use waits for the axe"), Skill->IsActive() && Skill->InFlight))
	{
		return false;
	}
	const FVector Was = User.Character->GetActorLocation();
	if (!TestTrue(TEXT("set-up: the user goes to it"), Skill->GoToTheShot()))
	{
		return false;
	}
	const auto Left = AskedAt(Answer, EMoment::Leave);
	const auto Came = AskedAt(Answer, EMoment::Arrive);
	if (TestTrue(TEXT("**SEEN WHERE IT STOOD AND WHERE IT IS**"), Left.Num() == 1 && Came.Num() == 1))
	{
		TestEqual(TEXT("where it stood"), Left[0].At, Was, 1.0f);
		TestEqual(TEXT("where it is"), Came[0].At, User.Character->GetActorLocation(), 1.0f);
		TestTrue(TEXT("CONTROL: those are apart"), FVector::Dist2D(Left[0].At, Came[0].At) > M);
		TestEqual(TEXT("as large as the body"), Came[0].DrawnCm, User.Character->GetSimpleCollisionHalfHeight() * 2.0f, 0.1f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksStrikeToComeTest, "Cataclysm.SkillLooksShapes.WhereAStrikeWillFallIsShownFromItsSwingUntilItFalls")

/** Rending Strike reaches 3 m before the user. */
bool FCataclysmLooksStrikeToComeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	ON_SCOPE_EXIT { Signs = FSigns(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&StandsLook);
	const TCHAR* const Row = TEXT("War_Sword_Heavy");
	Give(Answer, Row, {EMoment::Cast}, ESize::Radius);
	FUser User(World, TEXT("Sword"));
	UCataclysmStrikeSkill* Skill = User.System ? Cast<UCataclysmStrikeSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Rending Strike"), Skill)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f)))
		|| !TestTrue(TEXT("set-up: its blow is still to come"), Skill->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	const auto Shown = AskedAt(Answer, EMoment::Cast);
	if (TestTrue(TEXT("**SHOWN AS THE SWING BEGINS**"), Shown.Num() >= 1))
	{
		const float Reach = Skill->SwingReachCm();
		TestEqual(TEXT("in the middle of what it reaches"), Shown[0].At, User.Character->GetActorLocation() + FVector(Reach / 2.0f, 0.0f, 0.0f), 2.0f);
		TestEqual(TEXT("as wide as it reaches"), Shown[0].DrawnCm, Reach, 0.1f);
		TestTrue(TEXT("and told how long until the blow"), Shown[0].Seconds > 0.0f);
	}
	TestEqual(TEXT("one stands there"), Signs.Lasting.Num(), 1);
	TestEqual(TEXT("until the blow"), Signs.Ended.Num(), 0);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestFalse(TEXT("set-up: the blow has fallen"), Skill->IsWaitingForTheSwingToConnect());
	TestEqual(TEXT("**AND IS GONE WITH IT**"), Signs.Ended.Num(), 1);

	if (TestTrue(TEXT("set-up: used again"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		TestEqual(TEXT("a second one stands"), Signs.Lasting.Num(), 2);
		User.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
		TestEqual(TEXT("**AND GOES WITH A BLOW THAT IS GIVEN UP**"), Signs.Ended.Num(), 2);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAuraWhoTest, "Cataclysm.SkillLooksShapes.AnAuraIsSeenOnWhomItHoldsAndOnWhomItHelpsForAsLongAsItDoes")

/** Blood and Iron reaches 10 m and lays nothing that is a tag. Conflagration reaches 4 m and sets alight. */
bool FCataclysmLooksAuraWhoTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	const TCHAR* const Iron = TEXT("War_All_Aura");
	const TCHAR* const Fire = TEXT("Demonic_All_Aura");
	WornAt = {{FName(Iron), EMoment::Cursed}, {FName(Iron), EMoment::Sheltered}, {FName(Fire), EMoment::Cursed}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	FUser User(World, TEXT("Sword"));
	UCataclysmAuraSkill* Held = User.System ? Cast<UCataclysmAuraSkill>(User.Learn(Iron)) : nullptr;
	ACataclysmEnemyCharacter* Inside = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = EnemyAt(World, FVector(30.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Blood and Iron and two enemies"), Held && Inside && Outside)
		|| !TestTrue(TEXT("set-up: it is switched on"), User.UseAimedAt(*Held, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: it has pulsed three times"), Held->Pulses >= 3);
	TestTrue(TEXT("set-up: it lays no tag"), Held->WhatItsBlowsLeave().IsEmpty());
	const auto On = AskedOf(Answer, Iron, EMoment::Cursed);
	if (TestEqual(TEXT("**ONE ENEMY WEARS IT, AND ONE LOOK OF IT**"), On.Num(), 1))
	{
		TestTrue(TEXT("the one inside"), On[0].Body.Get() == Inside);
	}
	const auto Helped = AskedOf(Answer, Iron, EMoment::Sheltered);
	if (TestEqual(TEXT("**AND THE USER WEARS THE OTHER**"), Helped.Num(), 1))
	{
		TestTrue(TEXT("the user"), Helped[0].Body.Get() == User.Character);
	}
	const auto OnTheEnemy = [&]()
	{
		return Signs.Lasting.FindByPredicate([&](const TWeakObjectPtr<AActor>& One) { return One.IsValid() && One->GetAttachParentActor() == Inside; });
	};
	if (!TestNotNull(TEXT("set-up: it is there"), OnTheEnemy()))
	{
		return false;
	}
	OnTheEnemy()->Get()->Destroy();
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**ONE THAT WAS ENDED FOR ANOTHER COMES BACK AT THE NEXT PULSE**"), AskedOf(Answer, Iron, EMoment::Cursed).Num(), 2);
	TestNotNull(TEXT("on the enemy"), OnTheEnemy());
	TestEqual(TEXT("and the aura ended none itself"), Signs.Ended.Num(), 0);
	Inside->SetActorLocation(FVector(30.0f * M, 3.0f * M, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**IT ENDS AS THE ENEMY LEAVES**"), Signs.Ended.Num(), 1);
	TestNull(TEXT("and the enemy wears none"), OnTheEnemy());
	Inside->SetActorLocation(FVector(6.0f * M, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("in again, it wears a new one"), AskedOf(Answer, Iron, EMoment::Cursed).Num(), 3);
	User.System->CancelAbilityHandle(Held->GetCurrentAbilitySpecHandle());
	TestEqual(TEXT("**AND BOTH END WITH THE AURA**, the enemy's and the user's"), Signs.Ended.Num(), 3);

	Inside->SetActorLocation(FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmAuraSkill* Burns = Cast<UCataclysmAuraSkill>(User.Learn(Fire));
	if (!TestNotNull(TEXT("set-up: Conflagration"), Burns)
		|| !TestTrue(TEXT("set-up: it is switched on"), User.UseAimedAt(*Burns, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: the enemy carries what it lays"), Burns->WhatItsBlowsLeave().ContainsByPredicate(
		[Inside](const FGameplayTag& One) { return UCataclysmSkillEffects::HasTag(Inside, One); }));
	// ITS OWN FIRE AND THE TEST'S LOOK BESIDE IT, each once.
	const auto Laid = AskedOf(Answer, Fire, EMoment::Cursed);
	TestEqual(TEXT("**ONE WHAT IT LAYS KEEPS IS LAID ONCE TOO**"), Laid.Num() - EffectsOf(Laid).Num(), 1);
	TestEqual(TEXT("and its fire once"), EffectsOf(Laid).Num(), 1);
	User.System->CancelAbilityHandle(Burns->GetCurrentAbilitySpecHandle());
	TestTrue(TEXT("**AND STAYS AFTER THE AURA**, for the enemy still burns"), Signs.Ended.Num() == 3 && OnTheEnemy() != nullptr);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWarBuffsTest, "Cataclysm.SkillLooksShapes.ABuffShowsEachAttackMadeUnderItEachBlockAndItsStoreSpent")

/** Combat Stance asks for no kind of blow. Braced Guard stores what is blocked, twice the weapon's damage at the most. */
bool FCataclysmLooksWarBuffsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Stance = TEXT("War_Sword_Support");
	const TCHAR* const Guard = TEXT("War_Shield_Support");
	// WHAT A BUFF SHOWS ON ITS USER AS AN ATTACK LANDS IS `AsItLands` since 2026-12-30, and never `Hit`: a buff's `Hit` is what its traps, its echo or
	// its crows show on the enemies they strike (`Cataclysm.SeenBody.WhatIsMeantForEnemiesIsNeverDrawnAtThePlayer`). This test still asked for `Hit`.
	Give(Answer, Stance, {EMoment::AsItLands, EMoment::Hit}, ESize::Body);
	Give(Answer, Guard, {EMoment::Blocked, EMoment::Spent}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Strike = User.System ? User.Learn(TEXT("War_Sword_Heavy")) : nullptr;
	UCataclysmSelfBuffSkill* Stands = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Stance)) : nullptr;
	UCataclysmSelfBuffSkill* Guards = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Guard)) : nullptr;
	ACataclysmEnemyCharacter* One = EnemyAt(World, FVector(1.8f * M, -0.3f * M, 0.0f));
	ACataclysmEnemyCharacter* Two = EnemyAt(World, FVector(1.8f * M, 0.3f * M, 0.0f));
	const FVector Ahead(1.8f * M, 0.0f, 0.0f);
	if (Stands)
	{
		// BOTH BUFFS ARE ON ONE KEY HERE, and a key has one cooldown.
		Stands->CooldownOverride = 0.01f;
	}
	if (!TestTrue(TEXT("set-up: three skills and two enemies"), Strike && Stands && Guards && One && Two)
		|| !TestTrue(TEXT("set-up: Combat Stance"), User.UseAimedAt(*Stands, Ahead)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("CONTROL: nothing without an attack"), AskedOf(Answer, Stance, EMoment::AsItLands).Num(), 0);
	if (!TestTrue(TEXT("set-up: Rending Strike"), User.UseAimedAt(*Strike, Ahead)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.0f);
	const auto Shown = EffectsOf(AskedOf(Answer, Stance, EMoment::AsItLands));
	if (TestEqual(TEXT("**ONCE FOR AN ATTACK THAT STRUCK TWO**"), Shown.Num(), 1))
	{
		TestTrue(TEXT("on the user"), Shown[0].Body.Get() == User.Character);
	}
	TestFalse(TEXT("**AND NEVER AS A HIT ON ITS USER**, though it has a look for one"),
			  AskedOf(Answer, Stance, EMoment::Hit).ContainsByPredicate([&User](const FCataclysmSkillVisuals::FAsked& One) { return One.Body.Get() == User.Character; }));

	if (!TestTrue(TEXT("set-up: Braced Guard"), User.UseAimedAt(*Guards, Ahead)))
	{
		return false;
	}
	User.System->NoteBlocked(One, Guards->StoreCeiling() / 2.0f);
	const auto Blocks = EffectsOf(AskedOf(Answer, Guard, EMoment::Blocked));
	if (TestEqual(TEXT("**A BLOCK IS SEEN**"), Blocks.Num(), 1))
	{
		TestTrue(TEXT("on the user"), Blocks[0].Body.Get() == User.Character);
		TestEqual(TEXT("toward the one whose blow it was"), Blocks[0].Toward, One->GetActorLocation(), 1.0f);
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("CONTROL: the store is not spent yet"), AskedOf(Answer, Guard, EMoment::Spent).Num(), 0);
	if (!TestTrue(TEXT("set-up: Rending Strike again"), User.UseAimedAt(*Strike, Ahead)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.0f);
	const auto Paid = EffectsOf(AskedOf(Answer, Guard, EMoment::Spent));
	if (TestEqual(TEXT("**THE STORE IS SEEN BEING SPENT, ON THE FIRST IT STRIKES**"), Paid.Num(), 1))
	{
		TestTrue(TEXT("on an enemy"), Paid[0].Body.Get() == One || Paid[0].Body.Get() == Two);
		TestEqual(TEXT("half full, it is of its middle size"), Paid[0].DrawnCm, One->GetSimpleCollisionHalfHeight() * 2.0f, 2.0f);
	}
	TestEqual(TEXT("nearly empty, it is still seen"), FCataclysmSkillVisuals::SpentTimesAsLarge(0.0f), 0.6f, 0.001f);
	TestEqual(TEXT("and no share makes it larger than full"), FCataclysmSkillVisuals::SpentTimesAsLarge(3.0f), 1.4f, 0.001f);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksChargeTest, "Cataclysm.SkillLooksShapes.AChargeIsSeenOnItsUserFromWhereItBegins")

bool FCataclysmLooksChargeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("War_Shield_Movement");
	Give(Answer, Row, {EMoment::Carried}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	if (!TestNotNull(TEXT("set-up: Shield Charge"), Skill)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(9.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const auto Worn = EffectsOf(AskedAt(Answer, EMoment::Carried));
	if (TestEqual(TEXT("**ONE GOES ALONG AS IT RUNS**"), Worn.Num(), 1))
	{
		TestTrue(TEXT("on the user"), Worn[0].Body.Get() == User.Character);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAddedStrikeTest, "Cataclysm.SkillLooksShapes.AStrikeAnEnchantmentAddsToASkillLooksLikeThatSkillsAsFarAsItReaches")

/** A row that names a skill's slot adds its blow to that skill. One that names none is a passive's or an item's. */
bool FCataclysmLooksAddedStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Give(Answer, TEXT("War_Sword_Heavy"), {EMoment::Hit}, ESize::Body);
	Give(Answer, TEXT("War_AnyStrike"), {EMoment::AllRound}, ESize::Radius);
	Give(Answer, TEXT("War_AnyStrike"), {EMoment::LineAhead}, ESize::Length);
	Give(Answer, TEXT("Demonic_Greataxe_Heavy"), {EMoment::Hit}, ESize::Body);
	Give(Answer, TEXT("Demonic_AnyStrike"), {EMoment::AllRound}, ESize::Radius);
	FUser User(World, TEXT("Sword"));
	User.ForgetsItsWeaponsSkills();
	const UCataclysmSkillTemplate* const Rending = User.System ? User.Learn(TEXT("War_Sword_Heavy")) : nullptr;
	if (!TestNotNull(TEXT("set-up: Rending Strike"), Rending))
	{
		return false;
	}
	const FGameplayTagContainer Heavy(FGameplayTag::RequestGameplayTag(TEXT("Slot.Heavy")));
	const ACataclysmEnemyCharacter* const InReach = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	int32 Bursts = 0;
	const FName Dealt(TEXT("hit_dealt"));
	const auto After = [&](ECataclysmNearbyAction Kind, float Metres, const FGameplayTagContainer& Named)
	{
		FCataclysmPoolAction Action;
		Action.Event = Dealt;
		Action.Pool = FName(UCataclysmAbilitySystemComponent::SmiteNearbyAction);
		Action.Percent = 10.0f;
		Action.Nearby = Kind;
		Action.EventValue = Metres;
		Action.RequiredTags = Named;
		User.System->SetPoolActions({Action});
		Answer.Asked.Reset();
		const int32 Before = UCataclysmImpactEffect::TimesAsked;
		User.System->ActOnEvent(Dealt, &Heavy, 100.0f);
		Bursts = UCataclysmImpactEffect::TimesAsked - Before;
	};
	const auto ItsOwnHitAlone = [&](const TCHAR* What)
	{
		const auto Hits = AskedOf(Answer, TEXT("War_Sword_Heavy"), EMoment::Hit);
		TestTrue(What, Hits.Num() == 1 && Hits[0].Body.Get() == InReach);
		TestEqual(TEXT("**AND NO GENERAL BURST BESIDES**"), Bursts, 0);
	};
	After(ECataclysmNearbyAction::SmiteByHit, 4.0f, FGameplayTagContainer());
	TestEqual(TEXT("CONTROL: a row that names no slot shows nothing"), Answer.Asked.Num(), 0);
	TestEqual(TEXT("CONTROL: but the general burst on whom it strikes"), Bursts, 1);
	After(ECataclysmNearbyAction::SmiteByHit, 4.0f, Heavy);
	ItsOwnHitAlone(TEXT("**THE CIRCLE'S BLOW SHOWS THE SKILL'S OWN HIT**"));
	if (TestEqual(TEXT("**ALL ROUND, AS ANY OF WAR'S STRIKES LOOKS**"), AskedAt(Answer, EMoment::AllRound).Num(), 1))
	{
		TestEqual(TEXT("as far as it reaches"), Answer.Asked[0].DrawnCm, 4.0f * M, 0.1f);
	}
	After(ECataclysmNearbyAction::SmiteLineByHit, 6.0f, Heavy);
	ItsOwnHitAlone(TEXT("**AND THE LINE'S**"));
	if (TestEqual(TEXT("**AND ALONG A LINE**"), AskedAt(Answer, EMoment::LineAhead).Num(), 1))
	{
		TestEqual(TEXT("as long as it is"), Answer.Asked[0].DrawnCm, 6.0f * M, 0.1f);
	}

	// TWO SKILLS THE ROW'S WORDS FIT, which an item can bring about: the blow follows the one that was used.
	const UCataclysmSkillTemplate* const Cleave = User.Learn(TEXT("Demonic_Greataxe_Heavy"));
	if (!TestNotNull(TEXT("set-up: Molten Cleave besides"), Cleave))
	{
		return false;
	}
	const auto LooksAfter = [&](const UCataclysmSkillTemplate* Used)
	{
		User.System->NoteSkillUsedLast(Used->GetCurrentAbilitySpecHandle());
		After(ECataclysmNearbyAction::SmiteByHit, 4.0f, Heavy);
		const auto Round = AskedAt(Answer, EMoment::AllRound);
		return Round.Num() == 1 ? Round[0].SkillRow : NAME_None;
	};
	TestEqual(TEXT("**AFTER THE SECOND ONE'S USE IT IS THE SECOND ONE'S**"), LooksAfter(Cleave), FName(TEXT("Demonic_AnyStrike")));
	TestEqual(TEXT("and after the first one's the first one's"), LooksAfter(Rending), FName(TEXT("War_AnyStrike")));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksShelterTest, "Cataclysm.SkillLooksShapes.AWallIsSeenOnWhoeverItSheltersForAsLongAsTheyStandBehindIt")

/** Shield Wall stands 1 m before the user, 4 m long, for 8 seconds. */
bool FCataclysmLooksShelterTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	const TCHAR* const Row = TEXT("War_Shield_Special");
	WornAt = {{FName(Row), EMoment::Sheltered}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	FUser User(World, TEXT("Sword"));
	UCataclysmSelfBuffSkill* Skill = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Shield Wall"), Skill)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(5.0f * M, 0.0f, 0.0f)))
		|| !TestNotNull(TEXT("set-up: its wall stands"), Skill->WallRaisedThisCast()))
	{
		return false;
	}
	const FVector Behind = User.Character->GetActorLocation();
	const auto First = AskedOf(Answer, Row, EMoment::Sheltered);
	if (TestEqual(TEXT("**THE USER BEHIND IT WEARS IT**"), First.Num(), 1))
	{
		TestTrue(TEXT("the user"), First[0].Body.Get() == User.Character);
	}
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("and one look of it, however often it is asked"), AskedOf(Answer, Row, EMoment::Sheltered).Num(), 1);
	User.Character->SetActorLocation(Behind + FVector(4.0f * M, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("CONTROL: none before the wall"), AskedOf(Answer, Row, EMoment::Sheltered).Num(), 1);
	TestEqual(TEXT("**AND ITS OWN HAS ENDED**"), Signs.Ended.Num(), 1);
	User.Character->SetActorLocation(Behind);
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("behind it again, a new one"), AskedOf(Answer, Row, EMoment::Sheltered).Num(), 2);
	TestEqual(TEXT("which is there"), Signs.Ended.Num(), 1);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWaveTest, "Cataclysm.SkillLooksShapes.AStrikeThatGoesOnAsAWaveIsSeenAsFarAsItComesAndOnWhatItStrikes")

/** Rending Strike reaches 3 m, and a row sends it on as a wave to 10. */
bool FCataclysmLooksWaveTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("War_Sword_Heavy");
	const FName Any(TEXT("War_AnyStrike"));
	Give(Answer, Row, {EMoment::Hit}, ESize::Body);
	Give(Answer, TEXT("War_AnyStrike"), {EMoment::HalfRound}, ESize::Radius);
	FUser User(World, TEXT("Sword"));
	UCataclysmStrikeSkill* Skill = User.System ? Cast<UCataclysmStrikeSkill>(User.Learn(Row)) : nullptr;
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(7.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Rending Strike and an enemy beyond its reach"), Skill && Far))
	{
		return false;
	}
	Wears(User, {{UCataclysmStrikeSkill::StrikeWaveMetresStat, 10.0f}, {UCataclysmStrikeSkill::StrikeWaveDamagePercentStat, 50.0f}});
	const auto Use = [&]()
	{
		Answer.Asked.Reset();
		const bool bUsed = User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f));
		CataclysmTestWorld::RunClock(World, 3.0f);
		return bUsed;
	};
	if (!TestTrue(TEXT("set-up: it is used"), Use()))
	{
		return false;
	}
	const auto Sweeps = AskedOf(Answer, Any, EMoment::HalfRound);
	if (TestEqual(TEXT("**WITH NO LOOK FOR A WAVE IT IS A WIDENED STRIKE'S SWEEP**"), Sweeps.Num(), 1))
	{
		TestEqual(TEXT("as far as it comes"), Sweeps[0].DrawnCm, 10.0f * M, 0.1f);
	}
	const auto Hits = AskedOf(Answer, Row, EMoment::Hit);
	if (TestEqual(TEXT("**AND THE ONE IT STRIKES SHOWS THE BLOW**"), Hits.Num(), 1))
	{
		TestTrue(TEXT("the far one"), Hits[0].Body.Get() == Far);
	}

	Give(Answer, Row, {EMoment::Wave}, ESize::Radius);
	CataclysmTestWorld::RunClock(World, 30.0f);
	if (!TestTrue(TEXT("set-up: it is used again"), Use()))
	{
		return false;
	}
	const auto Waves = AskedOf(Answer, Row, EMoment::Wave);
	if (TestEqual(TEXT("**WITH ONE, THAT**"), Waves.Num(), 1))
	{
		TestEqual(TEXT("as far as it comes"), Waves[0].DrawnCm, 10.0f * M, 0.1f);
		TestEqual(TEXT("for as long as it takes from the strike's reach"), Waves[0].Seconds,
				  (10.0f * M - Skill->ScaledRadiusCm()) / UCataclysmStrikeSkill::WaveSpeedCmPerSecond, 0.001f);
	}
	TestEqual(TEXT("and no sweep"), AskedOf(Answer, Any, EMoment::HalfRound).Num(), 0);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksLeapBackTest, "Cataclysm.SkillLooksShapes.ALeapThatMayGoBackShowsWhereToAndTheGroundItLeavesShowsAsTheSkills")

/** Savage Leap with a row that lets a second press go back within 6 seconds, and one that leaves ground where it lands. */
bool FCataclysmLooksLeapBackTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("War_Greataxe_Movement");
	Give(Answer, Row, {EMoment::Leave, EMoment::Arrive, EMoment::Mark, EMoment::Back}, ESize::Body);
	Give(Answer, Row, {EMoment::LeftBehind}, ESize::Radius);
	FUser User(World, TEXT("Greataxe"));
	UCataclysmMovementSkill* Skill = User.System ? Cast<UCataclysmMovementSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Savage Leap"), Skill))
	{
		return false;
	}
	Wears(User, {{UCataclysmMovementSkill::MovementReturnsWithinSecondsStat, 6.0f}, {UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 4.0f}});
	const FVector Start = User.Character->GetActorLocation();
	if (!TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(8.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.0f);
	if (!TestTrue(TEXT("set-up: it has landed and may go back"), Skill->bMayReturn))
	{
		return false;
	}
	const auto Marks = AskedAt(Answer, EMoment::Mark);
	if (TestEqual(TEXT("**WHERE IT MAY GO BACK TO IS MARKED**"), Marks.Num(), 1))
	{
		TestTrue(TEXT("where the leap began"), FVector::Dist2D(Marks[0].At, Start) < 1.0f);
	}
	const ACataclysmGroundZone* Ground = nullptr;
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		Ground = *It;
	}
	const auto Left = AskedAt(Answer, EMoment::LeftBehind);
	if (TestNotNull(TEXT("set-up: the row left ground"), Ground)
		&& TestEqual(TEXT("**THE GROUND IT LEFT IS SHOWN AS THE SKILL'S**"), Left.Num(), 1))
	{
		TestTrue(TEXT("where it lies"), FVector::Dist2D(Left[0].At, Ground->GetActorLocation()) < 1.0f);
		TestEqual(TEXT("as wide as it is"), Left[0].DrawnCm, Ground->RadiusCm, 0.1f);
	}
	const int32 Leaves = AskedAt(Answer, EMoment::Leave).Num();
	const int32 Landings = AskedAt(Answer, EMoment::Arrive).Num();
	TestEqual(TEXT("CONTROL: it has not gone back"), AskedAt(Answer, EMoment::Back).Num(), 0);
	Skill->LeapBack();
	const auto Backs = AskedAt(Answer, EMoment::Back);
	if (TestEqual(TEXT("**THE WAY BACK IS SEEN WHERE IT ENDS**"), Backs.Num(), 1))
	{
		TestTrue(TEXT("where the leap began"), FVector::Dist2D(Backs[0].At, Start) < 5.0f);
	}
	TestEqual(TEXT("and where it began"), AskedAt(Answer, EMoment::Leave).Num(), Leaves + 1);
	TestEqual(TEXT("and it is no landing, for it strikes nobody"), AskedAt(Answer, EMoment::Arrive).Num(), Landings);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksThrownStrikeTest, "Cataclysm.SkillLooksShapes.AStrikeThatIsThrownFliesAsItsSkillDoes")

/** One row throws the blow itself, 8 m. The other throws a blade at whoever stands beyond the swing's reach. */
bool FCataclysmLooksThrownStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Row = TEXT("War_Sword_Heavy");
	const auto Flights = [&](const TCHAR* Stat, float Metres)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, Row, {EMoment::Flight}, ESize::Body);
		FUser User(World, TEXT("Sword"));
		UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
		if (!TestTrue(TEXT("set-up: Rending Strike and an enemy beyond its reach"), Skill && EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f))))
		{
			return -1;
		}
		if (Stat)
		{
			Wears(User, {{Stat, Metres}});
		}
		if (!TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f))))
		{
			return -1;
		}
		CataclysmTestWorld::RunClock(World, 2.0f);
		return AskedAt(Answer, EMoment::Flight).Num();
	};
	TestEqual(TEXT("CONTROL: a swing throws nothing"), Flights(nullptr, 0.0f), 0);
	TestEqual(TEXT("**THE THROWN BLOW**"), Flights(UCataclysmStrikeSkill::StrikeThrownMetresStat, 8.0f), 1);
	TestEqual(TEXT("**THE BLADE THROWN BEYOND ITS REACH**"), Flights(UCataclysmStrikeSkill::StrikeThrowsBeyondReachMetresStat, 8.0f), 1);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAddedStepTest, "Cataclysm.SkillLooksShapes.AStepAnEnchantmentAddsAfterAKillLooksLikeItsSkillsOwn")

/** The Lunge enchantment's action, and the strike an aura's row makes at the most armoured enemy inside. */
bool FCataclysmLooksAddedStepTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Lunge = TEXT("War_Sword_Movement");
	const TCHAR* const Iron = TEXT("War_All_Aura");
	Give(Answer, Lunge, {EMoment::Way}, ESize::Length);
	Give(Answer, Lunge, {EMoment::Hit}, ESize::Body);
	Give(Answer, Iron, {EMoment::Hit}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	User.ForgetsItsWeaponsSkills();
	ACataclysmEnemyCharacter* Next = EnemyAt(World, FVector(8.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Lunge and an enemy"), User.System && User.Learn(Lunge) && Next))
	{
		return false;
	}
	const FVector Start = User.Character->GetActorLocation();
	const auto Kills = [&](const FGameplayTagContainer& Named)
	{
		FCataclysmPoolAction Action;
		Action.Event = FName(TEXT("kill"));
		Action.Pool = FName(UCataclysmAbilitySystemComponent::DashToStrongestAndStrikeAction);
		Action.Percent = 100.0f;
		Action.bDashToStrongestAndStrike = true;
		Action.TriggerKey = FName(TEXT("Lunge:kill"));
		Action.RequiredTags = Named;
		User.System->SetPoolActions({Action});
		User.Character->SetActorLocation(Start);
		Answer.Asked.Reset();
		const FGameplayTagContainer Killed(FGameplayTag::RequestGameplayTag(TEXT("Slot.Movement")));
		User.System->ActOnEvent(Action.Event, &Killed, 0.0f);
	};
	int32 Bursts = UCataclysmImpactEffect::TimesAsked;
	Kills(FGameplayTagContainer());
	TestEqual(TEXT("CONTROL: a row that names no slot shows nothing"), Answer.Asked.Num(), 0);
	TestTrue(TEXT("CONTROL: and yet it stepped"), FVector::Dist2D(User.Character->GetActorLocation(), Start) > M);
	TestEqual(TEXT("CONTROL: its blow shows the general burst"), UCataclysmImpactEffect::TimesAsked - Bursts, 1);
	Bursts = UCataclysmImpactEffect::TimesAsked;
	Kills(FGameplayTagContainer(FGameplayTag::RequestGameplayTag(TEXT("Slot.Movement"))));
	TestEqual(TEXT("**AND THE SKILL'S BLOW DOES NOT SHOW THAT BESIDES ITS OWN**"), UCataclysmImpactEffect::TimesAsked - Bursts, 0);
	const auto Ways = AskedOf(Answer, Lunge, EMoment::Way);
	if (TestEqual(TEXT("**THE STEP IS SEEN**"), Ways.Num(), 1))
	{
		TestTrue(TEXT("from where the user stood"), FVector::Dist2D(Ways[0].At, Start) < 1.0f);
		TestTrue(TEXT("to where it is"), FVector::Dist2D(Ways[0].Toward, User.Character->GetActorLocation()) < 1.0f);
	}
	const auto Hits = AskedOf(Answer, Lunge, EMoment::Hit);
	if (TestEqual(TEXT("**AND ITS BLOW**"), Hits.Num(), 1))
	{
		TestTrue(TEXT("on the one it went to"), Hits[0].Body.Get() == Next);
	}

	User.System->SetPoolActions({});
	Wears(User, {{UCataclysmAuraSkill::AuraStrikesMostArmouredPercentStat, 40.0f}});
	UCataclysmSkillTemplate* Aura = User.Learn(Iron);
	Answer.Asked.Reset();
	if (!TestTrue(TEXT("set-up: Blood and Iron is switched on"), Aura && User.UseAimedAt(*Aura, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 12.0f);
	const auto Struck = AskedOf(Answer, Iron, EMoment::Hit);
	if (TestTrue(TEXT("**THE STRIKE AT THE MOST ARMOURED IS SEEN**"), Struck.Num() >= 1))
	{
		TestTrue(TEXT("on that enemy"), Struck[0].Body.Get() == Next);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// THE DEMONIC AXE AND FIST, AND SEVEN ENCHANTMENTS OF THE OTHER THREE WEAPONS, 2026-12-23. These read the shipped table and give no rows.
// ---------------------------------------------------------------------------------------------------------------------------------

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksHeldRackTest, "Cataclysm.SkillLooksShapes.TheAxesOfAHeldRackBurnHotterTheLongerItIsHeldAndThoseOfAnOrdinaryOneDoNot")

bool FCataclysmLooksHeldRackTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bHeld : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const TCHAR* const Bill = TEXT("Demonic_Axe_Ultimate");
		FUser User(World, TEXT("Axe"));
		if (bHeld && User.System)
		{
			Wears(User, {{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, 3.0f}});
		}
		UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Bill) : nullptr;
		if (!TestTrue(TEXT("set-up: Butcher's Bill and an enemy"), Skill && EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f)))
			|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(6.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 3.0f);
		if (!TestTrue(TEXT("each axe has its tail of flame"), AskedOf(Answer, Bill, EMoment::Flight).Num() >= 5)
			|| !TestTrue(TEXT("set-up: and each was told how hot it is"), Answer.Strengths.Num() >= 5))
		{
			return false;
		}
		TestEqual(TEXT("the first as they are made"), Answer.Strengths[0], 0.0f, 0.001f);
		if (bHeld)
		{
			TestTrue(TEXT("**HELD, THE LAST BURNS HOTTER**"), Answer.Strengths.Last() > 0.15f);
		}
		else
		{
			TestEqual(TEXT("**THE LAST OF AN ORDINARY RACK AS THE FIRST**"), FMath::Max(Answer.Strengths), 0.0f, 0.001f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksRackBesideAnotherTest, "Cataclysm.SkillLooksShapes.ARackThrowsOnWithoutTakingTheBodyFromAnotherSkill")

/** Butcher's Bill keeps no other skill waiting, so one may be swinging as the next axe goes. */
bool FCataclysmLooksRackBesideAnotherTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FUser User(World, TEXT("Axe"));
	UCataclysmProjectileSkill* Rack = User.System ? Cast<UCataclysmProjectileSkill>(User.Learn(TEXT("Demonic_Axe_Ultimate"))) : nullptr;
	UCataclysmSkillTemplate* Other = Rack ? User.Learn(TEXT("Demonic_Axe_Heavy")) : nullptr;
	if (!TestTrue(TEXT("set-up: Butcher's Bill, Carom and an enemy"), Other && EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f)))
		|| !TestTrue(TEXT("set-up: the rack is thrown"), User.UseAimedAt(*Rack, FVector(6.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.6f);
	// UNTIL ITS FIRST SWING IS OVER, which is the rack's own; it throws for eight seconds.
	for (float Waited = 0.0f; Waited < 3.0f && User.System->AnotherSkillIsInUse(Other->GetCurrentAbilitySpecHandle()); Waited += 0.1f)
	{
		CataclysmTestWorld::RunClock(World, 0.1f);
	}
	TestTrue(TEXT("set-up: the rack still throws"), Rack->IsActive());
	TestTrue(TEXT("alone, the body is the rack's"), Rack->ItsBodyIsFree());
	User.System->NoteSkillUseBegan(Other->GetCurrentAbilitySpecHandle(), /*SwingSeconds=*/1.0f, /*bWholeRunBlocks=*/false);
	TestFalse(TEXT("**NOT WHILE ANOTHER SKILL SWINGS**"), Rack->ItsBodyIsFree());
	TestTrue(TEXT("which has the body to itself"), Other->ItsBodyIsFree());

	const FName Carom(TEXT("Demonic_Axe_Heavy"));
	const UAnimInstance* const Body = User.Character->GetMesh() ? User.Character->GetMesh()->GetAnimInstance() : nullptr;
	const int32 Before = Rack->ThrowsMade;
	if (!Body || !User.Character->PlaySkillMovement(Carom, ECataclysmMovementPart::Start))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Axe's clips or the Mannequin are not here"));
	}
	else
	{
		const UAnimMontage* const Swings = Body->GetCurrentActiveMontage();
		TestTrue(TEXT("set-up: another axe goes"), Rack->ThrowOne() && Rack->ThrowsMade > Before);
		TestTrue(TEXT("**AND THE SWING GOES ON**"), Swings && Body->GetCurrentActiveMontage() == Swings);
	}
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestTrue(TEXT("and once that is over the body throws again"), Rack->ItsBodyIsFree());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksEruptionsTest, "Cataclysm.SkillLooksShapes.EachEruptionIsTheSkillsSplashAndNotTheBurstBesides")

/** Blood Pyre, with the row that makes it erupt again where it landed. */
bool FCataclysmLooksEruptionsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Pyre = TEXT("Demonic_Fist_Special");
	FUser User(World, TEXT("Fist"));
	if (User.System)
	{
		Wears(User, {{UCataclysmProjectileSkill::ImpactEruptsAgainPercentStat, 50.0f}});
	}
	UCataclysmProjectileSkill* Skill = User.System ? Cast<UCataclysmProjectileSkill>(User.Learn(Pyre)) : nullptr;
	if (!TestTrue(TEXT("set-up: Blood Pyre is used"), Skill && User.UseAimedAt(*Skill, FVector(6.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const int32 Bursts = UCataclysmStrikeEffect::TimesAsked;
	// IT LEAVES THE HAND AS THE THROW GETS THERE, so the clock runs first.
	CataclysmTestWorld::RunClock(World, 1.5f);
	Fly(World, 2.0f);
	CataclysmTestWorld::RunClock(World, 3.0f);
	if (!TestTrue(TEXT("set-up: it erupted again"), Skill->EruptionsThisUse > 0))
	{
		return false;
	}
	TestEqual(TEXT("**A SPLASH AS IT LANDS AND ONE FOR EACH ERUPTION**"), AskedOf(Answer, Pyre, EMoment::Arrive).Num(), 1 + Skill->EruptionsThisUse);
	TestEqual(TEXT("**AND NOT ONE GENERAL BURST BESIDES**"), UCataclysmStrikeEffect::TimesAsked, Bursts);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAtAPlaceTest, "Cataclysm.SkillLooksShapes.AnAxeThrownAtAPlaceStrikesStoneAndOneThrownAtAnEnemyStrikesThat")

/** Emberhaul, with the row that lets it go to the aimed place, and an enemy in reach or none. */
bool FCataclysmLooksAtAPlaceTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bEnemy : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const TCHAR* const Haul = TEXT("Demonic_Axe_Movement");
		FUser User(World, TEXT("Axe"));
		if (User.System)
		{
			Wears(User, {{UCataclysmMovementSkill::MovementGoesToAimWithoutTargetStat, 1.0f}});
		}
		UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Haul) : nullptr;
		if (bEnemy)
		{
			EnemyAt(World, FVector(8.0f * M, 0.0f, 0.0f));
		}
		if (!TestTrue(TEXT("set-up: Emberhaul is used"), Skill && User.UseAimedAt(*Skill, FVector(8.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("the cord is seen once"), AskedOf(Answer, Haul, EMoment::Leave).Num(), 1);
		TestEqual(bEnemy ? TEXT("no stone beside an enemy") : TEXT("**STONE WHERE NOBODY STOOD**"), AskedOf(Answer, Haul, EMoment::AtAPlace).Num(), bEnemy ? 0 : 1);
		TestEqual(bEnemy ? TEXT("**THE ENEMY IS STRUCK**") : TEXT("and no wound"), AskedOf(Answer, Haul, EMoment::Hit).Num(), bEnemy ? 1 : 0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksCutTest, "Cataclysm.SkillLooksShapes.ABurningCutLiesWhereAnEnemyFellAndRunsIntoWhoWalksOverIt")

bool FCataclysmLooksCutTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Heats = TEXT("Demonic_Axe_Support");
	FUser User(World, TEXT("Axe"));
	if (User.System)
	{
		Wears(User, {{UCataclysmSelfBuffSkill::KillDropsACutSecondsStat, 5.0f}});
	}
	UCataclysmSelfBuffSkill* Skill = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Heats)) : nullptr;
	const ACataclysmEnemyCharacter* Fallen = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Butcher's Heat is used"), Skill && Fallen && User.UseAimedAt(*Skill, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	Skill->NoteKillOf(Fallen);
	const auto Lies = AskedOf(Answer, Heats, EMoment::LeftBehind);
	if (TestEqual(TEXT("**A CUT LIES THERE**"), Lies.Num(), 1))
	{
		TestTrue(TEXT("where the enemy fell"), FVector::Dist2D(Lies[0].At, Fallen->GetActorLocation()) < 1.0f);
		TestEqual(TEXT("smaller than its ring"), Lies[0].DrawnCm, UCataclysmSelfBuffSkill::CutDrawnCm, 0.1f);
	}
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("CONTROL: far from it nothing runs"), AskedOf(Answer, Heats, EMoment::Step).Num(), 0);
	User.Character->SetActorLocation(FVector(5.0f * M, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.5f);
	const auto Runs = AskedOf(Answer, Heats, EMoment::Step);
	if (TestEqual(TEXT("**AND RUNS INTO THE USER**"), Runs.Num(), 1))
	{
		TestTrue(TEXT("from the cut"), FVector::Dist2D(Runs[0].At, Fallen->GetActorLocation()) < 1.0f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSevenTest, "Cataclysm.SkillLooksShapes.EnchantmentsOfTheDaggerTheGreataxeAndTheWarhammerAreSeenAndNotWithoutThem")

/** Slipstream, Burning Wrath held, Molten Crush, Crater and Everywhere at Once: each once with its row and once without. */
bool FCataclysmLooksSevenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bRow : {false, true})
	{
		const int32 Seen = bRow ? 1 : 0;
		const auto With = [&](const TCHAR* Weapon, const TCHAR* Skill, const TCHAR* Stat, float Value, ECataclysmStatBucket Bucket, TFunctionRef<void(FUser&, UWorld*, UCataclysmSkillTemplate&)> Then,
							  EMoment Moment, const TCHAR* What, bool bAtLeast = false)
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			FUser User(World, Weapon);
			if (bRow && User.System)
			{
				FCataclysmStatModifier Worn;
				Worn.Bucket = Bucket;
				Worn.Source = ECataclysmModifierSource::Enchantment;
				Worn.Value = Value;
				TMap<FName, FCataclysmStatInputs> Lines;
				Lines.FindOrAdd(FName(Stat)).Modifiers.Add(Worn);
				User.System->SetStatInputs(MoveTemp(Lines));
			}
			UCataclysmSkillTemplate* Made = User.System ? User.Learn(Skill) : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("set-up: %s"), Skill), Made))
			{
				return;
			}
			Then(User, World, *Made);
			const int32 Found = AskedOf(Answer, Skill, Moment).Num();
			TestTrue(*FString::Printf(TEXT("**%s** %s: seen %d times"), What, bRow ? TEXT("with its row") : TEXT("without it"), Found),
					 bRow && bAtLeast ? Found >= 1 : Found == Seen);
		};
		const auto Use = [this](FUser& User, UWorld* World, UCataclysmSkillTemplate& Skill, const FVector& At, float Seconds)
		{
			TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(Skill, At));
			CataclysmTestWorld::RunClock(World, Seconds);
		};
		With(TEXT("Dagger"), TEXT("Demonic_Dagger_Support"), UCataclysmSelfBuffSkill::BuffRearHitsAfterMovingSecondsStat, 1.0f, ECataclysmStatBucket::Flat,
			 [&](FUser& User, UWorld* World, UCataclysmSkillTemplate& Skill)
			 {
				 Use(User, World, Skill, FVector(M, 0.0f, 0.0f), 1.0f);
				 User.System->NoteMovementSkillEnded();
			 }, EMoment::Arrive, TEXT("FLAMES OFF THE BODY AFTER A MOVEMENT SKILL"));
		With(TEXT("Greataxe"), TEXT("Demonic_Greataxe_Support"), UCataclysmSelfBuffSkill::BuffHeldAsAuraStat, 1.0f, ECataclysmStatBucket::Flat,
			 [&](FUser& User, UWorld* World, UCataclysmSkillTemplate& Skill) { Use(User, World, Skill, FVector(M, 0.0f, 0.0f), 1.0f); }, EMoment::HeldOn,
			 TEXT("FIRE ROUND WHO HOLDS BURNING WRATH"));
		With(TEXT("Warhammer"), TEXT("Demonic_Warhammer_Heavy"), UCataclysmSkillTemplate::KnockbackThrowsIntoOthersPercentStat, 50.0f, ECataclysmStatBucket::Flat,
			 [&](FUser& User, UWorld* World, UCataclysmSkillTemplate& Skill)
			 {
				 EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
				 EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
				 Use(User, World, Skill, FVector(2.0f * M, 0.0f, 0.0f), 2.0f);
			 }, EMoment::ThrownInto, TEXT("WHERE TWO THROWN ENEMIES MEET"), /*bAtLeast=*/true);
		// THE ENCHANTMENT'S ROW DOUBLES THE RANGE: from 9 metres to 18.
		With(TEXT("Warhammer"), TEXT("Demonic_Warhammer_Movement"), UCataclysmSkillTemplate::SkillRangeStat, 100.0f, ECataclysmStatBucket::Increased,
			 [&](FUser& User, UWorld* World, UCataclysmSkillTemplate& Skill) { Use(User, World, Skill, FVector(8.0f * M, 0.0f, 0.0f), 1.5f); }, EMoment::Carried,
			 TEXT("FIRE BEHIND THE LONG LEAP"));
		With(TEXT("Dagger"), TEXT("Demonic_Dagger_Ultimate"), UCataclysmMovementSkill::FlickerArrivesNearestAimStat, 1.0f, ECataclysmStatBucket::Flat,
			 [&](FUser& User, UWorld* World, UCataclysmSkillTemplate& Skill)
			 {
				 EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
				 EnemyAt(World, FVector(-6.0f * M, 0.0f, 0.0f));
				 Use(User, World, Skill, FVector(6.0f * M, 0.0f, 0.0f), 1.0f);
			 }, EMoment::Step, TEXT("A LINE TO WHERE THE PLAYER POINTS"), /*bAtLeast=*/true);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWoundedTest, "Cataclysm.SkillLooksShapes.ABlowThatGainsFromMissingHealthIsDrawnAsFullAsMuchIsMissing")

/** Searing Hook, unhurt and with a quarter of the health left. */
bool FCataclysmLooksWoundedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const float Left : {1.0f, 0.25f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const TCHAR* const Hook = TEXT("Demonic_Fist_Heavy");
		FUser User(World, TEXT("Fist"));
		UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Hook) : nullptr;
		if (!TestTrue(TEXT("set-up: Searing Hook and an enemy"), Skill && EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		const float Most = User.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		User.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Most * Left);
		TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(1.5f * M, 0.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 1.5f);
		const auto Ways = AskedOf(Answer, Hook, EMoment::Way);
		if (TestEqual(TEXT("its half circle, once"), Ways.Num(), 1))
		{
			// A LITTLE HEALTH COMES BACK during the swing.
			TestEqual(TEXT("**AS FULL AS THE HEALTH IS EMPTY**"), Ways[0].Strength, 1.0f - Left, 0.05f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWaveAloneTest, "Cataclysm.SkillLooksShapes.ARushSentAheadIsAWedgeThatFliesAloneAndARunOneBeforeTheBody")

bool FCataclysmLooksWaveAloneTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bSent : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const TCHAR* const Rush = TEXT("Demonic_Fist_Movement");
		FUser User(World, TEXT("Fist"));
		if (bSent && User.System)
		{
			Wears(User, {{UCataclysmMovementSkill::MovementSendsAWaveStat, 1.0f}});
		}
		UCataclysmMovementSkill* Skill = User.System ? Cast<UCataclysmMovementSkill>(User.Learn(Rush)) : nullptr;
		// SIDEWAYS, along the world's Y: along X a wedge that never turned would look right.
		if (!TestTrue(TEXT("set-up: Cinder Rush is used"), Skill && User.UseAimedAt(*Skill, FVector(0.0f, 10.0f * M, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 0.3f);
		for (const FCataclysmSkillVisuals::FAsked& Wedge : AskedOf(Answer, Rush, EMoment::Flight))
		{
			TestEqual(TEXT("**AND ITS POINT IS WHERE IT FLIES**"), Wedge.Yaw, 90.0f, 1.0f);
		}
		TestEqual(bSent ? TEXT("**THE WEDGE FLIES**") : TEXT("nothing flies"), AskedOf(Answer, Rush, EMoment::Flight).Num(), bSent ? 1 : 0);
		TestEqual(bSent ? TEXT("and none is before the body") : TEXT("**THE WEDGE IS BEFORE THE BODY**"), AskedOf(Answer, Rush, EMoment::Carried).Num(), bSent ? 0 : 1);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksLodgedTest, "Cataclysm.SkillLooksShapes.AWeaponInABodyHasItsStrikingPartThereAndItsGripOutside")

/** A weapon 80 cm long whose far end is at the mesh's +Z, thrown along X. */
bool FCataclysmLooksLodgedTest::RunTest(const FString&)
{
	const FBoxSphereBounds Bounds(FVector(0.0, 0.0, 40.0), FVector(15.0, 3.0, 40.0), 45.0);
	const FVector Where(100.0, 50.0, 120.0);
	// A CLEAVER IS AN AXE THOUGH ITS NAME DOES NOT END SO, a Maul a hammer, and a Kris a dagger.
	for (const TCHAR* const Base : {TEXT("Weapon_Axe"), TEXT("Weapon_Axe_Cleaver"), TEXT("Weapon_Warhammer_Maul"), TEXT("Weapon_Dagger"), TEXT("Weapon_Dagger_Kris")})
	{
		// WITHOUT A TABLE no row turns the grip, and the base's name alone says whether it has a point.
		const FTransform Sits = UCataclysmWeaponMeshes::LodgedFor(nullptr, FName(Base), Bounds, 1.5f, Where, FVector::ForwardVector);
		const FVector Strikes = Sits.TransformPosition(UCataclysmWeaponMeshes::StrikingPart(nullptr, FName(Base), Bounds));
		const FVector Grip = Sits.TransformPosition(FVector::ZeroVector);
		TestTrue(*FString::Printf(TEXT("%s: **what strikes is at the wound** (%s)"), Base, *Strikes.ToString()), Strikes.Equals(Where, 0.1));
		TestTrue(*FString::Printf(TEXT("%s: the grip is on the side it came from (%s)"), Base, *Grip.ToString()), Grip.X < Where.X - 20.0);
		TestTrue(*FString::Printf(TEXT("%s: at its own size"), Base), Sits.GetScale3D().Equals(FVector(1.5), 1.0e-4));
		TestEqual(*FString::Printf(TEXT("%s: an axe's haft hangs down and a blade's hilt stands up"), Base), Grip.Z > Where.Z, FCString::Strstr(Base, TEXT("Dagger")) != nullptr);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksStandsInTheFloorTest, "Cataclysm.SkillLooksShapes.AWeaponDrivenIntoTheFloorStandsOnItsStrikingEnd")

/**
 * The same weapon, driven into the floor by somebody who faces along X. Buried Fire's sword was placed with `LodgedFor` until 2026-12-30 and lay
 * 15 degrees below level: flat on the floor (the film of 2026-12-26).
 */
bool FCataclysmLooksStandsInTheFloorTest::RunTest(const FString&)
{
	const FBoxSphereBounds Bounds(FVector(0.0, 0.0, 40.0), FVector(15.0, 3.0, 40.0), 45.0);
	const FVector Where(100.0, 50.0, -18.0);
	const FName Base(TEXT("Weapon_Greatsword"));
	const FTransform Stands = UCataclysmWeaponMeshes::StandingInTheFloorFor(nullptr, Base, Bounds, 1.5f, Where, FVector::ForwardVector);
	const FVector Strikes = Stands.TransformPosition(UCataclysmWeaponMeshes::StrikingPart(nullptr, Base, Bounds));
	const FVector Grip = Stands.TransformPosition(FVector::ZeroVector);
	const double LongCm = FVector::Dist(Grip, Strikes);
	TestTrue(*FString::Printf(TEXT("**what strikes is where it was driven in** (%s)"), *Strikes.ToString()), Strikes.Equals(Where, 0.1));
	TestTrue(*FString::Printf(TEXT("**IT STANDS: its grip is nearly straight above** (%.1f of %.1f cm)"), Grip.Z - Where.Z, LongCm), Grip.Z - Where.Z > 0.95 * LongCm);
	TestTrue(*FString::Printf(TEXT("and leans back toward whoever drove it in (%s)"), *Grip.ToString()), Grip.X < Where.X - 0.1 * LongCm && Grip.X > Where.X - 0.35 * LongCm);
	TestTrue(TEXT("at its own size"), Stands.GetScale3D().Equals(FVector(1.5), 1.0e-4));
	// CONTROL: the pose for a body is not a standing one, which is why the floor has its own.
	const FTransform Lies = UCataclysmWeaponMeshes::LodgedFor(nullptr, Base, Bounds, 1.5f, Where, FVector::ForwardVector);
	TestTrue(TEXT("CONTROL: as in a body it would lie nearly level"), Lies.TransformPosition(FVector::ZeroVector).Z - Where.Z < 0.4 * LongCm);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// THE DEMONIC GREATSWORD AND SPEAR, 2026-12-23. These read the shipped table and give no rows.
// ---------------------------------------------------------------------------------------------------------------------------------

namespace CataclysmSkillLooksShapesTest
{
	/** A world, a user with this weapon who knows this one skill, and what was asked for. */
	struct FSkillInUse
	{
		FSkillInUse(const TCHAR* Weapon, const TCHAR* Skill, const TArray<TPair<const TCHAR*, float>>& Worn = {})
			: Answer(true), World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()), User(World, Weapon), Row(Skill)
		{
			if (User.System)
			{
				if (!Worn.IsEmpty())
				{
					Wears(User, Worn);
				}
				Its = User.Learn(Row);
			}
		}
		~FSkillInUse() { World->DestroyWorld(false); }
		TArray<FCataclysmSkillVisuals::FAsked> At(EMoment Moment) const { return AskedOf(Answer, Row, Moment); }

		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		UWorld* World;
		FUser User;
		FName Row;
		UCataclysmSkillTemplate* Its = nullptr;
	};
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksHeldSwingTest, "Cataclysm.SkillLooksShapes.AHeldSwingIsAsStrongAsItWasHeldLongAndCutsWhoStrikesIt")

/** Backswing goes from 191% to 382% over two seconds. */
bool FCataclysmLooksHeldSwingTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Greatsword"), TEXT("Demonic_Greatsword_Heavy"), {{UCataclysmStrikeSkill::HoldCutsMeleeAttackersPercentStat, 30.0f}});
	UCataclysmStrikeSkill* const Swing = Cast<UCataclysmStrikeSkill>(Scene.Its);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Backswing and an enemy"), Swing && Enemy)
		|| !TestTrue(TEXT("set-up: it is drawn back"), Scene.User.UseAimedAt(*Swing, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	if (!TestTrue(TEXT("set-up: what shows of the hold was told how full it is"), Scene.Answer.Strengths.Num() >= 2))
	{
		return false;
	}
	TestTrue(TEXT("**IT BEGINS LOW**"), Scene.Answer.Strengths[0] < 0.1f);
	const float Halfway = Scene.Answer.Strengths.Last();
	TestTrue(*FString::Printf(TEXT("**AND GROWS WHILE IT IS HELD** (%.2f)"), Halfway), Halfway > 0.2f && Halfway < 0.8f);
	TestEqual(TEXT("CONTROL: no arc yet"), Scene.At(EMoment::Way).Num(), 0);
	Swing->NoteBlowTakenWhileHolding(Enemy, /*bWasMelee=*/true);
	const auto Answers = Scene.At(EMoment::Answers);
	if (TestEqual(TEXT("**WHO STRIKES IT IS CUT, AND THAT IS SEEN**"), Answers.Num(), 1))
	{
		TestTrue(TEXT("toward that enemy"), FVector::Dist2D(Answers[0].Toward, Enemy->GetActorLocation()) < 1.0f);
	}
	CataclysmTestWorld::RunClock(Scene.World, 2.0f);
	const auto Ways = Scene.At(EMoment::Way);
	if (TestEqual(TEXT("then one arc"), Ways.Num(), 1))
	{
		TestEqual(TEXT("**AS STRONG AS A FULL HOLD**"), Ways[0].Strength, 1.0f, 0.01f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWholeCircleTest, "Cataclysm.SkillLooksShapes.TheWholeWeightFallsAsHalfACircleOrAsAWholeOne")

bool FCataclysmLooksWholeCircleTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	float HalfsStrength = -1.0f;
	for (const bool bWhole : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bWhole)
		{
			Worn.Add({UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 360.0f});
		}
		FSkillInUse Scene(TEXT("Greatsword"), TEXT("Demonic_Greatsword_Ultimate"), Worn);
		if (!TestTrue(TEXT("set-up: The Whole Weight is used"), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, FVector(3.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 3.5f);
		TestEqual(bWhole ? TEXT("no half") : TEXT("**HALF A CIRCLE**"), Scene.At(EMoment::Way).Num(), bWhole ? 0 : 1);
		const auto Wholes = Scene.At(EMoment::AllRound);
		if (!TestEqual(bWhole ? TEXT("**A WHOLE CIRCLE**") : TEXT("no whole"), Wholes.Num(), bWhole ? 1 : 0))
		{
			continue;
		}
		if (bWhole)
		{
			TestEqual(TEXT("**AS STRONG AS THE HALF ONE IS**"), Wholes[0].Strength, HalfsStrength, 0.01f);
		}
		else if (const auto Halves = Scene.At(EMoment::Way); !Halves.IsEmpty())
		{
			HalfsStrength = Halves[0].Strength;
			TestTrue(TEXT("and with no blow taken that is weak"), HalfsStrength < 0.5f);
		}
	}
	return true;
}

namespace CataclysmSkillLooksShapesTest
{
	/** "Pulling Buried Fire free throws the greatsword back to your hand through every enemy between, at the eruption's damage." */
	const TCHAR* const ThrowsItBack = TEXT("Positive_Pulling_Buried_Fire_free_throws_the_greatsword_b");
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksBuriedFireTest, "Cataclysm.SkillLooksShapes.APlantedSwordsFireGrowsAndItsColumnIsAsStrongAsItStoodLong")

bool FCataclysmLooksBuriedFireTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bCalledBack : {false, true})
	{
		FSkillInUse Scene(TEXT("Greatsword"), TEXT("Demonic_Greatsword_Special"));
		if (bCalledBack)
		{
			TestTrue(TEXT("set-up: the sword has the row"), CarriesOnItsWeapon(Scene.User, TEXT("Greatsword"), ThrowsItBack));
			Scene.Its = Scene.User.System ? Scene.User.Learn(Scene.Row) : nullptr;
		}
		UCataclysmStrikeSkill* const Buried = Cast<UCataclysmStrikeSkill>(Scene.Its);
		if (!TestTrue(TEXT("set-up: Buried Fire is used"), Buried && Scene.User.UseAimedAt(*Buried, FVector(3.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		TestEqual(TEXT("**FIRE STANDS ROUND THE SWORD**"), Scene.At(EMoment::Open).Num(), 1);
		const ACataclysmPlantedWeapon* const Sword = ACataclysmPlantedWeapon::HeldBy(Scene.User.Character);
		if (!TestNotNull(TEXT("set-up: the sword stands"), Sword))
		{
			return false;
		}
		// THE CRACKS IT STANDS AMONG "brighten every second" (the approved line). Until 2026-12-30 they glowed as they opened and never changed.
		const ACataclysmGroundZone* const Burns = Sword->Fire.Get();
		const ACataclysmGroundLook* const Cracks = Burns && Burns->LooksUnderIt.Num() > 0 ? Burns->LooksUnderIt[0].Get() : nullptr;
		if (!TestNotNull(TEXT("set-up: cracks lie under the sword"), Cracks))
		{
			return false;
		}
		const float GlowedFirst = Cracks->GlowsAs();
		TestTrue(TEXT("the cracks begin dim"), GlowedFirst < 0.25f);
		CataclysmTestWorld::RunClock(Scene.World, 5.0f);
		const float Stood = Sword->SecondsPlanted() / 10.0f;
		TestEqual(TEXT("**AS HOT AS IT STOOD LONG**"), Scene.Answer.Strengths.Last(), Stood, 0.11f);
		TestTrue(TEXT("**THE CRACKS ARE BRIGHTER FIVE SECONDS LATER**"), Cracks->GlowsAs() > GlowedFirst + 0.3f);
		TestEqual(TEXT("as bright as the sword stood long"), Cracks->GlowsAs(), Stood, 0.11f);
		const FVector Where = Sword->GetActorLocation();
		Scene.User.Character->SetActorLocation(FVector(-6.0f * M, 0.0f, Scene.User.Character->GetActorLocation().Z));
		Buried->PullTheWeaponFree();
		const auto Columns = Scene.At(EMoment::Arrive);
		if (TestEqual(TEXT("**THE COLUMN RISES**"), Columns.Num(), 1))
		{
			TestTrue(TEXT("where the sword stood"), FVector::Dist2D(Columns[0].At, Where) < 1.0f);
			TestEqual(TEXT("**AS STRONG AS THAT**"), Columns[0].Strength, Stood, 0.11f);
		}
		const auto Ways = Scene.At(EMoment::Way);
		if (TestEqual(bCalledBack ? TEXT("**IT FLIES BACK TO THE HAND**") : TEXT("CONTROL: nothing flies back"), Ways.Num(), bCalledBack ? 1 : 0)
			&& bCalledBack)
		{
			TestTrue(TEXT("to where the user is"), FVector::Dist2D(Ways[0].Toward, Scene.User.Character->GetActorLocation()) < 1.0f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksRecallOnTheSpotTest, "Cataclysm.SkillLooksShapes.ASwordCalledBackWhereItStoodDrawsNoWay")

bool FCataclysmLooksRecallOnTheSpotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Greatsword"), TEXT("Demonic_Greatsword_Special"));
	TestTrue(TEXT("set-up: the sword has the row"), CarriesOnItsWeapon(Scene.User, TEXT("Greatsword"), ThrowsItBack));
	Scene.Its = Scene.User.System ? Scene.User.Learn(Scene.Row) : nullptr;
	UCataclysmStrikeSkill* const Buried = Cast<UCataclysmStrikeSkill>(Scene.Its);
	if (!TestTrue(TEXT("set-up: Buried Fire is used"), Buried && Scene.User.UseAimedAt(*Buried, FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 3.0f);
	const ACataclysmPlantedWeapon* const Sword = ACataclysmPlantedWeapon::HeldBy(Scene.User.Character);
	if (!TestNotNull(TEXT("set-up: the sword stands"), Sword))
	{
		return false;
	}
	const FVector Where = Sword->GetActorLocation();
	Scene.User.Character->SetActorLocation(FVector(Where.X + 10.0, Where.Y, Scene.User.Character->GetActorLocation().Z));
	Buried->PullTheWeaponFree();
	TestEqual(TEXT("CONTROL: the column rises"), Scene.At(EMoment::Arrive).Num(), 1);
	TestEqual(TEXT("**AND NO WAY IS DRAWN**"), Scene.At(EMoment::Way).Num(), 0);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksInexorableTest, "Cataclysm.SkillLooksShapes.InexorablesWallBeginsWithoutStrengthAndGrowsWithTheWay")

bool FCataclysmLooksInexorableTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Greatsword"), TEXT("Demonic_Greatsword_Movement"));
	if (!TestTrue(TEXT("set-up: Inexorable is used"), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, FVector(10.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const auto Walls = Scene.At(EMoment::Carried);
	if (TestEqual(TEXT("a wall is carried"), Walls.Num(), 1))
	{
		TestEqual(TEXT("**ITS FIRST PICTURE HAS NO STRENGTH**"), Walls[0].Strength, 0.0f, 0.01f);
	}
	return true;
}

namespace CataclysmSkillLooksShapesTest
{
	/** Clips that are in git, in the places of Nail Down's own. */
	TArray<FCataclysmSkillMovement> NailDownsMovements()
	{
		using EPart = ECataclysmMovementPart;
		const TCHAR* const Turn = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Turn.PM_Own_Dagger_Turn");
		const TCHAR* const Stab = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Dagger_Stab.PM_Own_Dagger_Stab");
		TArray<FCataclysmSkillMovement> Rows;
		for (const FCataclysmSkillMovement& Row : FCataclysmSkillMovements::Table())
		{
			if (FString(Row.SkillRow) == TEXT("Demonic_Spear_Movement"))
			{
				Rows.Add({TEXT("Demonic_Spear_Movement"), Row.Part, Row.Part == EPart::Held ? Turn : Stab, ECataclysmBladeGoes::NotAcross, 0.0f, 0.0f,
						  ECataclysmMovementHand::Both});
			}
		}
		return Rows;
	}
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksNailDownTest, "Cataclysm.SkillLooksShapes.NailDownIsRunAndVaultsOnlyWithItsEnchantment")

bool FCataclysmLooksNailDownTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	using EPart = ECataclysmMovementPart;
	const FName Row(TEXT("Demonic_Spear_Movement"));
	for (const bool bVaults : {false, true})
	{
		FCataclysmSkillMovements::FScopedTestRows Movements(NailDownsMovements());
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bVaults)
		{
			Worn.Add({TEXT("shape_mode_leap"), 1.0f});
		}
		FSkillInUse Scene(TEXT("Spear"), *Row.ToString(), Worn);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(6.0f * M, 0.0f, 0.0f));
		const auto PartNow = [&Scene]()
		{
			const FCataclysmSkillMovement* const Now = Scene.User.Character->LastMovementBegun();
			return Now ? static_cast<int32>(Now->Part) : -1;
		};
		if (!TestTrue(TEXT("set-up: Nail Down and an enemy"), Scene.Its && Enemy)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 0.1f);
		TestEqual(bVaults ? TEXT("**WITH ITS ENCHANTMENT IT VAULTS**") : TEXT("**IT SETS OFF AT A RUN**"), PartNow(),
				  static_cast<int32>(bVaults ? EPart::Air : EPart::SetsOff));
		TestEqual(bVaults ? TEXT("and runs nowhere") : TEXT("**AND RUNS**"), Scene.User.Character->HeldInTheMovementOf() == Row, !bVaults);
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestEqual(TEXT("**AND STABS DOWN AT THE END**"), PartNow(), static_cast<int32>(EPart::End));
		TestTrue(TEXT("no longer running"), Scene.User.Character->HeldInTheMovementOf().IsNone());
		if (!bVaults)
		{
			// THE ENEMY STOOD AT SIX METRES and is carried to the end of a run of twelve.
			TestTrue(*FString::Printf(TEXT("set-up: the enemy was carried on (now at %.0f cm)"), Enemy->GetActorLocation().X),
					 Enemy->GetActorLocation().X > 9.0f * M);
			const auto Blows = Scene.At(EMoment::Hit);
			if (TestTrue(TEXT("**THE BLOW IS SEEN ON IT**, once"), Blows.Num() == 1 && Blows[0].Body.Get() == Enemy))
			{
				TestTrue(TEXT("**WHERE IT IS NAILED DOWN**, at the end of the run"), FVector::Dist2D(Blows[0].At, Enemy->GetActorLocation()) < 0.5f * M);
			}
			const auto Pins = Scene.At(EMoment::Pinned);
			if (TestTrue(TEXT("**AND THE SPEAR IN IT**"), Pins.Num() > 0))
			{
				TestTrue(TEXT("**WHERE THE RUN ENDS**, on that enemy"), Pins[0].Body.Get() == Enemy && Pins[0].At.X > 9.0f * M);
			}
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksNailDownCarriesTest, "Cataclysm.SkillLooksShapes.WhomNailDownAndCavalryChargeCarryHangsOnTheSpearUntilTheRunEnds")

/** Runs of 12 m and 8 m. HALF WAY THROUGH THE RUN the body is seen ahead of the runner, and the rules have it where it stood. At the end it lies ahead of the
 * runner. ONE THAT EVADES is caught as well, is struck by nothing seen and moved by nothing, and slides back to where it stands. CONTROL: a Boss stays. */
bool FCataclysmLooksNailDownCarriesTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	struct FCase
	{
		const TCHAR* Row;
		float EnemyAtM, AimedAtM, CarriedAtLeastM;
		bool bBoss, bEvades;
	};
	const FCase Cases[] = {{TEXT("Demonic_Spear_Movement"), 4.0f, 4.0f, 5.0f, false, false},
						   {TEXT("Demonic_Spear_Movement"), 4.0f, 4.0f, 0.0f, true, false},
						   {TEXT("Demonic_Spear_Movement"), 4.0f, 4.0f, 5.0f, false, true},
						   {TEXT("War_Spear_Movement"), 3.0f, 8.0f, 3.0f, false, false},
						   {TEXT("War_Spear_Movement"), 3.0f, 8.0f, 0.0f, true, false},
						   {TEXT("War_Spear_Movement"), 3.0f, 8.0f, 3.0f, false, true}};
	for (const FCase& Case : Cases)
	{
		const bool bBoss = Case.bBoss;
		const CataclysmTestWorld::FScopedEvasionRoll Rolls(Case.bEvades ? 0.0f : 99.9f);
		FSkillInUse Scene(TEXT("Spear"), Case.Row);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(Case.EnemyAtM * M, 0.0f, 0.0f));
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s and an enemy"), Case.Row), Scene.Its && Enemy))
		{
			return false;
		}
		if (bBoss)
		{
			Enemy->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
		}
		if (Case.bEvades && !TestTrue(TEXT("set-up: it evades"), CataclysmTestLooks::MakeItEvade(Enemy)))
		{
			return false;
		}
		const FVector Stood = Enemy->GetActorLocation();
		if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, FVector(Case.AimedAtM * M, 0.0f, Stood.Z))))
		{
			return false;
		}
		// THE RUN TAKES 0.3 s OR SO: look until the runner is past where the enemy stood and not yet there.
		bool bSeenOnTheWay = false;
		double Farthest = 0.0;
		for (int32 Step = 0; Step < 40 && Scene.Its->IsActive(); ++Step)
		{
			CataclysmTestWorld::RunClock(Scene.World, 0.02f, 0.02f);
			const double Seen = FCataclysmBodySlide::SeenAt(*Enemy).X;
			// THE CLOCK RUNS TIMERS ONLY, and a player's body is moved in the player's own tick.
			ACataclysmPlayerCharacter* const Runner = Scene.User.Character;
			Runner->Tick(0.02f);
			const double RunnerSeen = Runner->GetMesh()->GetComponentLocation().X;
			if (FVector::Dist(Enemy->GetActorLocation(), Stood) < 1.0)
			{
				Farthest = FMath::Max(Farthest, Seen - Stood.X);
				TestEqual(TEXT("**WHILE IT ONLY HANGS NO BLOW IS SEEN**"), Scene.Its->IsActive() ? Scene.At(EMoment::Hit).Num() : 0, 0);
				bSeenOnTheWay |= Seen > Stood.X + 1.5 * M && Seen < Stood.X + (Case.CarriedAtLeastM + 1.5) * M && Seen > RunnerSeen + 0.5 * M && Seen < RunnerSeen + 2.5 * M;
			}
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f, 0.025f);
		TestEqual(*FString::Printf(TEXT("%s: %s (it was seen %.0f cm from its place)"), Case.Row,
								   bBoss ? TEXT("CONTROL: a Boss hangs on no spear") : TEXT("**ON THE WAY IT HANGS AHEAD OF THE RUNNER**"), Farthest),
				  bSeenOnTheWay, !bBoss);
		const auto Hits = Scene.At(EMoment::Hit);
		if (Case.bEvades)
		{
			TestTrue(TEXT("**EVADED, IT IS NOT MOVED**"), FVector::Dist(Enemy->GetActorLocation(), Stood) < 1.0);
			TestEqual(TEXT("**AND NO BLOW IS SEEN**"), Hits.Num(), 0);
		}
		else if (!bBoss)
		{
			const FVector Lies = Enemy->GetActorLocation();
			TestTrue(TEXT("the rules carried it"), Lies.X > Stood.X + Case.CarriedAtLeastM * M);
			const double AheadCm = Lies.X - Scene.User.Character->GetActorLocation().X;
			TestTrue(*FString::Printf(TEXT("**AND LAID IT AHEAD OF THE RUNNER** (%.0f cm)"), AheadCm), AheadCm > 0.6 * M && AheadCm < 1.6 * M);
			TestTrue(TEXT("**WHO HAS NOT TURNED ROUND**"), Scene.User.Character->GetActorForwardVector().X > 0.9);
			// WHAT IS SEEN OF THE BLOW, for a skill whose own effects are made: ONE EFFECT ON THE BODY. WHAT ELSE THAT BLOW SHOWS IS NO SECOND BLOW. Cavalry
			// Charge breaks the stone under whom it slams down (`FCataclysmWarSpearLooks`), a look that is no effect and is asked for with the same blow.
			// Until 2026-12-30 this counted every look of the moment, and found two where one blow had also broken the floor.
			const auto Effects = Hits.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path != nullptr; });
			TestTrue(TEXT("**STRUCK WHERE IT LIES, ONCE**"),
					 FCataclysmSkillVisuals::HasFor(Scene.Row, EMoment::Hit) ? Effects.Num() == 1 && FVector::Dist2D(Effects[0].At, Lies) < 0.5f * M : Hits.IsEmpty());
			TestFalse(TEXT("and whatever else that blow shows is on the same body, where it lies"),
					  Hits.ContainsByPredicate([Enemy, &Lies](const FCataclysmSkillVisuals::FAsked& One)
					  {
						  return One.Body.Get() != Enemy || FVector::Dist2D(One.At, Lies) >= 0.5f * M;
					  }));
		}
		TestTrue(TEXT("**AND AT THE END IT IS SEEN WHERE IT IS**"), FCataclysmBodySlide::OffsetNow(Enemy).IsNearlyZero(0.1) && !FCataclysmBodySlide::HangsOnASpear(Enemy));
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksFlashpointGoesOnTest, "Cataclysm.SkillLooksShapes.FlashpointGoingOnIsSeenAsItsFirstDashIs")

/** "Flashpoint carries on through enemies to the next burning enemy": one 4 m ahead, the next 4 m to the side of that one. CONTROL: without the row, one. */
bool FCataclysmLooksFlashpointGoesOnTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bGoesOn : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bGoesOn)
		{
			Worn = {{UCataclysmMovementSkill::MovementLeapChainReachMetresStat, 8.0f}, {UCataclysmMovementSkill::MovementLeapChainLeapsStat, 1.0f}};
		}
		FSkillInUse Scene(TEXT("Sword"), TEXT("Demonic_Sword_Movement"), Worn);
		ACataclysmEnemyCharacter* const First = EnemyAt(Scene.World, FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Next = EnemyAt(Scene.World, FVector(4.0f * M, 4.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: Flashpoint and two enemies"), Scene.Its && First && Next))
		{
			return false;
		}
		for (ACataclysmEnemyCharacter* const One : {First, Next})
		{
			TestTrue(TEXT("set-up: it burns"), UCataclysmSkillEffects::ApplyBurn(Scene.User.Character, One, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true));
		}
		if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, First->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 2.0f);
		const int32 Dashes = bGoesOn ? 2 : 1;
		const auto Ways = Scene.At(EMoment::Way);
		const auto Arrivals = Scene.At(EMoment::Arrive);
		TestEqual(bGoesOn ? TEXT("**EACH DASH HAS ITS STREAK**") : TEXT("CONTROL: one dash, one streak"), Ways.Num(), Dashes);
		TestEqual(bGoesOn ? TEXT("**AND ITS OWN BURST**") : TEXT("CONTROL: one burst"), Arrivals.Num(), Dashes);
		TestTrue(TEXT("whom it strikes shows it"), Scene.At(EMoment::Hit).Num() >= Dashes);
		if (bGoesOn && Ways.Num() == 2 && Arrivals.Num() == 2)
		{
			TestTrue(TEXT("the second goes to the second enemy"), FVector::Dist2D(Arrivals[1].At, Next->GetActorLocation()) < 2.0f * M);
			TestTrue(TEXT("from where the first ended"), FVector::Dist2D(Ways[1].At, Arrivals[0].At) < 50.0f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSkewersPatchTest, "Cataclysm.SkillLooksShapes.SkewersPatchBurnsWithItsSpearSlantingTheWayItFlew")

bool FCataclysmLooksSkewersPatchTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Spear"), TEXT("Demonic_Spear_Special"), {{UCataclysmDamageCalculation::ZoneAtImpactSecondsStat, 4.0f}});
	if (!TestTrue(TEXT("set-up: Skewer is thrown"), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, FVector(12.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	// THE USER WALKS AWAY WHILE IT FLIES, so the way from the user is not the way it flew.
	Scene.User.Character->SetActorLocation(FVector(0.0f, 9.0f * M, Scene.User.Character->GetActorLocation().Z));
	Fly(Scene.World, 3.0f);
	const auto Left = Scene.At(EMoment::LeftBehind);
	const FCataclysmSkillVisuals::FAsked* const Fire = Left.FindByPredicate([](const auto& One) { return One.Path != nullptr; });
	const FCataclysmSkillVisuals::FAsked* const Spear = Left.FindByPredicate([](const auto& One) { return One.Path == nullptr; });
	if (TestTrue(TEXT("**THE FIRE IS SEEN, AND THE SPEAR IN IT**"), Fire && Spear))
	{
		TestEqual(TEXT("**AS WIDE AS THE PATCH**"), Fire->DrawnCm, 150.0f, 1.0f);
		TestTrue(TEXT("the spear stands in its middle"), FVector::Dist2D(Fire->At, Spear->At) < 1.0f);
		TestTrue(TEXT("**AND LEANS THE WAY IT FLEW**"), (Spear->Toward - Spear->At).GetSafeNormal2D().X > 0.98);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksUnbrokenTest, "Cataclysm.SkillLooksShapes.UnbrokenShattersAtItsEndAndItsLeapIsSeen")

bool FCataclysmLooksUnbrokenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bLeaps : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bLeaps)
		{
			Worn.Add({UCataclysmSelfBuffSkill::BuffLeapsMetresStat, 8.0f});
		}
		// SOMETHING STANDS IN FOR THE STONE, or nothing would be left to shatter: a test makes no look of the game's own.
		Signs = FSigns();
		WornAt = {{FName(TEXT("Demonic_Greatsword_Support")), EMoment::While}};
		ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
		FSkillInUse Scene(TEXT("Greatsword"), TEXT("Demonic_Greatsword_Support"), Worn);
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
		if (!TestTrue(TEXT("set-up: Unbroken is used"), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, FVector(6.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		// TWO: the stone itself, and the embers, grit and light that come off it.
		TestEqual(TEXT("**STONE IS ON THE LEGS, and what comes off it is seen with it**"), Scene.At(EMoment::While).Num(), 2);
		TestEqual(bLeaps ? TEXT("**THE LEAP IS SEEN**") : TEXT("CONTROL: no leap"), Scene.At(EMoment::Step).Num(), bLeaps ? 1 : 0);
		TestEqual(TEXT("CONTROL: nothing shatters yet"), Scene.At(EMoment::Finish).Num(), 0);
		if (!bLeaps && TestTrue(TEXT("set-up: the stone was told how high it is"), !Scene.Answer.Strengths.IsEmpty()))
		{
			// 12.5% OF 50% AFTER ONE SECOND.
			const float Grown = Scene.Answer.Strengths.Last();
			TestTrue(*FString::Printf(TEXT("**IT GROWS AS THE BONUS DOES** (%.2f)"), Grown), Grown > 0.15f && Grown < 0.35f);
			Scene.User.Character->GetCharacterMovement()->Velocity = FVector(300.0f, 0.0f, 0.0f);
			Cast<UCataclysmSelfBuffSkill>(Scene.Its)->StandingBeat();
			TestTrue(TEXT("**AND IS LOWER AS SOON AS ITS HOLDER WALKS**"), Scene.Answer.Strengths.Last() < Grown);
			Scene.User.Character->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
		CataclysmTestWorld::RunClock(Scene.World, 11.0f);
		const auto Ends = Scene.At(EMoment::Finish);
		if (TestEqual(TEXT("**WHAT IS LEFT SHATTERS AT THE END**"), Ends.Num(), 1))
		{
			TestTrue(TEXT("no stronger than all of it"), Ends[0].Strength <= 1.0f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksImpaleTest, "Cataclysm.SkillLooksShapes.TheSpearIsSeenInWhomItPinsAndBurstsOutOfOnePinnedAlready")

bool FCataclysmLooksImpaleTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Spear"), TEXT("Demonic_Spear_Heavy"), {{UCataclysmStrikeSkill::StrikeTearsOutOfPinnedPercentStat, 200.0f}});
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(2.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Impale and an enemy"), Scene.Its && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 2.0f);
	const auto Pinned = Scene.At(EMoment::Pinned);
	// ITS FIRE AND THE SPEAR ITSELF, which is a model and no effect.
	if (TestEqual(TEXT("**THE SPEAR AND ITS FIRE ARE IN THE ENEMY**"), Pinned.Num(), 2))
	{
		TestTrue(TEXT("in that one"), Pinned[0].Body.Get() == Enemy);
	}
	TestEqual(TEXT("CONTROL: it was not torn out"), Scene.At(EMoment::Rupture).Num(), 0);
	if (!TestTrue(TEXT("set-up: it is held"), UCataclysmSkillEffects::IsPinned(Enemy))
		|| !TestTrue(TEXT("set-up: and struck again"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	const auto Bursts = Scene.At(EMoment::Rupture);
	if (TestEqual(TEXT("**TORN OUT, IT BURSTS TO ALL SIDES**"), Bursts.Num(), 1))
	{
		TestTrue(*FString::Printf(TEXT("as far as it strikes (%.0f cm)"), Bursts[0].DrawnCm), Bursts[0].DrawnCm >= 290.0f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSkewerTest, "Cataclysm.SkillLooksShapes.OneBarHoldsALineRunThroughAndTheTailGrowsOnlyWhereItsBlowDoes")

bool FCataclysmLooksSkewerTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bGrows : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bGrows)
		{
			Worn.Add({UCataclysmProjectileSkill::ProjectileMoreDamagePerEnemyPiercedStat, 20.0f});
		}
		FSkillInUse Scene(TEXT("Spear"), TEXT("Demonic_Spear_Special"), Worn);
		ACataclysmEnemyCharacter* const First = EnemyAt(Scene.World, FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Second = EnemyAt(Scene.World, FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Skewer and two enemies"), Scene.Its && First && Second)
			|| !TestTrue(TEXT("set-up: it is thrown"), Scene.User.UseAimedAt(*Scene.Its, FVector(12.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestEqual(TEXT("**IT BURNS AS IT FLIES**"), Scene.At(EMoment::Flight).Num(), 1);
		Fly(Scene.World, 2.0f);
		const auto Bars = Scene.At(EMoment::HeldLine);
		if (TestEqual(TEXT("**ONE BAR HOLDS THEM**"), Bars.Num(), 1))
		{
			TestTrue(TEXT("from one of them to the other"), FMath::IsNearlyEqual(FVector::Dist2D(Bars[0].At, Bars[0].Toward),
				FVector::Dist2D(First->GetActorLocation(), Second->GetActorLocation()), 5.0));
		}
		const float Strongest = Scene.Answer.Strengths.IsEmpty() ? 0.0f : FMath::Max(Scene.Answer.Strengths);
		TestEqual(bGrows ? TEXT("**ITS TAIL GROWS WITH EACH**") : TEXT("CONTROL: its tail stays"), Strongest > 0.05f, bGrows);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksThicketTest, "Cataclysm.SkillLooksShapes.AThicketBreaksOutRoundItsUserOrAlongALine")

bool FCataclysmLooksThicketTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bLine : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bLine)
		{
			Worn.Add({UCataclysmStrikeSkill::TerrainThicketLineMetresStat, 30.0f});
		}
		FSkillInUse Scene(TEXT("Spear"), TEXT("Demonic_Spear_Ultimate"), Worn);
		if (!TestTrue(TEXT("set-up: Thicket is used"), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, FVector(3.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 2.0f);
		TestEqual(bLine ? TEXT("no circle") : TEXT("**ROUND THE USER**"), Scene.At(EMoment::Ground).Num(), bLine ? 0 : 1);
		const auto Lines = Scene.At(EMoment::LineAhead);
		if (TestEqual(bLine ? TEXT("**ALONG A LINE**") : TEXT("no line"), Lines.Num(), bLine ? 1 : 0) && bLine)
		{
			TestEqual(TEXT("as long as it stands"), FVector::Dist2D(Lines[0].At, Lines[0].Toward), 2600.0, 60.0);
		}
		TestEqual(TEXT("**AND THE SPEARS STAND**"), Scene.At(EMoment::Open).Num(), 1);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksHeldFastTest, "Cataclysm.SkillLooksShapes.HeldFastShowsItsSpearheadOverThePinnedAloneAndDemonicMadnessIsSeen")

bool FCataclysmLooksHeldFastTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Spear"), TEXT("Demonic_Spear_Support"));
	ACataclysmEnemyCharacter* const Nailed = EnemyAt(Scene.World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Free = EnemyAt(Scene.World, FVector(0.0f, 5.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: Held Fast and two enemies"), Scene.Its && Nailed && Free)
		|| !TestTrue(TEXT("set-up: one is nailed down"), UCataclysmSkillEffects::ApplyPin(Scene.User.Character, Nailed, 8.0f))
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Nailed->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 3.5f);
	const auto Heads = Scene.At(EMoment::Pinned);
	TestTrue(*FString::Printf(TEXT("**A SPEARHEAD OVER THE PINNED ONE, EACH SECOND** (%d)"), Heads.Num()), Heads.Num() >= 2);
	TestFalse(TEXT("**AND NONE OVER THE OTHER**"), Heads.ContainsByPredicate([Free](const auto& One) { return One.Body.Get() == Free; }));

	const FName Any(TEXT("Demonic_AnyStrike"));
	FCataclysmSkillVisuals::BeginOnTheMad(*Scene.User.Character, *Free, TEXT("Void_Wand_Heavy"));
	TestEqual(TEXT("CONTROL: madness of another damage type shows none of this"), AskedOf(Scene.Answer, Any, EMoment::Mad).Num(), 0);
	{
		// BY THE ONE WAY EVERY MADNESS TAKES, so that nobody can leave the look out of it.
		const FCataclysmMadnessCause Because(TEXT("Demonic_Spear_Heavy"));
		TestTrue(TEXT("set-up: it goes mad"), UCataclysmSkillEffects::ApplyNamedEffect(Scene.User.Character, Free, UCataclysmTeams::MadnessTag(), 4.0f, 0.0f,
																						NAME_None));
	}
	const auto Mad = AskedOf(Scene.Answer, Any, EMoment::Mad);
	if (TestEqual(TEXT("**DEMONIC MADNESS IS SEEN**"), Mad.Num(), 1))
	{
		TestTrue(TEXT("on the mad one"), Mad[0].Body.Get() == Free);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksModelPlacesTest, "Cataclysm.SkillLooksShapes.AWoodOfSpearsLeavesRoomForItsUserAndStoneGrowsPlateByPlate")

bool FCataclysmLooksModelPlacesTest::RunTest(const FString&)
{
	const TArray<FVector2D> Places = ACataclysmSkillModel::PlacesInACircle(1200.0f);
	TestEqual(TEXT("**FORTY SPEARS IN TWELVE METRES**"), Places.Num(), ACataclysmSkillModel::MostInAWood);
	for (const FVector2D& One : Places)
	{
		TestTrue(TEXT("none in the user, and none outside"), One.Size() >= 160.0 && One.Size() <= 1200.0);
	}
	TestTrue(TEXT("a small wood has fewer, and still a wood"), ACataclysmSkillModel::PlacesInACircle(300.0f).Num() < 20
			 && ACataclysmSkillModel::PlacesInACircle(300.0f).Num() >= 8);
	TestEqual(TEXT("no strength, no stone"), ACataclysmSkillModel::PlatesAt(0.0f), 0);
	TestEqual(TEXT("a little, one plate"), ACataclysmSkillModel::PlatesAt(0.02f), 1);
	TestEqual(TEXT("half, half of them"), ACataclysmSkillModel::PlatesAt(0.5f), ACataclysmSkillModel::MostPlates / 2);
	TestEqual(TEXT("all of it, all of them"), ACataclysmSkillModel::PlatesAt(1.0f), ACataclysmSkillModel::MostPlates);
	TestTrue(TEXT("**FOURTEEN TO EIGHTEEN PLATES A LEG**"), ACataclysmSkillModel::MostPlates / 2 >= 14 && ACataclysmSkillModel::MostPlates / 2 <= 18);
	TestEqual(TEXT("in four steps, one for each second stood"), ACataclysmSkillModel::PlatesInARing * 4, ACataclysmSkillModel::MostPlates);
	// A CRUST AND NOT A FEW SLABS: until 2026-12-30 sixteen plates of 36 to 62 cm, which were one or two black plates before one leg.
	const TArray<FVector> Plates = ACataclysmSkillModel::PlateMeasures();
	TestEqual(TEXT("every plate has its measures"), Plates.Num(), ACataclysmSkillModel::MostPlates);
	TSet<int32> SidesOfTheRightLeg;
	for (int32 Index = 0; Index < Plates.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("**A PLATE IS 8 TO 15 CM WIDE AND AT MOST 21 LONG** (%d: %.0f by %.0f)"), Index, Plates[Index].X, Plates[Index].Y),
				 Plates[Index].Y >= 8.0 && Plates[Index].Y <= 15.0 && Plates[Index].X >= Plates[Index].Y && Plates[Index].X <= 21.0);
		// A SHELL AND NOT A SKIN: until 2026-12-30 a plate was a third of its width thick and stood half in the leg.
		TestTrue(*FString::Printf(TEXT("**A PLATE IS AT LEAST 5 CM THICK** (%d)"), Index), ACataclysmSkillModel::PlateThickCm(static_cast<float>(Plates[Index].Y)) >= 5.0f);
		if (Index % 2 == 0)
		{
			SidesOfTheRightLeg.Add(FMath::FloorToInt32(FRotator::ClampAxis(static_cast<float>(Plates[Index].Z)) / 90.0f));
		}
	}
	TestEqual(TEXT("**THEY FACE ALL FOUR SIDES OF THE LEG**"), SidesOfTheRightLeg.Num(), 4);
	TestEqual(TEXT("**AT THE FIRST STEP THE THIGHS' RING IS GONE**"), ACataclysmSkillModel::LeftWithoutTheTopmostRing(32), 24);
	TestEqual(TEXT("a ring not yet whole goes too"), ACataclysmSkillModel::LeftWithoutTheTopmostRing(10), 8);
	// ONLY THE BROKEN EDGE GLOWS, AND NOT FOR LONG: a plate in flight was whole yellow on one side for 0.7 seconds (the film of 2026-12-30).
	TestEqual(TEXT("the edge of a plate glows as it breaks off"), ACataclysmSkillModel::EdgeGlowAfter(0.0f), 1.0f);
	TestTrue(TEXT("less soon after"), ACataclysmSkillModel::EdgeGlowAfter(0.2f) > 0.0f && ACataclysmSkillModel::EdgeGlowAfter(0.2f) < 0.5f);
	TestEqual(TEXT("**AND IS DARK AFTER 0.4 SECONDS**"), ACataclysmSkillModel::EdgeGlowAfter(0.4f), 0.0f);
	TestEqual(TEXT("of the first ring one plate stays while there is a bonus"), ACataclysmSkillModel::LeftWithoutTheTopmostRing(3), 1);
	TestEqual(TEXT("of none, none"), ACataclysmSkillModel::LeftWithoutTheTopmostRing(0), 0);
	TestTrue(TEXT("Impale's spear is a model"), ACataclysmSkillModel::KindFor(TEXT("Demonic_Spear_Heavy"), ECataclysmVisualMoment::Pinned).IsSet());
	TestFalse(TEXT("and its blow is none"), ACataclysmSkillModel::KindFor(TEXT("Demonic_Spear_Heavy"), ECataclysmVisualMoment::Hit).IsSet());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksHiddenStoneTest, "Cataclysm.SkillLooksShapes.TheStoneOnABodyIsHiddenWithItAndNothingElseThatHangsThere")

bool FCataclysmLooksHiddenStoneTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Greatsword"));
	ACataclysmSkillModel* const Stone = World->SpawnActor<ACataclysmSkillModel>();
	ACataclysmEnemyCharacter* const Clings = EnemyAt(World, FVector(M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up"), User.Character && User.Character->GetMesh() && Stone && Clings))
	{
		return false;
	}
	const auto HangOn = [&User](AActor* Whose)
	{
		UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(Whose);
		Made->SetupAttachment(User.Character->GetMesh());
		Made->RegisterComponent();
		return Made;
	};
	const UStaticMeshComponent* const Plate = HangOn(Stone);
	const UStaticMeshComponent* const Another = HangOn(Clings);
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Hidden = FCataclysmSkillBodies::Hide(*User.Character);
	TestTrue(TEXT("CONTROL: the body is hidden"), User.Character->GetMesh()->bHiddenInGame);
	TestTrue(TEXT("**ITS STONE IS HIDDEN WITH IT**"), Plate->bHiddenInGame);
	TestFalse(TEXT("an enemy that hangs on it is not"), Another->bHiddenInGame);
	FCataclysmSkillBodies::Show(Hidden);
	TestFalse(TEXT("**AND SEEN AGAIN WITH IT**"), Plate->bHiddenInGame);
	return true;
}

// ==========================================================================
// What the Sword and the Staff needed first, 2026-12-23: fire taken, fire that leaps, a creature that strikes by order, and one that is taken
// ==========================================================================

namespace CataclysmSkillLooksShapesTest
{
	/** The text itself, for `Give`: a row keeps the pointer it is given. */
	const TCHAR* const AnyDemonicRow = TEXT("Demonic_AnyStrike");
	const FName AnyDemonic(AnyDemonicRow);

	bool Alight(const FSkillInUse& Scene, AActor* Enemy)
	{
		return Enemy && UCataclysmSkillEffects::ApplyBurn(Scene.User.Character, Enemy, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
	}

	/** ALSO ONE THAT DIED OF IT, which a creature without a clip for that leaves the world in the next frame. */
	bool OnlyOn(const TArray<FCataclysmSkillVisuals::FAsked>& Seen, const AActor* One)
	{
		return Seen.Num() == 1 && Seen[0].Body.Get(/*bEvenIfPendingKill=*/true) == One;
	}

	void LeaveItLittleHealth(const AActor* Enemy)
	{
		if (UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(Enemy))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
		}
	}

	/** A creature of the user's that no skill took. */
	ACataclysmEnemyCharacter* CommandedAt(const FSkillInUse& Scene, const FVector& Where)
	{
		ACataclysmEnemyCharacter* const Made = EnemyAt(Scene.World, Where);
		return Made && UCataclysmCommand::Subjugate(Scene.User.Character, Made) ? Made : nullptr;
	}
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksFireTakenTest, "Cataclysm.SkillLooksShapes.FireIsSeenTakenFromWhoBurnedAndLeapsOnOnlyDuringAshenEdge")

/** Quench reaches the first two of three; the third stands within four metres of the burning one and not within the cut. */
bool FCataclysmLooksFireTakenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bEdge : {false, true})
	{
		const TCHAR* const Quench = TEXT("Demonic_Sword_Heavy");
		FSkillInUse Scene(TEXT("Sword"), Quench);
		Give(Scene.Answer, Quench, {EMoment::FireTaken}, ESize::Body);
		Give(Scene.Answer, AnyDemonicRow, {EMoment::FireLeaps}, ESize::Length);
		UCataclysmSkillTemplate* const Edge = Scene.User.System ? Scene.User.Learn(TEXT("Demonic_Sword_Support")) : nullptr;
		ACataclysmEnemyCharacter* const Burning = EnemyAt(Scene.World, FVector(2.2f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Cold = EnemyAt(Scene.World, FVector(1.5f * M, 1.2f * M, 0.0f));
		ACataclysmEnemyCharacter* const Beyond = EnemyAt(Scene.World, FVector(5.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Quench, Ashen Edge and three enemies"), Scene.Its && Edge && Burning && Cold && Beyond)
			|| (bEdge && !TestTrue(TEXT("set-up: Ashen Edge runs"), Scene.User.UseAimedAt(*Edge, FVector(M, 0.0f, 0.0f)))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		if (!TestTrue(TEXT("set-up: one burns"), Alight(Scene, Burning))
			|| !TestTrue(TEXT("set-up: Quench is used"), Scene.User.UseAimedAt(*Scene.Its, Burning->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		const auto Taken = Scene.At(EMoment::FireTaken);
		if (TestTrue(TEXT("**THE FIRE IS TAKEN FROM THE ONE THAT BURNED**, and from no other"), OnlyOn(Taken, Burning)))
		{
			TestEqual(TEXT("toward the user"), Taken[0].Toward, Scene.User.Character->GetActorLocation(), 60.0f);
		}
		const auto Leaps = AskedOf(Scene.Answer, AnyDemonic, EMoment::FireLeaps);
		if (!bEdge)
		{
			TestEqual(TEXT("without Ashen Edge it leaps nowhere"), Leaps.Num(), 0);
			continue;
		}
		const auto Far = Leaps.FilterByPredicate([Beyond](const auto& One) { return One.Body.Get() == Beyond; });
		if (TestEqual(TEXT("**DURING ASHEN EDGE IT LEAPS TO ONE THE CUT DID NOT REACH**"), Far.Num(), 1))
		{
			TestEqual(TEXT("from the one that burned"), Far[0].At, Burning->GetActorLocation(), 1.0f);
			TestEqual(TEXT("to it"), Far[0].Toward, Beyond->GetActorLocation(), 1.0f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksTouchedOffTest, "Cataclysm.SkillLooksShapes.EachFireTouchedOffBurstsRoundItOrAsAConeAwayFromTheUser")

bool FCataclysmLooksTouchedOffTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const TouchOff = TEXT("Demonic_Sword_Special");
	for (const bool bCone : {false, true})
	{
		FSkillInUse Scene(TEXT("Sword"), TouchOff,
						  bCone ? TArray<TPair<const TCHAR*, float>>{{UCataclysmSkillTemplate::ConsumeSpreadConeMetresStat, 6.0f}}
								: TArray<TPair<const TCHAR*, float>>());
		Give(Scene.Answer, TouchOff, {EMoment::Rupture}, ESize::Radius);
		Give(Scene.Answer, TouchOff, {EMoment::LineAhead, EMoment::FireLeaps}, ESize::Length);
		ACataclysmEnemyCharacter* const One = EnemyAt(Scene.World, FVector(5.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Other = EnemyAt(Scene.World, FVector(0.0f, -5.0f * M, 0.0f));
		const ACataclysmEnemyCharacter* const Cold = EnemyAt(Scene.World, FVector(-5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Touch Off, two that burn and one that does not"), Scene.Its && Cold && Alight(Scene, One) && Alight(Scene, Other))
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, One->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestEqual(TEXT("**A SPARK RUNS TO EACH THAT BURNS**, and to no other"), Scene.At(EMoment::FireLeaps).Num(), 2);
		const auto Rounds = Scene.At(EMoment::Rupture);
		const auto Cones = Scene.At(EMoment::LineAhead);
		TestEqual(TEXT("bursts all round"), Rounds.Num(), bCone ? 0 : 2);
		TestEqual(TEXT("bursts thrown away"), Cones.Num(), bCone ? 2 : 0);
		for (const auto& Each : Rounds)
		{
			TestEqual(TEXT("**AS WIDE AS IT STRIKES**, three metres and not the eight it looks for fires in"), Each.DrawnCm, 3.0f * M, 1.0f);
		}
		for (const auto& Each : Cones)
		{
			TestEqual(TEXT("six metres long"), static_cast<float>(FVector::Dist2D(Each.At, Each.Toward)), 6.0f * M, 1.0f);
			TestTrue(TEXT("**AND AWAY FROM THE USER**"),
					 FVector::DotProduct((Each.Toward - Each.At).GetSafeNormal2D(),
										 (Each.At - Scene.User.Character->GetActorLocation()).GetSafeNormal2D()) > 0.99);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksIntoOneTest, "Cataclysm.SkillLooksShapes.WhenEveryFireGoesIntoOneEnemyOnlyThatOneIsSeenStruck")

bool FCataclysmLooksIntoOneTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Extinction = TEXT("Demonic_Sword_Ultimate");
	enum class EHow { Each, IntoOne, IntoOneThatEvades };
	for (const EHow How : {EHow::Each, EHow::IntoOne, EHow::IntoOneThatEvades})
	{
		const bool bIntoOne = How != EHow::Each;
		const bool bEvades = How == EHow::IntoOneThatEvades;
		const CataclysmTestWorld::FScopedEvasionRoll Rolls(bEvades ? 0.0f : 99.9f);
		FSkillInUse Scene(TEXT("Sword"), Extinction,
						  bIntoOne ? TArray<TPair<const TCHAR*, float>>{{UCataclysmSkillTemplate::ConsumedIntoOneEnemyStat, 1.0f}}
								   : TArray<TPair<const TCHAR*, float>>());
		Give(Scene.Answer, Extinction, {EMoment::FireTaken, EMoment::Hit, EMoment::Spent}, ESize::Body);
		Give(Scene.Answer, Extinction, {EMoment::FireLeaps}, ESize::Length);
		ACataclysmEnemyCharacter* const Strong = EnemyAt(Scene.World, FVector(6.0f * M, 0.0f, 0.0f));
		TArray<ACataclysmEnemyCharacter*> Weak = {EnemyAt(Scene.World, FVector(0.0f, 6.0f * M, 0.0f)), EnemyAt(Scene.World, FVector(0.0f, -6.0f * M, 0.0f))};
		if (!TestTrue(TEXT("set-up: Extinction and three that burn"), Scene.Its && Alight(Scene, Strong) && Alight(Scene, Weak[0]) && Alight(Scene, Weak[1])))
		{
			return false;
		}
		for (const ACataclysmEnemyCharacter* const One : Weak)
		{
			UCataclysmTargeting::AbilitySystemOf(One)->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 5000000.0f);
		}
		if (bEvades && !TestTrue(TEXT("set-up: the strongest evades"), CataclysmTestLooks::MakeItEvade(Strong)))
		{
			return false;
		}
		if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Strong->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestEqual(TEXT("each fire is taken"), Scene.At(EMoment::FireTaken).Num(), 3);
		const auto Struck = Scene.At(EMoment::Hit);
		const auto Leaps = Scene.At(EMoment::FireLeaps);
		const auto Large = Scene.At(EMoment::Spent);
		if (!bIntoOne)
		{
			TestEqual(TEXT("CONTROL: without the row each is struck"), Struck.Num(), 3);
			TestEqual(TEXT("CONTROL: and no fire flies to another"), Leaps.Num() + Large.Num(), 0);
			continue;
		}
		TestEqual(TEXT("**THE FIRES OF THE OTHERS FLY TO IT**"), Leaps.Num(), 2);
		if (bEvades)
		{
			TestEqual(TEXT("**AND NOTHING BURSTS ON ONE THAT EVADES THEM**"), Struck.Num() + Large.Num(), 0);
			continue;
		}
		TestTrue(TEXT("**ONLY THE ONE WITH THE MOST HEALTH IS SEEN STRUCK**"), OnlyOn(Struck, Strong));
		TestFalse(TEXT("to no other"), Leaps.ContainsByPredicate([Strong](const auto& One) { return One.Body.Get() != Strong; }));
		TestTrue(TEXT("and one large burst follows there"), OnlyOn(Large, Strong));
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksGivenBackTest, "Cataclysm.SkillLooksShapes.AKillThatGivesFlashpointBackIsSeenAndOneThatDoesNotIsNot")

/** The row that gives it back does so by the kill's event; `RefundsCooldown=Self` does the same here at the same arrival. */
bool FCataclysmLooksGivenBackTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Flashpoint = TEXT("Demonic_Sword_Movement");
	for (const bool bGivesBack : {false, true})
	{
		FSkillInUse Scene(TEXT("Sword"), Flashpoint);
		Give(Scene.Answer, Flashpoint, {EMoment::FireTaken, EMoment::Eaten}, ESize::Body);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Flashpoint and one that burns"), Scene.Its && Alight(Scene, Enemy)))
		{
			return false;
		}
		Scene.Its->Params.RefundsCooldown = bGivesBack ? TEXT("Self") : TEXT("");
		LeaveItLittleHealth(Enemy);
		if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestTrue(TEXT("set-up: its burst killed"), UCataclysmSkillEffects::IsDead(Enemy));
		TestTrue(TEXT("the fire is seen taken, also when it went out on the way"), OnlyOn(Scene.At(EMoment::FireTaken), Enemy));
		TestEqual(bGivesBack ? TEXT("**A KILL THAT GIVES IT BACK IS SEEN**") : TEXT("one that does not is not"), Scene.At(EMoment::Eaten).Num(),
				  bGivesBack ? 1 : 0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksThirdHitTest, "Cataclysm.SkillLooksShapes.AshenEdgeShowsTheFireOfItsThirdHitAlone")

bool FCataclysmLooksThirdHitTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Edge = TEXT("Demonic_Sword_Support");
	FSkillInUse Scene(TEXT("Sword"), Edge);
	Give(Scene.Answer, Edge, {EMoment::FireTaken}, ESize::Body);
	UCataclysmSelfBuffSkill* const Buff = Cast<UCataclysmSelfBuffSkill>(Scene.Its);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Ashen Edge and one that burns"), Buff && Alight(Scene, Enemy))
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Buff, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	Buff->NoteBurningHitLanded(Enemy, 100.0f, /*bConsumes=*/false);
	TestEqual(TEXT("a hit that only counts takes nothing"), Scene.At(EMoment::FireTaken).Num(), 0);
	TestTrue(TEXT("set-up: the third consumes"), Buff->NoteBurningHitLanded(Enemy, 100.0f, /*bConsumes=*/true));
	TestTrue(TEXT("**THE THIRD IS SEEN TO**"), OnlyOn(Scene.At(EMoment::FireTaken), Enemy));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksCompelTest, "Cataclysm.SkillLooksShapes.CompelsLanceIsALineAndEachCreatureThatObeysIsSeenStriking")

bool FCataclysmLooksCompelTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Compel = TEXT("Demonic_Staff_Heavy");
	for (const bool bEnchanted : {false, true})
	{
		FSkillInUse Scene(TEXT("Staff"), Compel,
						  bEnchanted ? TArray<TPair<const TCHAR*, float>>{{UCataclysmProjectileSkill::ProjectileCastThroughCommandedStat, 1.0f},
																		  {UCataclysmProjectileSkill::ProjectileArcsOnToStat, 2.0f},
																		  {UCataclysmProjectileSkill::ProjectileArcsOnMetresStat, 6.0f}}
									 : TArray<TPair<const TCHAR*, float>>());
		Give(Scene.Answer, Compel, {EMoment::Way, EMoment::Step, EMoment::Ordered, EMoment::FireLeaps}, ESize::Length);
		Give(Scene.Answer, Compel, {EMoment::Hit}, ESize::Body);
		ACataclysmEnemyCharacter* const Mine = Scene.Its ? CommandedAt(Scene, FVector(0.0f, 6.0f * M, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* const First = EnemyAt(Scene.World, FVector(8.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* const Second = EnemyAt(Scene.World, FVector(8.0f * M, -5.0f * M, 0.0f));
		if (Mine)
		{
			Mine->SetAttackDamage(50.0f);
		}
		if (!TestTrue(TEXT("set-up: Compel, a creature of the user's and two enemies"), Mine && First && Second)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, First->GetActorLocation())))
		{
			return false;
		}
		const FVector Stood = Mine->GetActorLocation();
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		const auto Lance = Scene.At(EMoment::Way);
		if (TestEqual(TEXT("**THE LANCE IS ONE LINE**"), Lance.Num(), 1))
		{
			TestEqual(bEnchanted ? TEXT("**OUT OF THE CREATURE**") : TEXT("out of the user"), FVector::Dist2D(Lance[0].At, bEnchanted ? Stood : FVector::ZeroVector),
					  0.0, 120.0);
			TestEqual(TEXT("to where it was aimed"), FVector::Dist2D(Lance[0].Toward, First->GetActorLocation()), 0.0, 100.0);
		}
		const auto Orders = Scene.At(EMoment::Ordered);
		if (TestEqual(TEXT("**THE CREATURE IS SEEN TO OBEY**, once"), Orders.Num(), 1))
		{
			TestEqual(TEXT("from where it stands"), FVector::Dist2D(Orders[0].At, Stood), 0.0, 1.0);
			TestTrue(TEXT("on the enemy struck"), Orders[0].Body.Get() == First);
		}
		TestEqual(TEXT("whom it struck"), Scene.At(EMoment::Hit).Num(), bEnchanted ? 2 : 1);
		TestEqual(TEXT("a line runs into the creature only when it is cast through it"), Scene.At(EMoment::Step).Num(), bEnchanted ? 1 : 0);
		const auto Bends = Scene.At(EMoment::FireLeaps);
		TestEqual(TEXT("and it bends on only by its row"), Bends.Num(), bEnchanted ? 1 : 0);
		if (bEnchanted && Bends.Num() == 1)
		{
			TestEqual(TEXT("from the first"), Bends[0].At, First->GetActorLocation(), 1.0f);
			TestTrue(TEXT("to the second"), Bends[0].Body.Get() == Second);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksObeyedTest, "Cataclysm.SkillLooksShapes.AnOrderedBlowIsSeenWhenItLandsAndNeverWhenItDoesNot")

/** A Brute's blow waits for its swing. Its picture comes with the blow, and there is none for a blow that is dropped or evaded. */
bool FCataclysmLooksObeyedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Compel = TEXT("Demonic_Staff_Heavy");
	enum class EBlow { Lands, IsDropped, IsEvaded, IsItsOwn };
	for (const EBlow Blow : {EBlow::Lands, EBlow::IsDropped, EBlow::IsEvaded, EBlow::IsItsOwn})
	{
		const CataclysmTestWorld::FScopedEvasionRoll Rolls(Blow == EBlow::IsEvaded ? 0.0f : 99.9f);
		FSkillInUse Scene(TEXT("Staff"), Compel);
		Give(Scene.Answer, Compel, {EMoment::Ordered}, ESize::Length);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmBruteCharacter* const Brute =
			Scene.World->SpawnActor<ACataclysmBruteCharacter>(FVector(0.0f, 6.0f * M, 0.0f), FRotator::ZeroRotator, Spawn);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Compel, a Brute and an enemy"), Scene.Its && Brute && Enemy))
		{
			return false;
		}
		Brute->AutoPossessAI = EAutoPossessAI::Disabled;
		Brute->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Brute->SetAttackDamage(50.0f);
		if (!TestTrue(TEXT("set-up: the Brute is the user's"), UCataclysmCommand::Subjugate(Scene.User.Character, Brute))
			|| (Blow == EBlow::IsEvaded && !TestTrue(TEXT("set-up: the enemy evades"), CataclysmTestLooks::MakeItEvade(Enemy))))
		{
			return false;
		}
		if (Blow == EBlow::IsItsOwn)
		{
			Brute->AttackTarget(Enemy);
		}
		else
		{
			TestTrue(TEXT("set-up: Compel is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation()));
			for (int32 Step = 0; Step < 40 && Scene.Its->CommandedStrikes == 0; ++Step)
			{
				CataclysmTestWorld::RunClock(Scene.World, 0.05f);
				Fly(Scene.World, 0.05f);
			}
			TestEqual(TEXT("set-up: one creature is ordered"), Scene.Its->CommandedStrikes, 1);
		}
		TestTrue(TEXT("set-up: its blow waits for its swing"), Brute->HasPendingBasicAttack());
		TestEqual(TEXT("**NOTHING IS SEEN BEFORE THE BLOW**"), Scene.At(EMoment::Ordered).Num(), 0);
		if (Blow == EBlow::IsDropped)
		{
			Brute->ForgetPendingBasicAttack();
		}
		CataclysmTestWorld::RunClock(Scene.World, ACataclysmBruteCharacter::SwingStrikeSeconds + 0.1f);
		// ITS OWN SWING MAY MISS from six metres away, which is as good: nothing is ordered.
		Brute->LandPendingBasicAttack();
		const auto Seen = Scene.At(EMoment::Ordered);
		if (Blow == EBlow::Lands)
		{
			TestTrue(TEXT("**ONE THAT LANDS IS SEEN**, once"), OnlyOn(Seen, Enemy));
		}
		else
		{
			TestEqual(Blow == EBlow::IsDropped  ? TEXT("**ONE THAT IS DROPPED IS NOT**")
					  : Blow == EBlow::IsEvaded ? TEXT("**NOR ONE THAT IS EVADED**")
												: TEXT("nor one it strikes by itself"),
					  Seen.Num(), 0);
		}
		TestFalse(TEXT("and no later strike obeys that order"), Brute->StrikesByOrderOf.IsValid() || Brute->HasPendingBasicAttack());
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksObeyedShotTest, "Cataclysm.SkillLooksShapes.AShotOrderedByCompelIsSeenWhenItLandsAndNotBefore")

/** An Archer's ordinary attack is a shot, which an order has made it fire since 2026-12-23. */
bool FCataclysmLooksObeyedShotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Compel = TEXT("Demonic_Staff_Heavy");
	const CataclysmTestWorld::FScopedEvasionRoll Rolls(99.9f);
	FSkillInUse Scene(TEXT("Staff"), Compel);
	Give(Scene.Answer, Compel, {EMoment::Ordered}, ESize::Length);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmArcherCharacter* const Archer =
		Scene.World->SpawnActor<ACataclysmArcherCharacter>(FVector(0.0f, 6.0f * M, 0.0f), FRotator::ZeroRotator, Spawn);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(8.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Compel, an Archer and an enemy"), Scene.Its && Archer && Enemy))
	{
		return false;
	}
	Archer->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Archer->SetAttackDamage(50.0f);
	if (!TestTrue(TEXT("set-up: the Archer is the user's"), UCataclysmCommand::Subjugate(Scene.User.Character, Archer)))
	{
		return false;
	}
	// WITHOUT A BRAIN IT SHOOTS AT ONCE; with one it draws its bow first, for which this world's clock moves no actor. It got one as it was
	// spawned, so it is taken from it here.
	Archer->DetachFromControllerPendingDestroy();
	const UAbilitySystemComponent* const Struck = UCataclysmTargeting::AbilitySystemOf(Enemy);
	const auto HealthOf = [Struck]() { return Struck->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); };
	const float Whole = HealthOf();
	const auto LetItFly = [&Scene]()
	{
		for (int32 Step = 0; Step < 60 && Scene.At(EMoment::Ordered).IsEmpty(); ++Step)
		{
			Fly(Scene.World, 0.05f);
		}
	};
	Archer->UseEnemyAbility(0, Enemy, Enemy->GetActorLocation());
	LetItFly();
	TestTrue(TEXT("set-up: its own shot lands"), HealthOf() < Whole);
	TestEqual(TEXT("CONTROL: its own shot is no order's"), Scene.At(EMoment::Ordered).Num(), 0);
	{
		const TGuardValue<TWeakObjectPtr<const UCataclysmSkillTemplate>> Obeys(Archer->StrikesByOrderOf,
																			  TWeakObjectPtr<const UCataclysmSkillTemplate>(Scene.Its));
		Archer->StrikeAsARuleOrders(Enemy);
	}
	TestEqual(TEXT("**NOTHING IS SEEN WHILE IT FLIES**"), Scene.At(EMoment::Ordered).Num(), 0);
	LetItFly();
	TestTrue(TEXT("**THE SHOT IS SEEN WHERE IT LANDS**, once"), OnlyOn(Scene.At(EMoment::Ordered), Enemy));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksMarkTest, "Cataclysm.SkillLooksShapes.ASkillWithoutALookForItsBlowLeavesTheMarkOfItsTypeOrKeepsTheBurst")

/** Held Fast's own looks are rings and a spearhead over who is pinned. Its skill enchantment strikes everybody within five metres. */
bool FCataclysmLooksMarkTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const HeldFast = TEXT("Demonic_Spear_Support");
	enum class EHas { NoLookForABlow, TheTypesMark, ItsOwn };
	for (const EHas Has : {EHas::NoLookForABlow, EHas::TheTypesMark, EHas::ItsOwn})
	{
		FSkillInUse Scene(TEXT("Spear"), HeldFast);
		Give(Scene.Answer, HeldFast, {EMoment::While, EMoment::Pinned}, ESize::Body);
		if (Has != EHas::NoLookForABlow)
		{
			Give(Scene.Answer, AnyDemonicRow, {EMoment::StruckAgain}, ESize::Body);
		}
		if (Has == EHas::ItsOwn)
		{
			Give(Scene.Answer, HeldFast, {EMoment::Hit}, ESize::Body);
		}
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Held Fast and an enemy"), Scene.Its && Enemy))
		{
			return false;
		}
		TestTrue(TEXT("CONTROL: it has looks of its own"), Scene.Its->DrawsItsOwnEffects());
		TestEqual(Has == EHas::NoLookForABlow ? TEXT("**WITH NONE FOR A BLOW IT KEEPS THE GENERAL BURST**") : TEXT("with one it does not"),
				  Scene.Its->ShowsWhomItStrikes(), Has != EHas::NoLookForABlow);
		Scene.Its->DrawWhomAnAddedStrikeHit({Enemy}, FVector::ZeroVector);
		TestEqual(TEXT("**THE MARK OF ITS TYPE, only when it has none of its own**"), AskedOf(Scene.Answer, AnyDemonic, EMoment::StruckAgain).Num(),
				  Has == EHas::TheTypesMark ? 1 : 0);
		TestEqual(TEXT("and its own when it has one"), Scene.At(EMoment::Hit).Num(), Has == EHas::ItsOwn ? 1 : 0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksTakenTest, "Cataclysm.SkillLooksShapes.ATakenCreatureShowsWhoseItIsDarkWhileItsOldPackSparesItAndNoLongerThanItIs")

bool FCataclysmLooksTakenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Subjugate = TEXT("Demonic_Staff_Ultimate");
	for (const bool bSpared : {false, true})
	{
		FSkillInUse Scene(TEXT("Staff"), Subjugate,
						  bSpared ? TArray<TPair<const TCHAR*, float>>{{UCataclysmSummonSkill::ThrallIgnoredByOldPackSecondsStat, 8.0f}}
								  : TArray<TPair<const TCHAR*, float>>());
		Give(Scene.Answer, Subjugate, {EMoment::Commanded}, ESize::Body);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Subjugate and an enemy"), Scene.Its && Enemy))
		{
			return false;
		}
		LeaveItLittleHealth(Enemy);
		if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		if (!TestTrue(TEXT("set-up: it is taken"), UCataclysmCommand::CommanderOf(Enemy) == Scene.User.Character)
			|| !TestTrue(TEXT("**IT SHOWS WHOSE IT IS**, once"), OnlyOn(Scene.At(EMoment::Commanded), Enemy)))
		{
			return false;
		}
		TestEqual(bSpared ? TEXT("**DARK FROM ITS FIRST PICTURE ON WHILE ITS OLD PACK SPARES IT**") : TEXT("bright at once"),
				  Scene.At(EMoment::Commanded)[0].Strength, bSpared ? 0.0f : 1.0f);
		FCataclysmSkillVisuals::BeginOnTheCommanded(*Scene.User.Character, *Enemy);
		CataclysmTestWorld::RunClock(Scene.World, 9.0f);
		TestEqual(TEXT("asked again it does not begin again"), Scene.At(EMoment::Commanded).Num(), 1);
		TestEqual(TEXT("told only when that changes"), Scene.Answer.Strengths.Num(), bSpared ? 1 : 0);
		TestTrue(TEXT("**AFTER THE EIGHT SECONDS IT IS BRIGHT**"), !bSpared || (!Scene.Answer.Strengths.IsEmpty() && Scene.Answer.Strengths.Last() == 1.0f));
		TestTrue(TEXT("CONTROL: it still shows whose it is"), Enemy->ShownAsCommandedBy == Scene.User.Character);
		Enemy->SetOwner(nullptr);
		CataclysmTestWorld::RunClock(Scene.World, 0.5f);
		TestFalse(TEXT("**AND NO LONGER WHEN IT IS NOBODY'S**"), Enemy->ShownAsCommandedBy.IsValid());
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksManyTakenTest, "Cataclysm.SkillLooksShapes.OneMoreTakenCreatureThanMayShowItWaitsAndTakesItFromNobody")

bool FCataclysmLooksManyTakenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Subjugate = TEXT("Demonic_Staff_Ultimate");
	TestEqual(TEXT("**TWELVE MAY IN THE GAME**"), FCataclysmSkillVisuals::MostAtOnce(Subjugate, EMoment::Commanded), 12);
	FSkillInUse Scene(TEXT("Staff"), Subjugate);
	Scene.Answer.InPlaceOfTheTable.Add({Subjugate, EMoment::Commanded, TEXT("/Game/None.None"), ESize::Body, 100.0f, 1});
	ACataclysmEnemyCharacter* const First = Scene.Its ? CommandedAt(Scene, FVector(3.0f * M, 0.0f, 0.0f)) : nullptr;
	ACataclysmEnemyCharacter* const Second = Scene.Its ? CommandedAt(Scene, FVector(6.0f * M, 0.0f, 0.0f)) : nullptr;
	if (!TestTrue(TEXT("set-up: two creatures of the user's"), First && Second))
	{
		return false;
	}
	const auto AskForBoth = [&]()
	{
		for (ACataclysmEnemyCharacter* const One : {First, Second})
		{
			if (UCataclysmCommand::CommanderOf(One) == Scene.User.Character)
			{
				One->TakenBySkillRow = Subjugate;
				FCataclysmSkillVisuals::BeginOnTheCommanded(*Scene.User.Character, *One);
			}
		}
	};
	AskForBoth();
	AskForBoth();
	TestTrue(TEXT("**THE FIRST KEEPS IT**"), OnlyOn(Scene.At(EMoment::Commanded), First));
	First->SetOwner(nullptr);
	CataclysmTestWorld::RunClock(Scene.World, 0.5f);
	AskForBoth();
	TestTrue(TEXT("**AND THE SECOND HAS IT WHEN THAT ONE IS NOBODY'S**"), Second->ShownAsCommandedBy == Scene.User.Character);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksQuarryTest, "Cataclysm.SkillLooksShapes.QuarryBringsTheUsersCreaturesInSightAndItsMarkFliesOnFromTheDead")

bool FCataclysmLooksQuarryTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Quarry = TEXT("Demonic_Staff_Support");
	TestEqual(TEXT("**TWELVE MAY GO AND TWELVE COME IN ONE FRAME**, with one effect"), FCataclysmSkillVisuals::MostAtOnce(Quarry, EMoment::Arrive), 24);
	FSkillInUse Scene(TEXT("Staff"), Quarry, {{UCataclysmDebuffSkill::QuarryBringsCommandedStat, 1.0f}});
	Give(Scene.Answer, Quarry, {EMoment::Leave, EMoment::Arrive, EMoment::Cursed}, ESize::Body);
	Give(Scene.Answer, Quarry, {EMoment::TornFree}, ESize::Length);
	ACataclysmEnemyCharacter* const Mine = Scene.Its ? CommandedAt(Scene, FVector(0.0f, 10.0f * M, 0.0f)) : nullptr;
	ACataclysmEnemyCharacter* const Marked = EnemyAt(Scene.World, FVector(8.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Next = EnemyAt(Scene.World, FVector(12.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Quarry, a creature of the user's and two enemies"), Mine && Marked && Next))
	{
		return false;
	}
	const FVector Stood = Mine->GetActorLocation();
	if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Marked->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	const auto Went = Scene.At(EMoment::Leave);
	const auto Came = Scene.At(EMoment::Arrive);
	if (TestTrue(TEXT("**THE CREATURE GOES AND COMES IN SIGHT**"), OnlyOn(Went, Mine) && OnlyOn(Came, Mine)))
	{
		TestEqual(TEXT("from where it stood"), Went[0].At, Stood, 1.0f);
		TestTrue(TEXT("to the marked one's side"), FVector::Dist2D(Came[0].At, Marked->GetActorLocation()) < 5.0 * M);
	}
	TestTrue(TEXT("CONTROL: the mark is on the first alone"), OnlyOn(Scene.At(EMoment::Cursed), Marked));
	TestEqual(TEXT("CONTROL: and flies nowhere while it lives"), Scene.At(EMoment::TornFree).Num(), 0);
	const FVector Fell = Marked->GetActorLocation();
	UCataclysmSkillEffects::ApplyDirectDamage(Scene.User.Character, Marked, 1.0e12f);
	const auto Flies = Scene.At(EMoment::TornFree);
	if (TestTrue(TEXT("**AT ITS DEATH THE MARK FLIES TO THE NEXT**"), OnlyOn(Flies, Next)))
	{
		TestEqual(TEXT("from where it fell"), Flies[0].At, Fell, 1.0f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksThrownImpTest, "Cataclysm.SkillLooksShapes.AThrownImpIsSeenInTheAirAndBurstsAsWideAsItStrikes")

bool FCataclysmLooksThrownImpTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Imp = TEXT("Demonic_Staff_Special");
	FSkillInUse Scene(TEXT("Staff"), Imp, {{UCataclysmSummonSkill::SummonThrownMetresStat, 12.0f},
										   {UCataclysmSummonSkill::SummonArrivalDamagePercentStat, 100.0f}});
	Give(Scene.Answer, Imp, {EMoment::Flight, EMoment::Arrive}, ESize::Radius);
	Give(Scene.Answer, Imp, {EMoment::Rises}, ESize::Body);
	const FVector There(8.0f * M, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: Summon Imp"), Scene.Its != nullptr) || !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, There)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	TestEqual(TEXT("**IT IS SEEN IN THE AIR**"), Scene.At(EMoment::Flight).Num(), 1);
	TestEqual(TEXT("and has not come down"), Scene.At(EMoment::Arrive).Num() + Scene.At(EMoment::Rises).Num(), 0);
	Fly(Scene.World, 4.0f);
	const auto Bursts = Scene.At(EMoment::Arrive);
	if (TestEqual(TEXT("**IT BURSTS WHERE IT LANDS**"), Bursts.Num(), 1))
	{
		TestEqual(TEXT("there"), FVector::Dist2D(Bursts[0].At, There), 0.0, 60.0);
		TestEqual(TEXT("as wide as it strikes"), Bursts[0].DrawnCm, 3.0f * M, 1.0f);
	}
	TestEqual(TEXT("and an imp rises"), Scene.At(EMoment::Rises).Num(), 1);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSpentBallTest, "Cataclysm.SkillLooksShapes.AStaffsBallGoesOutWhereItsWayEndsUnlessItStruckSomebody")

/** The basic attack's use is over as the ball leaves the hand, so nothing of the use is there to show how the ball ends. */
bool FCataclysmLooksSpentBallTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Basic = TEXT("Demonic_Staff_Basic");
	for (const bool bStrikes : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, Basic, {EMoment::Flight, EMoment::Hit, EMoment::Arrive}, ESize::Body);
		FUser User(World, TEXT("Staff"));
		ACataclysmEnemyCharacter* const Enemy = bStrikes ? EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f)) : nullptr;
		if (!TestTrue(TEXT("set-up: the staff's basic attack is used"), User.System && UCataclysmBasicAttack::Swing(User.System, Enemy)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("set-up: one ball flies"), AskedOf(Answer, Basic, EMoment::Flight).Num(), 1);
		Fly(World, 5.0f);
		TestEqual(bStrikes ? TEXT("**ONE THAT STRIKES SHOWS ITS BLOW**") : TEXT("one that strikes nobody shows no blow"),
				  AskedOf(Answer, Basic, EMoment::Hit).Num(), bStrikes ? 1 : 0);
		TestEqual(bStrikes ? TEXT("and does not go out a second time") : TEXT("**IT GOES OUT WHERE ITS WAY ENDED**"),
				  AskedOf(Answer, Basic, EMoment::Arrive).Num(), bStrikes ? 0 : 1);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksShotsEndTest, "Cataclysm.SkillLooksShapes.EveryShotThatFliesShowsWhereItComesDown")

/**
 * EVERY SKILL WHOSE SHOT TAKES TIME TO FLY AND THAT HAS A LOOK FOR ITS END, with the game's own rows, because Blood Pyre had a splash that no use
 * of it ever asked for. A LOOK AS WIDE AS THE SKILL STRIKES comes in every use. ONE OF A SINGLE SPOT comes only where the shot landed on nobody:
 * on empty ground, and at an enemy that evaded it.
 */
bool FCataclysmLooksShotsEndTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	enum class EMeets { Nobody, AnEnemy, OneThatEvades };
	// ASKED OF EVERY SKILL THERE IS, and of every kind of look: the table of effects alone does not name Wraith Knife, whose cloth is a model.
	const UDataTable* const Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("set-up: the weapons' skills"), Skills))
	{
		return false;
	}
	TArray<FName> Rows;
	{
		const FCataclysmSkillVisuals::FScopedTestAnswer AllLoads(true);
		for (const FName Row : Skills->GetRowNames())
		{
			if (FCataclysmSkillVisuals::HasFor(Row, EMoment::Arrive))
			{
				Rows.Add(Row);
			}
		}
	}
	int32 Wide = 0, Spots = 0, Piercing = 0;
	for (const FName Row : Rows)
	{
		FCataclysmWeaponSkill Skill;
		if (!UCataclysmWeaponSkills::SkillOfRow(Skills, Row, Skill)
			|| Skill.Shape != ECataclysmSkillShape::Projectile || Skill.Params.SpeedCmPerSecond <= 0.0f)
		{
			continue;
		}
		TArray<FString> Parts;
		Row.ToString().ParseIntoArray(Parts, TEXT("_"));
		for (const EMeets Meets : {EMeets::Nobody, EMeets::AnEnemy, EMeets::OneThatEvades})
		{
			const FString What = FString::Printf(TEXT("%s, %s"), *Row.ToString(),
				Meets == EMeets::Nobody ? TEXT("onto empty ground") : Meets == EMeets::AnEnemy ? TEXT("onto an enemy") : TEXT("onto one that evades"));
			const CataclysmTestWorld::FScopedEvasionRoll Rolls(0.0f);
			FSkillInUse Scene(*Parts[1], *Row.ToString());
			const FVector Aim(6.0f * M, 0.0f, 0.0f);
			ACataclysmEnemyCharacter* const Enemy = Meets == EMeets::Nobody ? nullptr : EnemyAt(Scene.World, Aim);
			if (Meets == EMeets::OneThatEvades && !TestTrue(*(What + TEXT(": set-up: it evades")), CataclysmTestLooks::MakeItEvade(Enemy)))
			{
				continue;
			}
			if (!TestTrue(*(What + TEXT(": set-up: it is used")), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, Aim)))
			{
				continue;
			}
			CataclysmTestWorld::RunClock(Scene.World, 1.5f);
			TArray<ACataclysmProjectile*> Shots;
			for (TActorIterator<ACataclysmProjectile> It(Scene.World); It; ++It)
			{
				Shots.Add(*It);
			}
			if (!TestEqual(*(What + TEXT(": set-up: one shot flies")), Shots.Num(), 1))
			{
				continue;
			}
			TestEqual(*(What + TEXT(": nothing has come down while it flies")), Scene.At(EMoment::Arrive).Num(), 0);
			Fly(Scene.World, 5.0f);
			auto Ends = Scene.At(EMoment::Arrive);
			// ONE LOOK OF AN EFFECT AND OF MODELS, as Catapult Stone's boulder that breaks: the models are asked at the same end, and counted once.
			if (Ends.ContainsByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path != nullptr; }))
			{
				Ends.RemoveAll([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path == nullptr; });
			}
			// A SHOT THAT PIERCES COMES DOWN NOWHERE: Wraith Knife's row is the player's own arrival at the knife.
			if (Skill.Params.Pierce > 0)
			{
				++Piercing;
				TestEqual(*(What + TEXT(": CONTROL: ONE THAT PIERCES SHOWS NO END")), Ends.Num(), 0);
				continue;
			}
			const bool bWide = FCataclysmSkillVisuals::IsAsWideAsItStrikes(Row, EMoment::Arrive);
			++(bWide ? Wide : Spots);
			const bool bLands = Meets == EMeets::AnEnemy;
			TestEqual(*(What + TEXT(": set-up: the blow it shows")), Scene.At(EMoment::Hit).Num(), bLands ? 1 : 0);
			if (TestEqual(*(What + TEXT(": **ITS END IS SEEN ONCE, UNLESS ITS BLOW SHOWS THAT SPOT**")), Ends.Num(), bWide || !bLands ? 1 : 0)
				&& Ends.Num() == 1)
			{
				TestTrue(*(What + TEXT(": **WHERE THE SHOT IS**")), FVector::Dist2D(Ends[0].At, Shots[0]->GetActorLocation()) < 1.0f);
				TestTrue(*(What + TEXT(": and that is far from the hand")), Ends[0].At.X > 4.0f * M);
				if (bWide)
				{
					TestEqual(*(What + TEXT(": **AS LARGE AS IT STRIKES**")), Ends[0].DrawnCm, Shots[0]->RadiusCm, 1.0f);
				}
			}
		}
	}
	TestTrue(TEXT("control: a splash was looked for, onto each of the three"), Wide >= 3);
	TestTrue(TEXT("control: and a puff"), Spots >= 3);
	TestTrue(TEXT("control: and a shot that pierces"), Piercing >= 3);
	return true;
}

// WHAT THE WAND, THE WHIP AND THE AURA NEEDED, 2026-12-23.

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksTetherTest,
							"Cataclysm.SkillLooksShapes.TethersLineRunsFromBodyToBodyFollowsBothAndIsTautAsItPulls")

/** Two enemies three metres apart on a line of five metres, and four with the enchantment. */
bool FCataclysmLooksTetherTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bWeb : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bWeb)
		{
			Worn.Add({UCataclysmProjectileSkill::TetherMostEnemiesStat, 4.0f});
		}
		FSkillInUse Scene(TEXT("Whip"), TEXT("Demonic_Whip_Special"), Worn);
		Give(Scene.Answer, TEXT("Demonic_Whip_Special"), {EMoment::Between}, ESize::Length);
		UCataclysmProjectileSkill* const Tether = Cast<UCataclysmProjectileSkill>(Scene.Its);
		ACataclysmEnemyCharacter* const One = EnemyAt(Scene.World, FVector(4.0f * M, -1.5f * M, 0.0f));
		ACataclysmEnemyCharacter* const Other = EnemyAt(Scene.World, FVector(4.0f * M, 1.5f * M, 0.0f));
		if (bWeb)
		{
			EnemyAt(Scene.World, FVector(6.0f * M, -1.5f * M, 0.0f));
			EnemyAt(Scene.World, FVector(6.0f * M, 1.5f * M, 0.0f));
		}
		if (!TestTrue(TEXT("set-up: Tether and its enemies"), Tether && One && Other)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Tether, One->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		const auto Lines = Scene.At(EMoment::Between);
		if (bWeb)
		{
			TestEqual(TEXT("**FOUR ENEMIES: A LINE BETWEEN EACH TWO OF THEM**"), Lines.Num(), 6);
			continue;
		}
		ACataclysmTether* const Line = Tether->Tethered.Get();
		if (!TestEqual(TEXT("**ONE LINE IS DRAWN**"), Lines.Num(), 1) || !TestNotNull(TEXT("set-up: the line"), Line)
			|| !TestTrue(TEXT("set-up: it is drawn"), Line->IsDrawn()))
		{
			return false;
		}
		TestEqual(TEXT("**AS LONG AS THE TWO ARE APART**"), Lines[0].DrawnCm, 3.0f * M, 1.0f);
		TestEqual(TEXT("**AND SLACK**"), Lines[0].Strength, 0.0f, 0.001f);
		Other->SetActorLocation(FVector(4.0f * M, 3.4f * M, 0.0f));
		Scene.Answer.Followed.Reset();
		Scene.Answer.Strengths.Reset();
		Line->DrawItself();
		TestEqual(TEXT("and it is not begun again"), Scene.At(EMoment::Between).Num(), 1);
		if (TestEqual(TEXT("**IT FOLLOWS**"), Scene.Answer.Followed.Num(), 1))
		{
			const FVector Reaches = Scene.Answer.Followed[0].Value - Scene.Answer.Followed[0].Key;
			TestEqual(TEXT("**FROM THE ONE TO THE OTHER**"), static_cast<float>(Reaches.Size2D()), 4.9f * M, 1.0f);
		}
		if (TestTrue(TEXT("**AND IS TOLD THAT IT IS TAUT**"), Scene.Answer.Strengths.Num() == 1))
		{
			TestEqual(TEXT("nearly as much as it gets"), Scene.Answer.Strengths[0], 0.95f, 0.01f);
		}
		Other->Destroy();
		Line->DrawItself();
		TestFalse(TEXT("**AND IT GOES WITH ONE OF ITS ENDS**"), Line->IsDrawn());
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksHandedOnTest,
							"Cataclysm.SkillLooksShapes.AWhisperThatPassesOnIsSeenFromOneEnemyToTheNext")

bool FCataclysmLooksHandedOnTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Wand"), TEXT("Demonic_Wand_Special"), {{UCataclysmDebuffSkill::DebuffPassesToMoreEnemiesStat, 3.0f}});
	Give(Scene.Answer, TEXT("Demonic_Wand_Special"), {EMoment::HandedOn}, ESize::Length);
	ACataclysmEnemyCharacter* const First = EnemyAt(Scene.World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Second = EnemyAt(Scene.World, FVector(7.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the whisper and two enemies"), Scene.Its && First && Second)
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, First->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	TestEqual(TEXT("CONTROL: before two seconds it has not gone on"), Scene.At(EMoment::HandedOn).Num(), 0);
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	const auto Passed = Scene.At(EMoment::HandedOn);
	if (TestEqual(TEXT("**THEN IT GOES ON, AND THAT IS SEEN ONCE**"), Passed.Num(), 1))
	{
		TestTrue(TEXT("from the first"), FVector::Dist2D(Passed[0].At, First->GetActorLocation()) < 1.0f);
		TestTrue(TEXT("on the second"), Passed[0].Body.Get() == Second);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksMaleficeTest,
							"Cataclysm.SkillLooksShapes.MaleficesCurseGoesOverToTheNearestTwoAndOnlyWhenThereIsOne")

bool FCataclysmLooksMaleficeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	for (const bool bCursed : {false, true})
	{
		FSkillInUse Scene(TEXT("Wand"), TEXT("Demonic_Wand_Heavy"));
		Give(Scene.Answer, TEXT("Demonic_Wand_Heavy"), {EMoment::HandedOn}, ESize::Length);
		ACataclysmEnemyCharacter* const Struck = EnemyAt(Scene.World, FVector(4.0f * M, 0.0f, 0.0f));
		for (const float Side : {2.0f, -2.5f, 5.0f})
		{
			EnemyAt(Scene.World, FVector(5.0f * M, Side * M, 0.0f));
		}
		if (!TestTrue(TEXT("set-up: Malefice and an enemy"), Scene.Its && Struck))
		{
			return false;
		}
		if (bCursed
			&& !TestTrue(TEXT("set-up: the enemy is cursed"),
						 UCataclysmSkillEffects::ApplyNamedEffect(Scene.User.Character, Struck, UCataclysmSkillShapes::StatusTagFor(TEXT("Shred")),
																  10.0f, 20.0f, TEXT("Demonic"))))
		{
			return false;
		}
		if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Struck->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		Fly(Scene.World, 1.0f);
		const auto Threads = Scene.At(EMoment::HandedOn);
		TestEqual(bCursed ? TEXT("**A THREAD TO EACH OF THE NEAREST TWO**") : TEXT("CONTROL: with no curse there is none"), Threads.Num(), bCursed ? 2 : 0);
		for (const FCataclysmSkillVisuals::FAsked& One : Threads)
		{
			TestTrue(TEXT("from the one it struck"), FVector::Dist2D(One.At, Struck->GetActorLocation()) < 1.0f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSplashTest,
							"Cataclysm.SkillLooksShapes.ABurnThatSplashesFromAHexedEnemyIsSeenOnEachItReaches")

bool FCataclysmLooksSplashTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Wand"), TEXT("Demonic_Wand_Support"), {{UCataclysmDebuffSkill::DebuffBurnTicksSplashPercentStat, 20.0f}});
	Give(Scene.Answer, TEXT("Demonic_Wand_Support"), {EMoment::Splashes}, ESize::Length);
	ACataclysmEnemyCharacter* const Hexed = EnemyAt(Scene.World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Near = EnemyAt(Scene.World, FVector(7.0f * M, 0.0f, 0.0f));
	EnemyAt(Scene.World, FVector(9.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the hex and its enemies"), Scene.Its && Hexed && Near)
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Hexed->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	TestEqual(TEXT("CONTROL: with no burn there is nothing to splash"), Scene.At(EMoment::Splashes).Num(), 0);
	UCataclysmSkillEffects::ApplyBurn(Scene.User.Character, Hexed, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
	CataclysmTestWorld::RunClock(Scene.World, 1.2f);
	const auto Sparks = Scene.At(EMoment::Splashes);
	if (TestTrue(TEXT("**THE TICK IS SEEN TO GO OVER**"), Sparks.Num() >= 1))
	{
		TestTrue(TEXT("from the hexed enemy"), FVector::Dist2D(Sparks[0].At, Hexed->GetActorLocation()) < 1.0f);
	}
	TestTrue(TEXT("**TO THE ONE WITHIN THREE METRES AND NO OTHER**"),
			 !Sparks.ContainsByPredicate([Near](const FCataclysmSkillVisuals::FAsked& One) { return One.Body.Get() != Near; }));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksCoilTest,
							"Cataclysm.SkillLooksShapes.CoilOfEmbersIsSeenToThrowAnEnemyOutAndToCatchAShot")

bool FCataclysmLooksCoilTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Whip"), TEXT("Demonic_Whip_Support"), {{UCataclysmSelfBuffSkill::BuffCatchesProjectilesMetresStat, 3.0f}});
	Give(Scene.Answer, TEXT("Demonic_Whip_Support"), {EMoment::ThrownOut, EMoment::Caught}, ESize::Length);
	ACataclysmEnemyCharacter* const Close = EnemyAt(Scene.World, FVector(1.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Archer = EnemyAt(Scene.World, FVector(0.0f, 9.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the coil and two enemies"), Scene.Its && Close && Archer)
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	const FVector Stood = Close->GetActorLocation();
	CataclysmTestWorld::RunClock(Scene.World, 1.8f);
	const auto Thrown = Scene.At(EMoment::ThrownOut);
	if (TestTrue(TEXT("**WHOM THE COIL THROWS OUT IS SEEN**"), Thrown.Num() >= 1))
	{
		TestTrue(TEXT("on that enemy"), Thrown[0].Body.Get() == Close);
		TestTrue(TEXT("where it stood"), FVector::Dist2D(Thrown[0].Toward, Stood) < 1.0f);
	}
	TestFalse(TEXT("and nobody farther away"),
			  Thrown.ContainsByPredicate([Archer](const FCataclysmSkillVisuals::FAsked& One) { return One.Body.Get() == Archer; }));
	TestEqual(TEXT("CONTROL: no shot, nothing caught"), Scene.At(EMoment::Caught).Num(), 0);
	const FVector Flies(0.0f, 2.0f * M, 0.0f);
	ACataclysmProjectile* const Shot =
		ACataclysmProjectile::Fire(Archer, Flies, FVector::ZeroVector, 20.0f, 10.0f, /*InPierce=*/0, /*bInReturns=*/false, 10.0f,
								   FGameplayTagContainer(), /*bInBurns=*/false);
	if (!TestNotNull(TEXT("set-up: a shot"), Shot))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 0.5f);
	const auto Caught = Scene.At(EMoment::Caught);
	if (TestEqual(TEXT("**A SHOT IT CATCHES IS SEEN ONCE**"), Caught.Num(), 1))
	{
		TestTrue(TEXT("where it was caught"), FVector::Dist2D(Caught[0].At, Flies) < 30.0f);
		TestTrue(TEXT("toward whom it is thrown back"), FVector::Dist2D(Caught[0].At, Caught[0].Toward) > M);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksPassedBurnTest,
							"Cataclysm.SkillLooksShapes.InConflagrationTheFireOfOneThatDiesLeapsToTheNext")

bool FCataclysmLooksPassedBurnTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FSkillInUse Scene(TEXT("Whip"), TEXT("Demonic_All_Aura"));
	Give(Scene.Answer, TEXT("Demonic_All_Aura"), {EMoment::FireLeaps}, ESize::Length);
	ACataclysmEnemyCharacter* const Dies = EnemyAt(Scene.World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* const Next = EnemyAt(Scene.World, FVector(3.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the aura and two enemies"), Scene.Its && Dies && Next)
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	UCataclysmSkillEffects::ApplyBurn(Scene.User.Character, Dies, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
	TestEqual(TEXT("CONTROL: while it lives nothing leaps"), Scene.At(EMoment::FireLeaps).Num(), 0);
	if (!TestTrue(TEXT("set-up: it dies"), UCataclysmSkillEffects::MarkDead(Dies)))
	{
		return false;
	}
	const auto Leaps = Scene.At(EMoment::FireLeaps);
	TestTrue(TEXT("**ITS FIRE IS SEEN TO LEAP TO THE NEXT**"), Leaps.Num() == 1 && Leaps[0].Body.Get() == Next);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksDecoyTest,
							"Cataclysm.SkillLooksShapes.FoulWakesShapeSinksOrWithItsEnchantmentStandsAndBursts")

bool FCataclysmLooksDecoyTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Wake = TEXT("Demonic_Wand_Movement");
	for (const bool bStands : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bStands)
		{
			Worn.Add({UCataclysmMovementSkill::BlinkLeavesADecoySecondsStat, 3.0f});
		}
		FSkillInUse Scene(TEXT("Wand"), Wake, Worn);
		Give(Scene.Answer, Wake, {EMoment::Leave, EMoment::Stands, EMoment::Hit}, ESize::Body);
		Give(Scene.Answer, Wake, {EMoment::Rupture}, ESize::Radius);
		UCataclysmMovementSkill* const Its = Cast<UCataclysmMovementSkill>(Scene.Its);
		if (!TestTrue(TEXT("set-up: Foul Wake"), Its != nullptr)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Its, FVector(-6.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		TestTrue(TEXT("CONTROL: the user has gone"), Scene.User.Character->GetActorLocation().Size2D() > 3.0f * M);
		const auto Sinks = Scene.At(EMoment::Leave);
		const auto Stands = Scene.At(EMoment::Stands);
		TestEqual(bStands ? TEXT("**NOTHING SINKS WHERE THE SHAPE STANDS**") : TEXT("**THE SHAPE SINKS WHERE THE USER STOOD**"), Sinks.Num(), bStands ? 0 : 1);
		if (!TestEqual(bStands ? TEXT("**THE SHAPE STANDS**") : TEXT("and none stands"), Stands.Num(), bStands ? 1 : 0))
		{
			return false;
		}
		if (!bStands)
		{
			TestTrue(TEXT("there"), Sinks.Num() == 1 && Sinks[0].At.Size2D() < 0.5f * M);
			continue;
		}
		ACataclysmMinion* const Decoy = Its->DecoyLeft.Get();
		if (!TestNotNull(TEXT("set-up: the decoy. If not, DT_MinionTypes may be older than the CSV"), Decoy))
		{
			return false;
		}
		TestTrue(TEXT("the look hangs on the decoy"), Stands[0].Body.Get() == Decoy);
		const UStaticMeshComponent* const Cone = Decoy->FindComponentByClass<UStaticMeshComponent>();
		// THE FIGURE NEEDS THE EMBERS' MATERIAL AND THE PLAYER'S MESH, which a worktree without the art may lack: then the cone stays.
		if (Scene.User.Character->GetMesh()->GetSkeletalMeshAsset())
		{
			TestTrue(TEXT("**AND ITS PLAIN CONE IS NOT SEEN**"), Cone && Cone->bHiddenInGame);
		}
		const FVector Stood = Decoy->GetActorLocation();
		TestEqual(TEXT("CONTROL: it has not burst"), Scene.At(EMoment::Rupture).Num(), 0);
		ACataclysmEnemyCharacter* const Beside = EnemyAt(Scene.World, Stood + FVector(0.0f, 1.5f * M, 0.0f));
		TestEqual(TEXT("CONTROL: nobody has been struck"), Scene.At(EMoment::Hit).Num(), 0);
		CataclysmTestWorld::RunClock(Scene.World, 2.6f);
		const auto Struck = Scene.At(EMoment::Hit);
		TestTrue(TEXT("**AND WHOM IT STRIKES SHOWS IT**"), Struck.Num() == 1 && Struck[0].Body.Get() == Beside);
		const auto Bursts = Scene.At(EMoment::Rupture);
		if (TestEqual(TEXT("**AFTER ITS THREE SECONDS IT BURSTS**"), Bursts.Num(), 1))
		{
			TestTrue(TEXT("where it stood"), FVector::Dist2D(Bursts[0].At, Stood) < 1.0f);
			TestEqual(TEXT("as wide as it strikes"), Bursts[0].DrawnCm, Its->ScaledRadiusCm(), 1.0f);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksLashTest,
							"Cataclysm.SkillLooksShapes.AWhipsLashIsAsLongAsItStrikesAtAnyAttackRangeAndTheEnchantedOneCracksBehindToo")

/** At about half, at the whole and at twice the attack range. Searing Lash strikes as far as five metres. */
bool FCataclysmLooksLashTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Lash = TEXT("Demonic_Whip_Heavy");
	for (const float MoreMetres : {-2.5f, 0.0f, 5.0f})
	{
		for (const bool bBehind : {false, true})
		{
			TArray<TPair<const TCHAR*, float>> Worn = {{UCataclysmSkillTemplate::MeleeReachMetresStat, MoreMetres}};
			if (bBehind)
			{
				Worn.Add({UCataclysmStrikeSkill::StrikeCracksBackPercentStat, 70.0f});
			}
			FSkillInUse Scene(TEXT("Whip"), Lash, Worn);
			Give(Scene.Answer, Lash, {EMoment::Way}, ESize::Length);
			const float Reach = (5.0f + MoreMetres) * M;
			const auto Enemy = [&Scene](float Cm) { return EnemyAt(Scene.World, FVector(Cm, 0.0f, 0.0f)); };
			ACataclysmEnemyCharacter* const Within = Enemy(Reach - 60.0f);
			ACataclysmEnemyCharacter* const Beyond = Enemy(Reach + 200.0f);
			if (!TestTrue(TEXT("set-up: Searing Lash and two enemies"), Scene.Its && Within && Beyond))
			{
				return false;
			}
			const float Whole = UCataclysmTargeting::AbilitySystemOf(Within)->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
			if (!TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Within->GetActorLocation())))
			{
				return false;
			}
			CataclysmTestWorld::RunClock(Scene.World, 1.2f);
			const auto Left = [](AActor* Of) { return UCataclysmTargeting::AbilitySystemOf(Of)->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); };
			TestTrue(TEXT("CONTROL: it strikes the one within its reach"), Left(Within) < Whole);
			TestEqual(TEXT("CONTROL: and not the one beyond it"), Left(Beyond), Whole);
			const auto Ways = Scene.At(EMoment::Way);
			if (!TestEqual(bBehind ? TEXT("**ONE AHEAD AND ONE BEHIND**") : TEXT("one lash"), Ways.Num(), bBehind ? 2 : 1))
			{
				return false;
			}
			for (const FCataclysmSkillVisuals::FAsked& One : Ways)
			{
				TestEqual(TEXT("**AS LONG AS IT STRIKES**"), One.DrawnCm, Reach, 2.0f);
			}
			TestTrue(TEXT("ahead"), (Ways[0].Toward.X * Ways.Last().Toward.X < 0.0) == bBehind);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksGatheringTest,
							"Cataclysm.SkillLooksShapes.TheHeapLiesWhereTheEnemiesAreGatheredAndACordRunsToEach")

bool FCataclysmLooksGatheringTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Gathering = TEXT("Demonic_Whip_Ultimate");
	for (const bool bAtTheAim : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bAtTheAim)
		{
			Worn.Add({UCataclysmSkillTemplate::GathersAtAimWithinMetresStat, 12.0f});
		}
		FSkillInUse Scene(TEXT("Whip"), Gathering, Worn);
		Give(Scene.Answer, Gathering, {EMoment::Way}, ESize::Body);
		Give(Scene.Answer, Gathering, {EMoment::Dragged}, ESize::Length);
		const FVector Aimed(6.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* const One = EnemyAt(Scene.World, FVector(5.0f * M, 5.0f * M, 0.0f));
		ACataclysmEnemyCharacter* const Other = EnemyAt(Scene.World, FVector(5.0f * M, -5.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: The Gathering and two enemies"), Scene.Its && One && Other)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Aimed)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		const auto Heaps = Scene.At(EMoment::Way);
		if (TestEqual(TEXT("one heap"), Heaps.Num(), 1))
		{
			TestTrue(bAtTheAim ? TEXT("**THE HEAP LIES AT THE AIMED PLACE**") : TEXT("**THE HEAP LIES AT THE USER'S FEET**"),
					 FVector::Dist2D(Heaps[0].At, bAtTheAim ? Aimed : FVector::ZeroVector) < 0.5f * M);
		}
		TestEqual(TEXT("**A CORD TO EACH OF THE TWO**"), Scene.At(EMoment::Dragged).Num(), 2);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksReelTest,
							"Cataclysm.SkillLooksShapes.ReelsLineIsSeenAsItsUserGoesAndACordOnTheEnemyItHaulsInInstead")

bool FCataclysmLooksReelTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Reel = TEXT("Demonic_Whip_Movement");
	for (const bool bHauls : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bHauls)
		{
			Worn.Add({UCataclysmMovementSkill::MovementHaulsTheEnemyInStat, 1.0f});
		}
		FSkillInUse Scene(TEXT("Whip"), Reel, Worn);
		Give(Scene.Answer, Reel, {EMoment::Leave, EMoment::Dragged}, ESize::Length);
		Give(Scene.Answer, Reel, {EMoment::Hit}, ESize::Body);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(7.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: Reel and an enemy"), Scene.Its && Enemy)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		TestEqual(TEXT("CONTROL: whether the user has gone"), Scene.User.Character->GetActorLocation().Size2D() > 3.0f * M, !bHauls);
		TestEqual(bHauls ? TEXT("no line for a user who stays") : TEXT("**THE LINE THE USER IS PULLED ALONG**"), Scene.At(EMoment::Leave).Num(), bHauls ? 0 : 1);
		const auto Hits = Scene.At(EMoment::Hit);
		TestTrue(TEXT("**THE ENEMY IT STRIKES SHOWS THE BLOW, BOTH WAYS**"), Hits.Num() == 1 && Hits[0].Body.Get() == Enemy);
		if (bHauls)
		{
			const auto Cords = Scene.At(EMoment::Dragged);
			TestTrue(TEXT("**A CORD ON THE ENEMY IT HAULS IN**"), Cords.Num() == 1 && Cords[0].Body.Get() == Enemy);
		}
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksOwnCurseEndsTest,
							"Cataclysm.SkillLooksShapes.TheSignOfOneSkillsCurseEndsWithThatCurseThoughAnotherKeepsItsKindOnTheEnemy")

/**
 * The hex lasts six seconds and Anathema's curse ten. SOMETHING ELSE'S SHRED STANDS ON for thirty: the sign goes all the same, and one that is
 * the sign of Shred itself stays.
 */
bool FCataclysmLooksOwnCurseEndsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	struct FCase
	{
		const TCHAR* Skill;
		EMoment Moment;
		float LastsSeconds;
	};
	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	const FString ShredsName = Shred.ToString();
	FCataclysmSkillVisual OfOne = {TEXT("War_Sword_Heavy"), EMoment::Wound, TEXT("/Game/None.None"), ESize::Body, 100.0f, 12};
	TestEqual(TEXT("one that names no condition stays with everything its skill leaves"), FCataclysmSkillVisuals::WhatKeeps(OfOne, {Burn, Shred}).Num(), 2);
	OfOne.KeptByTag = *ShredsName;
	const TArray<FGameplayTag> Keeps = FCataclysmSkillVisuals::WhatKeeps(OfOne, {Burn, Shred});
	TestTrue(TEXT("**AND ONE THAT NAMES ITS CONDITION WITH THAT ALONE**"), Keeps.Num() == 1 && Keeps[0] == Shred);
	for (const FCase& Case : {FCase{TEXT("Demonic_Wand_Support"), EMoment::Cursed, 6.0f}, FCase{TEXT("Demonic_Wand_Ultimate"), EMoment::Wound, 10.0f}})
	{
		Signs = FSigns();
		// THE SECOND KEEPS A MOMENT FOR A CURSE BECAUSE THAT IS WHAT MAKES ITS WOUND ITS CURSE'S.
		WornAt = {{FName(Case.Skill), Case.Moment}, {FName(Case.Skill), EMoment::Cursed}, {TheSkill, EMoment::Wound}};
		ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
		FSkillInUse Scene(TEXT("Wand"), Case.Skill);
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: the skill and an enemy"), Scene.Its && Enemy)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
		{
			return false;
		}
		for (float Waited = 0.0f; Signs.Lasting.IsEmpty() && Waited < 3.0f; Waited += 0.05f)
		{
			CataclysmTestWorld::RunClock(Scene.World, 0.05f);
		}
		const FString Name(Case.Skill);
		if (!TestEqual(*(Name + TEXT(": set-up: one sign is worn")), Signs.Lasting.Num(), 1))
		{
			return false;
		}
		const TWeakObjectPtr<AActor> Its = Signs.Lasting[0];
		TestTrue(*(Name + TEXT(": **AND IS TOLD HOW LONG THAT IS**")),
				 Scene.Answer.Asked.ContainsByPredicate([&Case](const FCataclysmSkillVisuals::FAsked& One)
				 { return !One.Path && One.Moment == Case.Moment && FMath::IsNearlyEqual(One.Seconds, Case.LastsSeconds, 0.01f); }));
		CataclysmTestWorld::RunClock(Scene.World, 0.5f);
		TestTrue(TEXT("set-up: something else lays Shred as well"),
				 UCataclysmSkillEffects::ApplyNamedEffect(Scene.User.Character, Enemy, Shred, 30.0f, 10.0f, TEXT("Demonic")));
		FCataclysmSkillVisuals::BeginWound(*Scene.User.Character, *Enemy, TheSkill, TEXT("Demonic"), FVector::ZeroVector, MakeArrayView(&Shred, 1));
		if (!TestEqual(TEXT("set-up: and Shred's own sign is worn"), Signs.Lasting.Num(), 2))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(Scene.World, Case.LastsSeconds - 1.5f);
		TestTrue(*(Name + TEXT(": **IT STANDS WHILE ITS CURSE DOES**")), Its.IsValid());
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestTrue(TEXT("CONTROL: the enemy still carries Shred"), UCataclysmSkillEffects::HasTag(Enemy, Shred));
		TestEqual(TEXT("**A COPY ON ONE THAT CARRIES IT LONGER LASTS AS LONG AS THE SKILL LAYS IT, AND NO LONGER**"), Scene.Its->SecondsOfACopyOn(Enemy),
				  Case.LastsSeconds, 0.01f);
		TestEqual(TEXT("and on one that carries none as long as the design gives it"),
				  Scene.Its->SecondsOfACopyOn(EnemyAt(Scene.World, FVector(-9.0f * M, 0.0f, 0.0f))),
				  UCataclysmSkillEffects::NumbersForEffectTag(Shred).DurationSeconds, 0.01f);
		TestFalse(*(Name + TEXT(": **AND GOES WITH IT**")), Its.IsValid());
		TestTrue(TEXT("**AND THE SIGN OF SHRED ITSELF STAYS**"), Signs.Lasting[1].IsValid());

		// A NEW USE BEGINS IT ANEW.
		Scene.Its->DrawItsCurseOn(Enemy, 2.0f);
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		Scene.Its->DrawItsCurseOn(Enemy, 2.0f);
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		TestTrue(TEXT("**LAID AGAIN, IT LASTS FROM THEN**"), Signs.Lasting.Last().IsValid());
		CataclysmTestWorld::RunClock(Scene.World, 1.0f);
		TestFalse(TEXT("and no longer"), Signs.Lasting.Last().IsValid());
	}

	// A SKILL WITH NO LOOK FOR ITS CURSE: its sign has no latest end, and is told how long the skill's own effects last all the same.
	const TCHAR* const Lash = TEXT("Demonic_Whip_Heavy");
	Signs = FSigns();
	WornAt = {{FName(Lash), EMoment::Wound}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	FSkillInUse Scene(TEXT("Whip"), Lash);
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Searing Lash and an enemy"), Scene.Its && Enemy))
	{
		return false;
	}
	Scene.Its->Params.Effect = TEXT("Shred");
	Scene.Its->Params.EffectDuration = 7.0f;
	Scene.Its->DrawItsWoundOn(*Enemy, FVector::ZeroVector);
	const auto Told = Scene.At(EMoment::Wound);
	TestTrue(TEXT("**ITS SIGN HAS NO LATEST END AND KNOWS ITS SKILL'S SECONDS**"),
			 Told.Num() == 1 && Told[0].Seconds == 0.0f && FMath::IsNearlyEqual(Told[0].LaidSeconds, 7.0f, 0.01f));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksLongerCurseTest,
							"Cataclysm.SkillLooksShapes.ACurseThatIsMadeLongerKeepsItsMarkAndAnotherSkillsMarkGoesAtItsOwnTime")

/** The hex lasts six seconds. A death in the user's aura makes it two longer (`LengthenAllOf`): its mark goes with it, at eight. */
bool FCataclysmLooksLongerCurseTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Hex = TEXT("Demonic_Wand_Support");
	Signs = FSigns();
	WornAt = {{FName(Hex), EMoment::Cursed}, {TheSkill, EMoment::Cursed}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	FSkillInUse Scene(TEXT("Wand"), Hex);
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the hex and an enemy"), Scene.Its && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, Enemy->GetActorLocation())))
	{
		return false;
	}
	for (float Waited = 0.0f; Signs.Lasting.IsEmpty() && Waited < 3.0f; Waited += 0.05f)
	{
		CataclysmTestWorld::RunClock(Scene.World, 0.05f);
	}
	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	FCataclysmSkillVisuals::BeginWound(*Scene.User.Character, *Enemy, TheSkill, TEXT("Demonic"), FVector::ZeroVector, MakeArrayView(&Shred, 1),
									   EMoment::Cursed, 6.0f);
	if (!TestEqual(TEXT("set-up: the hex's mark and another skill's"), Signs.Lasting.Num(), 2))
	{
		return false;
	}
	const TWeakObjectPtr<AActor> Its = Signs.Lasting[0];
	const TWeakObjectPtr<AActor> Another = Signs.Lasting[1];
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	UCataclysmSupportCurses::LengthenAllOf(Scene.User.Character, 2.0f, 8.0f);
	CataclysmTestWorld::RunClock(Scene.World, 5.6f);
	TestTrue(TEXT("CONTROL: the enemy is still cursed after 6.6 seconds"), UCataclysmSkillEffects::HasTag(Enemy, Shred));
	TestTrue(TEXT("**AND STILL SHOWS IT**"), Its.IsValid());
	TestFalse(TEXT("CONTROL: another skill's mark went after its six"), Another.IsValid());
	CataclysmTestWorld::RunClock(Scene.World, 2.0f);
	TestFalse(TEXT("**AND THE HEX'S AFTER EIGHT**"), Its.IsValid());
	return true;
}

namespace CataclysmSkillLooksShapesTest
{
	TArray<TWeakObjectPtr<AActor>> Anew;

	/** One that is begun anew when its reach changes, as Pall of Ending's grey floor is. */
	const FCataclysmOtherLook AnewLook = {
		[](FName, TOptional<EMoment>) { return false; }, [](FName) { return TArray<FString>(); },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) {}, &MakeOne,
		[](AActor& Shown) { return Anew.Contains(&Shown) && Shown.Destroy(); }, /*SetStrength=*/nullptr, /*bBeginsAnewToResize=*/true};
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksResizeAllTest, "Cataclysm.SkillLooksShapes.WhenOneOfAnAurasLooksBeginsAnewToGrowTheOthersEndWithIt")

/** The skill begins its looks again only when none is seen, so what stays would keep the ended one away for good. */
bool FCataclysmLooksResizeAllTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	ON_SCOPE_EXIT { Signs = FSigns(); Anew.Reset(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&SignsLook);
	Answer.InPlaceOfTheOtherLooks.Add(&AnewLook);
	const auto Stands = [World]() { return World->SpawnActor<ATargetPoint>(FVector::ZeroVector, FRotator::ZeroRotator); };

	AActor* const Grows = Stands();
	Signs.Lasting.Add(Grows);
	FCataclysmSkillVisuals::Resize({Grows}, 1.5f);
	TestTrue(TEXT("CONTROL: alone, one that can grow does"), IsValid(Grows) && Signs.Ended.IsEmpty()
			 && FMath::IsNearlyEqual(Grows->GetRootComponent()->GetRelativeScale3D().X, 1.5, 0.001));

	AActor* const Floor = Stands();
	Anew.Add(Floor);
	const TArray<TWeakObjectPtr<UObject>> Both = {Grows, Floor};
	FCataclysmSkillVisuals::Resize(Both, 1.5f);
	TestEqual(TEXT("**THE OTHER ENDS WITH THE ONE THAT BEGINS ANEW**"), Signs.Ended.Num(), 1);
	TestFalse(TEXT("**SO THAT NONE IS SEEN AND THE SKILL BEGINS BOTH AGAIN**"), FCataclysmSkillVisuals::IsAnySeen(Both));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksOwnFireTest,
							"Cataclysm.SkillLooksShapes.ConflagrationsFlamesGoWithItsOwnFireThoughAnothersBurnStandsOn")

/** The burn lasts four seconds and is laid anew every second. SOMETHING ELSE'S BURN AND SHRED STAND ON for thirty. */
bool FCataclysmLooksOwnFireTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Fire = TEXT("Demonic_All_Aura");
	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	Signs = FSigns();
	WornAt = {{FName(Fire), EMoment::Cursed}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	FSkillInUse Scene(TEXT("Wand"), Fire);
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	ACataclysmEnemyCharacter* const Enemy = EnemyAt(Scene.World, FVector(2.0f * M, 0.0f, 0.0f));
	const auto LayAnothers = [&]()
	{
		return UCataclysmSkillEffects::ApplyDamageOverTime(Scene.User.Character, Enemy, 1.0f, 30.0f, Burn, /*bScalesWithInstigator=*/false)
			&& UCataclysmSkillEffects::ApplyNamedEffect(Scene.User.Character, Enemy, Shred, 30.0f, 10.0f, TEXT("Demonic"));
	};
	if (!TestTrue(TEXT("set-up: the aura and an enemy"), Scene.Its && Enemy)
		|| !TestTrue(TEXT("set-up: the enemy burns already and has its resistance cut"), LayAnothers())
		|| !TestTrue(TEXT("set-up: it is switched on"), Scene.User.UseAimedAt(*Scene.Its, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 0.5f);
	TestEqual(TEXT("**ANOTHER'S FIRE SHOWS NO FLAMES OF THE AURA'S**"), Signs.Lasting.Num(), 0);
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	if (!TestEqual(TEXT("**ITS OWN DOES**, from the first pulse on"), Signs.Lasting.Num(), 1))
	{
		return false;
	}
	const TWeakObjectPtr<AActor> Its = Signs.Lasting[0];
	CataclysmTestWorld::RunClock(Scene.World, 6.0f);
	TestTrue(TEXT("**LAID ANEW EVERY SECOND, THE SAME ONE GOES ON** past the burn's four"), Its.IsValid() && Signs.Lasting.Num() == 1);
	Scene.User.System->CancelAbilityHandle(Scene.Its->GetCurrentAbilitySpecHandle());
	TestTrue(TEXT("set-up: another's burn and Shred are laid again"), LayAnothers());
	CataclysmTestWorld::RunClock(Scene.World, 2.0f);
	TestTrue(TEXT("**IT STAYS AFTER THE AURA WHILE THE AURA'S FIRE LASTS**"), Its.IsValid());
	CataclysmTestWorld::RunClock(Scene.World, 2.5f);
	TestTrue(TEXT("CONTROL: the enemy still burns and its resistance is still cut"),
			 UCataclysmSkillEffects::HasTag(Enemy, Burn) && UCataclysmSkillEffects::HasTag(Enemy, Shred));
	TestFalse(TEXT("**AND GOES WITH IT, THOUGH ANOTHER'S BURN STANDS ON**"), Its.IsValid());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksRingGrowsTest,
							"Cataclysm.SkillLooksShapes.AnAurasRingIsAsWideAsItReachesWhenThatChangesWhileItIsOn")

bool FCataclysmLooksRingGrowsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Aura = TEXT("Demonic_All_Aura");
	const TCHAR* const Area = UCataclysmItemModifiers::AreaOfEffectStat;
	Signs = FSigns();
	WornAt = {{FName(Aura), EMoment::While}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	FSkillInUse Scene(TEXT("Wand"), Aura, {{Area, 100.0f}});
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	if (!TestTrue(TEXT("set-up: Conflagration is on"), Scene.Its && Scene.User.UseAimedAt(*Scene.Its, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.5f);
	if (!TestTrue(TEXT("set-up: one ring"), Signs.Lasting.Num() == 1 && Signs.Lasting[0].IsValid()))
	{
		return false;
	}
	const float Before = Scene.Its->ScaledRadiusCm();
	const double DrawnBefore = Signs.Lasting[0]->GetActorScale3D().X;
	for (const float Percent : {160.0f, 80.0f})
	{
		Wears(Scene.User, {{Area, Percent}});
		const float Reaches = Scene.Its->ScaledRadiusCm();
		TestEqual(TEXT("set-up: it reaches as far as the area says"), Reaches, Before * Percent / 100.0f, 1.0f);
		CataclysmTestWorld::RunClock(Scene.World, 1.5f);
		if (!TestTrue(TEXT("it is not begun again"), Signs.Lasting.Num() == 1 && Signs.Lasting[0].IsValid()))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("**AT %.0f PERCENT THE RING IS AS WIDE AS IT REACHES**"), Percent),
				  static_cast<float>(Signs.Lasting[0]->GetActorScale3D().X / DrawnBefore), Reaches / Before, 0.01f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksFloorKeepsDirectionTest,
							"Cataclysm.SkillLooksShapes.WhatLiesOnTheFloorRoundABodyKeepsItsDirectionWhenTheBodyTurns")

/** The owner on Conflagration's ring, 2026-12-24: "it spins with you when you turn which is super annoying". */
bool FCataclysmLooksFloorKeepsDirectionTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(/*bEveryEffectLoads=*/true);
	Answer.bHangsStandIns = true;
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRotator Before(0.0, 30.0, 0.0);
	const FRotator Turned(0.0, 120.0, 0.0);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* const Carriers[] = {World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, Before, Spawn),
								World->SpawnActor<ACataclysmMinion>(FVector(10.0f * M, 0.0f, 0.0f), Before, Spawn), EnemyAt(World, FVector(20.0f * M, 0.0f, 0.0f))};
	// EVERY MOMENT THAT LASTS ON A BODY as a whole and on no part of it.
	const EMoment OnABody[] = {EMoment::While, EMoment::HeldOn, EMoment::Sheltered, EMoment::Cursed, EMoment::Carried, EMoment::Ploughs, EMoment::Commanded, EMoment::Stands,
							   EMoment::DeviceHolds};
	TSet<FString> Kept;
	int32 Turns = 0;
	for (AActor* const Carrier : Carriers)
	{
		if (!TestNotNull(TEXT("set-up: a player, a minion and an enemy"), Carrier))
		{
			return false;
		}
		Carrier->SetActorRotation(Before);
		Answer.StandIns.Reset();
		TSet<TPair<FName, uint8>> Begun;
		for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
		{
			const TPair<FName, uint8> One(FName(Visual.SkillRow), static_cast<uint8>(Visual.Moment));
			if (MakeArrayView(OnABody).Contains(Visual.Moment) && !Begun.Contains(One))
			{
				Begun.Add(One);
				FCataclysmSkillVisuals::BeginLasting(Carrier, One.Key, NAME_None, Visual.Moment, nullptr, NAME_None, FVector::ZeroVector, /*RadiusCm=*/4.0f * M);
			}
		}
		// AND WHAT A BLOW OR A CURSE LEAVES ON ONE, which begins by another way: an aura that sets alight lays its flames at the feet by this one.
		const int32 FirstWound = Answer.StandIns.Num();
		Begun.Reset();
		for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
		{
			const TPair<FName, uint8> One(FName(Visual.SkillRow), static_cast<uint8>(Visual.Moment));
			if ((Visual.Moment == EMoment::Cursed || Visual.Moment == EMoment::HeldOn || Visual.Moment == EMoment::Wound) && !Begun.Contains(One))
			{
				Begun.Add(One);
				FCataclysmSkillVisuals::BeginWound(*Carriers[0], *Carrier, One.Key, NAME_None, Carrier->GetActorLocation(), {}, Visual.Moment);
			}
		}
		for (const TCHAR* const Row : {TEXT("Demonic_All_Aura"), TEXT("Demonic_Greataxe_Support")})
		{
			TestTrue(*FString::Printf(TEXT("set-up: %s leaves one of its own on %s"), Row, *Carrier->GetClass()->GetName()),
					 MakeArrayView(Answer.StandIns).RightChop(FirstWound).ContainsByPredicate([Row](const auto& One)
			{ return One.Key->KeepsItsDirection() && FName(One.Key->SkillRow) == FName(Row); }));
		}
		TArray<double> Yaws;
		for (const TPair<const FCataclysmSkillVisual*, TWeakObjectPtr<USceneComponent>>& One : Answer.StandIns)
		{
			Yaws.Add(One.Value.IsValid() ? One.Value->GetComponentRotation().Yaw : 0.0);
		}
		const FVector From = Carrier->GetActorLocation();
		Carrier->SetActorLocationAndRotation(From + FVector(3.0f * M, 0.0f, 0.0f), Turned);
		for (int32 Index = 0; Index < Answer.StandIns.Num(); ++Index)
		{
			const FCataclysmSkillVisual& Visual = *Answer.StandIns[Index].Key;
			const USceneComponent* const Hung = Answer.StandIns[Index].Value.Get();
			const FString Name = FString::Printf(TEXT("%s at moment %d on %s"), Visual.SkillRow, static_cast<int32>(Visual.Moment), *Carrier->GetClass()->GetName());
			if (!TestNotNull(*(TEXT("set-up: it hangs there: ") + Name), Hung))
			{
				continue;
			}
			const double By = FMath::Abs(FRotator::NormalizeAxis(Hung->GetComponentRotation().Yaw - Yaws[Index]));
			const bool bOnTheFloor = Visual.Size == ESize::Radius || Visual.bOnTheFloor;
			if (bOnTheFloor)
			{
				Kept.Add(Visual.SkillRow);
				TestEqual(*(TEXT("**IT KEEPS ITS DIRECTION AS THE BODY TURNS**: ") + Name), By, 0.0, 0.1);
				TestEqual(*(TEXT("and it has that direction from the start: ") + Name), Yaws[Index], 0.0, 0.1);
			}
			else
			{
				++Turns;
				TestEqual(*(TEXT("**AND WHAT IS FASTENED TO THE BODY TURNS WITH IT**: ") + Name), By, 90.0, 0.1);
			}
			TestEqual(*(TEXT("both go where it goes: ") + Name), FVector::Dist2D(Hung->GetComponentLocation(), Carrier->GetActorLocation()), 0.0, 1.0);
		}
	}
	for (const TCHAR* const Row : {TEXT("Demonic_All_Aura"), TEXT("Demonic_Fist_Ultimate"), TEXT("Death_All_Aura"), TEXT("Death_Greatsword_Support"), TEXT("War_All_Aura"),
								   TEXT("Demonic_Greataxe_Support")})
	{
		TestTrue(*FString::Printf(TEXT("%s has something on the floor"), Row), Kept.Contains(Row));
	}
	TestTrue(TEXT("CONTROL: some looks are fastened to the body"), Turns > 0);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksBurntRingTest,
							"Cataclysm.SkillLooksShapes.TheBurntStripIsAsWideAsItsAuraAndGoesWithItsBearerWithoutTurning")

/** One flat model for Conflagration and Living Pyre, 2026-12-25. How it glows is its material's, and is judged in pictures. */
bool FCataclysmLooksBurntRingTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const FCataclysmOtherLook& Look = FCataclysmBurntRing::Look();
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* const Bearer = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(300.0, 0.0, 0.0), FRotator(0.0, 30.0, 0.0), Spawn);
	if (!TestNotNull(TEXT("set-up: somebody bears it"), Bearer))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = Bearer->GetActorLocation();
	Place.RadiusCm = 6.0f * M;
	TestNull(TEXT("CONTROL: no other skill has it"), Look.Begin(*Bearer, TEXT("Demonic_Fist_Support"), EMoment::While, TEXT("Demonic"), Place, Bearer->GetRootComponent()));
	TestFalse(TEXT("nor another moment of the same"), Look.Has(TEXT("Demonic_All_Aura"), EMoment::Cursed));
	TArray<float> Glows;
	for (const TCHAR* const Row : {TEXT("Demonic_All_Aura"), TEXT("Demonic_Fist_Ultimate")})
	{
		Bearer->SetActorLocationAndRotation(Place.At, FRotator(0.0, 30.0, 0.0));
		ACataclysmModelLook* const Ring = Cast<ACataclysmModelLook>(Look.Begin(*Bearer, Row, EMoment::While, TEXT("Demonic"), Place, Bearer->GetRootComponent()));
		const UInstancedStaticMeshComponent* const Drawn = Ring ? Ring->DrawnWith(FCataclysmBurntRing::Model) : nullptr;
		FTransform Stands;
		if (!TestTrue(*FString::Printf(TEXT("**%s HAS ITS STRIP**"), Row), Drawn && Drawn->GetInstanceCount() == 1 && Drawn->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true)))
		{
			return false;
		}
		TestEqual(TEXT("**AS WIDE AS THE AURA REACHES**, of a model made for four metres"), static_cast<float>(Stands.GetScale3D().X), 1.5f, 0.001f);
		TestEqual(TEXT("the reach it is made for lies inside its model"), FMath::Clamp(FCataclysmBurntRing::MadeForCm, 0.0f, static_cast<float>(Drawn->GetStaticMesh()->GetBounds().BoxExtent.X)),
				  FCataclysmBurntRing::MadeForCm);
		TestTrue(TEXT("under the skill's own flames and under every warning"), Drawn->TranslucencySortPriority < FCataclysmEnemyVisuals::DrawnBeforeWarnings);
		Glows.Add(Drawn->PerInstanceSMCustomData[3]);
		Bearer->SetActorLocationAndRotation(Place.At + FVector(0.0, 250.0, 0.0), FRotator(0.0, 140.0, 0.0));
		Drawn->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
		TestEqual(TEXT("**IT GOES WHERE ITS BEARER GOES**"), FVector::Dist2D(Stands.GetLocation(), Bearer->GetActorLocation()), 0.0, 0.5);
		TestEqual(TEXT("**AND DOES NOT TURN WITH THEM**"), static_cast<double>(Stands.Rotator().Yaw), 0.0, 0.1);
		TestTrue(TEXT("it is ended as what it is"), Look.End(*Ring) && Ring->IsEnding());
	}
	TestTrue(TEXT("Living Pyre's glows in more places"), Glows[1] > Glows[0]);
	TestFalse(TEXT("CONTROL: another actor is not one"), Look.End(*Bearer));
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksTetherRoomTest,
							"Cataclysm.SkillLooksShapes.ATethersChainWaitsForRoomAndIsDrawnAgainWhenSomethingEndedIt")

bool FCataclysmLooksTetherRoomTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Row = TEXT("Demonic_Whip_Special");
	TestEqual(TEXT("**THE CHAINS OF FOUR USES ON FOUR ENEMIES FIT**"), FCataclysmSkillVisuals::MostAtOnce(Row, EMoment::Between), 4 * 6);
	Signs = FSigns();
	WornAt = {{FName(Row), EMoment::Between}};
	ON_SCOPE_EXIT { Signs = FSigns(); WornAt.Reset(); };
	FSkillInUse Scene(TEXT("Whip"), Row);
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&WornLook);
	Scene.Answer.bNoRoom = true;
	UCataclysmProjectileSkill* const Tether = Cast<UCataclysmProjectileSkill>(Scene.Its);
	ACataclysmEnemyCharacter* const One = EnemyAt(Scene.World, FVector(4.0f * M, -1.5f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: Tether and its enemies"), Tether && One && EnemyAt(Scene.World, FVector(4.0f * M, 1.5f * M, 0.0f)))
		|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Tether, One->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(Scene.World, 1.0f);
	ACataclysmTether* const Line = Tether->Tethered.Get();
	if (!TestNotNull(TEXT("set-up: the line holds"), Line))
	{
		return false;
	}
	Line->DrawItself();
	TestTrue(TEXT("**WITH NO ROOM NOTHING IS DRAWN**"), Signs.Lasting.IsEmpty() && !Line->IsDrawn());
	Scene.Answer.bNoRoom = false;
	Line->DrawItself();
	TestTrue(TEXT("**AND THE CHAIN AS SOON AS THERE IS SOME**"), Signs.Lasting.Num() == 1 && Line->IsDrawn());
	Line->DrawItself();
	TestEqual(TEXT("once"), Signs.Lasting.Num(), 1);
	if (Signs.Lasting.Num() == 1 && Signs.Lasting[0].IsValid())
	{
		Signs.Lasting[0]->Destroy();
	}
	TestFalse(TEXT("ended by something else, it counts as drawn no more"), Line->IsDrawn());
	Line->DrawItself();
	TestTrue(TEXT("**AND IS DRAWN AGAIN**"), Signs.Lasting.Num() == 2 && Line->IsDrawn());

	// THE SAME TWO BOUND ONCE MORE, the other way round: one chain is seen between them, until that line has gone.
	ACataclysmTether* const Second = ACataclysmTether::Bind(Scene.User.Character, {Line->Second.Get(), Line->First.Get()}, 500.0f, 20.0f, 50.0f, Tether);
	if (!TestNotNull(TEXT("set-up: they are bound again"), Second))
	{
		return false;
	}
	Second->DrawItself();
	TestTrue(TEXT("**TWO BOUND TWICE HAVE ONE CHAIN**"), Signs.Lasting.Num() == 2 && !Second->IsDrawn());
	Line->Destroy();
	Second->DrawItself();
	TestTrue(TEXT("**WHICH STAYS WHEN THE FIRST LINE ENDS**"), Signs.Lasting.Num() == 3 && Second->IsDrawn());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWalkedChargeTest,
							"Cataclysm.SkillLooksShapes.AWalkedChargeShowsEachItStrikesOnItsWayAndItsArrivalOnce")

/** Inexorable, fourteen metres in a second and a half. The test world's clock moves no body, so the test walks it. */
bool FCataclysmLooksWalkedChargeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	const TCHAR* const Row = TEXT("Demonic_Greatsword_Movement");
	for (const bool bDriftsBack : {false, true})
	{
		TArray<TPair<const TCHAR*, float>> Worn;
		if (bDriftsBack)
		{
			Worn.Add({UCataclysmMovementSkill::MovementDriftsBackStat, 1.0f});
		}
		FSkillInUse Scene(TEXT("Greatsword"), Row, Worn);
		Give(Scene.Answer, Row, {EMoment::Hit, EMoment::Arrive}, ESize::Body);
		const FVector Stands(5.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* const Near = EnemyAt(Scene.World, Stands);
		EnemyAt(Scene.World, FVector(5.0f * M, 8.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: Inexorable and its enemies"), Scene.Its && Near)
			|| !TestTrue(TEXT("set-up: it is used"), Scene.User.UseAimedAt(*Scene.Its, FVector(12.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		float Farthest = 0.0f;
		for (int32 Step = 0; Step < 40; ++Step)
		{
			const FVector Along = UCataclysmMovementSkill::AdvanceDirectionFor(Scene.User.Character);
			Scene.User.Character->SetActorLocation(Scene.User.Character->GetActorLocation() + Along * 0.9f * M);
			CataclysmTestWorld::RunClock(Scene.World, 0.1f);
			// BACK TO ITS PLACE, from which the blow has thrown it.
			Near->SetActorLocation(Stands);
			Farthest = FMath::Max(Farthest, static_cast<float>(Scene.User.Character->GetActorLocation().X));
		}
		TestFalse(TEXT("set-up: the charge is over"), Scene.Its->IsActive());
		TestTrue(TEXT("set-up: it went past the enemy"), Farthest > 9.0f * M);
		const auto Hits = Scene.At(EMoment::Hit);
		TestEqual(bDriftsBack ? TEXT("**STRUCK ON THE WAY OUT AND ON THE WAY BACK, IT SHOWS BOTH**") : TEXT("**WHOM IT RUNS INTO SHOWS THE BLOW ONCE**"),
				  Hits.Num(), bDriftsBack ? 2 : 1);
		TestFalse(TEXT("CONTROL: and nobody beside the way does"),
				  Hits.ContainsByPredicate([Near](const FCataclysmSkillVisuals::FAsked& One) { return One.Body.Get() != Near; }));
		const auto Arrivals = Scene.At(EMoment::Arrive);
		if (TestEqual(TEXT("**ONE ARRIVAL, WHERE THE WAY OUT ENDS**"), Arrivals.Num(), 1))
		{
			TestTrue(TEXT("there"), Arrivals[0].At.X > Farthest - 1.5f * M);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
