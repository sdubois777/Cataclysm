// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/**
 * THE EFFECTS OF WAR'S GREATSWORD, 2026-12-26: one long dull sweep of steel, dust and iron splinters; nothing glows and nothing is red but blood. The cloth,
 * the slabs, the stripe and the swords are models and stand in `CataclysmWarGreatswordLooks.cpp`; both belong to one look.
 */
namespace CataclysmSkillVisualsWarGreatswordFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	constexpr const TCHAR* WhileItBleeds = TEXT("Keyword.DoT.Bleed");

	// Made for this weapon by `tools/generate_war_greatsword.py`.
	constexpr const TCHAR* Long = TEXT("/Game/Effects/Systems/Skills/NS_War_Long.NS_War_Long");
	constexpr const TCHAR* Sentence = TEXT("/Game/Effects/Systems/Skills/NS_War_Sentence.NS_War_Sentence");
	constexpr const TCHAR* NeckBar = TEXT("/Game/Effects/Systems/Skills/NS_War_Neck_Bar.NS_War_Neck_Bar");
	constexpr const TCHAR* PointDrags = TEXT("/Game/Effects/Systems/Skills/NS_War_Point_Drags.NS_War_Point_Drags");
	constexpr const TCHAR* Decree = TEXT("/Game/Effects/Systems/Skills/NS_War_Decree.NS_War_Decree");
	constexpr const TCHAR* Cleft = TEXT("/Game/Effects/Systems/Skills/NS_War_Cleft.NS_War_Cleft");
	constexpr const TCHAR* Gash = TEXT("/Game/Effects/Systems/Skills/NS_War_Gash.NS_War_Gash");
	constexpr const TCHAR* Chain = TEXT("/Game/Effects/Systems/Skills/NS_War_Chain.NS_War_Chain");

	constexpr const TCHAR* BannerDust = TEXT("/Game/Effects/Systems/Skills/NS_War_Banner_Dust.NS_War_Banner_Dust");
	constexpr const TCHAR* ClothDust = TEXT("/Game/Effects/Systems/Skills/NS_War_Cloth_Dust.NS_War_Cloth_Dust");

	// ITS OWN HITS: War's without the ball of light.
	constexpr const TCHAR* Nick = TEXT("/Game/Effects/Systems/Skills/NS_War_Blade_Nick.NS_War_Blade_Nick");
	constexpr const TCHAR* Slam = TEXT("/Game/Effects/Systems/Skills/NS_War_Blade_Slam.NS_War_Blade_Slam");
	constexpr const TCHAR* Lands = TEXT("/Game/Effects/Systems/Skills/NS_War_Blade_Lands.NS_War_Blade_Lands");

	// Shared with the rest of War, `tools/generate_war_effects.py`.
	constexpr const TCHAR* Drops = TEXT("/Game/Effects/Systems/Skills/NS_War_Drops.NS_War_Drops");
	constexpr const TCHAR* Torn = TEXT("/Game/Effects/Systems/Skills/NS_War_Torn.NS_War_Torn");
	constexpr const TCHAR* Trail = TEXT("/Game/Effects/Systems/Skills/NS_War_Trail.NS_War_Trail");
	constexpr const TCHAR* Heaped = TEXT("/Game/Effects/Systems/Skills/NS_War_Heaped.NS_War_Heaped");
	constexpr const TCHAR* Grit = TEXT("/Game/Effects/Systems/Skills/NS_War_Grit.NS_War_Grit");

	// HOW LARGE EACH IS AT SCALE ONE: what it is built with in those scripts.
	constexpr float BodyCm = 180.0f;
	constexpr float LongLengthCm = 250.0f;
	constexpr float SentenceLengthCm = 400.0f;
	constexpr float NeckBarLengthCm = 800.0f;
	constexpr float DecreeRadiusCm = 800.0f;
	constexpr float CleftRadiusCm = 400.0f;
	constexpr float ChainLengthCm = 1000.0f;
	constexpr float BannerDustRadiusCm = 1000.0f;
	constexpr float ClothDustRadiusCm = 500.0f;
	constexpr float TrailLengthCm = 400.0f;
	constexpr float AheadLengthCm = 600.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		{TEXT("War_Greatsword_Basic"), EMoment::Way, Long, ESize::Length, LongLengthCm, 2},
		{TEXT("War_Greatsword_Basic"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Executioner's Arc: half around the user as far as it strikes, and more blood from whoever it kills.
		{TEXT("War_Greatsword_Heavy"), EMoment::Way, Sentence, ESize::Length, SentenceLengthCm, 2},
		{TEXT("War_Greatsword_Heavy"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greatsword_Heavy"), EMoment::Eaten, Torn, ESize::Body, BodyCm, StruckAtOnce},
		// WITH ITS ENCHANTMENT a flat bar of dust flies on at neck height.
		{TEXT("War_Greatsword_Heavy"), EMoment::LineAhead, NeckBar, ESize::Length, NeckBarLengthCm, 2},

		// War Shout: dust jumps as far as it is heard, and with its enchantment once more as it ends.
		{TEXT("War_Greatsword_Support"), EMoment::Shout, BannerDust, ESize::Radius, BannerDustRadiusCm, 2},
		{TEXT("War_Greatsword_Support"), EMoment::AllRound, ClothDust, ESize::Radius, ClothDustRadiusCm, 2},
		// AND WHOM THAT STRIKES is jolted, without the ball of light any strike of War's shows on a body.
		{TEXT("War_Greatsword_Support"), EMoment::Hit, Slam, ESize::Body, BodyCm, StruckAtOnce},

		// Warlord's Decree: earth where the point drags, then the dust the torn ring sends out. The chain is an enchantment's.
		{TEXT("War_Greatsword_Ultimate"), EMoment::Weapon, PointDrags, ESize::Body, BodyCm, 2},
		{TEXT("War_Greatsword_Ultimate"), EMoment::Way, Decree, ESize::Radius, DecreeRadiusCm, 2},
		{TEXT("War_Greatsword_Ultimate"), EMoment::Hit, Slam, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greatsword_Ultimate"), EMoment::Between, Chain, ESize::Length, ChainLengthCm, 2},

		// Leaping Cleave: a boot's worth of earth where it leaves, and the dust between the two slabs where it lands.
		{TEXT("War_Greatsword_Movement"), EMoment::Leave, Heaped, ESize::Body, BodyCm, 2},
		{TEXT("War_Greatsword_Movement"), EMoment::Arrive, Cleft, ESize::Radius, CleftRadiusCm, 2},
		{TEXT("War_Greatsword_Movement"), EMoment::Hit, Lands, ESize::Body, BodyCm, StruckAtOnce},
		// WITH ITS ENCHANTMENT the split runs on.
		{TEXT("War_Greatsword_Movement"), EMoment::LineAhead, Grit, ESize::Length, AheadLengthCm, 2},

		// Sundering Throw: earth from the rut under the sword as it flies, and a chain that brings it back.
		{TEXT("War_Greatsword_Special"), EMoment::Flight, Gash, ESize::Body, BodyCm, 3},
		{TEXT("War_Greatsword_Special"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greatsword_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
		{TEXT("War_Greatsword_Special"), EMoment::Recalled, Trail, ESize::Length, TrailLengthCm, 2},
		{TEXT("War_Greatsword_Special"), EMoment::Between, Chain, ESize::Length, ChainLengthCm, 2},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::WarGreatsword()
{
	return CataclysmSkillVisualsWarGreatswordFile::Rows;
}
