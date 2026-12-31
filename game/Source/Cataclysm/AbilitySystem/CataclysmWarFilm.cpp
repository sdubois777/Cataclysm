// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"

/** War's scenes for the film of the skills, `-CataclysmSkillFilmType=War`. RIGHT IN THE PICTURE IS +Y. */
namespace CataclysmWarFilm
{
	using namespace CataclysmSkillFilm;
	using ESlot = ECataclysmAbilitySlot;
	using FAt = FVector2D;
	using FStands = std::initializer_list<FStand>;
	using FActs = std::initializer_list<FAct>;

	/** A dark body beside the Imp's pale one: chalk, leather and iron have to show on both. */
	UClass* Soldier()
	{
		return ACataclysmLegionaryCharacter::StaticClass();
	}
	FStand Dark(double X, double Y, float Yaw)
	{
		return FStand{FAt(X, Y), Yaw, 0.0f, &Soldier};
	}
	UClass* Bowman()
	{
		return ACataclysmArcherCharacter::StaticClass();
	}
	/** One of War's archers, who shoots at the player every so many seconds from any distance: for what a wall stops. */
	FStand Shoots(double X, double Y, float Yaw, float EverySeconds)
	{
		FStand Who{FAt(X, Y), Yaw, 0.0f, &Bowman};
		Who.StrikesEvery = EverySeconds;
		return Who;
	}
	/**
	 * One that strikes the player every so many seconds: Braced Guard and Fortress show themselves only at a blow that is blocked. IT STANDS WITHIN
	 * 115 CM: a Legionary reaches 120 and an Imp 132, and a blow at one farther off lands nowhere.
	 */
	FStand Strikes(FStand Who, float EverySeconds)
	{
		Who.StrikesEvery = EverySeconds;
		return Who;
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

		/** At 100, 150 and 200 percent area of effect, with the skill's reach as a ring round the player and an enemy just inside it. */
		void AddSizes(const TCHAR* What, float Seconds, ESlot Slot, double EnemyCm, FAt PlayerAt = FAt(0.0, 0.0), FAt Aim = FAt(0.0, 190.0))
		{
			FTake Take;
			Take.Seconds = Seconds;
			Take.PlayerAt = PlayerAt;
			Take.RingOf = Slot;
			Take.RingAt = PlayerAt;
			Take.bStartsEmpty = true;
			AddAtThreeSizes(All, What, Take, {Dark(PlayerAt.X, PlayerAt.Y + EnemyCm, -90.0f)}, {FAct{PressSeconds, Slot, Aim}});
		}

		/** Each skill set down as a trap and as a gadget: the player walks away, and it acts from where it stands. */
		void AddDevices(bool bBasicToo)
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
				if (Device.Slot == ESlot::BasicAttack && !bBasicToo)
				{
					continue;
				}
				// WITHIN 1.5 M OF IT: a gadget with a near skill does not act on one beyond.
				Add(Device.Name, 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0), {FStand{FAt(90.0, 150.0), 180.0f}, Dark(-80.0, 200.0, 0.0f)},
					{FAct{PressSeconds, Device.Slot, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}}, Device.Wears);
			}
		}

		/** The aura, which every weapon has. Its key again at the end, so that it does not go on in the next scene. */
		void AddAura()
		{
			const FStands Four = {FStand{FAt(120.0, 60.0), 180.0f}, Dark(-180.0, 130.0, 0.0f), FStand{FAt(60.0, 380.0), -90.0f},
								  Dark(-60.0, 620.0, -90.0f)};
			const FActs WalksInIt = {FAct{PressSeconds, ESlot::Aura, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::None, FAt(0.0, 4000.0), 0.5f},
									 FAct{2.6f, ESlot::None, FAt(0.0, -4000.0), 0.6f}, FAct{4.7f, ESlot::Aura, FAt(0.0, 100.0)}};
			Add(TEXT("blood_and_iron"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0), Four, WalksInIt);
			Add(TEXT("worn_aura_strikes"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0), Four, WalksInIt,
				TEXT("Positive_Every_2_seconds_Blood_and_Iron_strikes_the_enemy"));
		}
	};

	void Sword(FScenes& To)
	{
		To.Add(TEXT("basic"), 2.8f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
		// THE SAME AT THREE ATTACKS A SECOND: seven cuts, each begun as the one before ends. The clip then plays at 2.1 times its speed
		// (the fastest, 2.5, needs about 3.6 attacks a second), and its own blend-out begins before the blade is fast: the band has to run
		// to its end all the same, its front at the blade (`UCataclysmSwingBandComponent::TickComponent`).
		To.Add(TEXT("basic_fast"), 3.0f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{0.2f, ESlot::BasicAttack}, FAct{0.54f, ESlot::BasicAttack}, FAct{0.88f, ESlot::BasicAttack}, FAct{1.22f, ESlot::BasicAttack},
				FAct{1.56f, ESlot::BasicAttack}, FAct{1.9f, ESlot::BasicAttack}, FAct{2.24f, ESlot::BasicAttack}})
			.HeldAtAttackSpeed = 3.0f;
		// SPARKS JUMP FROM THE SMALL SHIELD at every attack made in it.
		To.Add(TEXT("combat_stance"), 4.0f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f), FStand{FAt(170.0, 90.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.5f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
		// AND ITS POINT REACHES WHOEVER STANDS BEHIND.
		To.Add(TEXT("rending_strike"), 3.4f, FAt(0.0, -160.0), FAt(0.0, 100.0), {Dark(0.0, 0.0, -90.0f), FStand{FAt(10.0, 110.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}});
		To.Add(TEXT("rending_strike_pale"), 3.4f, FAt(0.0, -160.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 0.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}});
		To.Add(TEXT("bladestorm"), 4.8f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {FStand{FAt(0.0, 190.0), -90.0f}, Dark(170.0, -140.0, 135.0f), FStand{FAt(-210.0, 90.0), 0.0f}, Dark(-120.0, -220.0, 45.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}, FAct{1.2f, ESlot::None, FAt(4000.0, 0.0), 0.4f},
				FAct{2.0f, ESlot::None, FAt(-4000.0, 0.0), 0.4f}});
		To.Add(TEXT("lunge"), 2.8f, FAt(0.0, -550.0), FAt(0.0, 100.0), {Dark(0.0, 120.0, -90.0f), FStand{FAt(0.0, 340.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 250.0)}});
		// IT WALKS NOWHERE without a controller, so the foot that drags is seen only in play.
		To.Add(TEXT("skirmish"), 5.4f, FAt(0.0, -450.0), FAt(0.0, 100.0), {Dark(0.0, 120.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 120.0)}});
		To.Add(TEXT("skirmish_pale"), 5.4f, FAt(0.0, -450.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 120.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 120.0)}});
		// WITH A SKILL ENCHANTMENT WORN: numbers 1 to 8 of the page. NUMBER 3 NEEDS A CRITICAL STRIKE, so it presses several times.
		To.Add(TEXT("worn_sweep_at_the_end"), 9.8f, FAt(0.0, 0.0), FAt(0.0, 250.0), {Dark(0.0, 190.0, -90.0f), FStand{FAt(220.0, 260.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}}, TEXT("Positive_When_Combat_Stance_ends_you_sweep_your_sword_ar"));
		To.Add(TEXT("worn_six_meters"), 3.4f, FAt(0.0, -300.0), FAt(0.0, 100.0),
			   {Dark(0.0, -140.0, -90.0f), FStand{FAt(20.0, 80.0), -90.0f}, Dark(-20.0, 260.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Rending_Strike_is_a_6_meter_thrust_through"));
		To.Add(TEXT("worn_drives_on"), 12.0f, FAt(0.0, -300.0), FAt(0.0, 100.0),
			   {Dark(0.0, -140.0, -90.0f), FStand{FAt(20.0, 80.0), -90.0f}, Dark(-20.0, 260.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{1.8f, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{3.3f, ESlot::Heavy, FAt(0.0, 100.0)},
				FAct{4.8f, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{6.3f, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{7.8f, ESlot::Heavy, FAt(0.0, 100.0)},
				FAct{9.3f, ESlot::Heavy, FAt(0.0, 100.0)}},
			   TEXT("Positive_Critical_strikes_with_your_Rending_Strike_drive"));
		To.Add(TEXT("worn_throws_blades"), 4.4f, FAt(0.0, 0.0), FAt(0.0, 250.0), {Dark(0.0, 190.0, -90.0f), FStand{FAt(60.0, 620.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}}, TEXT("Positive_Each_strike_of_your_Bladestorm_also_throws_a_bla"));
		To.Add(TEXT("worn_goes_on_after_a_kill"), 3.4f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {FStand{FAt(0.0, -50.0), -90.0f, 1.0f}, Dark(150.0, 450.0, -90.0f)}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 100.0)}},
			   TEXT("Positive_When_your_Lunge_kills_you_move_beside_the_stron"));
		To.Add(TEXT("worn_throws_its_target"), 3.4f, FAt(0.0, -550.0), FAt(0.0, 100.0), {Dark(0.0, -50.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Lunge_throws_its_target_4_6_meters_back"));
		To.Add(TEXT("worn_splits"), 3.4f, FAt(0.0, -450.0), FAt(0.0, 100.0),
			   {Dark(0.0, -50.0, -90.0f), FStand{FAt(-110.0, 330.0), -90.0f}, Dark(110.0, 330.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}}, TEXT("Positive_Your_Skirmish_splits_on_its_first_hit_into_2_3_s"));
		To.Add(TEXT("worn_circles"), 5.2f, FAt(0.0, 0.0), FAt(0.0, 300.0), {Dark(0.0, 300.0, -90.0f), FStand{FAt(300.0, 0.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}}, TEXT("Positive_Your_Skirmish_s_sword_circles_you_at_3_meters_fo"));
		To.AddSizes(TEXT("rending_strike"), 2.4f, ESlot::Heavy, 280.0);
		To.AddSizes(TEXT("bladestorm"), 4.2f, ESlot::Ultimate, 280.0);
		// SIDEWAYS ALONG A ROW OF ENEMIES, BACK, AND AWAY FROM THEM, striking all the time: do the feet slide?
		To.Add(TEXT("walking"), 3.8f, FAt(-200.0, -60.0), FAt(0.0, 70.0),
			   {FStand{FAt(-200.0, 70.0), -90.0f}, Dark(0.0, 70.0, -90.0f), FStand{FAt(200.0, 70.0), -90.0f}, Dark(400.0, 70.0, -90.0f)},
			   {FAct{0.1f, ESlot::None, FAt(4000.0, -60.0), 1.2f}, FAct{1.3f, ESlot::None, FAt(-4000.0, -60.0), 1.2f},
				FAct{2.5f, ESlot::None, FAt(-200.0, -4000.0), 1.2f}, FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack},
				FAct{1.6f, ESlot::BasicAttack}, FAct{2.3f, ESlot::BasicAttack}, FAct{3.0f, ESlot::Heavy}});
	}

	/** THE SHIELD HAS NO BASIC ATTACK. */
	void Shield(FScenes& To)
	{
		// THREE BLOWS, THREE DENTS, and the next hit lets go what they left.
		const FActs BracesAndBashes = {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{3.5f, ESlot::Heavy, FAt(0.0, 40.0)}};
		To.Add(TEXT("braced_guard"), 5.2f, FAt(0.0, -110.0), FAt(0.0, 100.0),
			   {Strikes(Dark(0.0, 0.0, -90.0f), 0.8f), FStand{FAt(190.0, 60.0), 180.0f}}, BracesAndBashes);
		To.Add(TEXT("shield_bash"), 3.6f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}});
		To.Add(TEXT("shield_bash_pale"), 3.6f, FAt(0.0, -110.0), FAt(0.0, 100.0), {FStand{FAt(0.0, 40.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}});
		To.Add(TEXT("fortress"), 7.2f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {Strikes(Dark(0.0, 112.0, -90.0f), 1.1f), Strikes(FStand{FAt(115.0, -40.0), 160.0f}, 1.7f), Dark(-230.0, 60.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}, FAct{3.0f, ESlot::Heavy, FAt(0.0, 200.0)}});
		To.Add(TEXT("shield_charge"), 3.6f, FAt(0.0, -550.0), FAt(0.0, 100.0),
			   {Dark(30.0, -150.0, -90.0f), FStand{FAt(-60.0, 80.0), -90.0f}, Dark(20.0, 280.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}});
		To.Add(TEXT("shield_wall"), 4.6f, FAt(0.0, -160.0), FAt(0.0, 200.0),
			   {Shoots(-110.0, 400.0, -80.0f, 0.55f), Shoots(120.0, 440.0, -100.0f, 0.7f), Dark(0.0, 240.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}});
		// WITH A SKILL ENCHANTMENT WORN: numbers 15 to 23 of the page.
		To.Add(TEXT("worn_over_three_hits"), 7.0f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Strikes(Dark(0.0, 0.0, -90.0f), 0.8f)},
			   {FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{3.5f, ESlot::Heavy, FAt(0.0, 40.0)}, FAct{4.6f, ESlot::Heavy, FAt(0.0, 40.0)},
				FAct{5.7f, ESlot::Heavy, FAt(0.0, 40.0)}},
			   TEXT("Positive_Your_Braced_Guard_s_store_is_spread_over_your_ne"));
		To.Add(TEXT("worn_shockwave"), 3.0f, FAt(0.0, -300.0), FAt(0.0, 100.0),
			   {Dark(0.0, -150.0, -90.0f), FStand{FAt(20.0, 60.0), -90.0f}, Dark(-20.0, 240.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Shield_Bash_sends_a_shockwave_6_meters_on_f"));
		To.Add(TEXT("worn_thrown"), 4.0f, FAt(0.0, -500.0), FAt(0.0, 100.0),
			   {Dark(0.0, 100.0, -90.0f), FStand{FAt(230.0, 330.0), 180.0f}, Dark(-240.0, 380.0, 0.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}}, TEXT("Positive_Your_Shield_Bash_throws_your_shield_up_to_8_mete"));
		To.Add(TEXT("worn_strikes_again"), 3.4f, FAt(0.0, -110.0), FAt(0.0, 100.0), {Dark(0.0, 40.0, -90.0f)},
			   {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}}, TEXT("Positive_Your_Shield_Bash_strikes_again_0_5_seconds_later"));
		To.Add(TEXT("worn_fortress_bursts"), 7.6f, FAt(0.0, 0.0), FAt(0.0, 250.0),
			   {Strikes(Dark(0.0, 112.0, -90.0f), 1.1f), FStand{FAt(-60.0, 560.0), -90.0f}, Dark(330.0, -180.0, 160.0f)},
			   {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}}, TEXT("Positive_When_your_Fortress_ends_it_strikes_every_enemy"));
		To.Add(TEXT("worn_throws_farther"), 3.6f, FAt(0.0, -550.0), FAt(0.0, 100.0), {Dark(40.0, -150.0, -90.0f), FStand{FAt(-60.0, 80.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}}, TEXT("Positive_Your_Shield_Charge_throws_each_enemy_it_strikes"));
		// THE CURSOR MOVES ASIDE AS IT RUNS.
		To.Add(TEXT("worn_turns"), 4.0f, FAt(-250.0, -550.0), FAt(0.0, 100.0), {Dark(-230.0, -150.0, -90.0f), FStand{FAt(60.0, 260.0), -90.0f}},
			   {FAct{PressSeconds, ESlot::Movement, FAt(-250.0, 300.0)}, FAct{0.6f, ESlot::None, FAt(900.0, 100.0)}},
			   TEXT("Positive_Your_Shield_Charge_turns_to_follow_your_aim_as_i"));
		To.Add(TEXT("worn_wall_slams_shut"), 10.0f, FAt(0.0, -160.0), FAt(0.0, 200.0), {Shoots(-90.0, 420.0, -80.0f, 0.9f), Shoots(130.0, 420.0, -110.0f, 1.2f), Dark(0.0, 220.0, -90.0f), FStand{FAt(300.0, -100.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}}, TEXT("Positive_When_your_Shield_Wall_ends_it_deals_150_200_w"));
		To.Add(TEXT("worn_half_circle"), 4.6f, FAt(0.0, -60.0), FAt(0.0, 300.0),
			   {Shoots(-60.0, 480.0, -85.0f, 0.6f), Shoots(430.0, 60.0, -165.0f, 0.8f), Dark(0.0, 380.0, -90.0f), FStand{FAt(380.0, 150.0), 180.0f}},
			   {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}}, TEXT("Positive_Your_Shield_Wall_is_8_meters_long_and_bends_arou"));
		To.AddSizes(TEXT("shield_bash"), 2.4f, ESlot::Heavy, 230.0);
	}

	TArray<FTake> Takes(const FString& Weapon)
	{
		FScenes Scenes;
		if (Weapon == TEXT("Sword"))
		{
			Sword(Scenes);
		}
		else if (Weapon == TEXT("Shield"))
		{
			Shield(Scenes);
		}
		else
		{
			return Scenes.All;
		}
		Scenes.AddDevices(Weapon != TEXT("Shield"));
		Scenes.AddAura();
		return MoveTemp(Scenes.All);
	}
	const FTakesOf War(TEXT("War"), &Takes);
}

#endif // !UE_BUILD_SHIPPING
