// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"

/**
 * War's Axe and Fist for the film of the skills, `-CataclysmSkillFilmType=War`. RIGHT IN THE PICTURE IS +Y. The Warhammer and the Greataxe stand in
 * CataclysmWarHeavyFilm.cpp. NOT FILMED, because the stage has no wall and nobody who staggers the player: a body thrown against a wall, Bull Rush off a
 * wall, and Iron Skin struck; those are looked at in a dungeon room.
 */
namespace CataclysmWarCloseFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using FAt = FVector2D;
	using FStands = std::initializer_list<FStand>;
	using FActs = std::initializer_list<FAct>;

	/** `Health` for one that the first blow is to kill. */
	FStand Dark(double X, double Y, float Yaw, float Health = 0.0f)
	{
		return FStand{FAt(X, Y), Yaw, Health, []() -> UClass* { return ACataclysmLegionaryCharacter::StaticClass(); }};
	}
	FStand Heavy(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, []() -> UClass* { return ACataclysmBruteCharacter::StaticClass(); }};
	}

	struct FScenes
	{
		TArray<FTake> All;

		void Add(const TCHAR* Name, float Seconds, FAt PlayerAt, FAt WarningAt, FStands Enemies, FActs Acts, const TCHAR* Wears = nullptr)
		{
			FTake& Take = All.AddDefaulted_GetRef();
			Take.Name = Name;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.WarningAt = WarningAt;
			Take.Enemies = Enemies;
			Take.Acts = Acts;
			Take.Wears = Wears;
			Take.bStartsEmpty = true;
		}

		/** To time them: each skill with twelve enemies round the user, as every Demonic weapon's are. */
		void AddCrowds()
		{
			const FStands Twelve = {
				FStand{FAt(0.0, 190.0), -90.0f}, Dark(150.0, 150.0, -90.0f), FStand{FAt(200.0, 0.0), 180.0f}, Dark(150.0, -150.0, 90.0f),
				FStand{FAt(0.0, -200.0), 90.0f}, Dark(-150.0, -150.0, 90.0f), FStand{FAt(-200.0, 0.0), 0.0f}, Dark(-150.0, 150.0, 0.0f),
				FStand{FAt(0.0, 330.0), -90.0f}, Dark(330.0, 0.0, 180.0f), FStand{FAt(0.0, -330.0), 90.0f}, Dark(-330.0, 0.0, 0.0f)};
			const struct
			{
				const TCHAR* Name;
				ESlot Slot;
			} Skills[] = {{TEXT("crowd_heavy"), ESlot::Heavy}, {TEXT("crowd_movement"), ESlot::Movement}, {TEXT("crowd_special"), ESlot::Special},
						  {TEXT("crowd_support"), ESlot::Support}, {TEXT("crowd_ultimate"), ESlot::Ultimate}};
			for (const auto& Skill : Skills)
			{
				Add(Skill.Name, 4.5f, FAt(0.0, 0.0), FAt(0.0, 0.0), Twelve, {FAct{PressSeconds, Skill.Slot, FAt(0.0, 190.0)}});
			}
		}

		/** Its Heavy set down as a trap: nothing of it may show on the player's body. */
		void AddTrap()
		{
			Add(TEXT("any_trap"), 4.2f, FAt(0.0, 0.0), FAt(0.0, 200.0), {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-60.0, 330.0, -90.0f)},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
				TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable"));
		}
	};

	void Axe(FScenes& To)
	{
		// AS EVERY THROWN WEAPON'S SCENE HAS THEM.
		const FStands InARow = {Dark(20.0, -150.0, -90.0f), FStand{FAt(-130.0, 120.0), -90.0f}, Dark(110.0, 340.0, -90.0f)};
		To.Add(TEXT("battle_rage"), 6.4f, FAt(0.0, -220.0), FAt(0.0, 200.0),
			   {Dark(10.0, 40.0, -90.0f, 1.0f), FStand{FAt(-150.0, 20.0), -90.0f}, FStand{FAt(160.0, 30.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.8f, ESlot::None, FAt(0.0, 4000.0), 0.4f}, FAct{2.8f, ESlot::BasicAttack},
				FAct{3.8f, ESlot::BasicAttack}, FAct{4.8f, ESlot::BasicAttack}});
		To.Add(TEXT("cleaving_blow"), 4.0f, FAt(0.0, -170.0), FAt(0.0, 200.0), {Heavy(0.0, 40.0, -90.0f), FStand{FAt(-190.0, 60.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// THE ONE IT STRIKES DIES OF IT, so that the burst is seen.
		To.Add(TEXT("skull_splitter"), 4.4f, FAt(0.0, -170.0), FAt(0.0, 200.0),
			   {Dark(0.0, 20.0, -90.0f, 1.0f), FStand{FAt(-220.0, 160.0), 180.0f}, FStand{FAt(230.0, 180.0), 180.0f}, Dark(40.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}});
		To.Add(TEXT("headlong_charge"), 4.0f, FAt(0.0, -550.0), FAt(120.0, 250.0), {Dark(20.0, -200.0, -90.0f), FStand{FAt(-30.0, 80.0), -90.0f}, Dark(20.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}});
		To.Add(TEXT("thrown_axe"), 4.6f, FAt(0.0, -550.0), FAt(100.0, 200.0), InARow, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}});
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -120.0), FAt(0.0, 100.0), {Heavy(0.0, 60.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		To.Add(TEXT("worn_strips_off"), 5.0f, FAt(0.0, -170.0), FAt(0.0, 200.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{2.8f, ESlot::Support, FAt(0.0, 100.0)}},
			   TEXT("Positive_Battle_Rage_can_be_used_again_while_it_runs_doi"));
		To.Add(TEXT("worn_thrown_chop"), 4.6f, FAt(0.0, -450.0), FAt(0.0, 200.0), {Dark(0.0, 120.0, -90.0f), FStand{FAt(-150.0, 220.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Cleaving_Blow_is_thrown_the_axe_flies_up_t"));
		To.Add(TEXT("worn_slants"), 4.4f, FAt(0.0, -170.0), FAt(0.0, 200.0),
			   {Dark(10.0, 30.0, -90.0f, 1.0f), FStand{FAt(-130.0, -20.0), -90.0f, 1.0f}, FStand{FAt(140.0, -10.0), -90.0f}, Dark(-60.0, 330.0, -90.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}},
			   TEXT("Positive_Skull_Splitter_hits_every_enemy_within_2_5_meter"));
		To.Add(TEXT("worn_into_others"), 4.0f, FAt(0.0, -550.0), FAt(120.0, 250.0),
			   {Dark(50.0, -150.0, -90.0f), FStand{FAt(240.0, -90.0), 180.0f}, FStand{FAt(-50.0, 130.0), -90.0f}, Dark(-240.0, 190.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}}, TEXT("Positive_Enemies_your_Headlong_Charge_knocks_aside_are_th"));
		To.Add(TEXT("worn_bursts"), 4.6f, FAt(0.0, -550.0), FAt(100.0, 200.0),
			   {Dark(20.0, -150.0, -90.0f, 1.0f), FStand{FAt(-130.0, 60.0), -90.0f}, Dark(110.0, 340.0, -90.0f)}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}},
			   TEXT("Positive_Enemies_your_Thrown_Axe_kills_burst_for_50_of_t"));
		To.Add(TEXT("worn_flies_back"), 4.6f, FAt(0.0, -550.0), FAt(100.0, 200.0), InARow, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}},
			   TEXT("Positive_Your_Thrown_Axe_returns_to_your_hand_after_its_l"));
		To.Add(TEXT("worn_skips"), 4.6f, FAt(0.0, -650.0), FAt(100.0, 500.0), {Dark(80.0, -240.0, -90.0f), FStand{FAt(-90.0, 160.0), -90.0f}, Dark(60.0, 560.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 600.0)}}, TEXT("Positive_Your_Thrown_Axe_skips_along_the_ground_down_your"));
	}

	void Fist(FScenes& To)
	{
		To.Add(TEXT("iron_skin"), 5.0f, FAt(0.0, -220.0), FAt(0.0, 200.0), {Dark(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.9f, ESlot::None, FAt(0.0, -4000.0), 0.7f}, FAct{3.0f, ESlot::None, FAt(0.0, 4000.0), 0.7f},
				FAct{4.0f, ESlot::BasicAttack}});
		To.Add(TEXT("haymaker"), 4.0f, FAt(0.0, -250.0), FAt(200.0, 200.0), {Dark(0.0, -90.0, -90.0f), FStand{FAt(-210.0, 60.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		To.Add(TEXT("unchained_fury"), 7.6f, FAt(0.0, -130.0), FAt(0.0, 200.0), {Heavy(0.0, 60.0, -90.0f), FStand{FAt(-150.0, 20.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}, FAct{1.9f, ESlot::BasicAttack}, FAct{2.8f, ESlot::BasicAttack}, FAct{3.7f, ESlot::BasicAttack},
				FAct{4.6f, ESlot::BasicAttack}});
		To.Add(TEXT("bull_rush"), 4.0f, FAt(0.0, -550.0), FAt(120.0, 250.0), {Dark(40.0, -200.0, -90.0f), FStand{FAt(-50.0, 80.0), -90.0f}, Dark(50.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}});
		To.Add(TEXT("bolas"), 5.6f, FAt(0.0, -450.0), FAt(100.0, 200.0), {Dark(0.0, 120.0, -90.0f), FStand{FAt(-160.0, 220.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}});
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -100.0), FAt(0.0, 100.0), {Heavy(0.0, 60.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.0f, ESlot::BasicAttack}, FAct{1.8f, ESlot::BasicAttack}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		To.Add(TEXT("worn_toward_the_cursor"), 4.0f, FAt(0.0, -150.0), FAt(200.0, 200.0), {Dark(0.0, 10.0, -90.0f), FStand{FAt(-210.0, 160.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(250.0, 60.0)}}, TEXT("Positive_Your_Haymaker_knocks_the_target_toward_your_curs"));
		To.Add(TEXT("worn_chain_flies_on"), 5.4f, FAt(0.0, -130.0), FAt(0.0, 200.0), {Dark(0.0, 20.0, -90.0f), FStand{FAt(-230.0, 200.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}, FAct{1.9f, ESlot::BasicAttack}, FAct{2.8f, ESlot::BasicAttack}, FAct{3.7f, ESlot::BasicAttack}},
			   TEXT("Positive_During_Unchained_Fury_every_punch_also_hits_the"));
		To.Add(TEXT("worn_thrown_high"), 6.0f, FAt(0.0, -500.0), FAt(150.0, -200.0), {Dark(0.0, 200.0, -90.0f), FStand{FAt(-150.0, 260.0), -90.0f}, FStand{FAt(140.0, 130.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Bolas_are_lobbed_to_the_aimed_spot_and_wrap"));
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Axe"))
		{
			Axe(Scenes);
		}
		else if (Weapon == TEXT("Fist"))
		{
			Fist(Scenes);
		}
		else
		{
			return Scenes.All;
		}
		Scenes.AddCrowds();
		Scenes.AddTrap();
		return MoveTemp(Scenes.All);
	}
	const FTakesOf War(TEXT("War"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
