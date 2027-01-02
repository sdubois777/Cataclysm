// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Items/CataclysmItem.h"
#include "UObject/ObjectKey.h"

class AActor;
class UCataclysmEquipmentComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMeshComponent;
class UTexture;
struct FCataclysmCharacterLook;

/**
 * THE ONE FUNCTION THAT MAKES A FIGURE OF A LOOK, for the player in the game and for the figure on the new-character screen alike
 * (`docs/DECISIONS.md`, 2026-12-30; the record is `FCataclysmCharacterLook`).
 *
 * THE HEIGHT is the scale of the body. THE BODY is `/Game/PlayerBodies/<Sex>/SKM_<Sex>`, a body without a head, and THE HEAD is
 * `/Game/PlayerBodies/Faces/<Face>/SKM_<Face>`, a mesh of its own on the body that takes every bone from it (the engine's leader pose).
 * WEIGHT AND MUSCLE are the four morph targets `Weight_Low`, `Weight_High`, `Muscle_Low`, `Muscle_High` on the body and on every
 * skeletal mesh that hangs on it, where a mesh has them: the body and each head have all four, and the neck stays closed at every mix.
 * `tools/generate_slider_bodies.py` makes those files, and git ignores them.
 *
 * SKIN, EYES, HAIR, BEARD AND BROWS are instances of Epic's own materials (`tools/generate_player_looks.py`): the skin of the body
 * and of the face in the look's tone, both from Epic's own tone function, so that face, neck and body are one; the eyes in the look's
 * colour; the hair and the beard as meshes of cards of their own on the body, in the look's hair colour, with the scalp and the skin
 * under them painted in it by Epic's skin itself; and each face's brows, a step darker than the hair. A machine without those files
 * shows the body and the head in grey with painted underclothes. The materials are copies of our own under `/Game/PlayerBodies/Epic`,
 * so the game is started without Epic's two plug-ins (`generate_player_looks.py` loads every file without them and stops at one
 * that is not whole).
 */
namespace CataclysmPlayerFigure
{
	struct FWorn;

	/**
	 * Makes the figure `Body` is the body of look like `Look`, which is brought into its limits first.
	 *
	 * MAY BE CALLED AGAIN AND AGAIN ON THE SAME ACTOR (a slider being dragged): it changes what is there and adds nothing twice.
	 *
	 * WHAT A HAND HOLDS KEEPS ITS SIZE: a static mesh that hangs on the body (a weapon in a hand) is made smaller by as much as the
	 * body is made larger, its place on the hand with it, so that it is as large as it was and held where it was held.
	 * WHOEVER PLACES SUCH A THING ANEW AFTERWARDS places it through `HeldAtItsOwnSize`.
	 *
	 * Without the files of `/Game/PlayerBodies` the grey figure stays, scaled. No error, no warning. A face whose file is missing leaves
	 * the head as it is, and a figure that has none without one.
	 *
	 * @param Worn  what it wears in the seven slots (`FWorn`, `WornOf`); a slot left empty shows the underclothes. WHOEVER
	 *              DRESSES A FIGURE THAT WEARS GEAR SAYS IT EVERY TIME: a call without it puts the linen back on.
	 */
	CATACLYSM_API void Dress(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Look, const FWorn& Worn);
	CATACLYSM_API void Dress(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Look);

	/**
	 * THE PLACES OF A BODY'S SKIN, by the names all gear uses and in their order (`gear_worn.md`). The trunk is cut in two: `Chest`
	 * above the lowest point of a shirt's slit and armholes, `Trunk` below it down to the hips. A material place of a body whose
	 * name holds `PlayerBodySkin_<Name>` is that place of its skin. A body with the one place `PlayerBodySkin` has none and is
	 * drawn whole, whatever it wears.
	 */
	enum class ESkinPlace : uint8
	{
		Neck,
		Chest,
		Trunk,
		Hips,
		UpperArms,
		Forearms,
		Wrists,
		Hands,
		Thighs,
		Knees,
		Shins,
		Feet,
		Count
	};

