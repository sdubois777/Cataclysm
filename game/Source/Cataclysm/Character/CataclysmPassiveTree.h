// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmPassiveTree.generated.h"

struct FCataclysmPassiveNodeRow;
struct FCataclysmPassiveEffectRow;
struct FCataclysmEnchantmentEffectRow;
class UDataTable;

/**
 * One node a character has put points into.
 *
 * KEYED BY THE NODE'S ROW NAME in `game/Data/PassiveNodes.csv`, which is the
 * tree and the node identifier together -- `Masochist_basic_spine_005`. A node
 * identifier alone is unique only within its tree.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSpentNode
{
	GENERATED_BODY()

	// SaveGame ON EVERY FIELD, because this struct is reached from
	// UCataclysmCharacterSave and the save writer walks only properties carrying
	// that marker. Without it the record serialises an empty object, the fixture
	// and the record disagree, and a character's whole tree is silently lost on
	// every save. FCataclysmAttributePoints carries the same warning and it is
	// the same trap. Issue #50.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Cataclysm|Passives")
	FName Node;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Cataclysm|Passives")
	int32 Points = 0;

	/**
	 * Which of a capstone's three options was taken: 1, 2 or 3.
	 *
	 * ZERO FOR EVERYTHING ELSE AND FOR A CAPSTONE NOT YET DECIDED. Zero is not
	 * an option number, so it cannot be mistaken for one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Cataclysm|Passives")
	int32 ChosenOption = 0;
};

/**
 * Everything a character has spent its passive points on.
 *
 * AN ARRAY RATHER THAN A MAP, and that is about the save format rather than
 * about taste. Every container already on `UCataclysmCharacterSave` is an array,
 * the writer is known to handle them, and a map's serialisation is a shape
 * nothing in this project has tried. The lists are short -- a character can
 * touch one tree for each damage type, at most 148 nodes across the 441 of
 * 2026-09-24, and in practice far fewer -- so a linear search is not worth
 * avoiding.
 *
 * ONLY NODES THAT HOLD SOMETHING ARE IN IT. A node with no points has no entry
 * rather than an entry saying zero, so an untouched character's `Nodes` is empty.
 *
 * AND ONE EXTRA OPTION, `ExtraOptionNode` and `ExtraOption`, which only the empire
 * upgrade tree uses: Imperial Prowess's extra pick from an earlier tier's milestone
 * (issue #2741 slice 8). One pair, because the coordinating session ruled one extra
 * pick in total (J2, 2026-11-21). A class tree leaves it at None and 0.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmPassiveAllocation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Cataclysm|Passives")
	TArray<FCataclysmSpentNode> Nodes;

	/**
	 * The centre milestone that holds an extra option, and which of its options it is: 1, 2 or 3; None and 0 when no
	 * extra option is taken. Imperial Prowess's "pick an additional keystone from a previous tier" (the project owner,
	 * 2026-11-21), taken through `UCataclysmEmpireTree::ChooseExtraOption`. Saved on the account record's `EmpireTree`
	 * and on the character record's three allocations since issue #2741 slice 8; the empire tree's rules alone read it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Cataclysm|Passives")
	FName ExtraOptionNode;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Cataclysm|Passives")
	int32 ExtraOption = 0;

	/** How many points are spent altogether, across every tree. */
	int32 Total() const;

	/** How many sit in one node. Zero for a node with no entry. */
	int32 PointsIn(FName Node) const;

	/** Which capstone option was taken, or 0 for none. */
	int32 ChosenOptionIn(FName Node) const;

	/** Add to a node, creating its entry if it has none. */
	void Add(FName Node, int32 Points);

	/** Record which of a capstone's three options was taken. */
	void SetChosenOption(FName Node, int32 Option);

	/** The extra option taken on this node, or 0 when it holds none. */
	int32 ExtraOptionIn(FName Node) const { return ExtraOption > 0 && ExtraOptionNode == Node ? ExtraOption : 0; }

	/** Record the one extra option: this node's option 1, 2 or 3. */
	void SetExtraOption(FName Node, int32 Option)
	{
		ExtraOptionNode = Node;
		ExtraOption = Option;
	}

	/** Forget everything, so every point can be spent again: every node, every choice and the extra option. */
	void Clear()
	{
		Nodes.Reset();
		ExtraOptionNode = NAME_None;
		ExtraOption = 0;
	}
};

