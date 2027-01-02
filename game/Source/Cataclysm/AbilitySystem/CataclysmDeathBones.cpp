// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathBones.h"

#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

namespace CataclysmDeathBonesFile
{
	constexpr float EachFrameSeconds = 1.0f / 60.0f;

	const TCHAR* const TheDance = TEXT("Death_Sword_Ultimate");

	/** The user's cut from the right, or the one from the left. */
	UAnimSequence* CutOf(bool bFromTheLeft)
	{
		const FCataclysmSkillMovement* Cut = FCataclysmSkillMovements::Find(TheDance, ECataclysmMovementPart::Again, bFromTheLeft ? 1 : 0);
		return Cut ? FCataclysmSkillMovements::ClipAt(Cut->Path) : nullptr;
	}

	/** Not registered yet. `On` may be null. */
	USkeletalMeshComponent* Make(ACataclysmDeathShown& Shown, USkeletalMesh& Bones, USceneComponent* On)
	{
		USkeletalMeshComponent* Look = NewObject<USkeletalMeshComponent>(&Shown);
		if (On)
		{
			Look->SetupAttachment(On);
		}
		Look->SetSkeletalMeshAsset(&Bones);
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		return Look;
	}

	void GoesWith(ACataclysmDeathShown& Shown, USkeletalMeshComponent* Look)
	{
		// AT ONCE, and not half a second later with the actor that holds it.
		Shown.AtTheEnd([Its = TWeakObjectPtr<USkeletalMeshComponent>(Look)]
		{
			if (Its.IsValid())
			{
				Its->DestroyComponent();
			}
		});
	}
}

USkeletalMeshComponent* FCataclysmDeathBones::InPlaceOf(ACharacter& Body, USkeletalMesh* Bones, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathBonesFile;
	USkeletalMeshComponent* Theirs = Body.GetMesh();
	if (!Bones || !Theirs || !Theirs->GetSkeletalMeshAsset() || Theirs->bHiddenInGame || !Theirs->GetVisibleFlag())
	{
		return nullptr;
	}
	USkeletalMeshComponent* Look = Make(Shown, *Bones, Theirs);
	Look->RegisterComponent();
	// EVERY BONE WHERE THE HIDDEN BODY HAS IT. The engine goes on moving a hidden body's bones for a second after it was last drawn, and no stride takes as long.
	Look->SetLeaderPoseComponent(Theirs);
	// THE WHOLE FIGURE AND NOTHING ELSE. A body of the player's own has no head: its head, hair, beard, brows and what it wears are
	// meshes of their own, and with the flesh they are gone, or a head and a shirt would hang in the air over the bones (ruled
	// 2026-12-30: "the armour is gone with the flesh, or nobody would see the bones"). What hangs on the body, as the weapon in its
	// hand, is still seen. ONLY WHAT WAS SEEN IS HIDDEN, so that the end shows nothing that something else has hidden meanwhile.
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> Hidden;
	for (USkeletalMeshComponent* const Mesh : CataclysmPlayerFigure::Meshes(Body, *Theirs))
	{
		if (Mesh && !Mesh->bHiddenInGame)
		{
			Mesh->SetHiddenInGame(true, /*bPropagateToChildren=*/false);
			Hidden.Add(Mesh);
		}
	}
	Shown.AtTheEnd([Hidden]
	{
		for (const TWeakObjectPtr<USkeletalMeshComponent>& Mesh : Hidden)
		{
			if (Mesh.IsValid())
			{
				Mesh->SetHiddenInGame(false, /*bPropagateToChildren=*/false);
			}
		}
	});
	GoesWith(Shown, Look);
	// WHO DIES IN THE MIDDLE OF IT IS SEEN TO FALL in their own body: a death ends no skill that runs.
	Shown.Every(EachFrameSeconds, [Whose = TWeakObjectPtr<const ACharacter>(&Body)](ACataclysmDeathShown& Its)
	{
		if (!Whose.IsValid() || UCataclysmSkillEffects::IsDead(Whose.Get()))
		{
			Its.End();
		}
	});
	return Look;
}

float FCataclysmDeathBones::LeadsAt(const USkeletalMeshComponent& Users)
{
	using namespace CataclysmDeathBonesFile;
	const UAnimInstance* Plays = Users.GetAnimInstance();
	if (!Plays)
	{
		return -1.0f;
	}
	const UAnimSequence* const Cuts[] = {CutOf(false), CutOf(true)};
	// THE LATEST FIRST: the cut before it is still blending out.
	for (int32 Index = Plays->MontageInstances.Num() - 1; Index >= 0; --Index)
	{
		const FAnimMontageInstance* One = Plays->MontageInstances[Index];
		const UAnimMontage* Montage = One && One->IsActive() ? One->Montage.Get() : nullptr;
		if (!Montage || Montage->SlotAnimTracks.IsEmpty() || Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty())
		{
			continue;
		}
		const UAnimSequenceBase* Clip = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference();
		for (int32 Cut = 0; Clip && Cut < static_cast<int32>(UE_ARRAY_COUNT(Cuts)); ++Cut)
		{
			if (Clip == Cuts[Cut])
			{
				return EachCutSeconds * Cut + FMath::Clamp(One->GetPosition(), 0.0f, EachCutSeconds);
			}
		}
	}
	return -1.0f;
}