	/** A place's name, as a body's material place ends: `Thighs`. */
	CATACLYSM_API const TCHAR* NameOf(ESkinPlace Place);

	/** A place as one bit of a number that holds several: `SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs)`. */
	constexpr uint32 SkinBit(const ESkinPlace Place)
	{
		return 1u << static_cast<uint32>(Place);
	}

	/** The seven slots a figure wears a mesh in (`gear_worn.md`). */
	enum class EWornSlot : uint8
	{
		Head,
		Shoulders,
		Chest,
		Hands,
		Belt,
		Pants,
		Boots,
		Count
	};

	/** What a piece worn on the head leaves of the head under it. */
	enum class EWornHead : uint8
	{
		/** A circlet: everything stays. */
		Seen,
		/** A hood: the hair is not drawn. */
		NoHair,
		/** A hood that lies on the brow: hair and brows are not drawn; face and beard stay. */
		NoHairNoBrows,
		/**
		 * A closed helm: hair, brows, beard, lashes, eyes, teeth and the head's skin are not drawn. THE HEAD'S SECOND PLACE
		 * `PlayerHeadSkin_Neck` (the shoulders' tops, the neck and the throat) STAYS, and goes with the body's place Neck as ever. A
		 * head that has no such place is not cut for gear and is drawn whole.
		 */
		Nothing,
	};

	/**
	 * ONE ROW OF `WornMeshes`: a piece a figure wears. A piece is one skeletal mesh for each sex, bound in the rest pose of that
	 * sex's body, with the sliders' four morph targets and its own materials; it follows the body's pose (the engine's leader
	 * pose) as the head does. NEW GEAR IS A ROW HERE and no code.
	 *
	 * A ROW SAYS OF EACH PLACE OF THE BODY'S SKIN: SHOWN (in neither number), HIDDEN (`Hides`: not drawn) OR COVERED (`Covers`: drawn in `Cover`, the piece's own cloth or leather, in place of the skin).
	 * Hide only what the piece covers whole in every pose; cover what a gap of it can show (an armpit under mail, a hand in a
	 * glove): then no gap of any look shows bare skin, and none is a hole one looks into.
	 */
	struct FWornMesh
	{
		/** What the piece is called by whoever asks for it. */
		const TCHAR* Name;
		EWornSlot Slot;
		/** The package of the mesh for each sex. */
		const TCHAR* Mans;
		const TCHAR* Womans;
		/** The places of the body's skin that are not drawn under it (`SkinBit`): only those it covers whole. */
		uint32 Hides;
		/** Whether a figure wears it wherever its slot shows no model of its own: a person is always at least in these. */
		bool bUnderclothes;
		/** The places of the body's skin that are drawn in `Cover` under it (`SkinBit`). */
		uint32 Covers = 0u;
		/** The package of the material those places are drawn in. Where its file is missing they keep the skin. */
		const TCHAR* Cover = nullptr;
		/** What a piece on the head leaves of the head. */
		EWornHead Head = EWornHead::Seen;
	};

	/**
	 * HOW WELL KEPT A WORN PIECE IS DRAWN, 0 beaten and rusty to 1 pristine: the `Condition` of the gear's two parents
	 * (`tools/gear_wear.py`). THIS IS WHAT A PIECE NOBODY TOLD ANYTHING IS DRAWN AT, in the game and in every picture of the tools.
	 */
	inline constexpr float AsMade = 0.6f;

	/**
	 * A WORN PIECE'S CONDITION BY ITS ITEM'S QUALITY (the owner, 2026-12-31: "an everyday whatever could be beat up and rusty/chipped
	 * while a masterful could be pristine and shiny with minimal damage"; 2027-01-01: "we should do everyday through masterful. We can find
	 * something more interesting later for legendary and above"): Everyday 0, Quality 0.2, Superb 0.67, Masterful 1. Legendary and everything
	 * above it are drawn as a Masterful piece until they have something of their own.
	 */
	CATACLYSM_API float ConditionFor(ECataclysmRarity Quality);

