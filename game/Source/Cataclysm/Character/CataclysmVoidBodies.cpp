// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidBodies.h"

#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"

const FCataclysmVoidClip* FCataclysmVoidBody::ClipOf(FName Attack) const
{
	return Attacks.FindByPredicate([Attack](const FCataclysmVoidClip& One) { return Attack == FName(One.Attack); });
}

const FCataclysmVoidBody& FCataclysmVoidBodies::Watcher()
{
	static const FCataclysmVoidBody Body = []
	{
		// THE GATEKEEPER'S, whose place it takes. It has no closed eye.
		using FStandIn = ACataclysmGatekeeperCharacter;
		FCataclysmVoidBody One;
		One.MeshPath = FStandIn::BodyMeshPath;
		One.AnimationFolder = FStandIn::AnimationFolder;
		One.Idle = FStandIn::IdleAnimationName;
		One.Walk = FStandIn::JogAnimationName;
		One.PhaseChange = FStandIn::SoulfallAnimationName;
		One.Death = FStandIn::DeathAnimationNames[0];
		One.Struck[0] = TEXT("Hitreact_Front");
		One.Struck[1] = TEXT("Hitreact_Back");
		One.Struck[2] = TEXT("Hitreact_Left");
		One.Struck[3] = TEXT("Hitreact_Right");
		One.Attacks = {{TEXT("Snap"), FStandIn::UltimateAnimationName, FStandIn::SoulHarvestStrikeSeconds},
					   {TEXT("Stare"), FStandIn::SoulfallAnimationName, FStandIn::SoulfallStrikeSeconds},
					   {TEXT("Stamp"), FStandIn::CleaveAnimationName, FStandIn::CleaveStrikeSeconds}};
		// WIDER THAN THE GATEKEEPER'S 48 cm: at the Boss rung, 2.0736 times, it is 1.24 m, and Snap can be left in time only
		// from beside a body of at least 1.2 m.
		One.CapsuleRadiusCm = 60.0f;
		One.CapsuleHalfHeightCm = FStandIn::GatekeeperCapsuleHalfHeight;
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
		// THE SUCCUBUS'S, whose place it takes.
		using FStandIn = ACataclysmSuccubusCharacter;
		FCataclysmVoidBody One;
		One.MeshPath = FStandIn::BodyMeshPath;
		One.AnimationFolder = FStandIn::AnimationFolder;
		One.Idle = FStandIn::IdleAnimationName;
		One.Walk = FStandIn::JogAnimationName;
		One.Death = FStandIn::DeathAnimationNames[0];
		One.Struck[0] = TEXT("Hitreact_Fwd");
		One.Struck[1] = TEXT("Hitreact_Bwd");
		One.Struck[2] = TEXT("Hitreact_Left");
		One.Struck[3] = TEXT("Hitreact_Right");
		// WHEN `Cast` LETS GO IS NOT MEASURED. Half a second is a guess that lasts until its own body comes.
		One.Attacks = {{TEXT("Pull"), FStandIn::CastAnimationName, 0.5f},
					   {TEXT("Bolt"), FStandIn::AttackAnimationName, FStandIn::SoulfireReleaseSeconds}};
		One.CapsuleRadiusCm = FStandIn::SuccubusCapsuleRadius;
		One.CapsuleHalfHeightCm = FStandIn::SuccubusCapsuleHalfHeight;
		return One;
	}();
	return Body;
}
