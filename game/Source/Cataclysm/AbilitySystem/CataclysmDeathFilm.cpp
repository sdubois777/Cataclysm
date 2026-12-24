// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmLegionaryCharacter.h"

/** Death's scenes for the film of the skills, `-CataclysmSkillFilmType=Death`. RIGHT IN THE PICTURE IS +Y. */
namespace CataclysmDeathFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using FAt = FVector2D;
	using FStands = std::initializer_list<FStand>;
	using FActs = std::initializer_list<FAct>;

	/** A dark body beside the Imp's pale one: every sign of Death has to show on both. */
	UClass* Soldier()
	{
		return ACataclysmLegionaryCharacter::StaticClass();
	}
	FStand Dark(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, &Soldier};
	}
	/** One that dies of the first blow. */
	FStand Weak(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 1.0f};
	}

	struct FScenes
	{
		TArray<FTake> All;

		FTake& Add(const TCHAR* Name, float Seconds, FAt PlayerAt, FAt WarningAt, FStands Enemies, FActs Acts, const TCHAR* Wears = nullptr)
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
			return Take;
		}

		/** At 100, 150 and 200 percent area of effect, with the skill's reach as a ring round `Ring` and an enemy just inside it. */
		void AddSizes(const TCHAR* What, float Seconds, ESlot Slot, FAt PlayerAt, FAt Ring, FAt Aim)
		{
			FTake Take;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.RingOf = Slot;
			Take.RingAt = Ring;
			Take.bStartsEmpty = true;
			AddAtThreeSizes(All, What, Take, {FStand{Ring + FAt(0.0, 190.0), -90.0f}}, {FAct{PressSeconds, Slot, Aim}});
		}

		/** Each skill set down as a trap and as a gadget: the player walks away, and it acts from where it stands. */
		void AddDevices()
		{
			const struct
			{
				const TCHAR* Name;
				ESlot Slot;
				const TCHAR* Wears;
			} Devices[] = {
				{TEXT("trap_basic"), ESlot::BasicAttack, TEXT("Positive_Your_basic_attack_is_converted_into_a_placeable")},
				{TEXT("gadget_basic"), ESlot::BasicAttack, TEXT("Positive_Your_basic_attack_is_converted_into_a_deployable")},
				{TEXT("trap_heavy"), ESlot::Heavy, TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable")},
				{TEXT("gadget_heavy"), ESlot::Heavy, TEXT("Positive_Your_heavy_attack_is_converted_into_a_deployable")},
				{TEXT("trap_special"), ESlot::Special, TEXT("Positive_Your_special_ability_is_converted_into_a_placeab")},
				{TEXT("gadget_special"), ESlot::Special, TEXT("Positive_Your_special_ability_is_converted_into_a_deploya")},
				{TEXT("trap_support"), ESlot::Support, TEXT("Positive_Your_support_ability_is_converted_into_a_placeab")},
				{TEXT("gadget_support"), ESlot::Support, TEXT("Positive_Your_support_ability_is_converted_into_a_deploya")},
				{TEXT("trap_ultimate"), ESlot::Ultimate, TEXT("Positive_Your_ultimate_ability_is_converted_into_a_placea")},
				{TEXT("gadget_ultimate"), ESlot::Ultimate, TEXT("Positive_Your_ultimate_ability_is_converted_into_a_deploy")},
			};
			for (const auto& Device : Devices)
			{
				// WITHIN 1.5 M OF IT, the Dagger's reach: a gadget does not act on one beyond.
				Add(Device.Name, 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0), {FStand{FAt(90.0, 150.0), 180.0f}, Dark(-80.0, 200.0, 0.0f)},
					{FAct{PressSeconds, Device.Slot, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}}, Device.Wears);
			}
		}

		/** The aura, which every weapon has. Its key again at the end, so that it does not burn on in the next scene. */
		void AddAura()
		{
			Add(TEXT("pall_of_ending"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0),
				{FStand{FAt(120.0, 40.0), 180.0f}, Dark(-180.0, 130.0, 0.0f), FStand{FAt(60.0, 380.0), -90.0f}, Dark(-60.0, 620.0, -90.0f)},
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::None, FAt(0.0, 4000.0), 0.6f},
				 FAct{2.6f, ESlot::None, FAt(0.0, -4000.0), 0.6f}, FAct{4.7f, ESlot::Aura, FAt(0.0, 100.0)}});
		}

		/** Sideways along a row of enemies, back the other way and then away from them, striking at the nearest all the time. */
		void AddWalking()
		{
			Add(TEXT("walking"), 3.8f, FAt(-200.0, -60.0), FAt(0.0, 70.0),
				{FStand{FAt(-200.0, 70.0), -90.0f}, Dark(0.0, 70.0, -90.0f), FStand{FAt(200.0, 70.0), -90.0f}, Dark(400.0, 70.0, -90.0f)},
				{FAct{0.1f, ESlot::None, FAt(4000.0, -60.0), 1.2f}, FAct{1.3f, ESlot::None, FAt(-4000.0, -60.0), 1.2f},
				 FAct{2.5f, ESlot::None, FAt(-200.0, -4000.0), 1.2f}, FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack},
				 FAct{1.6f, ESlot::BasicAttack}, FAct{2.3f, ESlot::BasicAttack}, FAct{3.0f, ESlot::Heavy}});
		}
	};

	void Dagger(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		To.Add(TEXT("wraith_knife"), 2.6f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(20.0, -150.0), -90.0f}, Dark(-20.0, 130.0, -90.0f), FStand{FAt(10.0, 420.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 700.0)}});
		To.Add(TEXT("gravepoint"), 2.6f, FAt(0.0, -80.0), FAt(0.0, 100.0), {Dark(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// NOT ITS WHOLE REACH, so that both places are in the near picture.
		To.Add(TEXT("veilstep"), 2.2f, FAt(0.0, -260.0), FAt(0.0, 200.0),
			   {FStand{FAt(140.0, -300.0), 180.0f}, Dark(-140.0, 270.0, 0.0f), FStand{FAt(120.0, 330.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 240.0)}});
		To.Add(TEXT("grave_shroud"), 7.4f, FAt(0.0, -60.0), FAt(0.0, 200.0),
			   {FStand{FAt(170.0, 60.0), 180.0f}, Dark(-200.0, 130.0, 0.0f), FStand{FAt(60.0, -300.0), 90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.4f, ESlot::None, FAt(0.0, 4000.0), 0.5f},
				FAct{2.4f, ESlot::BasicAttack}, FAct{3.2f, ESlot::None, FAt(0.0, -4000.0), 0.5f}});
		To.Add(TEXT("reaping_hour"), 3.4f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {FStand{FAt(0.0, 190.0), -90.0f}, Dark(170.0, -160.0, 180.0f), FStand{FAt(-220.0, 120.0), 0.0f}, Dark(-120.0, -280.0, 0.0f),
				FStand{FAt(260.0, 300.0), 180.0f}, Dark(40.0, 620.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_two_stabs"), 3.0f, FAt(0.0, -80.0), FAt(0.0, 100.0), {Dark(0.0, 100.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Gravepoint_strikes_twice_but_deals_25_less_dam"));
		To.Add(TEXT("worn_thrown"), 5.6f, FAt(0.0, -450.0), FAt(0.0, 200.0), {Dark(0.0, 250.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 250.0)}}, TEXT("Positive_Gravepoint_can_be_thrown_at_an_enemy_up_to_10_me"));
		To.Add(TEXT("worn_to_the_knife"), 2.6f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(40.0, -100.0), -90.0f}, Dark(-50.0, 200.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 700.0)}, FAct{0.95f, ESlot::Special, FAt(0.0, 700.0)}},
			   TEXT("Positive_Casting_Wraith_Knife_again_while_it_is_out_takes"));
		To.Add(TEXT("worn_hour_there"), 3.4f, FAt(0.0, -600.0), FAt(0.0, 200.0),
			   {FStand{FAt(0.0, 200.0), -90.0f}, Dark(200.0, 60.0, 180.0f), FStand{FAt(-200.0, 330.0), 0.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}}, TEXT("Positive_Reaping_Hour_can_be_cast_on_the_enemy_you_aim_at"));
		To.AddSizes(TEXT("grave_shroud"), 2.6f, ESlot::Support, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("reaping_hour"), 2.6f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("veilstep"), 2.0f, ESlot::Movement, FAt(0.0, -420.0), FAt(0.0, 100.0), FAt(0.0, 100.0));
	}

	void Greataxe(FScenes& To)
	{
		To.Add(TEXT("basic"), 3.4f, FAt(0.0, -140.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// ONE OF THEM DIES OF IT, so that its breath comes to the player.
		To.Add(TEXT("grim_swath"), 3.4f, FAt(0.0, -220.0), FAt(0.0, 200.0),
			   {Weak(10.0, 0.0, -90.0f), Dark(-190.0, 20.0, -90.0f), FStand{FAt(180.0, 40.0), -90.0f}, Dark(-60.0, 130.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// AND ONE THAT DIES WHILE IT RATTLES RISES.
		To.Add(TEXT("death_rattle"), 5.0f, FAt(0.0, -320.0), FAt(0.0, 100.0),
			   {Weak(0.0, -140.0, -90.0f), Dark(-200.0, 60.0, 0.0f), FStand{FAt(190.0, 90.0), 180.0f}, Dark(40.0, 290.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}, FAct{1.8f, ESlot::BasicAttack}});
		To.Add(TEXT("shallow_graves"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, 420.0), -90.0f}, Dark(-330.0, 120.0, 0.0f), Dark(340.0, 60.0, 180.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 80.0)}});
		To.Add(TEXT("exhume"), 4.6f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(230.0, 260.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}});
		// LONG ENOUGH TO SEE IT FILL: the grave lasts 6 seconds.
		To.Add(TEXT("open_grave"), 8.6f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-170.0, 160.0, 0.0f), FStand{FAt(210.0, -160.0), 180.0f}, Dark(20.0, 370.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{3.6f, ESlot::None, FAt(0.0, -4000.0), 1.4f}});
		To.Add(TEXT("open_grave_on_husks"), 5.6f, FAt(0.0, -450.0), FAt(0.0, 100.0), {Dark(-250.0, 180.0, 0.0f), FStand{FAt(240.0, 220.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 60.0)}, FAct{2.6f, ESlot::Movement, FAt(0.0, 60.0)}});
		// WITH A SKILL ENCHANTMENT WORN.
		To.Add(TEXT("worn_dragged"), 3.0f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(-330.0, 60.0), 0.0f}, Dark(330.0, 90.0, 180.0f), FStand{FAt(20.0, 380.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 60.0)}}, TEXT("Positive_Death_Rattle_drags_every_enemy_it_rattles_2_mete"));
		To.Add(TEXT("worn_cold_ground"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 40.0), -90.0f}, Dark(-150.0, 90.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{2.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			   TEXT("Positive_Grim_Swath_leaves_grave_cold_ground_3_meters_acr"));
		To.Add(TEXT("worn_wave"), 3.2f, FAt(0.0, -450.0), FAt(0.0, 200.0),
			   {FStand{FAt(0.0, -200.0), -90.0f}, Dark(-60.0, 150.0, -90.0f), FStand{FAt(90.0, 400.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Grim_Swath_sends_a_wave_of_grave_cold_on_through"));
		To.Add(TEXT("worn_two_reapers"), 4.6f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}}, TEXT("Positive_Exhume_raises_2_Bone_Reapers_for_the_Fervour_of"));
		To.Add(TEXT("worn_silence"), 3.4f, FAt(0.0, -450.0), FAt(0.0, 100.0), {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-170.0, 160.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}}, TEXT("Positive_Open_Grave_s_landing_always_Silences_every_enemy"));
		To.Add(TEXT("worn_leap_back"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 100.0), {FStand{FAt(150.0, 90.0), 180.0f}, Dark(-170.0, 160.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{2.8f, ESlot::Movement, FAt(0.0, -450.0)}},
			   TEXT("Positive_Within_6_seconds_you_may_cast_Open_Grave_again_t"));
		To.Add(TEXT("worn_under_their_feet"), 4.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {FStand{FAt(140.0, 60.0), 180.0f}, Dark(-150.0, 90.0, 0.0f), FStand{FAt(30.0, 300.0), -90.0f}, Dark(-240.0, 330.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 120.0)}}, TEXT("Positive_Shallow_Graves_husks_rise_at_the_feet_of_the_4"));
		To.Add(TEXT("worn_pall_on_a_servant"), 6.0f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 60.0, -90.0f), FStand{FAt(230.0, 260.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 60.0)}, FAct{3.0f, ESlot::Aura, FAt(0.0, 60.0)}, FAct{5.7f, ESlot::Aura, FAt(0.0, 60.0)}},
			   TEXT("Positive_Your_Pall_of_Ending_stands_around_your_nearest_p"));
		To.AddSizes(TEXT("grim_swath"), 2.4f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
		To.AddSizes(TEXT("death_rattle"), 2.4f, ESlot::Support, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
		To.AddSizes(TEXT("open_grave"), 2.6f, ESlot::Movement, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Dagger"))
		{
			Dagger(Scenes);
		}
		else if (Weapon == TEXT("Greataxe"))
		{
			Greataxe(Scenes);
		}
		else
		{
			return Scenes.All;
		}
		Scenes.AddDevices();
		Scenes.AddAura();
		Scenes.AddWalking();
		return MoveTemp(Scenes.All);
	}
	const FTakesOf Death(TEXT("Death"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
