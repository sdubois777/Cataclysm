// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidBodies.h"

#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

const FCataclysmVoidClip* FCataclysmVoidBody::ClipOf(FName Attack) const
{
	return Attacks.FindByPredicate([Attack](const FCataclysmVoidClip& One) { return Attack == FName(One.Attack); });
}

const FCataclysmVoidClip* FCataclysmVoidBody::ClipToward(FName Attack, float Degrees) const
{
	const FCataclysmVoidClip* Nearest = nullptr;
	float Least = 0.0f;
	for (const FCataclysmVoidClip& One : Attacks)
	{
		const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(One.TowardDegrees, Degrees));
		if (Attack == FName(One.Attack) && (!Nearest || Off < Least))
		{
			Nearest = &One;
			Least = Off;
		}
	}
	return Nearest;
}

TArray<const TCHAR*> FCataclysmVoidBody::EveryClip() const
{
	TArray<const TCHAR*> Names = {Idle, Walk, Asleep, PhaseChange, Death, OtherDeath, TurnLeft, TurnRight, Rise, Spit.Clip,
								  Stun, Stunned, Falls, Lies, GetsUp, Afraid};
	for (const FCataclysmVoidClip& One : Attacks)
	{
		Names.Add(One.Clip);
	}
	for (const FCataclysmVoidClip& One : Swings)
	{
		Names.Add(One.Clip);
	}
	for (const TCHAR* One : Struck)
	{
		Names.Add(One);
	}
	Names.RemoveAll([](const TCHAR* One) { return !One; });
	return Names;
}

void FCataclysmVoidLight::Grow(float Seconds, float ThenStaysSeconds)
{
	bGrows = true;
	GrowsSeconds = FMath::Max(Seconds, UE_KINDA_SMALL_NUMBER);
	StaysSeconds = ThenStaysSeconds;
	GrownSeconds = 0.0f;
}

void FCataclysmVoidLight::Step(USkeletalMeshComponent* Body, float Seconds)
{
	constexpr float More = BrightestTimes - 1.0f;
	if (bGrows)
	{
		GrownSeconds += Seconds;
		// NEVER DARKER THAN IT STILL IS from the attack before.
		Times = FMath::Max(Times, 1.0f + More * FMath::Min(1.0f, GrownSeconds / GrowsSeconds));
		bGrows = GrownSeconds < GrowsSeconds + StaysSeconds;
	}
	else
	{
		Times = FMath::Max(1.0f, Times - More * Seconds / FallsWithinSeconds);
	}
	if (Times == ShownTimes || !Body)
	{
		return;
	}
	static const FName Glow(TEXT("Glow"));
	if (!Skin.IsValid())
	{
		// WHAT ITS MATERIAL SAYS is its light at rest, so a strength set by eye there needs no change here.
		const UMaterialInterface* Worn = Body->GetMaterial(0);
		if (!Worn || !Worn->GetScalarParameterValue(FMaterialParameterInfo(Glow), AtRest))
		{
			return;
		}
		Skin = Body->CreateDynamicMaterialInstance(0);
	}
	if (UMaterialInstanceDynamic* Now = Skin.Get())
	{
		Now->SetScalarParameterValue(Glow, AtRest * Times);
		ShownTimes = Times;
	}
}