	/** The same for an item. One whose counts no quality has is drawn as its next lower quality is, and one that carries nothing at all (no item of the game does) `AsMade`. */
	CATACLYSM_API float ConditionOfItem(const FCataclysmItem& Item);

	/** Gives a hand-made item of the picture tools the counts of the quality whose condition lies nearest: empty affixes, which do nothing. */
	CATACLYSM_API void MakeOfCondition(FCataclysmItem& Item, float Condition);

	/** AN ITEM BASE ON A FIGURE, AND HOW WELL KEPT IT IS DRAWN. A base alone is drawn `AsMade`. */
	struct FWornBase
	{
		FName Base;
		float Condition = AsMade;

		FWornBase() = default;
		FWornBase(const FName InBase, const float InCondition = AsMade)
			: Base(InBase)
			, Condition(InCondition)
		{
		}
		bool operator==(const FWornBase& Other) const = default;
	};

	/** "Head_Helm,Chest_Cuirass@0.5" as bases: with commas, each with its own condition after an `@` or `Otherwise`. For the picture tools. */
	CATACLYSM_API TArray<FWornBase> WornBasesFrom(const FString& Said, float Otherwise = AsMade);

	/**
	 * WHERE A MESH IS TOLD ITS CONDITION: this place of its own numbers (the engine's custom primitive data), which the gear's two
	 * parents read. A number of the mesh and not a material of its own for each piece: no material is made, and nothing asks for it again
	 * from picture to picture. It holds 1 + the condition, because a mesh nobody told anything holds 0 there.
	 */
	inline constexpr int32 ConditionIndex = 0;

	/** What the mesh has been told, or `AsMade`. */
	CATACLYSM_API float ConditionOf(const UPrimitiveComponent& Mesh);

	/** Tells a mesh its condition, and the engine only where that is another than before: a worn piece, or the weapon in a hand. */
	CATACLYSM_API void KeptAs(UPrimitiveComponent& Mesh, float Condition);

	/** A copy of one mesh is as well kept as the mesh it copies: a weapon that leaves the hand, or is seen in another's. */
	CATACLYSM_API void KeptLike(UPrimitiveComponent& Copy, const UPrimitiveComponent& Like);

	/**
	 * Every worn piece of `Body` is drawn in the condition of the same slot's piece of `Like`, and what it holds in that of what the same hand of `Like`
	 * holds: for a copy that stays while an item gets better.
	 */
	CATACLYSM_API void KeepLike(const AActor& Owner, const USkeletalMeshComponent& Body, const AActor& LikesOwner, const USkeletalMeshComponent& Like);

	/** What a figure wears in each of the seven slots: a row of `WornMeshes`, or null for a slot that shows the underclothes. */
	struct FWorn
	{
		const FWornMesh* In[static_cast<int32>(EWornSlot::Count)] = {};
		/** HOW WELL KEPT each of them is drawn, 0 beaten to 1 pristine (`ConditionFor`). The underclothes have no such picture and stay as they are. */
		float Condition[static_cast<int32>(EWornSlot::Count)] = {AsMade, AsMade, AsMade, AsMade, AsMade, AsMade, AsMade};
	};

	/** The row of that name, or null. */
	CATACLYSM_API const FWornMesh* PieceNamed(FName Name);

	/**
	 * THE SECOND TABLE: WHICH ITEM BASE SHOWS WHICH PIECE (`Head_Helm` shows `Iron_Head`). Every base of the seven slots has a
	 * row; one whose look is not made yet shows another look's piece of its slot or nothing of its own (the linen stays), as
	 * `docs/DECISIONS.md` of 2026-12-31 says. `tools/tests/test_worn_bases.py` names every base without a row.
	 *
	 * @param bOutKnown  whether the base has a row at all: a ring has none, and a base of the seven slots without one is a fault
	 * @return the piece, or null for a base that shows nothing of its own
	 */
	CATACLYSM_API const FWornMesh* ShownFor(FName Base, bool* bOutKnown = nullptr);