/**
 * The rules that decide where a passive point may go.
 *
 * WHY IT IS A SEPARATE CLASS FROM THE SCREEN, which is the reason
 * `UCataclysmCharacterCreation` is separate from its widget: the automation test
 * command in `tools/unreal_build.py` passes `-nullrhi`, so nothing that reaches
 * a screen can be watched by a test. Everything here is a static function over
 * plain values and a data table, so all of it is covered.
 *
 * THE FOUR RULES, ALL FROM `docs/Cataclysm_GDD_v2.md`:
 *
 *   a node holds at most its own MaxPoints
 *   an edge from A to B carrying `RequiredPoints: 6` means B is shut until A
 *     holds six. A node with several incoming edges opens when ANY of them is
 *     satisfied, because two edges into one node are two routes to it
 *   a keystone's edge asks for its parent in full -- "Keystones ... Require full
 *     investment in a parent node" -- which needs no rule of its own here,
 *     because the source files already set those edges to the parent's MaxPoints
 *   a capstone opens at 25, 50, 100 or 200 points spent in ITS OWN TREE, by
 *     total rather than by any path, and is one choice of three
 *
 * WHAT A SPENT POINT IS WORTH IS IN `game/Data/PassiveEffects.csv`, FOR 222 OF
 * THE 441 NODES, counted on 2026-09-24. `AccumulateInto` turns those into the
 * same three buckets a worn item's affixes produce. The rest say what they do only in a
 * sentence written for a player, and a character spending on one of them still
 * receives nothing: each needs machinery that does not exist -- threshold
 * clauses, timed conditional windows, and 76 keystones and capstone options that
 * are rule changes rather than modifiers. Issue #939 has the group-by-group
 * count and `tools/tests/test_passive_effects_match_the_node_text.py` pins how
 * many are authored today.
 *
 * A NODE MAY HAVE SEVERAL EFFECT ROWS AND ALL OF THEM APPLY, since issue #953.
 * One row per node was the shape until then, because the effect table's row name
 * was the node name, and it could not express a node granting two things at once
 * -- "+1% increased Maximum Health and +0.5% increased Armor", or the Masochist
 * starting node's three Fervour rates.
 *
 * AND A NODE THAT NAMES A REQUIRED TAG REACHES NOBODY, which is a separate gap
 * with a separate cause. `UCataclysmPlayerClassStats::ApplyTo` resolves every
 * stat with an empty tag container, so a scoped modifier is dropped before it
 * reaches the character. Issue #943, pinned by
 * `Cataclysm.Passives.ATagScopedNodeGrantsNothingYet`.
 */