void FCataclysmVoidLight::GoOut(USkeletalMeshComponent* Body)
{
	const UWorld* World = Body ? Body->GetWorld() : nullptr;
	if (UMaterialInstanceDynamic* Now = World && Body->GetMaterial(0) ? Body->CreateDynamicMaterialInstance(0) : nullptr)
	{
		Now->SetScalarParameterValue(TEXT("DiedAt"), World->GetTimeSeconds());
	}
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Watcher()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Watcher/SK_Watcher.SK_Watcher");
		One.AnimationFolder = TEXT("/Game/Creatures/Watcher/Clips");
		One.Idle = TEXT("Idle");
		One.Walk = TEXT("Walk");
		One.WalkSpeedCmPerSecond = 300.0f;
		One.LoopBlendSeconds = 0.2f;
		One.TurnLeft = TEXT("Turn_Left");
		One.TurnRight = TEXT("Turn_Right");
		One.Asleep = TEXT("Asleep");
		One.Rise = TEXT("Rise");
		One.PhaseChange = TEXT("Half");
		One.OpenedEnding = TEXT("_Open");
		One.Death = TEXT("Death");
		// `Struck` STAYS EMPTY: a boss of this size does not flinch.
		One.Attacks = {{TEXT("Snap"), TEXT("Snap"), 1.5f},
					   {TEXT("Stare"), TEXT("Stare"), 1.5f},
					   {TEXT("Stamp"), TEXT("Stamp_Ahead"), 1.26f, 0.0f},
					   {TEXT("Stamp"), TEXT("Stamp_Right"), 1.26f, 90.0f},
					   {TEXT("Stamp"), TEXT("Stamp_Left"), 1.26f, -90.0f},
					   {TEXT("Stamp"), TEXT("Stamp_Behind"), 1.26f, 180.0f}};
		One.Eyes = {{187.0f, 0.0f, 185.0f}, {4.0f, 125.0f, 169.0f}, {19.0f, -129.0f, 194.0f}};
		One.Spit = {TEXT("Spit"), TEXT("Spit"), 0.95f};
		One.SpitBones = {TEXT("eye_2"), TEXT("eye_1")};
		One.SpitFrom = {{171.0f, -38.0f, 168.0f}, {171.0f, 38.0f, 168.0f}};
		One.EyeBones = {TEXT("eye_0"), TEXT("eye_1"), TEXT("eye_2"), TEXT("eye_l"), TEXT("eye_r")};
		One.FeetBones = {TEXT("hand_l"), TEXT("hand_r"), TEXT("foot_l"), TEXT("foot_r")};
		// MADE AT ITS FULL SIZE, and the Boss rung grows a body 2.0736 times.
		One.MeshScale = 1.0f / 2.0736f;
		// 1.24 m AT THAT RUNG. Snap can be left in time only from beside a body of at least 1.2 m.
		One.CapsuleRadiusCm = 60.0f;
		// 1.70 m there, so the bar stands just over its spines, which reach 3.39 m.
		One.CapsuleHalfHeightCm = 82.0f;
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::DroppedEye()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE VOIDLING'S, at half its size and standing still.
		using FStandIn = ACataclysmVoidlingCharacter;
		FCataclysmVoidBody One;
		One.bStandsIn = true;
		One.MeshPath = FStandIn::BodyMeshPathInUse;
		One.AnimationFolder = FStandIn::AnimationFolderPath;
		One.Idle = TEXT("NonCombat_Idle");
		One.Death = TEXT("Death_A");
		One.MeshScale = FStandIn::VoidlingMeshScale * 0.5f;
		One.CapsuleRadiusCm = 30.0f;
		One.CapsuleHalfHeightCm = FStandIn::VoidlingCapsuleHalfHeight * 0.5f;
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Angler()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Angler/SK_Angler.SK_Angler");
		One.AnimationFolder = TEXT("/Game/Creatures/Angler/Clips");
		One.Idle = TEXT("Idle");
		One.Walk = TEXT("Walk");
		One.WalkSpeedCmPerSecond = 300.0f;
		// ITS LONG ARM GOES FROM BEHIND IT TO BEFORE IT between walking and standing, up to 8 m of way for the hand.
		One.LoopBlendSeconds = 0.35f;
		One.Death = TEXT("Death");
		for (const TCHAR*& From : One.Struck)
		{
			From = TEXT("Hurt");
		}
		One.Attacks = {{TEXT("Pull"), TEXT("Pull"), 1.3f}, {TEXT("Bolt"), TEXT("Bolt"), 0.5f}};
		One.CapsuleRadiusCm = 40.0f;
		// ITS LONG ARM ON THE FLOOR IS NO PART OF IT: players and creatures walk over it.
		One.CapsuleHalfHeightCm = 115.0f;
		// THE EYE AS THE BOLT LEAVES: 86 cm before it, 138 above the floor.
		One.ShotAheadCm = 86.0f;
		One.ShotAboveMiddleCm = 138.0f - One.CapsuleHalfHeightCm;
		One.EyeBones = {TEXT("head")};
		One.FeetBones = {TEXT("foot_l"), TEXT("foot_r")};
		One.PullingHandBone = TEXT("hand_r");
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Gorge()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Gorge/SK_Gorge.SK_Gorge");
		One.AnimationFolder = TEXT("/Game/Creatures/Gorge/Clips");
		One.Idle = TEXT("Idle");
		One.Walk = TEXT("Walk");
		One.WalkSpeedCmPerSecond = 280.0f;
		One.LoopBlendSeconds = 0.2f;
		One.Afraid = TEXT("Run");
		One.AfraidSpeedCmPerSecond = 420.0f;
		One.Death = TEXT("Death_Open");
		One.OtherDeath = TEXT("Death_Over");
		One.Struck[0] = TEXT("Hurt_Front");
		One.Struck[1] = TEXT("Hurt_Back");
		One.Struck[2] = TEXT("Hurt_Left");
		One.Struck[3] = TEXT("Hurt_Right");
		One.Stunned = TEXT("Stunned");
		One.Falls = TEXT("Down");
		One.Lies = TEXT("Lying");
		One.GetsUp = TEXT("Get_Up");
		// NOT THE BLOW BUT THE MOMENT IT LEAVES THE FLOOR, which is when its warning ends. It flies for 0.35 seconds more, as the
		// game carries it, and its jaws snap at 1.65.
		One.Attacks = {{TEXT("Bite"), TEXT("Bite"), 1.3f}};
		One.Swings = {{TEXT("Slap"), TEXT("Slap_Left"), 0.6f}, {TEXT("Slap"), TEXT("Slap_Right"), 0.6f}};
		// ITS ARMS REACH A METRE AND A HALF FURTHER and may pass through others. NOT WIDER: at the highest rung 70 is 174 cm, and
		// what a floor sets down leaves a creature 175 (`FCataclysmPlacedThingRoom::WidestCreatureRadiusCm`).
		One.CapsuleRadiusCm = 70.0f;
		// HIGHER THAN IT IS WIDE, or its charge, which sweeps a ball of its width, would scrape the floor and stop.
		One.CapsuleHalfHeightCm = 90.0f;
		One.FeetBones = {TEXT("hand_fl"), TEXT("hand_fr"), TEXT("hand_bl"), TEXT("hand_br")};
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Splinterer()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Splinterer/SK_Splinterer.SK_Splinterer");
		One.AnimationFolder = TEXT("/Game/Creatures/Splinterer/Clips");
		One.Idle = TEXT("Idle");
		One.Walk = TEXT("Glide");
		One.WalkSpeedCmPerSecond = 350.0f;
		One.LoopBlendSeconds = 0.2f;
		One.Afraid = TEXT("Flee");
		One.AfraidSpeedCmPerSecond = 450.0f;
		One.Death = TEXT("Death_Shut");
		One.OtherDeath = TEXT("Death_Torn");
		One.Struck[0] = TEXT("Hurt_Front");
		One.Struck[1] = TEXT("Hurt_Back");
		One.Struck[2] = TEXT("Hurt_Left");
		One.Struck[3] = TEXT("Hurt_Right");
		One.Stunned = TEXT("Stunned");
		One.Falls = TEXT("Down");
		One.Lies = TEXT("Lying");
		One.GetsUp = TEXT("Get_Up");
		// THE THIRD IS NO ATTACK: how it comes out of the second tear.
		One.Attacks = {{TEXT("Shard"), TEXT("Shard"), 1.0f}, {TEXT("Step Through"), TEXT("Step_Through"), 0.0f},
					   {TEXT("Arrive"), TEXT("Arrive"), 0.0f}};
		One.CapsuleRadiusCm = 45.0f;
		One.CapsuleHalfHeightCm = 105.0f;
		One.EyeBones = {TEXT("eye"), TEXT("tear")};
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Unburied()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Unburied/SK_Unburied.SK_Unburied");
		One.AnimationFolder = TEXT("/Game/Creatures/Unburied/Clips");
		One.Idle = TEXT("Idle");
		One.Walk = TEXT("Crawl");
		One.WalkSpeedCmPerSecond = 150.0f;
		One.LoopBlendSeconds = 0.15f;
		One.Afraid = TEXT("Flee");
		One.AfraidSpeedCmPerSecond = 260.0f;
		One.Death = TEXT("Death_Down");
		One.OtherDeath = TEXT("Death_Back");
		One.Struck[0] = TEXT("Struck_Front");
		One.Struck[1] = TEXT("Struck_Back");
		One.Struck[2] = TEXT("Struck_Left");
		One.Struck[3] = TEXT("Struck_Right");
		One.Stunned = TEXT("Stunned");
		One.Falls = TEXT("Knocked_Over");
		One.Lies = TEXT("Lying");
		One.GetsUp = TEXT("Gets_Up");
		// THE OTHER TWO ARE NO ATTACK: how he is fetched out of the ground, and how he goes under it.
		One.Attacks = {{TEXT("Comes Up"), TEXT("Comes_Up"), 1.0f}, {TEXT("Is Fetched"), TEXT("Comes_Up_Dazed"), 0.0f},
					   {TEXT("Goes Under"), TEXT("Dives"), 0.0f}};
		One.Swings = {{TEXT("Claw"), TEXT("Claw_Left"), 0.4f}, {TEXT("Claw"), TEXT("Claw_Right"), 0.4f}};
		// AS HIGH AS HE LIES: 70 cm. What he drags behind him is no part of it.
		One.CapsuleRadiusCm = 35.0f;
		One.CapsuleHalfHeightCm = 35.0f;
		One.FistBones = {TEXT("hand_L"), TEXT("hand_R")};
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Pallbearer()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Pallbearer/SK_Pallbearer.SK_Pallbearer");
		One.AnimationFolder = TEXT("/Game/Creatures/Pallbearer/Clips");
		One.Idle = TEXT("Wait");
		One.Walk = TEXT("Walk");
		// MADE FOR 280, but its 0.74 seconds are no whole number of frames and were stored as 44 of a sixtieth: his feet go this fast.
		One.WalkSpeedCmPerSecond = 282.5f;
		One.LoopBlendSeconds = 0.15f;
		One.Afraid = TEXT("Afraid");
		One.AfraidSpeedCmPerSecond = 280.0f;
		One.Death = TEXT("Death_Under");
		One.OtherDeath = TEXT("Death_Side");
		One.Struck[0] = TEXT("Struck_Front");
		One.Struck[1] = TEXT("Struck_Back");
		One.Struck[2] = TEXT("Struck_Left");
		One.Struck[3] = TEXT("Struck_Right");
		One.Stun = TEXT("Stun");
		One.Stunned = TEXT("Stunned");
		One.Falls = TEXT("Fall");
		One.Lies = TEXT("Down");
		One.GetsUp = TEXT("GetUp");
		// HIS BLOW IS THE LAST PICTURE of its movement. The other two are what comes after it.
		One.Attacks = {{TEXT("Coffin Blow"), TEXT("Coffin_Blow"), 1.2f}, {TEXT("Coffin Lies"), TEXT("Coffin_Lies"), 0.0f},
					   {TEXT("Coffin Lift"), TEXT("Coffin_Lift"), 0.0f}};
		One.Swings = {{TEXT("Fist"), TEXT("Fist"), 0.55f}};
		One.CapsuleRadiusCm = 50.0f;
		One.CapsuleHalfHeightCm = 85.0f;
		One.FistBones = {TEXT("hand_R")};
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Nailer()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/Nailer/SK_Nailer.SK_Nailer");
		One.AnimationFolder = TEXT("/Game/Creatures/Nailer/Clips");
		One.Idle = TEXT("Wait");
		One.Walk = TEXT("Walk");
		// MADE FOR 300. No whole number of frames, as the Pallbearer's: 0.66 seconds were stored as 40 of a sixtieth, and the
		// 0.54 of the other as 32. At 300 his toes slid 3 pixels over the floor (2026-12-30).
		One.WalkSpeedCmPerSecond = 297.0f;
		One.LoopBlendSeconds = 0.15f;
		One.Afraid = TEXT("Afraid");
		One.AfraidSpeedCmPerSecond = 303.75f;
		One.Death = TEXT("Death_Nailed");
		One.OtherDeath = TEXT("Death_Flung");
		One.Struck[0] = TEXT("Struck_Front");
		One.Struck[1] = TEXT("Struck_Back");
		One.Struck[2] = TEXT("Struck_Left");
		One.Struck[3] = TEXT("Struck_Right");
		One.Stun = TEXT("Stun");
		One.Stunned = TEXT("Stunned");
		One.Falls = TEXT("Fall");
		One.Lies = TEXT("Down");
		One.GetsUp = TEXT("GetUp");
		// WHEN THE FIRST NAIL STANDS. All three and the pull at the chains are this one movement of 4.6 seconds.
		One.Attacks = {{TEXT("Coffin Nails"), TEXT("Nails"), 0.8f}};
		One.CapsuleRadiusCm = 40.0f;
		One.CapsuleHalfHeightCm = 105.0f;
		One.FistBones = {TEXT("hand_R"), TEXT("hand_L")};
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::WalkingGrave()
{
	static const FCataclysmVoidBody Body = []
	{
		FCataclysmVoidBody One;
		One.MeshPath = TEXT("/Game/Creatures/WalkingGrave/SK_WalkingGrave.SK_WalkingGrave");
		One.AnimationFolder = TEXT("/Game/Creatures/WalkingGrave/Clips");
		One.Idle = TEXT("Idle");
		One.Walk = TEXT("Walk");
		One.WalkSpeedCmPerSecond = 200.0f;
		// ITS MANY HANDS STAND UP TO A METRE ELSEWHERE between walking or lying and standing.
		One.LoopBlendSeconds = 0.25f;
		One.Afraid = TEXT("Run");
		One.AfraidSpeedCmPerSecond = 320.0f;
		One.Death = TEXT("Death_Down");
		One.OtherDeath = TEXT("Death_Side");
		// `Struck` STAYS EMPTY: a hill does not flinch. KNOCKED DOWN it sits low on its elbows, as when it is stunned.
		One.Stunned = TEXT("Stunned");
		One.Lies = TEXT("Stunned");
		One.Attacks = {{TEXT("Falls Forward"), TEXT("Falls_Forward"), 1.6f}, {TEXT("Open Grave"), TEXT("Tears_Open"), 1.3f},
					   {TEXT("Loses Coffin 0"), TEXT("Loses_Coffin_0"), 0.0f}, {TEXT("Loses Coffin 1"), TEXT("Loses_Coffin_1"), 0.0f},
					   {TEXT("Loses Coffin 2"), TEXT("Loses_Coffin_2"), 0.0f}};
		// 174 cm AT THE LARGEST IT GROWS (`ACataclysmWalkingGraveCharacter::MostBodyScale`), and what a floor sets down leaves a creature
		// 175. Its body reaches 2.4 m to each side: its outer arms may pass through others.
		One.CapsuleRadiusCm = 145.0f;
		One.CapsuleHalfHeightCm = 170.0f;
		One.FistBones = {TEXT("arm09_c"), TEXT("arm07_c")};
		One.FeetBones = {TEXT("low"), TEXT("top")};
		return One;
	}();
	return Body;
}