	/** What a figure that has those item bases on wears: each base's piece in the piece's slot, and the long handwraps where the robes' coat is not worn over them. */
	CATACLYSM_API FWorn WornOf(TConstArrayView<FWornBase> Bases);

	/** The item bases worn in the seven slots that show on a figure, each with its item's condition; none for no equipment. `WornOf` makes the pieces of them. */
	CATACLYSM_API TArray<FWornBase> BasesWornBy(const UCataclysmEquipmentComponent* Equipment);

	/** Every piece a figure can wear. */
	CATACLYSM_API TConstArrayView<FWornMesh> WornMeshes();

	/** What a figure wears in a slot that shows no model of its own, or null for a slot that is bare then. */
	CATACLYSM_API const FWornMesh* UnderclothesIn(EWornSlot Slot);

	/** The piece `Dress` has put on `Body` in that slot and that is seen, or null. */
	CATACLYSM_API USkeletalMeshComponent* WornIn(const AActor& Owner, const USkeletalMeshComponent& Body, EWornSlot Slot);

	/**
	 * EVERY MESH THE FIGURE IS SEEN IN: the body first, then its head, hair, beard, brows and every piece it wears, as far as each
	 * is there and seen. WHATEVER LIES OVER THE FIGURE, COPIES IT, HIDES IT OR MEASURES IT ASKS THIS, and never the body alone: a
	 * body of the player's own has no head.
	 */
	CATACLYSM_API TArray<USkeletalMeshComponent*> Meshes(const AActor& Owner, USkeletalMeshComponent& Body);

	/** What a figure is seen as: the models `Meshes` gives and those in its hands. Another list when it puts something on or off. */
	CATACLYSM_API TArray<FObjectKey> SeenAs(const AActor& Owner, USkeletalMeshComponent& Body);

	/** Whether `Body` is the body of a figure `Dress` has made: it has a head of its own. The grey figure and every enemy are not. */
	CATACLYSM_API bool IsOurOwn(const AActor& Owner, const USkeletalMeshComponent& Body);

	/** How `CopyOf` makes a copy. */
	struct FCopyAs
	{
		/**
		 * ONE MATERIAL ON ALL OF IT (embers, a soul's pale), or null: every mesh of the copy wears what the mesh it copies wears,
		 * the look's skin, eyes, hair and clothes.
		 */
		UMaterialInterface* Paint = nullptr;
		/**
		 * `Paint` FOR CARDS: its instance with the switch `OnCards` on, which cuts it by the cards' own coverage picture
		 * (`CardCoverParameter`). Hair, beard and brows wear it, each with its own picture. Null: A MESH OF CARDS IS LEFT OUT of a painted copy, because a
		 * material without the switch shows every card as a whole strip.
		 */
		UMaterialInterface* PaintOnCards = nullptr;
		/** Ash and ghosts leave the brows and the lashes out. */
		bool bBrowsAndLashes = true;
		/**
		 * STILL: it stands as the figure stands now, stance and closed hands with it, and never moves in itself again
		 * (`UCataclysmStillPoseAnimInstance::Stand`). OTHERWISE whoever asked plays a clip on the copy's body, as on any body.
		 */
		bool bStill = true;
		/**
		 * THE COPY MOVES AS THIS BODY MOVES, in every picture, and has no animation of its own: the living figure's body, for a
		 * clone that moves as its maker does. EVERY MESH OF THE COPY FOLLOWS THAT BODY ITSELF (the engine's leader pose) and not
		 * the copy's body: a mesh that follows has no bones of its own for another to follow. `bStill` then says nothing.
		 */
		USkeletalMeshComponent* Follows = nullptr;
		/** What hangs in the figure's hands and is drawn there hangs in the copy's, in `Paint` or in its own materials. */
		bool bWhatItHolds = false;
		bool bCastsShadow = false;
	};

	/** What `CopyOf` made. */
	struct FFigureCopy
	{
		/** The copy's body, which leads its head, hair and clothes. `Meshes(On, *Body)` gives all of them. Null: nothing was made. */
		USkeletalMeshComponent* Body = nullptr;
		/** Every instance made of `Paint` and of `PaintOnCards`. WHOEVER SETS A NUMBER OR A COLOUR SETS IT ON EACH OF THEM. */
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Paints;