UCLASS()
class CATACLYSM_API UCataclysmPassiveTree : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** How many options a capstone offers. Fixed by the design at three. */
	static constexpr int32 CapstoneOptions = 3;

	/** The `Kind` column's three values. */
	static const FString BasicKind;
	static const FString KeystoneKind;
	static const FString CapstoneKind;

	/** The generated node table, loaded once and kept. Null when missing. */
	static const UDataTable* LoadNodeTable();

	/** The generated edge table, the same way. */
	static const UDataTable* LoadEdgeTable();

	/** The generated effect table: what a node grants. Null when missing. A table `SetEffectTableForTests` set
	 *  wins while it is set. */
	static const UDataTable* LoadEffectTable();

	/**
	 * The effect table `LoadEffectTable` hands back while one is set, for a test that drives the real equipment
	 * refresh with rows of its own; null puts the generated table back. NOTHING IN PLAY CALLS IT, and a test that sets
	 * one puts it back before it ends.
	 *
	 * WHY IT EXISTS. The passive row port of 2026-11-24: the refresh loads the tables by path, and no authored row acts
	 * on an event yet, so without it the only way to show a node's action reaching the character would be to author
	 * one. Held weakly, so a table the test let go of is never handed back.
	 */
	static void SetEffectTableForTests(const UDataTable* Table);

	/** Every tree the node table names, in alphabetical order. */
	static TArray<FString> TreeNames(const UDataTable* NodeTable);

	/**
	 * Every node of one tree, in the order a screen should show them.
	 *
	 * SORTED BY WHERE THEY SIT ON THE AUTHORING TOOL'S CANVAS, top to bottom
	 * and then left to right, rather than by row name. The layout is a design
	 * decision -- which limb a node is on says as much as its words -- so
	 * reading down the list follows the tree rather than the alphabet.
	 */
	static TArray<FName> NodesIn(const UDataTable* NodeTable, const FString& Tree);

	/**
	 * Every dependency edge of one tree, as pairs of node row names.
	 *
	 * SORTED, LIKE `NodesIn`, so a screen drawing them puts them in the same
	 * order every time. A DataTable keeps its rows in a TMap and that order is
	 * an implementation detail.
	 *
	 * @return the source first and the target second, which is the direction
	 *         the requirement runs in: the target is shut until the source
	 *         holds enough points
	 */
	static TArray<TPair<FName, FName>> EdgesIn(const UDataTable* EdgeTable,
											   const FString& Tree);

	/** One node's row, or null. */
	static const FCataclysmPassiveNodeRow* FindNode(const UDataTable* NodeTable,
													FName Node);

	/**
	 * Forget every node the node table no longer has, which returns its points: a character's unspent points are the
	 * points it has earned less the allocation's total (`ACataclysmPlayerState::PassivePointsUnspent`), so there is no
	 * bank to add to. Forget an extra option held on such a node as well. Called as a saved character is loaded, in
	 * `FCataclysmSaveApply::CharacterInto`, as `UCataclysmEmpireTree::ReturnPointsOfRetiredNodes` is for the empire
	 * tree.
	 *
	 * WHY: the Shadow's Sidestep (`Shadow_keystone_d_kC`, a 10-point basic node despite its id) was removed in the
	 * owner's edit of the Shadow tree, built in the Shadow tree's slice S3 (2026-12-20). A saved allocation naming it
	 * kept its points spent and granting nothing (`AccumulateInto`), and the coordinating session ruled they are
	 * refunded on load, as the empire tree's are.
	 *
	 * NO TABLE, OR AN EMPTY ONE, NO CHANGE: against either every node would read as retired, and a player's whole
	 * allocation would be refunded on load.
	 *
	 * @return how many points were returned
	 */
	static int32 ReturnPointsOfRetiredNodes(const UDataTable* NodeTable, FCataclysmPassiveAllocation& Allocation);

	/** Which tree a node belongs to, or empty for a node that does not exist. */
	static FString TreeOf(const UDataTable* NodeTable, FName Node);

	/** How many points this allocation has put into one tree. */
	static int32 SpentInTree(const UDataTable* NodeTable,
							 const FCataclysmPassiveAllocation& Allocation,
							 const FString& Tree);

	/**
	 * Whether the paths leading to this node are open.
	 *
	 * TRUE FOR A NODE WITH NO INCOMING EDGE, which is how a tree is started:
	 * each of the six has exactly one such node and it is the one that unlocks
	 * the class's resource.
	 *
	 * TRUE FOR A CAPSTONE, which has no edges at all by design. Whether a
	 * capstone is open is a question about its threshold and is asked separately.
	 */
	static bool EdgesAllow(const UDataTable* NodeTable,
						   const UDataTable* EdgeTable,
						   const FCataclysmPassiveAllocation& Allocation,
						   FName Node);

	/**
	 * Why a point cannot go into this node, or empty when it can.
	 *
	 * A REASON RATHER THAN A BOOLEAN, so the screen and the console command say
	 * the same thing and a player learns which of the five refusals it was.
	 *
	 * @param PointsAvailable  what the character has earned altogether. The
	 *                         allocation says how many are already spent.
	 */
	static FString RefusalForSpending(const UDataTable* NodeTable,
									  const UDataTable* EdgeTable,
									  const FCataclysmPassiveAllocation& Allocation,
									  FName Node, int32 PointsAvailable);

	/**
	 * Put one point into a node.
	 *
	 * REFUSED WHOLE rather than clamped, with `OutReason` saying which refusal
	 * it was, for the reason `ACataclysmPlayerState::SpendAttributePoints`
	 * refuses: quietly doing nothing still reads as success.
	 */
	static bool Spend(const UDataTable* NodeTable, const UDataTable* EdgeTable,
					  FCataclysmPassiveAllocation& Allocation, FName Node,
					  int32 PointsAvailable, FString& OutReason);

	/** The three options a capstone offers, empty entries and all. */
	static TArray<FString> OptionNamesOf(const FCataclysmPassiveNodeRow& Row);

	/** What each of those three options does, empty entries and all. #1076. */
	static TArray<FString> OptionDescriptionsOf(
		const FCataclysmPassiveNodeRow& Row);

	/**
	 * What a player should be told about this node in ONE LINE. Issue #1078.
	 *
	 * THE NODE'S OWN WORDS FOR EVERY ORDINARY NODE, and for a capstone those
	 * words followed by the NAMES of its three options. Not what they do:
	 * `FullDescriptionOf` below is that, and it is seven lines.
	 *
	 * WHY LENGTH IS A CORRECTNESS QUESTION HERE AND NOT A MATTER OF TASTE. The
	 * screen draws the tree on the one child of its vertical box with a Fill
	 * size rule, so the panel gives up whatever height the labels below it take.
	 * A description that grows makes the panel shorter, and until issue #1078
	 * the graph kept the zoom it was fitted at and the part that no longer fit
	 * was clipped away, buttons and all. The refit that issue added means a long
	 * description no longer hides anything -- but it does shrink the whole tree
	 * while it is on screen, so what is shown by default is kept to one line.
	 *
	 * WITH AN EFFECT TABLE, A NODE OR AN OPTION WITH NO ROW IN IT IS MARKED (`MarkedNotBuiltYet`): the node's words,
	 * or the option's number and name. The War vow options' second slice, 2026-11-25. Without one, nothing is marked,
	 * which is what every caller before that slice asked for.
	 */
	static FString ShortDescriptionOf(const UDataTable* NodeTable, FName Node,
									  const UDataTable* EffectTable = nullptr);

	/**
	 * Everything a player reading this node should be told. Issue #1076.
	 *
	 * THE NODE'S OWN WORDS FOR EVERY ORDINARY NODE, which is what the screen
	 * showed before this existed.
	 *
	 * AND A CAPSTONE'S THREE OPTIONS WITH WHAT EACH ONE DOES, which it did not.
	 * Every capstone's own description is "Unlocks at N points spent. Choose
	 * one. The choice is permanent." -- it names no option and describes none,
	 * so the screen asked a player to make a permanent decision between three
	 * things it never described. The project owner reported on 2026-08-28 that
	 * you have to guess what they do.
	 *
	 * THE TEXT WAS ALREADY THERE AND UNREAD. `Option1Description` and its two
	 * siblings are on every capstone row of `game/Data/PassiveNodes.csv` and
	 * nothing in the interface read any of them.
	 *
	 * AN OPTION WITH NO NAME IS LEFT OUT RATHER THAN SHOWN BLANK. A capstone that
	 * names none at all -- the Saboteur's four until their options were written on
	 * 2026-11-25, issue #935 -- answers with the node's own description, which is
	 * honest: there is nothing else written.
	 *
	 * WITH AN EFFECT TABLE, A NODE OR AN OPTION WITH NO ROW IN IT IS MARKED, as `ShortDescriptionOf` marks it: an
	 * ordinary node's words, and an option's heading line.
	 */
	static FString FullDescriptionOf(const UDataTable* NodeTable, FName Node,
									 const UDataTable* EffectTable = nullptr);

	/**
	 * Whether the effect table holds a row for `Node`: for its `Option`, 1 to 3, on a capstone, and for the node's own
	 * points with 0. The War vow options' second slice, 2026-11-25. False for no table, which is why every caller
	 * asks only when it holds one: a table that failed to load must not mark every node.
	 *
	 * A NODE OR AN OPTION WITH NO ROW DOES NOTHING. Every effect a passive point has reaches the character through a
	 * row of this table -- `AccumulateInto` and `EnchantmentRowsFor` read nothing else, and no code reads a node by
	 * name -- so this is the whole answer to whether its words are built. A row that builds part of a sentence counts.
	 */
	static bool HasEffectRows(const UDataTable* EffectTable, FName Node, int32 Option = 0);

	/**
	 * `Name` followed by "(not built yet: it does nothing)", the words the floor modifier panel puts on a rule with no
	 * effect (`UCataclysmFloorModifierPanelLayout::NameLineFor`), so the game says it one way. The War vow options'
	 * second slice, 2026-11-25, accepted by the coordinating session: a player should not spend a point, or a
	 * permanent choice, on words that do nothing without being told.
	 */
	static FString MarkedNotBuiltYet(const FString& Name);

	/**
	 * Why one of a capstone's options cannot be taken, or empty when it can.
	 *
	 * A CAPSTONE OFFERING NONE, as the Saboteur's four did until 2026-11-25,
	 * refuses every option and the reason says so rather than reporting a bad
	 * option number. Issue #935.
	 */
	static FString RefusalForChoosingOption(const UDataTable* NodeTable,
											const FCataclysmPassiveAllocation& Allocation,
											FName Node, int32 Option);

	/** Take one of a capstone's three options. */
	static bool ChooseOption(const UDataTable* NodeTable,
							 FCataclysmPassiveAllocation& Allocation,
							 FName Node, int32 Option, FString& OutReason);

	/**
	 * Whether this node is a capstone that has opened and is waiting to be told
	 * which of its three options to take.
	 *
	 * WHY IT IS A QUESTION OF ITS OWN. Issue #1064. A capstone in this state
	 * cannot take a point -- `RefusalForSpending` says "Choose one of The First
	 * Vow's three options first" -- and everything that decides what a player
	 * may do asked only that. So the passive tree screen drew a capstone that
	 * had just opened as locked, and the one console command that lists what is
	 * open left it out. The project owner spent thirty points, crossed the first
	 * capstone's threshold of twenty-five, and nothing anywhere said a decision
	 * was waiting.
	 *
	 * IT IS THE SAME QUESTION IN BOTH PLACES, which is why it lives here rather
	 * than being written twice. The screen uses it to make the node clickable
	 * and to show the three names; the console listing uses it to name the
	 * capstone and say what it needs.
	 *
	 * FALSE FOR A CAPSTONE THAT OFFERS NO OPTIONS, as the Saboteur's four did
	 * until 2026-11-25. Issue #935. Announcing a decision that was never written
	 * would be worse than saying nothing.
	 *
	 * IT SAYS NOTHING ABOUT WHETHER A POINT IS SPARE. A capstone costs one point
	 * of its own on top of its threshold, and a player who has spent everything
	 * still has the decision to make and should still be told so. The refusal
	 * for spending is where "no points left" belongs.
	 */
	static bool AwaitsAnOptionChoice(
		const UDataTable* NodeTable,
		const FCataclysmPassiveAllocation& Allocation, FName Node);

	/** What a screen prints on one node: its points, its cap and its state. */
	static FString DescribeNode(const UDataTable* NodeTable,
								const UDataTable* EdgeTable,
								const FCataclysmPassiveAllocation& Allocation,
								FName Node, int32 PointsAvailable);

	//~ Which trees a character can reach, and what happens when it cannot.

	/**
	 * Whether a character carrying these damage types can spend in this tree.
	 *
	 * A TREE IS NAMED AFTER ITS CLASS, and a damage type unlocks its three
	 * classes: `docs/Cataclysm_GDD_v2.md` says "Each damage type unlocks three
	 * class passive trees" and "Players can spec into one class per damage type
	 * available on their weapon". So `Masochist` is reachable exactly when the
	 * character carries Demonic, and the three War trees when it carries War.
	 * `UCataclysmCharacterCreation::ClassesFor` is the one list of which classes
	 * belong to which damage type, and this asks it rather than holding a second.
	 */
	static bool TreeIsReachable(const FString& Tree,
								const TArray<FName>& DamageTypes);

	/**
	 * The class this allocation has chosen for one damage type, or empty.
	 *
	 * ONE CLASS PER DAMAGE TYPE. Issue #2064; the project owner decided it on
	 * 2026-09-24, and the design already said it: "Players can spec into one
	 * class per damage type available on their weapon." The first point spent
	 * in any of a damage type's three trees chooses that class.
	 *
	 * READ FROM THE ALLOCATION, NOT STORED BESIDE IT. The chosen class is the
	 * one of the three trees holding points, so there is nothing to keep in step.
	 * Points stay spent when the weapon that unlocked a tree comes off, so the
	 * choice stays with them. Emptying the tree is what frees it.
	 *
	 * THE FIRST IN THE ALLOCATION'S ORDER if more than one holds points, which
	 * only an allocation written without this check can do. `Add` appends a node
	 * the first time it is bought, so that is the tree the first point went into.
	 */
	static FString ClassChosenFor(const UDataTable* NodeTable,
								  const FCataclysmPassiveAllocation& Allocation,
								  FName DamageType);

	/**
	 * Why a point may not go into this tree because its damage type's class is
	 * another one, or empty when nothing refuses it.
	 *
	 * Asked for each carried damage type whose three classes include the tree.
	 * The sentence names the class chosen and says how to change it, and says
	 * nothing about the Trainer, which is not built (issue #48).
	 */
	static FString RefusalForClassChoice(const UDataTable* NodeTable,
										 const FCataclysmPassiveAllocation& Allocation,
										 const FString& Tree,
										 const TArray<FName>& DamageTypes);

	/**
	 * The tree the passive screen opens on: the first reachable tree that is the class chosen for one of these damage
	 * types (the one holding points), or else the first reachable tree, or else the first tree holding points; empty
	 * when there is none of those, so the screen lists nothing and says why.
	 *
	 * NOT THE FIRST TREE OF ALL ANY MORE, since 2026-11-28 (issue #2984): the screen lists only the trees
	 * `ListedTrees` names, and the tree it opens on must be one of them.
	 *
	 * THE CHOSEN CLASS FIRST since 2026-11-26. The trees are sorted by name, so a Soul Collector opened on the
	 * Necromancer tree, whose starting node is also called "Fervour" and held 0 of 1: the owner read it as the point
	 * they had just spent being lost.
	 */
	static FString TreeToOpenOn(const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
								const TArray<FName>& DamageTypes);

	/** Every tree in the table those damage types reach, in the table's order. */
	static TArray<FString> ReachableTrees(const UDataTable* NodeTable,
										  const TArray<FName>& DamageTypes);

	/**
	 * The trees the passive screen lists, in the table's order. The project owner, 2026-11-28 (issue #2984), chosen from
	 * three options: a tree is listed when its damage type is on a worn weapon (all three classes of that type, the two
	 * not chosen greyed by the screen), or when it holds points, even after the weapon that opened it came off. Every
	 * other tree is not listed.
	 *
	 * `WornDamageTypes` IS WHAT THE WORN WEAPONS CARRY, AND EMPTY WITH NONE WORN: not `CarriedDamageTypes`, which falls
	 * back to the creation type with nothing worn. `ACataclysmPlayerState::WornWeaponDamageTypes` gives it.
	 */
	static TArray<FString> ListedTrees(const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
									   const TArray<FName>& WornDamageTypes);

	/**
	 * Whether a tree a character has invested in is currently doing anything.
	 *
	 * THE PROJECT OWNER DECIDED THIS ON 2026-08-25 and `docs/DECISIONS.md`
	 * carries it with the sources. Taking off the weapon that unlocked a tree
	 * does NOT refund the points spent in it. They stay spent and everything the
	 * tree grants stops applying, until an equipped weapon carries its damage
	 * type again.
	 *
	 * THE ALTERNATIVE WAS REJECTED FOR A REASON. Refunding on unequip -- which
	 * is what Path of Exile 1 does when a cluster jewel is unsocketed -- would
	 * make a weapon swap an unlimited free respec, and this design already sells
	 * a class passive respec at the Trainer for a cost in days.
	 *
	 * THERE IS SOMETHING TO SWITCH OFF SINCE 2026-08-25. `AccumulateInto` asks
	 * this per tree and skips a dormant one, so the 26 nodes that carry an
	 * authored effect stop granting it the moment no equipped weapon reaches
	 * their tree. The points stay spent; only what they grant goes away.
	 */
	static bool TreeIsActive(const FString& Tree, const TArray<FName>& DamageTypes)
	{
		return TreeIsReachable(Tree, DamageTypes);
	}

	//~ What the spent points are worth.

	/**
	 * Every effect row in the table, grouped by the node it is about.
	 *
	 * WHY A LOOKUP BY ROW NAME NO LONGER ANSWERS THE QUESTION. Until issue #953
	 * the effect table's row name WAS the node name, so one `FindRow` did it.
	 * The row name is now the node with `#1`, `#2` and so on after it, because a
	 * node may grant several stats, and which node a row belongs to lives in the
	 * row's own `Node` field.
	 *
	 * BUILT ONCE AND HANDED BACK, so a caller walking a whole allocation reads
	 * the table once rather than once per spent node.
	 */
	static TMap<FName, TArray<const struct FCataclysmPassiveEffectRow*>>
		EffectsByNode(const UDataTable* EffectTable);

	/** What one node grants, in the order the sheet lists it. Empty for a node
	 *  nobody has authored, which is most of them. */
	static TArray<const struct FCataclysmPassiveEffectRow*> EffectsFor(
		const UDataTable* EffectTable, FName Node);

	/**
	 * Add what a character's spent passive points grant to its running totals.
	 *
	 * WHERE AN AFFIX JOINS, AND THE SAME SHAPE.
	 * `UCataclysmItemModifiers::AccumulateInto` does exactly this for a worn
	 * item, and `UCataclysmPlayerClassStats::ApplyTo` runs the result. A passive
	 * node is another authored source of the same three buckets, so it needed no
	 * new machinery in the pipeline at all.
	 *
	 * A DORMANT TREE CONTRIBUTES NOTHING, which is the project owner's decision
	 * of 2026-08-25 doing its work. Points spent in a tree no equipped weapon
	 * reaches stay spent and are skipped here, so the character loses what the
	 * tree granted and keeps the points.
	 *
	 * TIMES THE POINTS IN THE NODE. Every authored value is per point, which is
	 * what every description that has one says.
	 *
	 * MOST NODES ADD NOTHING BECAUSE MOST NODES HAVE NO ROW. A minority of the
	 * 293 do. Issue #939 measures that gap and says what each of the remaining
	 * groups would need. A node with no row is skipped silently, which is
	 * correct: it is not a fault, it is a node whose numbers nobody has authored.
	 *
	 * A NODE WITH SEVERAL ROWS ADDS ALL OF THEM. Issue #953.
	 *
	 * @param DamageTypes  what the character's equipped weapons carry. An empty
	 *                     array reaches no tree at all, so nothing is added.
	 * @return how many modifiers were added, so a caller can tell "nothing
	 *         applied" from "nothing was spent". A node granting two stats
	 *         counts twice, because it added two modifiers
	 */
	static int32 AccumulateInto(TMap<FName, TArray<FCataclysmStatModifier>>& Totals,
								const FCataclysmPassiveAllocation& Allocation,
								const UDataTable* NodeTable,
								const UDataTable* EffectTable,
								const TArray<FName>& DamageTypes);

	/** The same, as a fresh map. For a caller that has no running totals. */
	static TMap<FName, TArray<FCataclysmStatModifier>> ModifiersFor(
		const FCataclysmPassiveAllocation& Allocation,
		const UDataTable* NodeTable, const UDataTable* EffectTable,
		const TArray<FName>& DamageTypes);

	//~ The passive row port of 2026-11-24 (`plan_death_and_war.md`, slice B28).

	/**
	 * Whether a passive row is built as an enchantment row rather than read by `AccumulateInto`.
	 *
	 * A ROW THAT MOVES SOMETHING WHEN AN EVENT HAPPENS, OR WHOSE SIZE IS A COUNT AN EVENT GRANTS: a row stating
	 * `Action`, or scaled by `own_stacks` or `consecutive_hits`. Both need an action the character fires on its event,
	 * and the code that makes one from a row is `UCataclysmItemModifiers::AccumulateEnchantmentsInto`'s; the stat half
	 * of an own-stack row must be made there too, so its stack key and its grant's are one key. The generator's
	 * `SCALES_AN_ACTION_GRANTS` names the same two scales.
	 */
	static bool IsBuiltAsAnEnchantmentRow(const FCataclysmPassiveEffectRow& Effect);

	/**
	 * How many times a row's `ValuePerPoint` is paid at this many points in its node.
	 *
	 * THE THREE RULES IN ONE PLACE, so the stat rows and the enchantment-row copies cannot pay differently:
	 *   - no `MinPoints`: once per point, every point (the rule every row followed before issue #1755);
	 *   - `MinPoints` and no `PerPointFrom`: nothing below the threshold, then once (issue #1755);
	 *   - `MinPoints` and `PerPointFrom` N: nothing below the threshold, then once for every point from the Nth on
	 *     (the passive row port of 2026-11-24).
	 * Never below nought.
	 */
	static int32 PointsPaid(const FCataclysmPassiveEffectRow& Effect, int32 Points);

	/**
	 * The name a passive row carries when it is copied into an enchantment row: `Passive_` and its node, and
	 * `_Option` and the option for a capstone option's row.
	 *
	 * EVERY KEY THE BUILDER KEEPS IS MADE FROM IT -- a row's trigger cooldown, its own stacks, a next-use charge, an
	 * every-Nth count -- so it is the node and the option and never the row: two rows of one node share an own stack
	 * the way two rows of one enchantment do, and the generator refuses two action rows of one node, option, action
	 * and event, which would share a cooldown. THE SAME NAME AT EVERY REFRESH, so a stack held survives the refresh
	 * that the next item swap makes (`SetPoolActions` forgets a stack only when no action carries its key).
	 *
	 * NO ENCHANTMENT CAN BE CALLED THIS. An enchantment's row name keeps letters, digits and underscores and begins
	 * `Positive_` or `Negative_`.
	 */
	static FString EnchantmentNameFor(FName Node, int32 Option);

	/**
	 * What a player calls the node, or the chosen option, that `EnchantmentName` was made from: `EnchantmentNameFor` read
	 * back, an action row's `_From` and `_Row` endings left off. Empty for a name no passive row makes. For the character
	 * sheet's stat text, 2026-12-21.
	 */
	static FString PlayerNameFor(FName EnchantmentName, const UDataTable* NodeTable);

	/**
	 * The start of every passive row's enchantment name, `Passive_`, and so of its action rows' trigger keys. No
	 * enchantment begins so (see above). Read to tell a passive node's row from an item's: the overkill explosion's
	 * radius, the Death trees' slice C4c1 (2026-11-25).
	 */
	static const TCHAR* PassiveEnchantmentPrefix;

	/**
	 * The passive rows `IsBuiltAsAnEnchantmentRow` names, for the nodes this allocation holds, each copied into an
	 * enchantment row for `UCataclysmItemModifiers::AccumulateEnchantmentsInto`.
	 *
	 * THE SAME CHOICES `AccumulateInto` MAKES, in the same order: a node the table no longer has, a tree no worn
	 * weapon reaches, an option not taken and a threshold not reached each grant nothing. The value is
	 * `ValuePerPoint` times `PointsPaid`, written as both ends of the copy's range, so any roll gives it.
	 *
	 * RETURNED RATHER THAN BUILT HERE, so the builder stays the only code that turns a row into an action, and a test
	 * can read what the tree hands over.
	 *
	 * @param OutKillChainStackKeys  when given, receives the own-stack key (`UCataclysmItemModifiers::OwnStackKeyFor`)
	 *        of each copied row whose `StackSecondsFrom` names `kill_chain_seconds`: the stacks Unbroken Chain
	 *        lengthens (the Soul Collector tree's slice 5, 2026-12-20).
	 */
	static TArray<FCataclysmEnchantmentEffectRow> EnchantmentRowsFor(
		const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable,
		const UDataTable* EffectTable, const TArray<FName>& DamageTypes,
		TArray<FName>* OutKillChainStackKeys = nullptr);

	/**
	 * The name of the node, or of the capstone option, whose counted stat row for `Stat` is the largest this
	 * allocation holds, with that row's value in `OutValue`. Empty, and `OutValue` 0, when no counted row writes it.
	 * Issue #3035: the shield bar's pop-up names where the overleech cap comes from.
	 *
	 * THE ROWS `AccumulateInto` MAKES MODIFIERS OF, chosen the same way: a node the table no longer has, a tree no worn
	 * weapon reaches, an option not taken and a threshold not reached count nothing, and a row built as an
	 * enchantment row is not a stat row here. The value is `ValuePerPoint` times `PointsPaid`.
	 *
	 * THE LARGEST AND NOT THE SUM, because a stat read with `LargestOfItsRows` grants its largest row. A caller that
	 * reads a stat summed must not use this.
	 *
	 * AN OPTION ROW IS NAMED BY ITS OPTION ("Eternal Hunger"), any other by its node ("Open Wounds"); an option with no
	 * name falls back to its node's. Two rows of the same value: the first counted keeps it.
	 */
	static FString LargestRowSourceFor(
		const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable,
		const UDataTable* EffectTable, const TArray<FName>& DamageTypes, const FString& Stat, float& OutValue);

	//~ More points spent than earned. Ruled 2026-10-09.

	/**
	 * The allocation with enough points left out that its total is at most
	 * `PointsEarned`. A copy: the allocation handed in is not changed.
	 *
	 * WHEN THIS APPLIES. Worn gear can grant class points
	 * (`UCataclysmPassivePoints::GrantedByWornRows`). When that gear comes off
	 * the points it paid for stay spent, and the character has more spent than
	 * earned. The owner, 2026-10-09, accepted that the points stay spent and add
	 * nothing. This function says which points those are, and
	 * `UCataclysmEquipmentComponent::RefreshAttributes` hands its answer to
	 * `AccumulateInto` in place of the real allocation.
	 *
	 * THE LAST NODE FIRST TOUCHED GIVES UP ITS POINTS FIRST (P1). Not the last
	 * point spent: the game records no order of spending. `Nodes` is in the
	 * order in which each node got its FIRST point, because
	 * `FCataclysmPassiveAllocation::Add` appends an entry only for a node's
	 * first point and raises the count of an entry that exists. The excess is
	 * taken from the end of that array, node by node, each node giving up as
	 * many of its points as the excess still needs.
	 *
	 * A NODE THAT GIVES UP EVERY POINT IS LEFT OUT OF THE COPY, and a capstone's
	 * chosen option goes with its entry, so the copy grants nothing for it (P4).
	 * The real allocation still holds the point and the choice.
	 *
	 * AN ALLOCATION WITH NO EXCESS COMES BACK UNCHANGED, entry for entry.
	 *
	 * NOTHING MAY WRITE THE ANSWER BACK onto a character (P5). The points stay
	 * spent, and wearing the gear again gives everything back with no other act.
	 *
	 * IT DOES NOT ASK WHETHER WHAT IS LEFT IS STILL A LEGAL TREE. A node may keep
	 * its points while the node that opened it has given up some of its own.
	 * `AccumulateInto` does not ask that either: it grants for the points held.
	 */
	static FCataclysmPassiveAllocation ReducedToPointsEarned(
		const FCataclysmPassiveAllocation& Allocation, int32 PointsEarned);

	/** How many spent points add nothing: the total spent less the points
	 *  earned, and never below nought. */
	static int32 PointsAddingNothing(const FCataclysmPassiveAllocation& Allocation,
									 int32 PointsEarned);

	/**
	 * How many of one node's points add nothing: what it holds less what
	 * `ReducedToPointsEarned` leaves it. Nought for a node with no entry.
	 *
	 * WHAT THE SCREEN MARKS A NODE BY (P6). `DescribeNode` puts the count on the
	 * node's line and `UCataclysmPassiveTreeWidget` puts it on the node's label.
	 */
	static int32 PointsAddingNothingIn(const FCataclysmPassiveAllocation& Allocation,
									   int32 PointsEarned, FName Node);

	/**
	 * The line at the top of the passive tree screen: points unspent, points
	 * earned and the budget; and, when more are spent than earned, how many
	 * spent points add nothing and why (P6).
	 *
	 * HERE AND NOT IN THE WIDGET so that a test with no screen reads the same
	 * words a player does. `UCataclysmPassiveTreeWidget::PointsText` calls it.
	 *
	 * UNSPENT IS NEVER PRINTED BELOW NOUGHT. An overspent character has nothing
	 * to spend, and the second half of the line gives the figure.
	 */
	static FString DescribePoints(const FCataclysmPassiveAllocation& Allocation,
								  int32 PointsEarned);
};
