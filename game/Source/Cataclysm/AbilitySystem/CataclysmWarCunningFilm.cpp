// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"

/**
 * War's Dagger and Whip for the film of the skills, `-CataclysmSkillFilmType=War`. RIGHT IN THE PICTURE IS +Y. The other weapons stand in
 * CataclysmWarHeavyFilm.cpp and CataclysmWarCloseFilm.cpp. NOT FILMED: two enchantments that have no look of their own, because what they do is another
 * skill's readiness (Smoke Bomb) and a stronger wound (Snare Line).
 */
namespace CataclysmWarCunningFilm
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
	/** One that walks so many cm the way it looks, from this moment of the scene on. */
	FStand Walks(FStand Who, float Cm, float From)
	{
		Who.Walks = Cm;
		Who.WalksFrom = From;
		return Who;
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

	void Dagger(FScenes& To)
	{
		// MANY IN IT AND TWO WARNINGS: whether everything that matters is still seen through the smoke is looked at here first.
		const FStands Many = {FStand{FAt(-150.0, 60.0), 0.0f}, Dark(140.0, 90.0, 180.0f), FStand{FAt(10.0, 210.0), -90.0f}, Dark(-220.0, 230.0, -90.0f),
							  FStand{FAt(240.0, 260.0), -90.0f}, Dark(60.0, 380.0, -90.0f), FStand{FAt(-120.0, 400.0), -90.0f}, Dark(-330.0, 30.0, 0.0f)};
		To.Add(TEXT("smoke_bomb"), 5.0f, FAt(0.0, 0.0), FAt(180.0, 100.0), Many, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 200.0)}});
		To.Add(TEXT("gut_wire"), 4.4f, FAt(0.0, -200.0), FAt(200.0, 200.0), {Walks(Dark(0.0, 260.0, -90.0f), 330.0f, 1.3f), FStand{FAt(190.0, 120.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}, FAct{1.0f, ESlot::None, FAt(0.0, -4000.0), 0.5f}});
		To.Add(TEXT("thousand_cuts"), 6.4f, FAt(0.0, 0.0), FAt(300.0, 300.0), {Dark(20.0, 560.0, -90.0f), FStand{FAt(520.0, 60.0), 180.0f}, FStand{FAt(-480.0, 220.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}});
		To.Add(TEXT("vanishing_trap"), 4.6f, FAt(0.0, 0.0), FAt(0.0, -300.0), {Walks(Dark(0.0, 330.0, -90.0f), 330.0f, 1.0f), FStand{FAt(110.0, -330.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, -650.0)}});
		// ITS ENEMY COMES WITHIN 3 METERS OF THE HOLE and no nearer, which sets it off: the pot hops to it.
		To.Add(TEXT("proximity_mine"), 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0), {Walks(Dark(20.0, 420.0, -90.0f), 125.0f, 1.3f), FStand{FAt(-190.0, 380.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}, FAct{0.9f, ESlot::None, FAt(0.0, -4000.0), 0.6f}});
		To.Add(TEXT("basic"), 3.0f, FAt(0.0, -100.0), FAt(0.0, 100.0), {Heavy(0.0, 60.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		To.Add(TEXT("worn_smoke_thrown"), 5.0f, FAt(0.0, -550.0), FAt(100.0, 200.0), {Dark(-60.0, 150.0, -90.0f), FStand{FAt(120.0, 220.0), -90.0f}, FStand{FAt(20.0, 340.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Smoke_Bomb_is_thrown_up_to_10_metres_and_yo"));
		To.Add(TEXT("worn_wire_cuts_all"), 4.2f, FAt(0.0, -200.0), FAt(200.0, 200.0), {Walks(Dark(0.0, 110.0, -90.0f), 230.0f, 1.3f), Walks(FStand{FAt(90.0, 130.0), -90.0f}, 230.0f, 1.3f), Walks(FStand{FAt(-90.0, 140.0), -90.0f}, 230.0f, 1.3f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}, FAct{1.0f, ESlot::None, FAt(0.0, -4000.0), 0.5f}}, TEXT("Positive_Your_Gut_Wire_cuts_every_enemy_within_1_meter_of"));
		To.Add(TEXT("worn_wire_stays"), 6.4f, FAt(0.0, -200.0), FAt(200.0, 200.0), {Walks(Dark(0.0, 160.0, -90.0f), 420.0f, 1.3f), Walks(FStand{FAt(20.0, 420.0), -90.0f}, 680.0f, 1.3f), Walks(Dark(0.0, 680.0, -90.0f), 940.0f, 1.3f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}, FAct{1.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}}, TEXT("Positive_Your_Gut_Wire_is_not_used_up_it_cuts_each_enemy"));
		To.Add(TEXT("worn_ring_round_it"), 5.4f, FAt(0.0, -550.0), FAt(300.0, 300.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(-230.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Death_by_a_Thousand_Cuts_lays_its_ring_of_m"));
		To.Add(TEXT("worn_beside_each"), 4.8f, FAt(0.0, -550.0), FAt(200.0, 250.0), {Dark(70.0, -260.0, -90.0f), FStand{FAt(-80.0, -30.0), -90.0f}, Dark(80.0, 200.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 500.0)}}, TEXT("Positive_Your_Vanishing_Trap_leaves_a_blade_trap_beside_e"));
		To.Add(TEXT("worn_mine_thrown"), 4.6f, FAt(0.0, -550.0), FAt(200.0, 200.0), {Dark(0.0, 260.0, -90.0f), FStand{FAt(-180.0, 240.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 150.0)}}, TEXT("Positive_Your_Proximity_Mine_can_be_thrown_up_to_10_metre"));
	}

	void Whip(FScenes& To)
	{
		To.Add(TEXT("entangle"), 5.4f, FAt(0.0, -450.0), FAt(150.0, 100.0), {Dark(0.0, 150.0, -90.0f), FStand{FAt(-230.0, 200.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 150.0)}});
		To.Add(TEXT("flaying_lash"), 4.2f, FAt(0.0, -350.0), FAt(150.0, 100.0), {Heavy(0.0, 130.0, -90.0f), FStand{FAt(-250.0, 160.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 130.0)}});
		To.Add(TEXT("whirlwind"), 6.4f, FAt(0.0, 0.0), FAt(260.0, 260.0),
			   {FStand{FAt(-330.0, 120.0), 0.0f}, Dark(300.0, 60.0, 180.0f), FStand{FAt(40.0, 460.0), -90.0f}, Dark(-120.0, -330.0, 90.0f)}, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}});
		To.Add(TEXT("whip_swing"), 4.0f, FAt(0.0, -500.0), FAt(200.0, 200.0), {Dark(0.0, 300.0, -90.0f), FStand{FAt(-120.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 300.0)}});
		To.Add(TEXT("snare_line"), 5.4f, FAt(0.0, 0.0), FAt(200.0, -200.0), {Walks(Dark(20.0, 520.0, -90.0f), 150.0f, 1.6f), FStand{FAt(-260.0, 560.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}, FAct{0.9f, ESlot::None, FAt(0.0, -4000.0), 0.5f}});
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -150.0), FAt(0.0, 100.0), {Heavy(0.0, 100.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		To.Add(TEXT("worn_ties_two"), 5.4f, FAt(0.0, -450.0), FAt(200.0, 300.0), {Dark(0.0, 100.0, -90.0f), FStand{FAt(-250.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Entangle_ties_its_target_to_the_nearest_oth"));
		To.Add(TEXT("worn_through_all"), 4.2f, FAt(0.0, -350.0), FAt(0.0, 250.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(-180.0, 40.0), -90.0f}, FStand{FAt(180.0, 30.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}}, TEXT("Positive_Your_Flaying_Lash_cracks_through_every_enemy_in"));
		To.Add(TEXT("worn_wounds_at_once"), 5.4f, FAt(0.0, -350.0), FAt(150.0, 100.0), {Heavy(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{2.6f, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Critical_strikes_with_your_Flaying_Lash_deal_at"));
		To.Add(TEXT("worn_cracks_twice"), 4.2f, FAt(0.0, -350.0), FAt(150.0, 100.0), {Heavy(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Flaying_Lash_cracks_a_second_time_0_4_secon"));
		To.Add(TEXT("worn_blade_breaks"), 6.0f, FAt(0.0, 0.0), FAt(260.0, 260.0), {FStand{FAt(-330.0, 120.0), 0.0f}, Dark(300.0, 60.0, 180.0f), FStand{FAt(-60.0, 880.0), -90.0f}, Dark(150.0, 930.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}}, TEXT("Positive_Once_each_time_your_Whirlwind_of_Steel_strikes"));
		To.Add(TEXT("worn_left_standing"), 6.4f, FAt(0.0, 0.0), FAt(260.0, 260.0), {FStand{FAt(-330.0, 120.0), 0.0f}, Dark(300.0, 60.0, 180.0f), FStand{FAt(40.0, 360.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}, FAct{1.4f, ESlot::None, FAt(0.0, -4000.0), 0.8f}}, TEXT("Positive_Your_Whirlwind_of_Steel_is_left_as_a_7_meter_sto"));
		To.Add(TEXT("worn_kicks"), 4.4f, FAt(0.0, -500.0), FAt(200.0, 100.0), {Dark(0.0, 200.0, -90.0f), FStand{FAt(-100.0, 170.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Whip_Swing_throws_every_enemy_it_strikes_4"));
		To.Add(TEXT("worn_seizes_all"), 5.4f, FAt(0.0, 0.0), FAt(200.0, -200.0), {Dark(20.0, 350.0, -90.0f), FStand{FAt(-230.0, 300.0), -90.0f}, FStand{FAt(250.0, 280.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}, FAct{0.9f, ESlot::None, FAt(0.0, -4000.0), 0.5f}}, TEXT("Positive_Your_Snare_Line_seizes_every_enemy_within_4_mete"));
		To.Add(TEXT("worn_on_the_back"), 6.4f, FAt(0.0, -200.0), FAt(200.0, -100.0), {Dark(20.0, 260.0, -90.0f), FStand{FAt(-250.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}, FAct{1.2f, ESlot::None, FAt(0.0, 4000.0), 0.5f}}, TEXT("Positive_Your_Snare_Line_is_worn_instead_of_placed_it_fo"));
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Dagger"))
		{
			Dagger(Scenes);
		}
		else if (Weapon == TEXT("Whip"))
		{
			Whip(Scenes);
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