		template <typename FunctionType>
		void ForEachPaint(FunctionType&& Each) const
		{
			for (const TWeakObjectPtr<UMaterialInstanceDynamic>& Paint : Paints)
			{
				if (UMaterialInstanceDynamic* const One = Paint.Get())
				{
					Each(*One);
				}
			}
		}
	};

	/**
	 * A COPY OF A FIGURE OF OUR OWN ON ANOTHER ACTOR (or on its own): ash, a decoy, a ghost, a shadow image, a stand-in, the
	 * grave's figure. THE WHOLE PERSON: body, head, hair, beard and every worn piece, each with the morph weights of the one it
	 * copies, so a heavy person's copy is heavy and her hair lies on her own face.
	 *
	 * BUILT AS THE FIGURE ITSELF IS: the copy's body is a `USkeletalMeshComponent` with the body's own mesh, and every other mesh
	 * follows it (the engine's leader pose). No poseable mesh: behind one a follower has no morph targets
	 * (`UCataclysmStillPoseAnimInstance`).
	 *
	 * The copy's body hangs on `On`'s root where `Of` hangs on its own (place on the capsule, turn, the look's size); whoever
	 * asked moves it from there. Nothing of the copy collides, and nothing of it is found by a search for bodies.
	 * FOR A BODY THAT IS NOT OUR OWN (`IsOurOwn`), an enemy's or the grey figure's, ask this not: today's way stays for them.
	 *
	 * @param Of  the living figure's body, never one of its parts: a part's own bones are not evaluated
	 */
	CATACLYSM_API FFigureCopy CopyOf(AActor& On, USkeletalMeshComponent& Of, const FCopyAs& As);

	/** The texture parameter by which a material with the switch `OnCards` takes a mesh of cards' coverage: red is how much of a card is hair. */
	CATACLYSM_API extern const FName CardCoverParameter;

	/** The coverage picture of a mesh of cards (hair, beard, brows), read off the material it wears; null for a mesh that is none. */
	CATACLYSM_API UTexture* CardCoverOf(const USkeletalMeshComponent& Cards);

	// ---------------------------------------------------------------- for what lies over the figure (`UCataclysmBodyLayers`)

	/**
	 * `Meshes`, AND ALSO A PART THAT IS OUT OF SIGHT FOR A MOMENT (`SetHiddenInGame`: a body that is bare bones in mid-stride). What
	 * lies over the figure lies on these, so that it is still on a part when that part is seen again. A part `Dress` took away (no
	 * hair, no beard, a slot left bare) is in neither list.
	 */
	CATACLYSM_API TArray<USkeletalMeshComponent*> MeshesAlsoHidden(const AActor& Owner, USkeletalMeshComponent& Body);

	/** Whether a mesh of the figure is made of cards: its hair, its beard or its brows. A card is a strip, and only where its picture says so is it hair. */
	CATACLYSM_API bool MadeOfCards(const USkeletalMeshComponent& Mesh);

	/** The material place of a head's lashes, or INDEX_NONE for a mesh that has none. Lashes are cards too, and nothing is ever laid over them. */
	CATACLYSM_API int32 LashesOf(const USkeletalMeshComponent& Mesh);

	/**
	 * `Material` FOR CARDS: the instance of it whose switch `OnCards` is on, which cuts it by a mesh of cards' own coverage picture
	 * (`CardCoverParameter`, `CardCoverOf`). BY ITS NAME, beside the material: `M_FX_BodyEmbers` has `MI_FX_BodyEmbers_Cards`
	 * (`tools/generate_body_materials.py`, `CARDS`). Null for a material that has none, or whose instance is not loaded yet
	 * (`FCataclysmReadyAssets`): THEN NOTHING IS LAID ON HAIR, because without the cut every card is drawn as a whole strip.
	 */
	CATACLYSM_API UMaterialInterface* ForCards(const UMaterialInterface& Material);

