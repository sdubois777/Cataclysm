// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * SWITCHING ON AN AURA THAT ONLY RESERVES MANA IS NO USE OF A SKILL, ruled by the coordinating session on 2026-12-23, for
 * any row or node: `UCataclysmSkillTemplate::OnlySwitchesOn`. Before it, "Each skill use generates 1%-3% of your maximum
 * Fervour" paid for every second press of the aura's key, at no cost and with no wait. An aura with a cooldown or a price of
 * its own is used as before, and is the control of each test.
 */
namespace CataclysmAuraSwitchTest
{
	/** A player with health, mana and an empty Fervour pool of 100, and what it hears of its own uses. */
	struct FAuraSwitcher
	{
		explicit FAuraSwitcher(UWorld* World)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Player)
			{
				return;
			}
			Player->SetPlayerState(State);
			Player->OnRep_PlayerState();
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
			System->OnActionEvent.AddLambda([this](FName Raised) { ++Heard.FindOrAdd(Raised); });
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		float Fervour() const
		{
			return System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		int32 HeardOf(const TCHAR* Event) const { return Heard.FindRef(FName(Event)); }

		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Player);
			const FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
			T* Made = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Made)
			{
				Made->SkillName = TEXT("A skill of the aura switch tests");
				Made->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			}
			return Made;
		}

		bool SwitchOn(const UCataclysmSkillTemplate* Skill) const
		{
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		void SwitchOff(const UCataclysmSkillTemplate* Skill) const
		{
			System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		TMap<FName, int32> Heard;
	};

	/** "Each skill use generates 2% of your maximum Fervour", as an item builds it. */
	FCataclysmPoolAction FervourForEachUse()
	{
		FCataclysmPoolAction Made;
		Made.Event = FName(TEXT("skill_use"));
		Made.Pool = FName(TEXT("class_resource"));
		Made.Percent = 2.0f;
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraSwitchNoUseTest,
	"Cataclysm.AuraSwitch.SwitchingOnAnAuraThatOnlyReservesIsNoUseAndOneWithACooldownIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Feeding Dark's kind of aura, tagged as a healing skill, switched on, off and on again: no event, no Fervour, no health
 * paid, and not the last skill used, though its notice still goes out for the sound. THE CONTROL: a timed aura with a
 * cooldown, Living Pyre's kind, once.
 */
bool FCataclysmAuraSwitchNoUseTest::RunTest(const FString&)
{
	using namespace CataclysmAuraSwitchTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FAuraSwitcher Holder(World);
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestTrue(TEXT("set-up: a player and the world's events"), Holder.System && Events))
	{
		return false;
	}
	constexpr const TCHAR* Tags = TEXT("Element.Void, Type.AOE.Aura, Stat.Recovery.Regen");
	UCataclysmAuraSkill* Aura =
		Holder.Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Aura, TEXT("Radius=10; Interval=1"), Tags);
	UCataclysmAuraSkill* Timed =
		Holder.Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Support, TEXT("Radius=4; Duration=6; Interval=1"), Tags);
	if (!TestTrue(TEXT("set-up: two auras"), Aura && Timed))
	{
		return false;
	}
	Timed->CooldownOverride = 20.0f;
	Timed->ManaCostOverride = 0.0f;
	Holder.System->SetPoolActions({FervourForEachUse()});
	// EVERY SKILL COSTS A TENTH OF CURRENT HEALTH, as the Masochist's Exsanguinate asks.
	Holder.Set(UCataclysmClassResourceAttributeSet::GetAddedHealthCostOfCurrentAttribute(), 10.0f);

	int32 Notices = 0;
	const FDelegateHandle Listening =
		Events->OnSkillUsed.AddLambda([&Notices](const FCataclysmSkillUsedNotice&) { ++Notices; });
	ON_SCOPE_EXIT { Events->OnSkillUsed.Remove(Listening); };
	const uint32 UsesBefore = Events->SkillUsesSent();

	for (int32 Press = 0; Press < 2; ++Press)
	{
		TestTrue(TEXT("set-up: the aura is switched on"), Holder.SwitchOn(Aura) && Aura->IsHeld());
		Holder.SwitchOff(Aura);
	}
	TestEqual(TEXT("**switched on twice, it raised no skill_use**"), Holder.HeardOf(TEXT("skill_use")), 0);
	TestEqual(TEXT("no healing_skill_use"), Holder.HeardOf(TEXT("healing_skill_use")), 0);
	TestEqual(TEXT("and no attack_use"), Holder.HeardOf(TEXT("attack_use")), 0);
	TestEqual(TEXT("so the row gave no Fervour"), Holder.Fervour(), 0.0f, 0.001f);
	TestEqual(TEXT("no health was paid"), Holder.Health(), 1000.0f, 0.01f);
	TestFalse(TEXT("it is not the last skill used"),
			  Holder.System->IsTheLastSkillUsed(Aura->GetCurrentAbilitySpecHandle()));
	TestEqual(TEXT("no use was counted"), static_cast<int32>(Events->SkillUsesSent() - UsesBefore), 0);
	TestEqual(TEXT("and each switching on was announced, for its sound"), Notices, 2);

	TestTrue(TEXT("set-up: the timed aura is used"), Holder.SwitchOn(Timed));
	TestEqual(TEXT("CONTROL: an aura with a cooldown raises skill_use"), Holder.HeardOf(TEXT("skill_use")), 1);
	TestEqual(TEXT("CONTROL: and healing_skill_use"), Holder.HeardOf(TEXT("healing_skill_use")), 1);
	TestEqual(TEXT("CONTROL: and attack_use"), Holder.HeardOf(TEXT("attack_use")), 1);
	TestTrue(TEXT("CONTROL: the row gives Fervour for it"), Holder.Fervour() > 0.0f);
	TestTrue(TEXT("CONTROL: health was paid for it"), Holder.Health() < 1000.0f);
	TestTrue(TEXT("CONTROL: and it is the last skill used"),
			 Holder.System->IsTheLastSkillUsed(Timed->GetCurrentAbilitySpecHandle()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAuraSwitchHeldBuffTest,
	"Cataclysm.AuraSwitch.ABuffARowHoldsAsAnAuraIsOnlySwitchedOnToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Burning Wrath with its enchantment, "becomes an aura you hold", raises no use; without it, it raises one. */
bool FCataclysmAuraSwitchHeldBuffTest::RunTest(const FString&)
{
	using namespace CataclysmAuraSwitchTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FAuraSwitcher Holder(World);
	UCataclysmSelfBuffSkill* Wrath = Holder.System ? Holder.Grant<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Support,
		TEXT("Duration=10; Radius=15; Burn=1; BurnsAttackers=1; MoreDamagePer=4; ScalingSource=Burning"),
		TEXT("Item.Weapon.Greataxe, Element.Demonic, Type.Buff, Slot.Support")) : nullptr;
	if (!TestNotNull(TEXT("set-up: Burning Wrath"), Wrath))
	{
		return false;
	}
	FCataclysmStatModifier Row;
	Row.Bucket = ECataclysmStatBucket::Flat;
	Row.Source = ECataclysmModifierSource::Enchantment;
	Row.Value = 1.0f;
	TMap<FName, FCataclysmStatInputs> Inputs;
	FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmSelfBuffSkill::BuffHeldAsAuraStat));
	Line.Base = 0.0f;
	Line.Modifiers = {Row};
	Holder.System->SetStatInputs(MoveTemp(Inputs));

	TestTrue(TEXT("set-up: held as an aura, it is switched on"), Holder.SwitchOn(Wrath) && Wrath->IsHeldAsAura());
	TestEqual(TEXT("**which raises no skill_use**"), Holder.HeardOf(TEXT("skill_use")), 0);
	Holder.SwitchOff(Wrath);
	Holder.System->SetStatInputs(TMap<FName, FCataclysmStatInputs>());
	TestTrue(TEXT("set-up: without the row it is used"), Holder.SwitchOn(Wrath));
	TestEqual(TEXT("CONTROL: which raises one"), Holder.HeardOf(TEXT("skill_use")), 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
