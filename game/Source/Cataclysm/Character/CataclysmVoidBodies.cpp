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
	TArray<const TCHAR*> Names = {Idle, Walk, Asleep, PhaseChange, Death, TurnLeft, TurnRight, Rise, Spit.Clip};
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
		// THE WATCHER'S BODY AT ITS COMMON SIZE UNTIL ITS OWN IS MADE: wide, low and on four limbs, as this one will be.
		FCataclysmVoidBody One = Watcher();
		One.bStandsIn = true;
		One.OpenedEnding = nullptr;
		One.Asleep = One.Rise = One.PhaseChange = One.TurnLeft = One.TurnRight = nullptr;
		One.Eyes.Reset();
		One.Spit = FCataclysmVoidClip();
		One.SpitBones.Reset();
		One.SpitFrom.Reset();
		One.Attacks = {{TEXT("Bite"), TEXT("Snap"), 1.5f}};
		// THE BLOWS FALL WHEN THE AGREED ONES WILL. No clip of the Watcher's falls so soon.
		One.Swings = {{TEXT("Slap"), nullptr, 0.6f}, {TEXT("Slap"), nullptr, 0.6f}};
		One.CapsuleRadiusCm = 70.0f;
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Splinterer()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE ANGLER'S UNTIL ITS OWN IS MADE: tall and thin, as this one will be.
		FCataclysmVoidBody One = Angler();
		One.bStandsIn = true;
		One.Attacks = {{TEXT("Shard"), TEXT("Bolt"), 0.5f}};
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Unburied()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE HUSK OF THE PLAYER'S OWN DEAD UNTIL ITS OWN IS MADE. It walks on legs, which this one has not.
		FCataclysmVoidBody One;
		One.bStandsIn = true;
		One.MeshPath = TEXT("/Game/Models/DeathServants/SK_Husk.SK_Husk");
		One.AnimationFolder = TEXT("/Game/Models/DeathServants/Clips");
		One.Idle = TEXT("AS_Husk_Waits");
		One.Walk = TEXT("AS_Husk_Lurches");
		One.Death = TEXT("AS_Husk_FallsApart");
		One.Attacks = {{TEXT("Comes Up"), TEXT("AS_Husk_Rises"), 0.6f}};
		One.Swings = {{TEXT("Claw"), TEXT("AS_Husk_Strikes"), 0.4f}, {TEXT("Claw"), TEXT("AS_Husk_Strikes"), 0.4f}};
		One.MeshScale = 0.6f;
		One.CapsuleRadiusCm = 30.0f;
		One.CapsuleHalfHeightCm = 50.0f;
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Pallbearer()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE BARROW GUARD OF THE PLAYER'S OWN DEAD UNTIL HIS OWN IS MADE. It carries no coffin.
		FCataclysmVoidBody One;
		One.bStandsIn = true;
		One.MeshPath = TEXT("/Game/Models/DeathServants/SK_BarrowGuard.SK_BarrowGuard");
		One.AnimationFolder = TEXT("/Game/Models/DeathServants/Clips");
		One.Idle = TEXT("AS_BarrowGuard_Waits");
		One.Walk = TEXT("AS_BarrowGuard_Runs");
		One.Death = TEXT("AS_BarrowGuard_FallsApart");
		One.Attacks = {{TEXT("Coffin Blow"), TEXT("AS_BarrowGuard_Strikes"), 0.4f}};
		One.Swings = {{TEXT("Fist"), TEXT("AS_BarrowGuard_Strikes"), 0.55f}};
		One.MeshScale = 1.15f;
		One.CapsuleRadiusCm = 50.0f;
		One.CapsuleHalfHeightCm = 104.0f;
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Nailer()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE SKELETAL MAGE OF THE PLAYER'S OWN DEAD UNTIL HIS OWN IS MADE: tall and thin, as this one will be.
		FCataclysmVoidBody One;
		One.bStandsIn = true;
		One.MeshPath = TEXT("/Game/Models/DeathServants/SK_SkeletalMage.SK_SkeletalMage");
		One.AnimationFolder = TEXT("/Game/Models/DeathServants/Clips");
		One.Idle = TEXT("AS_SkeletalMage_Waits");
		One.Walk = TEXT("AS_SkeletalMage_Walks");
		One.Death = TEXT("AS_SkeletalMage_FallsApart");
		// WHEN THE NAIL STANDS: his hand opens at 0.6 seconds and it flies for 0.3.
		One.Attacks = {{TEXT("Coffin Nails"), TEXT("AS_SkeletalMage_Throws"), 0.9f}};
		One.MeshScale = 1.08f;
		One.CapsuleRadiusCm = 38.0f;
		One.CapsuleHalfHeightCm = 98.0f;
		return One;
	}();
	return Body;
}

const FCataclysmVoidBody& FCataclysmVoidBodies::WalkingGrave()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE BARROW GUARD OF THE PLAYER'S OWN DEAD, TWICE AS TALL AS THE PLAYER, UNTIL ITS OWN IS MADE: only its size is right.
		FCataclysmVoidBody One;
		One.bStandsIn = true;
		One.MeshPath = TEXT("/Game/Models/DeathServants/SK_BarrowGuard.SK_BarrowGuard");
		One.AnimationFolder = TEXT("/Game/Models/DeathServants/Clips");
		One.Idle = TEXT("AS_BarrowGuard_Waits");
		One.Walk = TEXT("AS_BarrowGuard_Runs");
		One.Death = TEXT("AS_BarrowGuard_FallsApart");
		One.Attacks = {{TEXT("Falls Forward"), TEXT("AS_BarrowGuard_Strikes"), 0.4f},
					   {TEXT("Open Grave"), TEXT("AS_BarrowGuard_Strikes"), 0.4f}};
		One.MeshScale = 1.75f;
		One.CapsuleRadiusCm = 100.0f;
		One.CapsuleHalfHeightCm = 180.0f;
		return One;
	}();
	return Body;
}