	/**
	 * Draws the places of a body's skin in `Places` no more (`SkinBit`), and every other place of its skin again: on every level of
	 * detail, each of which has sections of its own. A material place that is no place of the skin is never touched. THE HEAD'S
	 * MESH GOES WITH IT: a head cut for gear carries the shoulders' tops, the neck and the throat as `PlayerHeadSkin_Neck`, which is
	 * hidden and drawn with the body's place Neck.
	 */
	CATACLYSM_API void HideSkin(USkeletalMeshComponent& Body, uint32 Places);

	/** The places of a body's skin that are not drawn now, read off its nearest level of detail. */
	CATACLYSM_API uint32 HiddenSkin(const USkeletalMeshComponent& Body);

	/** The head `Dress` has put on `Body`, or null: a body nobody dressed, or a machine without the files. */
	CATACLYSM_API USkeletalMeshComponent* HeadOf(const AActor& Owner, const USkeletalMeshComponent& Body);

	/** The hair, the beard and the brows `Dress` has put on `Body` and that are seen, or null: a bald head, no beard, or no files. */
	CATACLYSM_API USkeletalMeshComponent* HairOf(const AActor& Owner, const USkeletalMeshComponent& Body);
	CATACLYSM_API USkeletalMeshComponent* BeardOf(const AActor& Owner, const USkeletalMeshComponent& Body);
	CATACLYSM_API USkeletalMeshComponent* BrowsOf(const AActor& Owner, const USkeletalMeshComponent& Body);

	/**
	 * Tells a body of our own what its hands hold: a weapon in the right, and one of its own in the left. A hand that holds closes
	 * round the grip (`UCataclysmPlayerHandsAnimInstance`). The grey figure has no such hands and is left as it is.
	 */
	CATACLYSM_API void HoldsInItsHands(USkeletalMeshComponent& Body, bool bRight, bool bLeft);

	/**
	 * Tells a body of our own how it stands, by the look's sex, weight and muscle (`UCataclysmPlayerHandsAnimInstance::StandsAs`).
	 * `Dress` does it, also for an instance that is there while the look changes under it (a slider being dragged). NOBODY ELSE
	 * NEEDS TO: the engine makes a new post-process instance with every change of the body's animation mode or class, and a new
	 * one reads off the body whose it is and how much is on it (`ReadOff`). The grey figure has no such instance and is left
	 * as it is.
	 */
	CATACLYSM_API void Stands(USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Look);

	/**
	 * Tells a body of our own that a movement made for both hands on one weapon plays for `Seconds` from now: its left hand closes
	 * and is brought to the place on the weapon where the mannequin's would be.
	 */
	CATACLYSM_API void MovesWithBothHands(USkeletalMeshComponent& Body, float Seconds);

	/** Whether the files of `/Game/PlayerBodies` are on this machine: git ignores them. Asked of the disk once. */
	CATACLYSM_API bool HasOwnBodies();

	/**
	 * WHAT A BODY OF OUR OWN SAYS OF ITS LOOK BY ITSELF: whose it is, by its mesh, and where its two sliders stand (-1 to 1), by
	 * the weights `Dress` or `CopyOf` laid on it. For whoever has the body and no look: the hands' instance of a copy, and of a
	 * body whose instance the engine has just made anew (a death and coming back each do). False, and nothing is given, for a
	 * body that is neither of the two.
	 */
	CATACLYSM_API bool ReadOff(const USkeletalMeshComponent& Body, bool& bOutWoman, float& OutWeight, float& OutMuscle);

	/**
	 * Where a thing that hangs on `Body` at `Grip` (its place, turn and size against the body's socket, as for a figure of the size it
	 * was made) must hang so that it is seen at that size on a body `Dress` has made larger or smaller.
	 */
	CATACLYSM_API FTransform HeldAtItsOwnSize(const USkeletalMeshComponent& Body, const FTransform& Grip);

	/** By how much `Dress` has made this body larger or smaller: 1 for one it has not dressed. */
	CATACLYSM_API float ScaleOf(const USkeletalMeshComponent& Body);
}
