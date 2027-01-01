// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "CataclysmBodyLayers.generated.h"

class UCataclysmBodyLayers;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;

/** A layer's instance for one mesh of hair cards, which shows the layer only where that mesh's own picture says a card is hair. */
USTRUCT()
struct FCataclysmCardPaint
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UMeshComponent> Mesh;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;
};

/** One material laid over a body, and why. */
USTRUCT()
struct FCataclysmBodyLayer
{
	GENERATED_BODY()

	UPROPERTY()
	FName Why;
	/** On the body, and on every other mesh of its figure that is not made of cards: its head and what it wears. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;
	/** One for each mesh of cards of the figure: hair, beard, brows. Empty for a body that has none. */
	UPROPERTY()
	TArray<FCataclysmCardPaint> OnCards;
	/** A flash: over everything else for as long as it lasts, and then taken off by itself. */
	UPROPERTY()
	bool bFlash = false;
	/** By the world's clock. */
	UPROPERTY()
	double FlashEndsAt = 0.0;
};

/**
 * ONE LAYER, FOR ITS NUMBERS AND COLOURS. A figure of the player's own is several meshes (`CataclysmPlayerFigure::Meshes`), and a
 * layer has more than one instance of its material on them: one for the body, the head and what is worn, and one for each mesh of
 * hair cards. WHAT IS SET HERE IS SET ON EVERY ONE OF THEM, and nobody holds a single instance: a number set on one alone would
 * leave the rime on the body and none on the head.
 *
 * The three functions are named as the engine names them on one instance. What is read is read off the body's.
 * IT NAMES THE LAYER AND DOES NOT HOLD IT: it may be kept for a timer, and says no (`operator bool`) once the layer was taken off.
 */
struct CATACLYSM_API FCataclysmLayerPaint
{
	FCataclysmLayerPaint() = default;

	/** Whether the layer lies there. */
	explicit operator bool() const;

	void SetScalarParameterValue(FName Name, float Value) const;
	void SetVectorParameterValue(FName Name, const FLinearColor& Value) const;
	/** Nought when the layer is gone, as the engine gives for a number the material has not. */
	float K2_GetScalarParameterValue(FName Name) const;

	/** Every instance of the layer now, the body's first. For a test, and for whoever must do to each what is not a number or a colour. */
	TArray<UMaterialInstanceDynamic*> Instances() const;

private:
	friend class UCataclysmBodyLayers;
	TWeakObjectPtr<UCataclysmBodyLayers> On;
	FName Why;
};

/**
 * WHICH SECOND MATERIAL A BODY SHOWS WHEN SEVERAL THINGS WANT ONE, 2026-12-23: a buff's glow, War's stripe, Death's rime, the flash of a hit.
 * The engine draws one over a mesh and no more. A FLASH WINS WHILE IT LASTS, THEN WHATEVER WAS PUT ON LAST, and what lies under it comes back
 * when that is taken off; last of all what the creature wears itself, as the Wraith its outline. Nobody else calls `SetOverlayMaterial` on a
 * body that skills can change.
 *
 * ON THE WHOLE FIGURE, 2026-12-31. Asked for the body of a figure of the player's own, the layer lies on every mesh that figure is seen in:
 * its head, its hair, its beard, its brows and every piece it wears. Before, it lay on the body alone, which has no head.
 *   HAIR, BEARD AND BROWS ARE CARDS, strips of which only a part is hair. They wear the material's instance for cards
 *   (`CataclysmPlayerFigure::ForCards`), each with its own coverage picture. A MATERIAL THAT HAS NO SUCH INSTANCE IS NOT LAID ON THEM: laid
 *   on as it is, it would show every strip whole.
 *   THE LASHES ARE LEFT OUT: they are cards in the head's own mesh, and the engine lays one material over a whole mesh or over single
 *   material places, so the head is laid over place by place and the lashes' place is not.
 *   A PART OF THE FIGURE NEVER WEARS A SECOND MATERIAL OF ITS OWN: taking the last layer off leaves it with none.
 * ON A CREATURE'S OTHER MESHES TOO, 2027-01-01, where it has any that is its body as much as the character's own mesh is: the heap an Unburied runs as,
 * the Wraith's helm. They carry the tag `OfTheSameBody`. Before, such a heap showed neither rime nor ash nor the flash of a hit. WITH THE LAST LAYER OFF
 * such a part wears what the body wears itself again, as the Wraith's helm its outline.
 * Asked for any other mesh (a weapon in a hand, a shield) it lies on that one mesh, as before.
 *
 * Made on the mesh's owner when it is first asked for, and gone with it.
 */
UCLASS()
class CATACLYSM_API UCataclysmBodyLayers : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Lays `Material` over `Mesh`. For a reason that lies on it already the same layer is given back, and counts as put on last.
	 *
	 * @param Mesh          a figure's BODY and never one of its parts, or any single mesh
	 * @param FlashSeconds  above nought for a flash, which takes itself off after them
	 * @return the layer, for its colours and times; one that says no when the mesh has no owner
	 */
	static FCataclysmLayerPaint PutOn(UMeshComponent& Mesh, UMaterialInterface& Material, FName Why, float FlashSeconds = 0.0f);

	/** A component tag: what lies on the character's own mesh lies on this skeletal mesh of it too. MODELLED LIKE THAT ONE, with its feet at nought, because
	 *  the materials measure their heights on it. */
	static const FName OfTheSameBody;

	/** Takes what was laid on for this reason off. Nothing when nothing was. */
	static void TakeOff(UMeshComponent& Mesh, FName Why);

	/** Whether something lies on it for this reason, seen or under another. */
	static bool Has(const UMeshComponent& Mesh, FName Why);

	/**
	 * THE FIGURE HAS OTHER MESHES NOW (it was dressed again, a piece was put on or taken off): what lies on the body is laid on them too.
	 * `CataclysmPlayerFigure::Dress` and whatever changes a worn piece call this. Nothing when nothing lies on the body.
	 */
	static void FigureChanged(UMeshComponent& Body);

private:
	friend struct FCataclysmLayerPaint;

	static UCataclysmBodyLayers* Of(const UMeshComponent& Mesh);
	void Show();
	/** Takes every layer off one other mesh. */
	void Bare(UMeshComponent& Part) const;
	/** Lays the layer that is seen on one other mesh of the figure. */
	void ShowOn(UMeshComponent& Part, FCataclysmBodyLayer& Seen);
	FCataclysmBodyLayer* LayerFor(FName Why);

	UPROPERTY()
	TObjectPtr<UMeshComponent> Over;
	/** Put on last, last. */
	UPROPERTY()
	TArray<FCataclysmBodyLayer> Layers;
	/** What the creature wears itself: over the whole mesh, and over single parts, which would hide what is laid over the whole. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Own;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInterface>> OwnOfTheParts;
	/** The figure's other meshes that a layer was laid on, so that it is taken off one that is no longer of the figure. */
	UPROPERTY()
	TArray<TObjectPtr<UMeshComponent>> LaidOn;
};
