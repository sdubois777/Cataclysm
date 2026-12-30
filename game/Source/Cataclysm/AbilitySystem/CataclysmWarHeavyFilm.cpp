// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"

/**
 * War's Warhammer and Greataxe for the film of the skills, `-CataclysmSkillFilmType=War`. RIGHT IN THE PICTURE IS +Y. War's other weapons stand in
 * CataclysmWarFilm.cpp. Where a Demonic skill breaks the ground too, the player and the enemies stand as in its scene, so that the two can be laid side by side.
 */
namespace CataclysmWarHeavyFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using FAt = FVector2D;
	using FStands = std::initializer_list<FStand>;
	using FActs = std::initializer_list<FAct>;

	FStand Dark(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, []() -> UClass* { return ACataclysmLegionaryCharacter::StaticClass(); }};
	}
	/** One in heavy armor, for Sundering Arc. */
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

	void Warhammer(FScenes& To)
	{
		// AS THE DEMONIC WARHAMMER'S CRATER AND BREAK THE WORLD STAND.
		const FStands Round = {Dark(150.0, 90.0, 180.0f), FStand{FAt(-160.0, 200.0), 180.0f}, Dark(230.0, -160.0, 180.0f), FStand{FAt(-230.0, -230.0), 180.0f},
							   Dark(30.0, 440.0, -90.0f)};
		To.Add(TEXT("earthquake"), 4.4f, FAt(0.0, 0.0), FAt(250.0, -350.0), Round, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 190.0)}});
		To.Add(TEXT("shockwave_leap"), 4.4f, FAt(0.0, -420.0), FAt(120.0, 250.0), {Dark(90.0, 60.0, 180.0f), FStand{FAt(-160.0, 200.0), 180.0f}, Dark(230.0, -160.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}});
		To.Add(TEXT("catapult_stone"), 4.6f, FAt(0.0, -550.0), FAt(100.0, 200.0), {Dark(0.0, 300.0, -90.0f), FStand{FAt(130.0, 380.0), 180.0f}, FStand{FAt(-140.0, 260.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}});
		To.Add(TEXT("warcry"), 5.4f, FAt(0.0, 0.0), FAt(0.0, 200.0), Round,
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 190.0)}, FAct{2.6f, ESlot::None, FAt(0.0, 4000.0), 0.6f}, FAct{3.6f, ESlot::BasicAttack}});
		To.Add(TEXT("worldbreaker"), 6.0f, FAt(0.0, 0.0), FAt(250.0, -350.0),
			   {FStand{FAt(250.0, -350.0), 0.0f}, Dark(-220.0, -250.0, 0.0f), FStand{FAt(230.0, 300.0), 180.0f}, Dark(-200.0, 380.0, 180.0f), FStand{FAt(0.0, 190.0), -90.0f},
				Dark(-380.0, 40.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -120.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		To.Add(TEXT("worn_second_wave"), 5.4f, FAt(0.0, 0.0), FAt(250.0, -350.0), Round, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 190.0)}},
			   TEXT("Positive_Your_Earthquake_strikes_twice_the_second_strike"));
		To.Add(TEXT("worn_fissures"), 8.0f, FAt(0.0, 0.0), FAt(250.0, -350.0), Round, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 190.0)}},
			   TEXT("Positive_Your_Earthquake_opens_3_fissures_that_run_8_mete"));
		To.Add(TEXT("worn_ploughs"), 4.4f, FAt(0.0, -550.0), FAt(120.0, 250.0), {Dark(20.0, -200.0, -90.0f), FStand{FAt(-30.0, 80.0), -90.0f}, Dark(120.0, 420.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 350.0)}}, TEXT("Positive_Your_Shockwave_Leap_ploughs_along_the_ground_ins"));
		To.Add(TEXT("worn_broken_ground"), 7.4f, FAt(0.0, -420.0), FAt(120.0, 250.0), {Dark(90.0, 60.0, 180.0f), FStand{FAt(-160.0, 200.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{1.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			   TEXT("Positive_Your_Shockwave_Leap_leaves_broken_ground_3_meter"));
		To.Add(TEXT("worn_rubble"), 6.4f, FAt(0.0, -550.0), FAt(100.0, 200.0), {Dark(0.0, 300.0, -90.0f), FStand{FAt(130.0, 380.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Catapult_Stone_leaves_rubble_3_meters_acros"));
		To.Add(TEXT("worn_cone"), 4.0f, FAt(0.0, -550.0), FAt(0.0, 200.0), {Dark(0.0, 100.0, -90.0f), FStand{FAt(250.0, 420.0), -90.0f}, Dark(-300.0, -550.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Warcry_carries_20_meters_in_a_60_degree_con"));
		To.Add(TEXT("worn_walks_on"), 5.0f, FAt(0.0, -450.0), FAt(250.0, -350.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(230.0, 200.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}, FAct{0.7f, ESlot::None, FAt(0.0, 4000.0), 1.2f}},
			   TEXT("Positive_Your_Worldbreaker_no_longer_holds_you_but_its_b"));
	}

	void Greataxe(FScenes& To)
	{
		const FStands InFront = {Dark(10.0, 40.0, -90.0f), FStand{FAt(-190.0, 60.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f}, Dark(-60.0, 130.0, -90.0f)};
		To.Add(TEXT("sundering_arc"), 3.6f, FAt(0.0, -220.0), FAt(0.0, 200.0), {Heavy(10.0, 60.0, -90.0f), FStand{FAt(-190.0, 60.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// AS THE DEMONIC GREATAXE'S INFERNAL PLUNGE STANDS.
		To.Add(TEXT("savage_leap"), 3.6f, FAt(0.0, -420.0), FAt(120.0, 250.0), {Dark(150.0, 90.0, 180.0f), FStand{FAt(-160.0, 200.0), 180.0f}, Dark(230.0, -160.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}});
		To.Add(TEXT("spinning_axe"), 4.6f, FAt(0.0, -550.0), FAt(100.0, 200.0), {Dark(20.0, -150.0, -90.0f), FStand{FAt(-20.0, 120.0), -90.0f}, Dark(30.0, 380.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}});
		// FIRST SOMEBODY MUST BLEED: the strips are as many as those who do.
		To.Add(TEXT("blood_frenzy"), 7.0f, FAt(0.0, -220.0), FAt(0.0, 200.0), InFront,
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{1.9f, ESlot::Support, FAt(0.0, 100.0)}, FAct{3.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f},
				FAct{5.0f, ESlot::None, FAt(0.0, 4000.0), 0.7f}, FAct{5.9f, ESlot::BasicAttack}});
		To.Add(TEXT("annihilator"), 5.6f, FAt(0.0, 0.0), FAt(250.0, -350.0),
			   {FStand{FAt(250.0, -150.0), 0.0f}, Dark(-220.0, -150.0, 0.0f), FStand{FAt(180.0, 200.0), 180.0f}, Dark(-180.0, 230.0, 180.0f), FStand{FAt(0.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 260.0)}});
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -140.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		To.Add(TEXT("worn_called_back"), 5.0f, FAt(0.0, -550.0), FAt(0.0, 200.0), {Dark(0.0, -250.0, -90.0f), FStand{FAt(-150.0, 200.0), -90.0f}, FStand{FAt(160.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 600.0)}, FAct{1.35f, ESlot::Heavy, FAt(0.0, 600.0)}},
			   TEXT("Positive_Using_Sundering_Arc_while_your_Spinning_Axe_is_i"));
		To.Add(TEXT("worn_armored_one"), 3.6f, FAt(0.0, -220.0), FAt(0.0, 200.0),
			   {Heavy(10.0, 60.0, -90.0f), FStand{FAt(-190.0, 60.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f}, Dark(-110.0, 120.0, -90.0f), Dark(140.0, 130.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_When_a_heavily_armoured_enemy_stands_in_your_Sun"));
		To.Add(TEXT("worn_leaps_on"), 4.6f, FAt(0.0, -700.0), FAt(120.0, 250.0), {Dark(0.0, -150.0, -90.0f), FStand{FAt(300.0, 380.0), 180.0f}, Dark(-250.0, 760.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, -200.0)}}, TEXT("Positive_After_landing_your_Savage_Leap_leaps_again_to_t"));
		To.Add(TEXT("worn_at_the_cursor"), 4.0f, FAt(0.0, -400.0), FAt(100.0, 200.0), {Dark(20.0, -100.0, -90.0f), FStand{FAt(-60.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Spinning_Axe_turns_back_at_your_cursor_inst"));
		To.Add(TEXT("worn_cuts_all"), 4.6f, FAt(0.0, -220.0), FAt(0.0, 200.0), InFront, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}},
			   TEXT("Positive_Casting_Blood_Frenzy_rolls_100_bleed_chance_on"));
		// THE PLAYER WALKS OUT OF THE CROWD between the first turns and the last blow: those struck before are then beyond its reach.
		To.Add(TEXT("worn_through_the_floor"), 5.6f, FAt(0.0, -150.0), FAt(250.0, -350.0),
			   {Dark(150.0, -100.0, 180.0f), FStand{FAt(-160.0, -120.0), 0.0f}, FStand{FAt(0.0, 30.0), -90.0f}, Dark(60.0, -320.0, 90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 30.0)}, FAct{0.9f, ESlot::None, FAt(0.0, 4000.0), 1.6f}},
			   TEXT("Positive_Your_Annihilator_s_final_hit_lands_on_every_enem"));
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Warhammer"))
		{
			Warhammer(Scenes);
		}
		else if (Weapon == TEXT("Greataxe"))
		{
			Greataxe(Scenes);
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