USkeletalMeshComponent* FCataclysmDeathBones::Leads(ACharacter& User, USkeletalMesh* Bones, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathBonesFile;
	UAnimSequence* Clip = FCataclysmReadyAssets::Get<UAnimSequence>(LeadsClip);
	USkeletalMeshComponent* Users = User.GetMesh();
	if (!Bones || !Clip || !Users)
	{
		return nullptr;
	}
	USkeletalMeshComponent* Look = Make(Shown, *Bones, Users);
	// THE CLIP HOLDS IT WHERE IT BELONGS BESIDE THE USER, in the space of the user's own body and for this size, so both have one middle on the floor.
	Look->SetRelativeScale3D(FVector(Taller));
	// AND SO IT IS FAR FROM ITS OWN MIDDLE, round which the engine looks for it.
	Look->SetBoundsScale(3.0f);
	Look->RegisterComponent();
	if (!UCataclysmCreatureAnimInstance::PlayLoop(Look, Clip, /*bLooping=*/true))
	{
		Look->DestroyComponent();
		return nullptr;
	}
	// HAND IN HAND: it is wherever its clip is when the user is where they are. WHILE THE USER HAS NOBODY TO CUT its own clip runs on and it whirls round them.
	Shown.Every(EachFrameSeconds, [Its = TWeakObjectPtr<USkeletalMeshComponent>(Look), With = TWeakObjectPtr<const USkeletalMeshComponent>(Users)](ACataclysmDeathShown&)
	{
		const float At = Its.IsValid() && With.IsValid() ? LeadsAt(*With) : -1.0f;
		if (At >= 0.0f)
		{
			Its->SetPosition(At, /*bFireNotifies=*/false);
		}
	});
	GoesWith(Shown, Look);
	return Look;
}

USkeletalMeshComponent* FCataclysmDeathBones::DancesAlone(const ACharacter& User, USkeletalMesh* Bones, const FVector& Feet, const FVector& Toward, bool bFromTheLeft,
														   ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathBonesFile;
	UAnimSequence* Clip = CutOf(bFromTheLeft);
	const USkeletalMeshComponent* Users = User.GetMesh();
	if (!Bones || !Clip || !Users)
	{
		return nullptr;
	}
	USkeletalMeshComponent* Look = Make(Shown, *Bones, nullptr);
	const FRotator Faces((Toward - Feet).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).Rotation());
	// ITS FEET AT THE PLACE, turned to its front as the player's own body is in its capsule.
	Look->SetWorldTransform(FTransform(Users->GetRelativeRotation(), FVector::ZeroVector, Users->GetRelativeScale3D() * Taller) * FTransform(Faces, Feet));
	Look->RegisterComponent();
	if (UCataclysmCreatureAnimInstance::PlayOneShot(Look, Clip, 1.0f, /*BlendInSeconds=*/0.0f, /*BlendOutSeconds=*/0.0f) <= 0.0f)
	{
		Look->DestroyComponent();
		return nullptr;
	}
	// WHAT THE USER HOLDS, in the same hand and lying in it the same way. By the hand's bone: the bones of this model have no grip of their own.
	const UStaticMeshComponent* Held = FCataclysmSkillBodies::WeaponInTheHand(User, TheDance);
	if (Held && Held->GetStaticMesh() && Held->GetAttachParent() == Users)
	{
		const FName Grip = Held->GetAttachSocketName();
		UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(&Shown);
		Copy->SetStaticMesh(Held->GetStaticMesh());
		CataclysmPlayerFigure::KeptLike(*Copy, *Held);
		Copy->SetupAttachment(Look, Users->GetSocketBoneName(Grip));
		Copy->SetRelativeTransform(Held->GetRelativeTransform() * Users->GetSocketTransform(Grip, RTS_ParentBoneSpace));
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCanEverAffectNavigation(false);
		Copy->RegisterComponent();
		for (int32 Slot = 0; Slot < Copy->GetNumMaterials(); ++Slot)
		{
			Copy->SetMaterial(Slot, Held->GetMaterial(Slot));
		}
		Shown.AtTheEnd([Its = TWeakObjectPtr<UStaticMeshComponent>(Copy)]
		{
			if (Its.IsValid())
			{
				Its->DestroyComponent();
			}
		});
	}
	GoesWith(Shown, Look);
	return Look;
}
