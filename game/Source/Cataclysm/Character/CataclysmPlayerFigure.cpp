// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPlayerFigure.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSwingBand.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerHandsAnimInstance.h"
#include "Character/CataclysmStillPoseAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture.h"
#include "GameFramework/Actor.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace CataclysmPlayerFigure
{
	namespace
	{
		/** The two bodies without a head, which every figure of our own begins with, and where the heads lie: `Faces/<Face>/SKM_<Face>`. */
		const TCHAR* const MansBody = TEXT("/Game/PlayerBodies/Man/SKM_Man");
		const TCHAR* const WomansBody = TEXT("/Game/PlayerBodies/Woman/SKM_Woman");
		const TCHAR* const Faces = TEXT("/Game/PlayerBodies/Faces");
		/**
		 * WHAT A LOOK CHOOSES, as `tools/generate_player_looks.py` makes it: the skin of each face and body in each tone, the eyes in
		 * each colour, and the hair, the beards and each face's brows as cards. All of it instances of Epic's own materials.
		 */
		const TCHAR* const Skins = TEXT("/Game/PlayerBodies/Skin");
		const TCHAR* const Eyes = TEXT("/Game/PlayerBodies/Eyes");
		const TCHAR* const Hairs = TEXT("/Game/PlayerBodies/Hair");
		const TCHAR* const Beards = TEXT("/Game/PlayerBodies/Beards");
		const TCHAR* const Brows = TEXT("/Game/PlayerBodies/Brows");
		/** What tells a figure's head, hair, beard and brows from everything else that hangs on its body. */
		const FName HeadTag(TEXT("CataclysmPlayerFigureHead"));
		const FName HairTag(TEXT("CataclysmPlayerFigureHair"));
		const FName BeardTag(TEXT("CataclysmPlayerFigureBeard"));
		const FName BrowsTag(TEXT("CataclysmPlayerFigureBrows"));
		/** What every mesh `Dress` hangs on a body carries beside the tag of what it is: `Meshes` finds them by it. */
		const FName PartTag(TEXT("CataclysmPlayerFigurePart"));
		/** What the piece worn in each slot carries, in the order of `EWornSlot`. */
		const FName WornTags[] = {FName(TEXT("CataclysmPlayerFigureWornHead")),	 FName(TEXT("CataclysmPlayerFigureWornShoulders")),
								  FName(TEXT("CataclysmPlayerFigureWornChest")), FName(TEXT("CataclysmPlayerFigureWornHands")),
								  FName(TEXT("CataclysmPlayerFigureWornBelt")),	 FName(TEXT("CataclysmPlayerFigureWornPants")),
								  FName(TEXT("CataclysmPlayerFigureWornBoots"))};
		static_assert(UE_ARRAY_COUNT(WornTags) == static_cast<int32>(EWornSlot::Count), "A tag for each slot.");
		/** The places of a body's skin, in the order of `ESkinPlace`. */
		const TCHAR* const SkinPlaceNames[] = {TEXT("Neck"),   TEXT("Chest"), TEXT("Trunk"),  TEXT("Hips"),	 TEXT("UpperArms"), TEXT("Forearms"),
											   TEXT("Wrists"), TEXT("Hands"), TEXT("Thighs"), TEXT("Knees"), TEXT("Shins"),		TEXT("Feet")};
		static_assert(UE_ARRAY_COUNT(SkinPlaceNames) == static_cast<int32>(ESkinPlace::Count), "A name for each place.");

		/**
		 * THE TABLE OF WHAT A FIGURE WEARS. Today the linen underclothes alone (`tools/generate_player_clothes.py`, in git): a
		 * sleeveless shirt, trousers and wraps round the shins. WHAT EACH HIDES is what it covers whole (that script's `COVERS`): the
		 * shirt the trunk below its slit and armholes, the trousers hips, thighs and knees. THE WRAPS HIDE NOTHING: their upper edge
		 * lies under the cut between knees and shins, so the place Shins shows above them.
		 */
		const FWornMesh WornRows[] = {
			{TEXT("Linen_Shirt"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Linen/SKM_Linen_Shirt_Man"), TEXT("/Game/Models/PlayerGear/Linen/SKM_Linen_Shirt_Woman"),
			 SkinBit(ESkinPlace::Trunk), true},
			{TEXT("Linen_Trousers"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Linen/SKM_Linen_Trousers_Man"), TEXT("/Game/Models/PlayerGear/Linen/SKM_Linen_Trousers_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), true},
			{TEXT("Linen_Wraps"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Linen/SKM_Linen_Wraps_Man"), TEXT("/Game/Models/PlayerGear/Linen/SKM_Linen_Wraps_Woman"),
			 0u, true},
			// IRON AND OLD GOLD, the first set (`tools/models/gear_look_iron.py`, `tools/generate_player_gear.py`). THE HELM IS CLOSED.
			// THE CHEST hides the trunk under its plates and COVERS chest and upper arms in a cloth as dark as its mail's shade: the
			// armpit under the mail and between its rings is never skin. Neck, forearms and hips stay. THE GAUNTLETS hide the wrists
			// under their cuffs and cover the hands in the gloves' leather. THE GREAVES bring trousers of their own and hide what
			// the linen's hide. THE SABATONS hide shins and feet. Shoulders and belt lie over what the chest covers.
			{TEXT("Iron_Head"), EWornSlot::Head, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Head_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Head_Woman"), 0u, false, 0u, nullptr,
			 EWornHead::Nothing},
			{TEXT("Iron_Shoulders"), EWornSlot::Shoulders, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Shoulders_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Shoulders_Woman"), 0u,
			 false},
			{TEXT("Iron_Chest"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Chest_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Chest_Woman"),
			 SkinBit(ESkinPlace::Trunk), false, SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::UpperArms), TEXT("/Game/Models/PlayerGear/Iron/MI_Iron_Chest_Cover")},
			{TEXT("Iron_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Hands_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Hands_Woman"),
			 SkinBit(ESkinPlace::Wrists), false, SkinBit(ESkinPlace::Hands), TEXT("/Game/Models/PlayerGear/Iron/MI_Iron_Hands_Cover")},
			{TEXT("Iron_Belt"), EWornSlot::Belt, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Belt_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Belt_Woman"), 0u, false},
			{TEXT("Iron_Pants"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Pants_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Pants_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false},
			{TEXT("Iron_Boots"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Boots_Man"), TEXT("/Game/Models/PlayerGear/Iron/SKM_Iron_Boots_Woman"),
			 SkinBit(ESkinPlace::Shins) | SkinBit(ESkinPlace::Feet), false},
			// HUNTER'S LEATHER, the second set (`tools/models/player_leather_game.py`, `ROWS`). THE HOOD takes hair and brows out of sight; face and beard stay.
			// What a piece covers only in part is COVERED in its own dark leather or cloth. The fingers stay bare.
			{TEXT("Leather_Head"), EWornSlot::Head, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Head_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Head_Woman"),
			 0u, false, 0u, nullptr, EWornHead::NoHairNoBrows},
			{TEXT("Leather_Shoulders"), EWornSlot::Shoulders, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Shoulders_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Shoulders_Woman"),
			 0u, false},
			{TEXT("Leather_Chest"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Chest_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Chest_Woman"),
			 SkinBit(ESkinPlace::Trunk), false, SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::UpperArms), TEXT("/Game/Models/PlayerGear/Leather/MI_Leather_Chest_Cover")},
			{TEXT("Leather_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Hands_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Hands_Woman"),
			 SkinBit(ESkinPlace::Wrists), false, SkinBit(ESkinPlace::Forearms), TEXT("/Game/Models/PlayerGear/Leather/MI_Leather_Hands_Cover")},
			{TEXT("Leather_Belt"), EWornSlot::Belt, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Belt_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Belt_Woman"),
			 0u, false},
			{TEXT("Leather_Pants"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Pants_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Pants_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false, SkinBit(ESkinPlace::Shins), TEXT("/Game/Models/PlayerGear/Leather/MI_Leather_Pants_Cover")},
			{TEXT("Leather_Boots"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Boots_Man"), TEXT("/Game/Models/PlayerGear/Leather/SKM_Leather_Boots_Woman"),
			 SkinBit(ESkinPlace::Feet), false, SkinBit(ESkinPlace::Shins), TEXT("/Game/Models/PlayerGear/Leather/MI_Leather_Boots_Cover")},
			// EMBROIDERED ROBES, the third set (`tools/models/gear_look_robes.py`). THE CIRCLET leaves head and hair. THE COAT hides trunk, upper arms and
			// forearms and COVERS the chest in the linen of its shirt. THE HANDWRAPS leave the fingers bare and hide nothing.
			{TEXT("Robes_Head"), EWornSlot::Head, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Head_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Head_Woman"),
			 0u, false},
			{TEXT("Robes_Shoulders"), EWornSlot::Shoulders, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Shoulders_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Shoulders_Woman"),
			 0u, false},
			{TEXT("Robes_Chest"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Chest_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Chest_Woman"),
			 SkinBit(ESkinPlace::Trunk) | SkinBit(ESkinPlace::UpperArms) | SkinBit(ESkinPlace::Forearms), false, SkinBit(ESkinPlace::Chest), TEXT("/Game/Models/PlayerGear/Robes/MI_Robes_Chest_Cover")},
			{TEXT("Robes_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Hands_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Hands_Woman"),
			 0u, false},
			{TEXT("Robes_Belt"), EWornSlot::Belt, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Belt_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Belt_Woman"),
			 0u, false},
			{TEXT("Robes_Pants"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Pants_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Pants_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false},
			{TEXT("Robes_Boots"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Boots_Man"), TEXT("/Game/Models/PlayerGear/Robes/SKM_Robes_Boots_Woman"),
			 SkinBit(ESkinPlace::Shins) | SkinBit(ESkinPlace::Feet), false},
			// MAIL AND WOOL, the fourth set (`tools/models/gear_look_mail.py`). THE HELM IS CLOSED, a mask under a crown of mail. THE HAUBERK'S SLEEVES end at the
			// elbow and its grey under-sleeve at the wrist: it hides the upper arms and covers the forearms. The gloves hide hands and wrists; their bracers begin
			// in the middle of the forearm, which stays bare above them where another chest piece has no long sleeve.
			{TEXT("Mail_Head"), EWornSlot::Head, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Head_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Head_Woman"),
			 0u, false, 0u, nullptr, EWornHead::Nothing},
			{TEXT("Mail_Shoulders"), EWornSlot::Shoulders, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Shoulders_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Shoulders_Woman"),
			 0u, false},
			{TEXT("Mail_Chest"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Chest_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Chest_Woman"),
			 SkinBit(ESkinPlace::Trunk) | SkinBit(ESkinPlace::UpperArms), false, SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::Forearms), TEXT("/Game/Models/PlayerGear/Mail/MI_Mail_Chest_Cover")},
			{TEXT("Mail_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Hands_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Hands_Woman"),
			 SkinBit(ESkinPlace::Wrists) | SkinBit(ESkinPlace::Hands), false},
			{TEXT("Mail_Belt"), EWornSlot::Belt, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Belt_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Belt_Woman"),
			 0u, false},
			{TEXT("Mail_Pants"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Pants_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Pants_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false},
			{TEXT("Mail_Boots"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Boots_Man"), TEXT("/Game/Models/PlayerGear/Mail/SKM_Mail_Boots_Woman"),
			 SkinBit(ESkinPlace::Shins) | SkinBit(ESkinPlace::Feet), false},
			// SHELL AND THORNS, the fifth set (`tools/models/gear_look_shell.py`). THE CASQUE takes the hair out of sight; brows, face and BEARD stay. THE CARAPACE
			// brings sleeves to the wrist and the neck cloth; chest and upper arms are COVERED in the sleeves' dark linen, for between jerkin and sleeve one can look in.
			// THE CEREMENTS are whole gloves, wound to below the elbow.
			{TEXT("Shell_Head"), EWornSlot::Head, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Head_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Head_Woman"),
			 0u, false, 0u, nullptr, EWornHead::NoHair},
			{TEXT("Shell_Shoulders"), EWornSlot::Shoulders, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Shoulders_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Shoulders_Woman"),
			 0u, false},
			{TEXT("Shell_Chest"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Chest_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Chest_Woman"),
			 SkinBit(ESkinPlace::Trunk) | SkinBit(ESkinPlace::Forearms), false, SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::UpperArms), TEXT("/Game/Models/PlayerGear/Shell/MI_Shell_Chest_Cover")},
			{TEXT("Shell_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Hands_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Hands_Woman"),
			 SkinBit(ESkinPlace::Wrists), false, SkinBit(ESkinPlace::Hands), TEXT("/Game/Models/PlayerGear/Shell/MI_Shell_Hands_Cover")},
			{TEXT("Shell_Belt"), EWornSlot::Belt, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Belt_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Belt_Woman"),
			 0u, false},
			{TEXT("Shell_Pants"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Pants_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Pants_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false, SkinBit(ESkinPlace::Shins), TEXT("/Game/Models/PlayerGear/Shell/MI_Shell_Pants_Cover")},
			{TEXT("Shell_Boots"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Boots_Man"), TEXT("/Game/Models/PlayerGear/Shell/SKM_Shell_Boots_Woman"),
			 SkinBit(ESkinPlace::Feet), false, SkinBit(ESkinPlace::Shins), TEXT("/Game/Models/PlayerGear/Shell/MI_Shell_Boots_Cover")},
			// BONE AND GRAVE LINEN, the sixth set (`tools/models/gear_look_bone.py`). THE DIADEM TAKES NOTHING AWAY: hair, brows and beard stay. THE BONECOAT brings
			// its own sleeves to below the elbow; what skin its collar leaves is COVERED in its leather. THE BINDINGS leave the fingers' ends bare, so the hands are drawn.
			{TEXT("Bone_Head"), EWornSlot::Head, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Head_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Head_Woman"),
			 0u, false},
			{TEXT("Bone_Shoulders"), EWornSlot::Shoulders, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Shoulders_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Shoulders_Woman"),
			 0u, false},
			{TEXT("Bone_Chest"), EWornSlot::Chest, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Chest_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Chest_Woman"),
			 SkinBit(ESkinPlace::Trunk) | SkinBit(ESkinPlace::UpperArms) | SkinBit(ESkinPlace::Forearms), false, SkinBit(ESkinPlace::Chest), TEXT("/Game/Models/PlayerGear/Bone/MI_Bone_Chest_Cover")},
			{TEXT("Bone_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Hands_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Hands_Woman"),
			 SkinBit(ESkinPlace::Wrists), false},
			{TEXT("Bone_Belt"), EWornSlot::Belt, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Belt_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Belt_Woman"),
			 0u, false},
			{TEXT("Bone_Pants"), EWornSlot::Pants, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Pants_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Pants_Woman"),
			 SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees), false, SkinBit(ESkinPlace::Shins), TEXT("/Game/Models/PlayerGear/Bone/MI_Bone_Pants_Cover")},
			{TEXT("Bone_Boots"), EWornSlot::Boots, TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Boots_Man"), TEXT("/Game/Models/PlayerGear/Bone/SKM_Bone_Boots_Woman"),
			 SkinBit(ESkinPlace::Feet), false, SkinBit(ESkinPlace::Shins), TEXT("/Game/Models/PlayerGear/Bone/MI_Bone_Boots_Cover")},
			// The same handwraps to below the elbow: no base shows them, `WornOf` puts them on where the chest is not the robes' coat.
			{TEXT("RobesBare_Hands"), EWornSlot::Hands, TEXT("/Game/Models/PlayerGear/RobesBare/SKM_RobesBare_Hands_Man"), TEXT("/Game/Models/PlayerGear/RobesBare/SKM_RobesBare_Hands_Woman"),
			 0u, false},
		};

		/** One row of the second table: an item base, and the piece of `WornRows` it shows; null: nothing of its own. */
		struct FBaseShows
		{
			const TCHAR* Base;
			const TCHAR* Piece;
		};

		/**
		 * WHICH ITEM BASE SHOWS WHICH PIECE. Every base of the seven slots (`game/Data/ItemBases.csv`), by the six looks of the
		 * gear's plan. Each look has pieces of its own (`docs/DECISIONS.md`, 2027-01-01).
		 */
		const FBaseShows BaseRows[] = {
			// 1, iron and old gold: its own.
			{TEXT("Head_Helm"), TEXT("Iron_Head")}, {TEXT("Shoulders_Pauldrons"), TEXT("Iron_Shoulders")}, {TEXT("Chest_Cuirass"), TEXT("Iron_Chest")},
			{TEXT("Gloves_Gauntlets"), TEXT("Iron_Hands")}, {TEXT("Belt_Cinch"), TEXT("Iron_Belt")}, {TEXT("Pants_Greaves"), TEXT("Iron_Pants")},
			{TEXT("Boots_Sabatons"), TEXT("Iron_Boots")},
			// 4, mail and wool: its own.
			{TEXT("Head_Visage"), TEXT("Mail_Head")}, {TEXT("Shoulders_Epaulets"), TEXT("Mail_Shoulders")}, {TEXT("Chest_Hauberk"), TEXT("Mail_Chest")},
			{TEXT("Gloves_Vambraces"), TEXT("Mail_Hands")}, {TEXT("Belt_Girdle"), TEXT("Mail_Belt")}, {TEXT("Pants_Kilt"), TEXT("Mail_Pants")},
			{TEXT("Boots_Sollerets"), TEXT("Mail_Boots")},
			// 5, shell and thorns: its own.
			{TEXT("Head_Casque"), TEXT("Shell_Head")}, {TEXT("Shoulders_Spaulders"), TEXT("Shell_Shoulders")}, {TEXT("Chest_Carapace"), TEXT("Shell_Chest")},
			{TEXT("Gloves_Cerements"), TEXT("Shell_Hands")}, {TEXT("Belt_Baldric"), TEXT("Shell_Belt")}, {TEXT("Pants_Faulds"), TEXT("Shell_Pants")},
			{TEXT("Boots_Treads"), TEXT("Shell_Boots")},
			// 2, hunter's leather: its own.
			{TEXT("Head_Hood"), TEXT("Leather_Head")}, {TEXT("Shoulders_Mantle"), TEXT("Leather_Shoulders")}, {TEXT("Chest_Jerkin"), TEXT("Leather_Chest")},
			{TEXT("Gloves_Grips"), TEXT("Leather_Hands")}, {TEXT("Belt_Purse"), TEXT("Leather_Belt")}, {TEXT("Pants_Leggings"), TEXT("Leather_Pants")},
			{TEXT("Boots_Striders"), TEXT("Leather_Boots")},
			// 3, embroidered robes: its own.
			{TEXT("Head_Circlet"), TEXT("Robes_Head")}, {TEXT("Shoulders_Amice"), TEXT("Robes_Shoulders")}, {TEXT("Chest_Vestment"), TEXT("Robes_Chest")},
			{TEXT("Gloves_Handwraps"), TEXT("Robes_Hands")}, {TEXT("Belt_Sash"), TEXT("Robes_Belt")}, {TEXT("Pants_Trousers"), TEXT("Robes_Pants")},
			{TEXT("Boots_Slippers"), TEXT("Robes_Boots")},
			// 6, bone and grave linen: its own.
			{TEXT("Head_Diadem"), TEXT("Bone_Head")}, {TEXT("Shoulders_Shawl"), TEXT("Bone_Shoulders")}, {TEXT("Chest_Bonecoat"), TEXT("Bone_Chest")},
			{TEXT("Gloves_Bindings"), TEXT("Bone_Hands")}, {TEXT("Belt_Cord"), TEXT("Bone_Belt")}, {TEXT("Pants_Wrappings"), TEXT("Bone_Pants")},
			{TEXT("Boots_Footwraps"), TEXT("Bone_Boots")},
		};

		/**
		 * Which place of the skin a mesh's material place is, or INDEX_NONE: `PlayerBodySkin_Thighs`, and Blender's `.001` behind it.
		 * `Skin` is what the mesh's skin places begin with: the body's, or the head's `PlayerHeadSkin`.
		 */
		int32 SkinPlaceOf(const FName MaterialPlace, const TCHAR* const Skin = TEXT("PlayerBodySkin"))
		{
			const FString Name = MaterialPlace.ToString();
			const FString Before = FString(Skin) + TEXT("_");
			const int32 At = Name.Find(Before);
			if (At == INDEX_NONE)
			{
				return INDEX_NONE;
			}
			FString Place = Name.Mid(At + Before.Len());
			if (int32 Dot = INDEX_NONE; Place.FindChar(TEXT('.'), Dot))
			{
				Place.LeftInline(Dot);
			}
			for (int32 Index = 0; Index < static_cast<int32>(ESkinPlace::Count); ++Index)
			{
				if (Place.Equals(SkinPlaceNames[Index], ESearchCase::IgnoreCase))
				{
					return Index;
				}
			}
			return INDEX_NONE;
		}

		/**
		 * A section of a level of detail of a body: which material place it draws, routed as the engine routes it, and whether that is
		 * hidden. `Skin` as `SkinPlaceOf` takes it: a head is asked with its own.
		 */
		template <typename FunctionType>
		void ForEachSkinSection(const USkeletalMeshComponent& Body, FunctionType&& Each, const TCHAR* const Skin = TEXT("PlayerBodySkin"))
		{
			const USkeletalMesh* const Asset = Body.GetSkeletalMeshAsset();
			const FSkeletalMeshRenderData* const Data = Asset ? Asset->GetResourceForRendering() : nullptr;
			if (!Data)
			{
				return;
			}
			const TArray<FSkeletalMaterial>& Materials = Asset->GetMaterials();
			for (int32 Level = 0; Level < Data->LODRenderData.Num(); ++Level)
			{
				const FSkeletalMeshLODInfo* const Info = Asset->GetLODInfo(Level);
				const TArray<FSkelMeshRenderSection>& Sections = Data->LODRenderData[Level].RenderSections;
				for (int32 Section = 0; Section < Sections.Num(); ++Section)
				{
					// AS `USkinnedMeshComponent::ShowMaterialSection` ROUTES IT: a level may draw a section with another material place.
					const bool bRouted = Info && Info->LODMaterialMap.IsValidIndex(Section) && Info->LODMaterialMap[Section] != INDEX_NONE;
					const int32 Material = bRouted ? Info->LODMaterialMap[Section] : Sections[Section].MaterialIndex;
					const int32 Place = Materials.IsValidIndex(Material) ? SkinPlaceOf(Materials[Material].MaterialSlotName, Skin) : INDEX_NONE;
					if (Place != INDEX_NONE)
					{
						const bool bHidden = Body.LODInfo.IsValidIndex(Level) && Body.LODInfo[Level].HiddenMaterials.IsValidIndex(Material) && Body.LODInfo[Level].HiddenMaterials[Material];
						Each(Level, Section, Sections[Section].MaterialIndex, Place, bHidden);
					}
				}
			}
		}
		/** The material places of a body and of a head, as Blender names them (`player_bodies.SLOTS`). */
		const TCHAR* const BodySkinPlace = TEXT("PlayerBodySkin");
		const TCHAR* const HeadSkinPlace = TEXT("PlayerHeadSkin");
		const TCHAR* const EyeLeftPlace = TEXT("PlayerEyeLeft");
		const TCHAR* const EyeRightPlace = TEXT("PlayerEyeRight");
		const TCHAR* const TeethPlace = TEXT("PlayerTeeth");
		const TCHAR* const LashesPlace = TEXT("PlayerLashes");

		/**
		 * A HAIR COLOUR IN THE NUMBERS OF EPIC'S HAIR: Melanin from white 0 to black 1, Redness from ash 0 to red 1, WhiteAmount the
		 * share of white hairs, and Scatter, how much of its own colour a hair shows in light that falls on it (the engine's hair
		 * shading; near 0 for black hair, more for blond). `tools/metahuman_bodies.py` holds the same table (HAIR_COLOURS), chosen
		 * there on pictures, and `tools/tests/test_generate_player_looks.py` holds the two equal.
		 */
		struct FHairColour
		{
			const TCHAR* Name;
			float Melanin;
			float Redness;
			float White;
			float Scatter;
		};

		const FHairColour HairColourValues[] = {
			{TEXT("Black"), 1.0f, 0.0f, 0.0f, 0.04f},
			{TEXT("SoftBlack"), 0.83f, 0.15f, 0.0f, 0.1f},
			{TEXT("DarkBrown"), 0.72f, 0.32f, 0.0f, 0.15f},
			{TEXT("Brown"), 0.61f, 0.44f, 0.0f, 0.19f},
			{TEXT("LightBrown"), 0.47f, 0.63f, 0.0f, 0.2f},
			{TEXT("DarkBlond"), 0.4f, 0.76f, 0.0f, 0.24f},
			{TEXT("Blond"), 0.3f, 0.95f, 0.0f, 0.3f},
			{TEXT("Platinum"), 0.15f, 0.7f, 0.0f, 0.42f},
			{TEXT("Auburn"), 0.83f, 0.8f, 0.0f, 0.11f},
			{TEXT("Red"), 0.58f, 1.0f, 0.0f, 0.42f},
			{TEXT("GreyMixed"), 0.8f, 0.1f, 0.55f, 0.1f},
			{TEXT("White"), 0.05f, 0.0f, 1.0f, 0.5f},
		};

		/**
		 * THE DYE OF RED HAIR, Epic's own `DyeColor` of the cards; every other colour has none (white). Hair's own pigments cannot
		 * give the copper of the button: the red one takes little more green away than red, so "Red" was golden yellow on the stage at
		 * every strength of light (the beard 149, 96, 35 of 255). Worked out from the engine's function of the three numbers
		 * (`GetHairColorFromMelanin`, HairShadingCommon.ush) and from two pictures of that beard: with (1, 0.036, 0.05) it was 129, 35, 32
		 * and a mohawk 121, 5, 13, a red no hair grows in; less of the green taken away should give about 149, 71, 32. 2026-12-31.
		 */
		const FLinearColor RedDye(1.0f, 0.14f, 0.05f);
		const FName DyedHair(TEXT("Red"));

		/**
		 * THE PAINT IN THE SKIN UNDER A HAIR is told this much darker than the cards over it, and THE BROWS this much darker than the
		 * hair, 1 at the most: a scalp lighter than its hair shows through it as a patch, and a brow must be seen from three metres.
		 * So the brows of fair and of white hair are never lighter than `BrowsAtLeast` either, and carry no white hairs: under blond
		 * and under red hair the first people had brows that were hardly seen. A judgement, made on the first people of 2026-12-31.
		 */
		constexpr float PaintDarker = 0.1f;
		constexpr float BrowsDarker = 0.12f;
		constexpr float BrowsAtLeast = 0.55f;
		/** Above this a hair is black, and only black hair has black brows: Melanin is steep at its end (0.96 is a dark brown, 1 black). */
		constexpr float BrowsAtMost = 0.96f;
		/** How much of the hair's Scatter the brows' cards have: in the hall's lamp brows with all of it were lighter than the hair,
		 *  with a third of it and 0.22 darker they were two steps darker than a dark blond's hair, nearly black, and with 0.6 of
		 *  it and 0.15 darker still a dark brown over light brown hair. */
		constexpr float BrowsScatter = 0.75f;

		float BrowsMelanin(const float HairMelanin)
		{
			return FMath::Max(FMath::Max(HairMelanin, FMath::Min(BrowsAtMost, HairMelanin + BrowsDarker)), BrowsAtLeast);
		}

		const FHairColour& HairColourOf(const FName Name)
		{
			for (const FHairColour& Colour : HairColourValues)
			{
				if (Name == FName(Colour.Name))
				{
					return Colour;
				}
			}
			return HairColourValues[2];
		}

		/** The asset of that package, which has the package's own name; null when the file is not on this machine. */
		template <typename AssetType>
		AssetType* Own(const FString& Package)
		{
			const FString Path = Package + TEXT(".") + FPackageName::GetShortName(Package);
			// ASKED OF THE DISK ONLY WHEN IT IS NOT LOADED, AND ONCE WHEN IT IS NOT THERE: a slider being dragged asks this with every move.
			if (AssetType* const Loaded = FindObject<AssetType>(nullptr, *Path))
			{
				return Loaded;
			}
			static TSet<FString> NotThere;
			if (NotThere.Contains(Package))
			{
				return nullptr;
			}
			if (!FPackageName::DoesPackageExist(Package))
			{
				NotThere.Add(Package);
				return nullptr;
			}
			return LoadObject<AssetType>(nullptr, *Path);
		}

		USkeletalMesh* OwnMesh(const FString& Package)
		{
			return Own<USkeletalMesh>(Package);
		}

		/** The mesh of the figure that carries `Tag`, or null. */
		USkeletalMeshComponent* PartOf(const AActor& Owner, const USkeletalMeshComponent& Body, const FName Tag)
		{
			TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Owner);
			for (USkeletalMeshComponent* const Mesh : Meshes)
			{
				if (Mesh && Mesh->GetAttachParent() == &Body && Mesh->ComponentHasTag(Tag))
				{
					return Mesh;
				}
			}
			return nullptr;
		}

		/** That part of the figure, made when there is none and `bMake`: a mesh of its own that takes every bone from the body. */
		USkeletalMeshComponent* ThePart(AActor& Owner, USkeletalMeshComponent& Body, const FName Tag, const bool bMake)
		{
			if (USkeletalMeshComponent* const Has = PartOf(Owner, Body, Tag))
			{
				return Has;
			}
			if (!bMake)
			{
				return nullptr;
			}
			USkeletalMeshComponent* const Part = NewObject<USkeletalMeshComponent>(&Owner);
			Part->ComponentTags.Add(Tag);
			Part->ComponentTags.Add(PartTag);
			Part->SetupAttachment(&Body);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// THE ENGINE'S OWN WAY for several meshes of one figure: the body's pose is the part's, and nothing is animated twice.
			Part->SetLeaderPoseComponent(&Body);
			Part->bUseBoundsFromLeaderPoseComponent = true;
			Part->SetCastShadow(Body.CastShadow);
			Part->SetReceivesDecals(false); // As every body: `ACataclysmCharacterBase::TakeNoDecals`.
			Part->RegisterComponent();
			return Part;
		}

		USkeletalMeshComponent* TheHead(AActor& Owner, USkeletalMeshComponent& Body, const bool bMake)
		{
			return ThePart(Owner, Body, HeadTag, bMake);
		}

		/** Which material place of a mesh has `Place` in its name, or INDEX_NONE: Blender puts a number behind a name it has used already. */
		int32 PlaceOf(const USkeletalMeshComponent& Mesh, const TCHAR* const Place)
		{
			const TArray<FName> Names = Mesh.GetMaterialSlotNames();
			for (int32 Index = 0; Index < Names.Num(); ++Index)
			{
				if (Names[Index].ToString().Contains(Place))
				{
					return Index;
				}
			}
			return INDEX_NONE;
		}

		/** Puts a material on a place of a mesh. A material whose file is missing leaves the place as it is. */
		void Wears(USkeletalMeshComponent& Mesh, const TCHAR* const Place, UMaterialInterface* const Wanted)
		{
			if (const int32 Index = PlaceOf(Mesh, Place); Index != INDEX_NONE && Wanted && Mesh.GetMaterial(Index) != Wanted)
			{
				Mesh.SetMaterial(Index, Wanted);
			}
		}

		/**
		 * Puts a material on a place of a mesh as one whose numbers can be set, and answers it. MADE ONCE: asked again for the same
		 * material it answers the one that is there, so a slider being dragged makes nothing anew.
		 */
		UMaterialInstanceDynamic* WearsItsOwn(USkeletalMeshComponent& Mesh, const int32 Index, UMaterialInterface* const Wanted)
		{
			if (Index == INDEX_NONE || !Wanted)
			{
				return nullptr;
			}
			if (UMaterialInstanceDynamic* const Has = Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(Index)); Has && Has->Parent == Wanted)
			{
				return Has;
			}
			UMaterialInstanceDynamic* const Made = UMaterialInstanceDynamic::Create(Wanted, &Mesh);
			Mesh.SetMaterial(Index, Made);
			return Made;
		}

		/**
		 * One mesh of cards on the figure (its hair, its beard or its brows) in a colour, or none: a mesh that is null takes the part
		 * out of sight. The cards wear the mesh's own materials, instances of Epic's card material with that hair's two pictures.
		 * A hair is made on its sex's first face and has a morph target that lays it on each other one (`Face_<Face>`).
		 */
		void Cards(AActor& Owner, USkeletalMeshComponent& Body, const FName Tag, USkeletalMesh* const Mesh, const FHairColour& Colour, const float Melanin, const float White,
			const float Scatter, const FCataclysmCharacterLook& Look)
		{
			USkeletalMeshComponent* const Part = ThePart(Owner, Body, Tag, Mesh != nullptr);
			if (!Part)
			{
				return;
			}
			Part->SetVisibility(Mesh != nullptr);
			if (!Mesh)
			{
				return;
			}
			if (Part->GetSkeletalMeshAsset() != Mesh)
			{
				Part->EmptyOverrideMaterials();
				Part->SetSkeletalMesh(Mesh);
			}
			const TArray<FSkeletalMaterial>& Its = Mesh->GetMaterials();
			for (int32 Index = 0; Index < Its.Num(); ++Index)
			{
				if (UMaterialInstanceDynamic* const Hair = WearsItsOwn(*Part, Index, Its[Index].MaterialInterface))
				{
					Hair->SetScalarParameterValue(TEXT("Melanin"), Melanin);
					Hair->SetScalarParameterValue(TEXT("Redness"), Colour.Redness);
					Hair->SetScalarParameterValue(TEXT("WhiteAmount"), White);
					Hair->SetScalarParameterValue(TEXT("Scatter"), Scatter);
					Hair->SetVectorParameterValue(TEXT("DyeColor"), DyedHair == Colour.Name ? RedDye : FLinearColor::White);
				}
			}
			for (const FCataclysmLookChoice& Face : CataclysmCharacterLook::Faces(Look.IsWoman()))
			{
				const FName Morph(*(FString(TEXT("Face_")) + Face.Name));
				if (Mesh->FindMorphTarget(Morph))
				{
					Part->SetMorphTarget(Morph, Look.Face == FName(Face.Name) ? 1.0f : 0.0f);
				}
			}
		}

		/** One kind of hair that Epic's skin paints into itself, in a colour: the picture of where it grows (null: the skin's own, which is none) and its numbers. */
		void Painted(UMaterialInstanceDynamic& Skin, const TCHAR* const Kind, UTexture* Where, const bool bItsPicture, const FHairColour& Colour, const float Melanin, const float White)
		{
			if (bItsPicture)
			{
				const FName Picture(*(FString(Kind) + TEXT("AttributeMap")));
				if (!Where && Skin.Parent)
				{
					// WHAT THE SKIN HAS WHERE NOTHING GROWS: the picture its own instance was given for that.
					Skin.Parent->GetTextureParameterValue(FHashedMaterialParameterInfo(Picture), Where);
				}
				if (Where)
				{
					Skin.SetTextureParameterValue(Picture, Where);
				}
			}
			Skin.SetScalarParameterValue(FName(*(FString(Kind) + TEXT("Melanin"))), Melanin);
			Skin.SetScalarParameterValue(FName(*(FString(Kind) + TEXT("Redness"))), Colour.Redness);
			Skin.SetScalarParameterValue(FName(*(FString(Kind) + TEXT("WhiteAmount"))), White);
		}

		/**
		 * WHETHER WHAT THE LOOKS' MATERIALS ARE MADE OF IS HERE. They are instances of OUR COPIES of Epic's materials, which
		 * `tools/generate_player_looks.py` makes under `/Game/PlayerBodies/Epic` (its part `Epic`): the two plug-ins of the engine
		 * that Epic's own lie in are off in the owner's game and in a package, and asking for those left everybody grey there.
		 * The copy asked for is the one made last, of the others. Where it is missing the looks are not loaded: each would say
		 * that its parent is missing, and a test charges that to itself.
		 */
		bool EpicsMaterialsAreHere()
		{
			return FPackageName::DoesPackageExist(TEXT("/Game/PlayerBodies/Epic/M_PlayerHairCards"));
		}

		/** The skin, the eyes, the hair, the beard and the brows of `Look`, where their files are on this machine. What is missing stays as it is. */
		void Coloured(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Look)
		{
			if (!EpicsMaterialsAreHere())
			{
				return;
			}
			const FString Sex = Look.Sex.ToString();
			const FString Face = Look.Face.ToString();
			const FString Tone = Look.SkinTone.ToString();
			const FString Eye = Look.EyeColour.ToString();
			const FString Hair = Look.Hair.ToString();
			const FString Beard = Look.Beard.ToString();
			const FHairColour& Colour = HairColourOf(Look.HairColour);
			const bool bHair = !Look.Hair.IsNone();
			const bool bBeard = !Look.IsWoman() && !Look.Beard.IsNone();
			const float Paint = FMath::Min(1.0f, Colour.Melanin + PaintDarker);
			const float BrowCards = BrowsMelanin(Colour.Melanin);

			// ONE TONE FOR BODY, NECK AND FACE: both instances were given the numbers of Epic's own tool for that tone.
			// EVERY PLACE OF THE BODY'S SKIN WEARS IT: a body cut into places for gear has a dozen, one that is not has one.
			if (UMaterialInterface* const Skin = Own<UMaterialInterface>(FString(Skins) / Sex / FString::Printf(TEXT("MI_%s_Body_%s"), *Sex, *Tone)))
			{
				const TArray<FName> Places = Body.GetMaterialSlotNames();
				for (int32 Index = 0; Index < Places.Num(); ++Index)
				{
					if (Places[Index].ToString().Contains(BodySkinPlace) && Body.GetMaterial(Index) != Skin)
					{
						Body.SetMaterial(Index, Skin);
					}
				}
			}
			if (USkeletalMeshComponent* const Head = HeadOf(Owner, Body))
			{
				Wears(*Head, EyeLeftPlace, Own<UMaterialInterface>(FString(Eyes) / (TEXT("MI_EyeLeft_") + Eye)));
				Wears(*Head, EyeRightPlace, Own<UMaterialInterface>(FString(Eyes) / (TEXT("MI_EyeRight_") + Eye)));
				Wears(*Head, TeethPlace, Own<UMaterialInterface>(FString(Eyes) / TEXT("MI_Teeth")));
				Wears(*Head, LashesPlace, Own<UMaterialInterface>(FString(Eyes) / TEXT("MI_Lashes")));
				UMaterialInterface* const Skin = Own<UMaterialInterface>(FString(Skins) / Face / FString::Printf(TEXT("MI_%s_Head_%s"), *Face, *Tone));
				if (UMaterialInstanceDynamic* const Worn = WearsItsOwn(*Head, PlaceOf(*Head, HeadSkinPlace), Skin))
				{
					// EVERY PLACE OF THE HEAD'S SKIN WEARS THAT ONE INSTANCE: a head cut for gear has a second place, `PlayerHeadSkin_Neck`
					// (the neck's base and the shoulders' tops). A head with one place has it already.
					const TArray<FName> HeadPlaces = Head->GetMaterialSlotNames();
					for (int32 Index = 0; Index < HeadPlaces.Num(); ++Index)
					{
						if (HeadPlaces[Index].ToString().Contains(HeadSkinPlace) && Head->GetMaterial(Index) != Worn)
						{
							Head->SetMaterial(Index, Worn);
						}
					}
					// THE SCALP UNDER THE HAIR, THE SKIN UNDER THE BEARD AND THE BROWS are painted by Epic's skin itself, in the hair's colour.
					Painted(*Worn, TEXT("Hair"), bHair ? Own<UTexture>(FString(Hairs) / Hair / FString::Printf(TEXT("T_%s_Baked"), *Hair)) : nullptr, true, Colour, Paint, Colour.White);
					Painted(*Worn, TEXT("Beard"), bBeard ? Own<UTexture>(FString(Beards) / Beard / FString::Printf(TEXT("T_%s_Baked"), *Beard)) : nullptr, true, Colour, Paint, Colour.White);
					Painted(*Worn, TEXT("Mustache"), bBeard ? Own<UTexture>(FString(Beards) / Beard / FString::Printf(TEXT("T_%s_Mustache_Baked"), *Beard)) : nullptr, true, Colour, Paint,
						Colour.White);
					Painted(*Worn, TEXT("Eyebrows"), nullptr, false, Colour, FMath::Min(1.0f, BrowCards + PaintDarker), 0.0f);
				}
			}
			Cards(Owner, Body, HairTag, bHair ? OwnMesh(FString(Hairs) / Hair / FString::Printf(TEXT("SKM_%s_%s"), *Hair, *Sex)) : nullptr, Colour, Colour.Melanin, Colour.White, Colour.Scatter, Look);
			Cards(Owner, Body, BeardTag, bBeard ? OwnMesh(FString(Beards) / Beard / (TEXT("SKM_") + Beard)) : nullptr, Colour, Colour.Melanin, Colour.White, Colour.Scatter, Look);
			Cards(Owner, Body, BrowsTag, OwnMesh(FString(Brows) / (TEXT("SKM_Brows_") + Face)), Colour, BrowCards, 0.0f, Colour.Scatter * BrowsScatter, Look);
		}

		/** The mesh of a face's head, or null where its file is not on this machine. */
		USkeletalMesh* HeadMeshOf(const FString& Face)
		{
			return OwnMesh(FString(Faces) / Face / (TEXT("SKM_") + Face));
		}

		/**
		 * The face a figure of `Look` wears on this machine: the look's own where its head's file is here, otherwise the first face
		 * of its sex, and no name where that one is missing too. THE LIST OF FACES IS LONGER THAN A CONTENT FOLDER NEED BE (git
		 * ignores the files, and a folder may hold some of them): a face without its file must not leave a body without a head.
		 */
		FName FaceThatIsHere(const FCataclysmCharacterLook& Look)
		{
			if (HeadMeshOf(Look.Face.ToString()))
			{
				return Look.Face;
			}
			const TConstArrayView<FCataclysmLookChoice> OfItsSex = CataclysmCharacterLook::Faces(Look.IsWoman());
			return OfItsSex.Num() > 0 && OfItsSex[0].Name && HeadMeshOf(OfItsSex[0].Name) ? FName(OfItsSex[0].Name) : FName();
		}

		/**
		 * The body and the head of `Look`. THE HEAD'S MESH IS FOUND FIRST, AND ONLY THEN IS THE BODY CHANGED: the body of our own has
		 * no head, so one put on before a head was found stood without one. Without a head's mesh or without the body's, nothing changes.
		 *
		 * @return whether the figure now has the body and a head of our own
		 */
		bool PutOn(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Look)
		{
			USkeletalMesh* const Face = HeadMeshOf(Look.Face.ToString());
			USkeletalMesh* const Own = Face ? OwnMesh(Look.IsWoman() ? WomansBody : MansBody) : nullptr;
			if (!Own)
			{
				return false;
			}
			if (Body.GetSkeletalMeshAsset() != Own)
			{
				// WHAT THE BODY BEFORE IT WORE WAS MADE FOR THAT BODY'S PLACES, and this one has its own materials.
				Body.EmptyOverrideMaterials();
				Body.SetSkeletalMesh(Own);
			}
			if (USkeletalMeshComponent* const Head = TheHead(Owner, Body, /*bMake=*/true); Head && Head->GetSkeletalMeshAsset() != Face)
			{
				Head->SetSkeletalMesh(Face);
			}
			return true;
		}

		/** Whether a material is one a row covers skin in. */
		bool IsACover(const UMaterialInterface* const Material)
		{
			const FString Package = Material ? Material->GetPackage()->GetName() : FString();
			for (const FWornMesh& Row : WornRows)
			{
				if (Row.Cover && Package == Row.Cover)
				{
					return true;
				}
			}
			return false;
		}

		/** Draws a material place of a mesh, or draws it no more, on every level of detail; told the engine only where it changes. */
		void DrawPlace(USkeletalMeshComponent& Mesh, int32 Place, bool bDraw);

		/**
		 * WHAT A PIECE ON THE HEAD LEAVES OF THE HEAD (`EWornHead`), after `Coloured` has put hair, beard and brows in sight where
		 * the look has them: a hood takes the hair out of sight, or hair and brows, a closed helm hair, beard, brows and every place of the head's
		 * mesh but `PlayerHeadSkin_Neck`. Without such a piece every place of the head is drawn again.
		 */
		void UnderAHelm(const AActor& Owner, const USkeletalMeshComponent& Body, const EWornHead Under)
		{
			for (const FName Tag : {HairTag, BeardTag, BrowsTag})
			{
				USkeletalMeshComponent* const Cards = PartOf(Owner, Body, Tag);
				if (Cards && Cards->GetVisibleFlag() && (Under == EWornHead::Nothing || (Under >= EWornHead::NoHair && Tag == HairTag) || (Under == EWornHead::NoHairNoBrows && Tag == BrowsTag)))
				{
					Cards->SetVisibility(false);
				}
			}
			USkeletalMeshComponent* const Head = PartOf(Owner, Body, HeadTag);
			const int32 Neck = Head ? PlaceOf(*Head, TEXT("PlayerHeadSkin_Neck")) : INDEX_NONE;
			for (int32 Place = 0; Neck != INDEX_NONE && Place < Head->GetNumMaterials(); ++Place)
			{
				if (Place != Neck)
				{
					DrawPlace(*Head, Place, Under != EWornHead::Nothing);
				}
			}
		}

		/**
		 * WHAT THE FIGURE WEARS: in every slot what `Worn` names, and where that is nothing the underclothes of `WornMeshes`, in the
		 * look's sex, where their files are on this machine. A slot without a piece is bare, and a piece whose file is missing
		 * takes its part out of sight. The skin under a piece that covers it whole is not drawn, the skin a row covers is drawn in
		 * the row's cloth, and a piece on the head says what is seen of the head.
		 */
		void Clothed(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Look, const FWorn& Worn)
		{
			uint32 Hidden = 0;
			UMaterialInterface* Covers[static_cast<int32>(ESkinPlace::Count)] = {};
			EWornHead Head = EWornHead::Seen;
			for (int32 Index = 0; Index < static_cast<int32>(EWornSlot::Count); ++Index)
			{
				// WHAT IT WEARS THERE, and where that shows nothing or its file is not on this machine, the underclothes.
				const FWornMesh* Row = Worn.In[Index];
				USkeletalMesh* Mesh = Row ? OwnMesh(Look.IsWoman() ? Row->Womans : Row->Mans) : nullptr;
				if (!Mesh)
				{
					Row = UnderclothesIn(static_cast<EWornSlot>(Index));
					Mesh = Row ? OwnMesh(Look.IsWoman() ? Row->Womans : Row->Mans) : nullptr;
				}
				USkeletalMeshComponent* const Part = ThePart(Owner, Body, WornTags[Index], Mesh != nullptr);
				if (!Part)
				{
					continue;
				}
				Part->SetVisibility(Mesh != nullptr);
				if (Mesh && Part->GetSkeletalMeshAsset() != Mesh)
				{
					// A PIECE WEARS ITS OWN MATERIALS, and what the piece before it wore was made for that one's places.
					Part->EmptyOverrideMaterials();
					Part->SetSkeletalMesh(Mesh);
				}
				if (!Mesh)
				{
					continue;
				}
				KeptAs(*Part, Row == Worn.In[Index] ? Worn.Condition[Index] : AsMade);
				Hidden |= Row->Hides;
				Head = FMath::Max(Head, Row->Head);
				// A COVER WHOSE FILE IS MISSING LEAVES THE SKIN: never a hole one looks into.
				if (UMaterialInterface* const Cover = Row->Covers && Row->Cover ? Own<UMaterialInterface>(Row->Cover) : nullptr)
				{
					for (int32 Place = 0; Place < static_cast<int32>(ESkinPlace::Count); ++Place)
					{
						if ((Row->Covers & (1u << Place)) && !Covers[Place])
						{
							Covers[Place] = Cover;
						}
					}
				}
			}
			// THE COVERED PLACES OF THE SKIN, after `Coloured` has given every place the look's skin. A place that wore a cover and is
			// covered no more, on a machine without the looks' skins, goes back to what its mesh has.
			const TArray<FName> Places = Body.GetMaterialSlotNames();
			for (int32 Index = 0; Index < Places.Num(); ++Index)
			{
				const int32 Place = SkinPlaceOf(Places[Index]);
				if (Place == INDEX_NONE)
				{
					continue;
				}
				UMaterialInterface* const Has = Body.GetMaterial(Index);
				if (Covers[Place])
				{
					if (Has != Covers[Place])
					{
						Body.SetMaterial(Index, Covers[Place]);
					}
				}
				else if (IsACover(Has))
				{
					Body.SetMaterial(Index, nullptr);
				}
			}
			HideSkin(Body, Hidden);
			UnderAHelm(Owner, Body, Head);
		}

		/** One slider's two morph targets on one mesh. A MESH WITHOUT THEM IS LEFT AS IT IS: the engine would keep a name it never draws. */
		void SetSlider(USkeletalMeshComponent& Mesh, const USkeletalMesh& Asset, FName LowMorph, FName HighMorph, float Value)
		{
			float Low = 0.0f;
			float High = 0.0f;
			CataclysmCharacterLook::MorphWeights(Value, Low, High);
			if (Asset.FindMorphTarget(LowMorph))
			{
				Mesh.SetMorphTarget(LowMorph, Low);
			}
			if (Asset.FindMorphTarget(HighMorph))
			{
				Mesh.SetMorphTarget(HighMorph, High);
			}
		}

		void SetSliders(USkeletalMeshComponent& Mesh, const FCataclysmCharacterLook& Look)
		{
			const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
			if (!Asset)
			{
				return;
			}
			SetSlider(Mesh, *Asset, CataclysmCharacterLook::WeightLowMorph, CataclysmCharacterLook::WeightHighMorph, Look.Weight);
			SetSlider(Mesh, *Asset, CataclysmCharacterLook::MuscleLowMorph, CataclysmCharacterLook::MuscleHighMorph, Look.Muscle);
		}

		/** The texture parameter of a card's own material that holds its coverage in red (`tools/generate_player_looks.py`, `CARD_PICTURES`). */
		const TCHAR* const CardsOwnCover = TEXT("Coverage-Depth-Seed");

		/** Whether a mesh of the figure is one of cards: its hair, its beard or its brows. */
		bool IsOfCards(const USkeletalMeshComponent& Mesh)
		{
			return Mesh.ComponentHasTag(HairTag) || Mesh.ComponentHasTag(BeardTag) || Mesh.ComponentHasTag(BrowsTag);
		}

		/**
		 * Draws a material place of a mesh, or draws it no more, on every level of detail: routed as `ShowMaterialSection` routes it.
		 * ONLY WHAT CHANGES IS TOLD THE ENGINE: each telling sends the level's whole list to the renderer.
		 */
		void DrawPlace(USkeletalMeshComponent& Mesh, const int32 Place, const bool bDraw)
		{
			const USkeletalMesh* const Asset = Mesh.GetSkeletalMeshAsset();
			const FSkeletalMeshRenderData* const Data = Asset ? Asset->GetResourceForRendering() : nullptr;
			if (!Data || Place == INDEX_NONE)
			{
				return;
			}
			for (int32 Level = 0; Level < Data->LODRenderData.Num(); ++Level)
			{
				const FSkeletalMeshLODInfo* const Info = Asset->GetLODInfo(Level);
				const TArray<FSkelMeshRenderSection>& Sections = Data->LODRenderData[Level].RenderSections;
				for (int32 Section = 0; Section < Sections.Num(); ++Section)
				{
					const bool bRouted = Info && Info->LODMaterialMap.IsValidIndex(Section) && Info->LODMaterialMap[Section] != INDEX_NONE;
					const bool bHidden = Mesh.LODInfo.IsValidIndex(Level) && Mesh.LODInfo[Level].HiddenMaterials.IsValidIndex(Place) && Mesh.LODInfo[Level].HiddenMaterials[Place];
					if ((bRouted ? Info->LODMaterialMap[Section] : Sections[Section].MaterialIndex) == Place && bHidden == bDraw)
					{
						Mesh.ShowMaterialSection(Sections[Section].MaterialIndex, Section, bDraw, Level);
					}
				}
			}
		}

		/** A mesh of a copy: on `On`, of the same mesh and morph weights as `Like`, and with what tells a part of a figure from another. */
		USkeletalMeshComponent* CopiedMesh(AActor& On, const USkeletalMeshComponent& Like, const bool bCastsShadow)
		{
			USkeletalMeshComponent* const Made = NewObject<USkeletalMeshComponent>(&On);
			Made->ComponentTags = Like.ComponentTags;
			KeptAs(*Made, ConditionOf(Like)); // A copy's gear is as worn as the gear it copies.
			Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Made->SetGenerateOverlapEvents(false);
			Made->SetCanEverAffectNavigation(false);
			Made->SetCastShadow(bCastsShadow);
			Made->SetReceivesDecals(false);
			Made->SetSkeletalMeshAsset(Like.GetSkeletalMeshAsset());
			// WEIGHT, MUSCLE AND WHOSE FACE A HAIR LIES ON: what `Dress` set on the one it copies, by name.
			for (const TPair<FName, float>& Morph : Like.GetMorphTargetCurves())
			{
				Made->SetMorphTarget(Morph.Key, Morph.Value);
			}
			return Made;
		}

		/** Every place of `Made` wears `Paint`, or what the same place of `Like` wears. */
		void WearsLike(USkeletalMeshComponent& Made, const USkeletalMeshComponent& Like, UMaterialInterface* const Paint)
		{
			for (int32 Place = 0; Place < Made.GetNumMaterials(); ++Place)
			{
				Made.SetMaterial(Place, Paint ? Paint : Like.GetMaterial(Place));
			}
		}

		/** Every material place of `Like` that is not drawn is not drawn on `Made`: the head under a closed helm, on a copy of the figure. */
		void HidesLike(USkeletalMeshComponent& Made, const USkeletalMeshComponent& Like)
		{
			for (int32 Place = 0; Like.LODInfo.IsValidIndex(0) && Place < Like.LODInfo[0].HiddenMaterials.Num(); ++Place)
			{
				if (Like.LODInfo[0].HiddenMaterials[Place])
				{
					DrawPlace(Made, Place, false);
				}
			}
		}

		/** The body and every part of the figure that `Dress` has not taken away; with `bAlsoHidden` also one that is out of sight for a moment. */
		TArray<USkeletalMeshComponent*> SeenIn(const AActor& Owner, USkeletalMeshComponent& Body, const bool bAlsoHidden)
		{
			TArray<USkeletalMeshComponent*> All;
			All.Add(&Body);
			TInlineComponentArray<USkeletalMeshComponent*> Its(&Owner);
			for (USkeletalMeshComponent* const Mesh : Its)
			{
				// A PART THAT `Dress` TOOK OUT OF SIGHT (no hair, no beard, a slot left bare) is no mesh the figure is seen in.
				if (Mesh && Mesh != &Body && Mesh->GetAttachParent() == &Body && Mesh->ComponentHasTag(PartTag) && Mesh->GetSkeletalMeshAsset()
					&& (bAlsoHidden ? Mesh->GetVisibleFlag() : Mesh->IsVisible()))
				{
					All.Add(Mesh);
				}
			}
			return All;
		}
	}

	const TCHAR* NameOf(const ESkinPlace Place)
	{
		return Place < ESkinPlace::Count ? SkinPlaceNames[static_cast<int32>(Place)] : TEXT("");
	}

	TConstArrayView<FWornMesh> WornMeshes()
	{
		return WornRows;
	}

	const FWornMesh* UnderclothesIn(const EWornSlot Slot)
	{
		for (const FWornMesh& Row : WornRows)
		{
			if (Row.bUnderclothes && Row.Slot == Slot)
			{
				return &Row;
			}
		}
		return nullptr;
	}

	const FWornMesh* PieceNamed(const FName Name)
	{
		for (const FWornMesh& Row : WornRows)
		{
			if (Name == FName(Row.Name))
			{
				return &Row;
			}
		}
		return nullptr;
	}

	const FWornMesh* ShownFor(const FName Base, bool* const bOutKnown)
	{
		for (const FBaseShows& Row : BaseRows)
		{
			if (Base == FName(Row.Base))
			{
				if (bOutKnown)
				{
					*bOutKnown = true;
				}
				return Row.Piece ? PieceNamed(Row.Piece) : nullptr;
			}
		}
		if (bOutKnown)
		{
			*bOutKnown = false;
		}
		return nullptr;
	}

	float ConditionFor(const ECataclysmRarity Quality)
	{
		switch (Quality)
		{
		case ECataclysmRarity::Everyday:
			return 0.0f;
		case ECataclysmRarity::Quality:
			return 0.2f;
		case ECataclysmRarity::Superb:
			return 0.67f;
		default:
			return 1.0f;
		}
	}

	float ConditionOfItem(const FCataclysmItem& Item)
	{
		ECataclysmRarity Quality = ECataclysmRarity::Everyday;
		for (int32 Affixes = Item.Affixes.Num(); Affixes >= 0; --Affixes)
		{
			if (UCataclysmItemValues::RarityOf(Item.EnchantmentCount, Affixes, Quality))
			{
				return ConditionFor(Quality);
			}
		}
		return Item.EnchantmentCount > 0 ? 1.0f : AsMade;
	}

	void MakeOfCondition(FCataclysmItem& Item, const float Condition)
	{
		ECataclysmRarity Nearest = ECataclysmRarity::Everyday;
		for (const ECataclysmRarity Quality : {ECataclysmRarity::Quality, ECataclysmRarity::Superb, ECataclysmRarity::Masterful})
		{
			if (FMath::Abs(ConditionFor(Quality) - Condition) < FMath::Abs(ConditionFor(Nearest) - Condition))
			{
				Nearest = Quality;
			}
		}
		Item.EnchantmentCount = UCataclysmItemValues::EnchantmentsFor(Nearest);
		Item.Affixes.SetNum(UCataclysmItemValues::AffixSlotsFor(Nearest));
	}

	TArray<FWornBase> WornBasesFrom(const FString& Said, const float Otherwise)
	{
		TArray<FString> Each;
		Said.ParseIntoArray(Each, TEXT(","));
		TArray<FWornBase> Bases;
		for (const FString& One : Each)
		{
			FString Base;
			FString Condition;
			const bool bTold = One.Split(TEXT("@"), &Base, &Condition);
			Bases.Emplace(FName(*(bTold ? Base : One).TrimStartAndEnd()), bTold ? FMath::Clamp(FCString::Atof(*Condition), 0.0f, 1.0f) : Otherwise);
		}
		return Bases;
	}

	float ConditionOf(const UPrimitiveComponent& Mesh)
	{
		const TArray<float>& Told = Mesh.GetCustomPrimitiveData().Data;
		return Told.IsValidIndex(ConditionIndex) && Told[ConditionIndex] >= 1.0f ? Told[ConditionIndex] - 1.0f : AsMade;
	}

	void KeptAs(UPrimitiveComponent& Mesh, const float Condition)
	{
		if (!FMath::IsNearlyEqual(ConditionOf(Mesh), Condition, 1.0e-4f))
		{
			Mesh.SetCustomPrimitiveDataFloat(ConditionIndex, 1.0f + FMath::Clamp(Condition, 0.0f, 1.0f));
		}
	}

	void KeptLike(UPrimitiveComponent& Copy, const UPrimitiveComponent& Like)
	{
		KeptAs(Copy, ConditionOf(Like));
	}

	/** What is in its hands and drawn there: not a whip's stiff coil, whose rope is drawn in its place, and not a swing's band of 3.7 m. */
	static bool IsInItsHands(const UStaticMeshComponent* const One, const USkeletalMeshComponent& Body)
	{
		return One && One->GetStaticMesh() && One->GetAttachParent() == &Body && One->IsVisible() && One->bRenderInMainPass
			&& !One->IsA<UCataclysmSwingBandComponent>();
	}

	void KeepLike(const AActor& Owner, const USkeletalMeshComponent& Body, const AActor& LikesOwner, const USkeletalMeshComponent& Like)
	{
		const TInlineComponentArray<UStaticMeshComponent*> Holds(&Owner);
		const TInlineComponentArray<UStaticMeshComponent*> TheyHold(&LikesOwner);
		for (UStaticMeshComponent* const One : Holds)
		{
			for (const UStaticMeshComponent* const Theirs : TheyHold)
			{
				if (IsInItsHands(One, Body) && IsInItsHands(Theirs, Like) && One->GetAttachSocketName() == Theirs->GetAttachSocketName())
				{
					KeptLike(*One, *Theirs);
				}
			}
		}
		for (int32 Index = 0; Index < static_cast<int32>(EWornSlot::Count); ++Index)
		{
			const EWornSlot Slot = static_cast<EWornSlot>(Index);
			USkeletalMeshComponent* const Piece = WornIn(Owner, Body, Slot);
			const USkeletalMeshComponent* const Theirs = Piece ? WornIn(LikesOwner, Like, Slot) : nullptr;
			if (Theirs)
			{
				KeptAs(*Piece, ConditionOf(*Theirs));
			}
		}
	}

	FWorn WornOf(const TConstArrayView<FWornBase> Bases)
	{
		FWorn Worn;
		for (const FWornBase& One : Bases)
		{
			if (const FWornMesh* const Piece = ShownFor(One.Base))
			{
				Worn.In[static_cast<int32>(Piece->Slot)] = Piece;
				Worn.Condition[static_cast<int32>(Piece->Slot)] = One.Condition;
			}
		}
		// THE SHORT HANDWRAPS END INSIDE THE COAT'S CUFFS: without that coat the long pair. What a base shows does not know what else is worn, the figure does.
		const FWornMesh*& Hands = Worn.In[static_cast<int32>(EWornSlot::Hands)];
		if (Hands && Hands == PieceNamed(TEXT("Robes_Hands")) && Worn.In[static_cast<int32>(EWornSlot::Chest)] != PieceNamed(TEXT("Robes_Chest")))
		{
			Hands = PieceNamed(TEXT("RobesBare_Hands"));
		}
		return Worn;
	}

	TArray<FWornBase> BasesWornBy(const UCataclysmEquipmentComponent* const Equipment)
	{
		TArray<FWornBase> Bases;
		for (const ECataclysmGearSlot Slot : {ECataclysmGearSlot::Head, ECataclysmGearSlot::Shoulders, ECataclysmGearSlot::Chest, ECataclysmGearSlot::Gloves,
											  ECataclysmGearSlot::Belt, ECataclysmGearSlot::Pants, ECataclysmGearSlot::Boots})
		{
			if (const FCataclysmItem* const Item = Equipment ? Equipment->EquippedAt(Slot) : nullptr)
			{
				Bases.Emplace(Item->Base, ConditionOfItem(*Item));
			}
		}
		return Bases;
	}

	USkeletalMeshComponent* WornIn(const AActor& Owner, const USkeletalMeshComponent& Body, const EWornSlot Slot)
	{
		USkeletalMeshComponent* const Piece = Slot < EWornSlot::Count ? PartOf(Owner, Body, WornTags[static_cast<int32>(Slot)]) : nullptr;
		return Piece && Piece->IsVisible() && Piece->GetSkeletalMeshAsset() ? Piece : nullptr;
	}

	TArray<USkeletalMeshComponent*> Meshes(const AActor& Owner, USkeletalMeshComponent& Body)
	{
		return SeenIn(Owner, Body, /*bAlsoHidden=*/false);
	}

	const FName CardCoverParameter(TEXT("CardCover"));

	bool IsOurOwn(const AActor& Owner, const USkeletalMeshComponent& Body)
	{
		const USkeletalMeshComponent* const Head = HeadOf(Owner, Body);
		return Head && Head->GetSkeletalMeshAsset();
	}

	UTexture* CardCoverOf(const USkeletalMeshComponent& Cards)
	{
		UTexture* Cover = nullptr;
		for (int32 Place = 0; !Cover && IsOfCards(Cards) && Place < Cards.GetNumMaterials(); ++Place)
		{
			if (const UMaterialInterface* const Worn = Cards.GetMaterial(Place))
			{
				Worn->GetTextureParameterValue(FHashedMaterialParameterInfo(FName(CardsOwnCover)), Cover);
			}
		}
		return Cover;
	}

	TArray<FObjectKey> SeenAs(const AActor& Owner, USkeletalMeshComponent& Body)
	{
		TArray<FObjectKey> Seen;
		for (const USkeletalMeshComponent* const One : Meshes(Owner, Body))
		{
			Seen.Emplace(One->GetSkeletalMeshAsset());
		}
		TInlineComponentArray<UStaticMeshComponent*> Held(&Owner);
		for (const UStaticMeshComponent* const One : Held)
		{
			if (IsInItsHands(One, Body))
			{
				Seen.Emplace(One->GetStaticMesh());
			}
		}
		return Seen;
	}

	FFigureCopy CopyOf(AActor& On, USkeletalMeshComponent& Of, const FCopyAs& As)
	{
		FFigureCopy Copy;
		const AActor* const Whose = Of.GetOwner();
		if (!Whose || !Of.GetSkeletalMeshAsset() || !On.GetRootComponent())
		{
			return Copy;
		}
		const auto PaintOf = [&Copy](UMaterialInterface* const Material, UObject& Outer) -> UMaterialInstanceDynamic*
		{
			UMaterialInstanceDynamic* const Made = Material ? UMaterialInstanceDynamic::Create(Material, &Outer) : nullptr;
			if (Made)
			{
				Copy.Paints.Add(Made);
			}
			return Made;
		};

		// THE BODY, which leads. Its mesh, weights and hidden skin are the living body's.
		USkeletalMeshComponent* const Body = CopiedMesh(On, Of, As.bCastsShadow);
		Body->ComponentTags.Reset();
		Body->SetupAttachment(On.GetRootComponent());
		Body->SetRelativeTransform(Of.GetRelativeTransform());
		Body->RegisterComponent();
		if (As.Follows)
		{
			Body->SetLeaderPoseComponent(As.Follows);
		}
		const bool bStill = As.bStill && !As.Follows;
		UMaterialInstanceDynamic* const Paint = PaintOf(As.Paint, *Body);
		WearsLike(*Body, Of, Paint);
		HideSkin(*Body, HiddenSkin(Of));
		if (bStill)
		{
			// A COPY THAT NEVER MOVES IS DRAWN AT THE LEVEL OF DETAIL ITS ORIGINAL SHOWS NOW. Its bones are sent to the renderer once,
			// and the level drawn is the one the component had at that sending (`USkinnedMeshComponent::SendRenderDynamicData_Concurrent`,
			// `SkinnedMeshComponent.cpp` line 1580); left to itself a new component has the nearest one. The engine counts a forced
			// level from 1 (`SetForceRenderedLOD`, line 4831), and it is taken at once by `UpdateLODStatus` (line 4913).
			Body->SetForcedLOD(Of.GetPredictedLODLevel() + 1);
			Body->UpdateLODStatus();
			// EVALUATED HERE, ONCE, before anything follows it: what follows is told at its making that its leader has a pose.
			UCataclysmStillPoseAnimInstance::Stand(*Body, Of);
		}
		Copy.Body = Body;

		// HEAD, HAIR, BEARD, BROWS AND EVERY WORN PIECE: each follows the copy's body as the one it copies follows the living body.
		const USkeletalMeshComponent* const TheirBrows = BrowsOf(*Whose, Of);
		for (const USkeletalMeshComponent* const Theirs : Meshes(*Whose, Of))
		{
			if (Theirs == &Of || (Theirs == TheirBrows && !As.bBrowsAndLashes))
			{
				continue;
			}
			// A PAINT WITHOUT A FORM FOR CARDS IS NOT LAID ON HAIR, because without the cut every card is drawn as a whole strip: the copy
			// has no mesh of cards at all then.
			if (Paint && !As.PaintOnCards && MadeOfCards(*Theirs))
			{
				continue;
			}
			USkeletalMeshComponent* const Part = CopiedMesh(On, *Theirs, As.bCastsShadow);
			Part->SetupAttachment(Body);
			// ITS BOX IS THE COPY'S BODY'S. Not the box of a body it follows from afar: that one stands where the maker stands.
			Part->bUseBoundsFromLeaderPoseComponent = As.Follows == nullptr;
			Part->RegisterComponent();
			// WHAT IS NOT DRAWN OF THE ONE IT COPIES IS NOT DRAWN OF IT: a head under a closed helm.
			HidesLike(*Part, *Theirs);
			// THE FOLLOWER'S MORPH WEIGHTS ARE LAID ON IN THIS CALL (`USkinnedMeshComponent::SetLeaderPoseComponent` ends in
			// `UpdateFollowerComponent`, `SkinnedMeshComponent.cpp` line 3438): the leader's by name, then its own.
			Part->SetLeaderPoseComponent(As.Follows ? As.Follows : Body);
			if (bStill)
			{
				// A FOLLOWER LAYS THEM ON AGAIN IN EVERY TICK OF ITS OWN and sends its bones again (`USkinnedMeshComponent::TickComponent`,
				// line 2029); behind a body that never moves that is work for nothing.
				Part->bNoSkeletonUpdate = true;
			}
			if (!Paint)
			{
				WearsLike(*Part, *Theirs, nullptr);
			}
			else if (UTexture* const Cover = CardCoverOf(*Theirs); Cover && As.PaintOnCards)
			{
				// A CARD IS A STRIP WITH A PICTURE OF HAIR ON IT: the paint is cut by that picture, each mesh of cards by its own.
				UMaterialInstanceDynamic* const OnCards = PaintOf(As.PaintOnCards, *Part);
				OnCards->SetTextureParameterValue(CardCoverParameter, Cover);
				WearsLike(*Part, *Theirs, OnCards);
			}
			else
			{
				WearsLike(*Part, *Theirs, Paint);
			}
			if (Theirs->ComponentHasTag(HeadTag) && (!As.bBrowsAndLashes || Paint))
			{
				// THE LASHES ARE CARDS ON THE HEAD'S OWN MESH: under one paint for all of the head they would be strips.
				DrawPlace(*Part, PlaceOf(*Part, LashesPlace), false);
			}
		}

		if (bStill)
		{
			// WHAT FOLLOWS TAKES ITS LEADER'S LEVEL, each as far as it has one (`UpdateLODStatus_Internal`, line 5011), before any of it is sent.
			Body->UpdateLODStatus();
		}

		if (As.bWhatItHolds)
		{
			TInlineComponentArray<UStaticMeshComponent*> Held(Whose);
			for (const UStaticMeshComponent* const One : Held)
			{
				if (IsInItsHands(One, Of))
				{
					UStaticMeshComponent* const Copied = NewObject<UStaticMeshComponent>(&On);
					Copied->SetStaticMesh(One->GetStaticMesh());
					Copied->SetupAttachment(Body, One->GetAttachSocketName());
					// AS IT HANGS ON THE LIVING BODY, which `Dress` made right for the look's size.
					Copied->SetRelativeTransform(One->GetRelativeTransform());
					Copied->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Copied->SetCanEverAffectNavigation(false);
					Copied->SetCastShadow(As.bCastsShadow);
					Copied->SetReceivesDecals(false);
					Copied->RegisterComponent();
					KeptLike(*Copied, *One);
					for (int32 Place = 0; Place < Copied->GetNumMaterials(); ++Place)
					{
						Copied->SetMaterial(Place, Paint ? static_cast<UMaterialInterface*>(Paint) : One->GetMaterial(Place));
					}
				}
			}
		}
		return Copy;
	}

	TArray<USkeletalMeshComponent*> MeshesAlsoHidden(const AActor& Owner, USkeletalMeshComponent& Body)
	{
		return SeenIn(Owner, Body, /*bAlsoHidden=*/true);
	}

	bool MadeOfCards(const USkeletalMeshComponent& Mesh)
	{
		return IsOfCards(Mesh);
	}

	int32 LashesOf(const USkeletalMeshComponent& Mesh)
	{
		return Mesh.ComponentHasTag(HeadTag) ? PlaceOf(Mesh, LashesPlace) : INDEX_NONE;
	}

	UMaterialInterface* ForCards(const UMaterialInterface& Material)
	{
		// THE MATERIAL ITSELF, not an instance made of it while the game runs: that one has no file and no name to go by.
		const UMaterialInterface* Named = &Material;
		while (const UMaterialInstanceDynamic* const Made = Cast<UMaterialInstanceDynamic>(Named))
		{
			Named = Made->Parent;
			if (!Named)
			{
				return nullptr;
			}
		}
		const UPackage* const In = Named->GetPackage();
		FString Name = Named->GetName();
		if (!In || In == GetTransientPackage() || Name.EndsWith(TEXT("_Cards")))
		{
			return nullptr;
		}
		if (Name.StartsWith(TEXT("M_")))
		{
			Name = TEXT("MI_") + Name.RightChop(2);
		}
		Name += TEXT("_Cards");
		const FString Package = FPackageName::GetLongPackagePath(In->GetName()) / Name;
		return FCataclysmReadyAssets::Get<UMaterialInterface>(*(Package + TEXT(".") + Name));
	}

	namespace
	{
		/** `HideSkin` on one mesh, whose skin places begin with `Skin`. */
		void HideSkinOn(USkeletalMeshComponent& Mesh, const uint32 Places, const TCHAR* const Skin)
		{
			// ONLY WHAT CHANGES IS TOLD THE ENGINE: each telling sends the level's whole list to the renderer, and a slider being dragged asks this with every move.
			struct FChange
			{
				int32 Level;
				int32 Section;
				int32 Material;
				bool bShow;
			};
			TArray<FChange> Changes;
			ForEachSkinSection(Mesh, [Places, &Changes](const int32 Level, const int32 Section, const int32 Material, const int32 Place, const bool bHidden)
			{
				if (const bool bHide = (Places & (1u << Place)) != 0; bHide != bHidden)
				{
					Changes.Add({Level, Section, Material, !bHide});
				}
			}, Skin);
			for (const FChange& Change : Changes)
			{
				Mesh.ShowMaterialSection(Change.Material, Change.Section, Change.bShow, Change.Level);
			}
		}
	}

	void HideSkin(USkeletalMeshComponent& Body, const uint32 Places)
	{
		HideSkinOn(Body, Places, BodySkinPlace);
		// THE HEAD'S MESH CARRIES THE SHOULDERS' TOPS, THE NECK AND THE THROAT as a skin place of its own, `PlayerHeadSkin_Neck`, which goes
		// with the body's place Neck. A head with the one place `PlayerHeadSkin` has no such place and is drawn whole.
		const AActor* const Owner = Body.GetOwner();
		if (USkeletalMeshComponent* const Head = Owner ? HeadOf(*Owner, Body) : nullptr)
		{
			HideSkinOn(*Head, Places, HeadSkinPlace);
		}
	}

	uint32 HiddenSkin(const USkeletalMeshComponent& Body)
	{
		uint32 Hidden = 0;
		ForEachSkinSection(Body, [&Hidden](const int32 Level, const int32, const int32, const int32 Place, const bool bHidden)
		{
			Hidden |= Level == 0 && bHidden ? 1u << Place : 0u;
		});
		return Hidden;
	}

	USkeletalMeshComponent* HeadOf(const AActor& Owner, const USkeletalMeshComponent& Body)
	{
		return PartOf(Owner, Body, HeadTag);
	}

	USkeletalMeshComponent* HairOf(const AActor& Owner, const USkeletalMeshComponent& Body)
	{
		USkeletalMeshComponent* const Hair = PartOf(Owner, Body, HairTag);
		return Hair && Hair->IsVisible() ? Hair : nullptr;
	}

	USkeletalMeshComponent* BeardOf(const AActor& Owner, const USkeletalMeshComponent& Body)
	{
		USkeletalMeshComponent* const Beard = PartOf(Owner, Body, BeardTag);
		return Beard && Beard->IsVisible() ? Beard : nullptr;
	}

	USkeletalMeshComponent* BrowsOf(const AActor& Owner, const USkeletalMeshComponent& Body)
	{
		USkeletalMeshComponent* const Found = PartOf(Owner, Body, BrowsTag);
		return Found && Found->IsVisible() ? Found : nullptr;
	}

	void HoldsInItsHands(USkeletalMeshComponent& Body, const bool bRight, const bool bLeft)
	{
		if (UCataclysmPlayerHandsAnimInstance* const Hands = Cast<UCataclysmPlayerHandsAnimInstance>(Body.GetPostProcessInstance()))
		{
			Hands->Holds(bRight, bLeft);
		}
	}

	void MovesWithBothHands(USkeletalMeshComponent& Body, const float Seconds)
	{
		if (UCataclysmPlayerHandsAnimInstance* const Hands = Cast<UCataclysmPlayerHandsAnimInstance>(Body.GetPostProcessInstance()))
		{
			Hands->HoldWithBothHandsFor(Seconds);
		}
	}

	void Stands(USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Asked)
	{
		if (UCataclysmPlayerHandsAnimInstance* const Hands = Cast<UCataclysmPlayerHandsAnimInstance>(Body.GetPostProcessInstance()))
		{
			const FCataclysmCharacterLook Look = Asked.Allowed();
			Hands->StandsAs(Look.IsWoman(), Look.Weight, Look.Muscle);
		}
	}

	bool ReadOff(const USkeletalMeshComponent& Body, bool& bOutWoman, float& OutWeight, float& OutMuscle)
	{
		const USkeletalMesh* const Asset = Body.GetSkeletalMeshAsset();
		const FString Package = Asset ? Asset->GetPackage()->GetName() : FString();
		const bool bWoman = Package == WomansBody;
		if (!bWoman && Package != MansBody)
		{
			return false;
		}
		bOutWoman = bWoman;
		// A SLIDER IS TWO WEIGHTS, of which one is nought (`CataclysmCharacterLook::MorphWeights`).
		OutWeight = Body.GetMorphTarget(CataclysmCharacterLook::WeightHighMorph) - Body.GetMorphTarget(CataclysmCharacterLook::WeightLowMorph);
		OutMuscle = Body.GetMorphTarget(CataclysmCharacterLook::MuscleHighMorph) - Body.GetMorphTarget(CataclysmCharacterLook::MuscleLowMorph);
		return true;
	}

	float ScaleOf(const USkeletalMeshComponent& Body)
	{
		const float Scale = static_cast<float>(Body.GetRelativeScale3D().Z);
		return Scale > UE_KINDA_SMALL_NUMBER ? Scale : 1.0f;
	}

	FTransform HeldAtItsOwnSize(const USkeletalMeshComponent& Body, const FTransform& Grip)
	{
		// THE BODY'S SCALE MULTIPLIES BOTH the thing's size and how far from the socket it hangs, so both are divided by it.
		const double By = 1.0 / ScaleOf(Body);
		FTransform Held = Grip;
		Held.SetTranslation(Grip.GetTranslation() * By);
		Held.SetScale3D(Grip.GetScale3D() * By);
		return Held;
	}

	void Dress(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Asked)
	{
		Dress(Owner, Body, Asked, FWorn());
	}

	void Dress(AActor& Owner, USkeletalMeshComponent& Body, const FCataclysmCharacterLook& Asked, const FWorn& Worn)
	{
		FCataclysmCharacterLook Look = Asked.Allowed();

		// THE BODY AND THE HEAD OF OUR OWN, where this machine has them: git ignores their files. A face whose files are not here is
		// the first face of its sex, in everything that goes by the face: head, skin and brows. Where no head is here at all, the
		// figure stays as it is, whole.
		if (HasOwnBodies())
		{
			Look.Face = FaceThatIsHere(Look);
			if (!Look.Face.IsNone() && PutOn(Owner, Body, Look))
			{
				Coloured(Owner, Body, Look);
				Clothed(Owner, Body, Look, Worn);
			}
		}

		// THE HEIGHT IS THE SIZE OF THE WHOLE FIGURE. The body's feet are its own origin, so they stay where they stood.
		const float Was = ScaleOf(Body);
		const float Now = Look.Scale();
		if (!FMath::IsNearlyEqual(Was, Now, 1.0e-6f))
		{
			Body.SetRelativeScale3D(FVector(Now));

			// WHAT A HAND HOLDS KEEPS ITS SIZE: it hung right for the size the body had, and now hangs right for this one.
			const double By = static_cast<double>(Was) / static_cast<double>(Now);
			TInlineComponentArray<UStaticMeshComponent*> Things(&Owner);
			for (UStaticMeshComponent* Thing : Things)
			{
				if (Thing && Thing->GetAttachParent() == &Body)
				{
					FTransform Held = Thing->GetRelativeTransform();
					Held.SetTranslation(Held.GetTranslation() * By);
					Held.SetScale3D(Held.GetScale3D() * By);
					Thing->SetRelativeTransform(Held);
				}
			}
		}

		// WEIGHT AND MUSCLE, on the body and on everything of the figure that follows it.
		SetSliders(Body, Look);
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Owner);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh != &Body && Mesh->IsAttachedTo(&Body))
			{
				SetSliders(*Mesh, Look);
			}
		}

		// HOW IT STANDS, where the body has hands of our own: the grey figure stands as its clips have it.
		Stands(Body, Look);

		// WHAT LIES OVER THE BODY LIES ON ITS OTHER MESHES, which may be others now: a head, hair or a piece put on or taken away.
		UCataclysmBodyLayers::FigureChanged(Body);
	}

	bool HasOwnBodies()
	{
		// ASKED OF THE DISK ONCE: a slider being dragged asks this with every move.
		static const bool bHas = FPackageName::DoesPackageExist(MansBody) && FPackageName::DoesPackageExist(WomansBody);
		return bHas;
	}
}
