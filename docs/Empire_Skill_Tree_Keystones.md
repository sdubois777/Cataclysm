# Empire Skill Tree Keystones

> **This file is commentary. `Empire_Development_Tree_Final.json` is the empire
> tree.** That file is the node graph the passive tree editor reads and writes,
> and it is what the game and the simulation are built against. This one is prose
> describing the same tree, and it is older and smaller: it was last edited on
> 2026-02-10 and the node graph on 2026-03-05, and it names 105 of the graph's 173
> nodes. Where the two disagree about a node, the graph is right. Issue #25.
>
> **Three entries were removed from this file on 2026-08-05** because the tree
> never had them. They were **Bounties** (a 10% chance for a dungeon to spawn a
> gold-dropping Elite), **Weightless Spoils** (+10 inventory slots) and **The 4
> Decision Nodes** (pick one Cataclysm type for 25% resistance). The project
> owner settled it on issue #260: this file is brainstorming written before the
> passive tree editor existed, so an idea here that is not in the graph was never
> built rather than lost from it. The three are recorded in full in
> `docs/DECISIONS.md` so the ideas survive, and one consequence of dropping
> Weightless Spoils is issue #308: nothing in the design grants inventory slots.
>
> Exported from Google Drive (Doc `1qhS-gsZvWEXgjefh4mrbrbezwyulD3L_dGwo_ybFgcM`)
> on 2026-08-02. As of that date the repository copy is the source of truth and is
> not synced back to Drive; treat the Drive original as historical. See
> `docs/README.md`.

### Tier 1: Foundations of the Empire

- **The Aegis of Hope:** Your Outposts have 50% increased defenses.
- **The Delver:** **-10%** of dungeon run time.
- **The Hoarder:** Magic Find is increased by **25%** and loot quantity by **100%**.

### Tier 2: The Edicts of Power

- **The Sentinel:** All of your cities gain **10%** damage reduction against the Cataclysm type with the most dungeons in that city.
- **The Collector's Decree:** Every dungeon has one more modifier, and its last boss drops twice as many items.
- **The Soul Forge:** When improving the level of an item, you have a **15%** chance to increase its level by **2** instead of 1, up to the maximum of 10.

### Tier 3: The Imperial Vanguard

- **The Warlord:** When you clear a dungeon, there is a **15%** chance to instantly remove another dungeon in the same city.
- **The Master Tinkerer:** When enchanting, you have a **5%** chance to hit a critical success, doubling the rolls of the enchantment and completing the craft instantly.
- **The Midas Touch:** All enemies drop 50% more gold.

### Tier 4: The Imperial Zenith

- **Imperial Prowess:** You can now take an additional keystone from any of the previous tiers.
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): one more option from the Tier 1 to Tier 3 milestones above, any not already picked. Not built yet.
- **The Last Stand:** When you enter a dungeon in a city that is within 7 days of falling, the time it takes to run that dungeon is reduced to **one day**.
- **The Flood Barrier:** Add 20 days to the surge timer. This applies to every surge.

## The Empire Development Tree: Final Design

The Empire Development Tree is a circular, four-branched skill tree that visually represents an empire expanding outwards from a central Pillar. The player invests points to progress through the tree, with each branch offering a unique path to victory.

The tree is divided into four distinct "pie slices," with each slice representing a core strategic path. The passives within each slice are tiered, radiating outwards from the center of the tree.

**The tiers are the run's tiers, since 2026-12-30.** The node graph draws circles at 280, 410 and 540 and labels the four rings TIER 1 to TIER 4. A node works only in a run whose difficulty tier has reached its ring (tier 4 and above open everything); below it the node sleeps: it keeps its points, can still be bought, and does nothing. The four milestones at the centre follow their text ("as you enter Tier N") and the four final capstones are of tier 4. A run saved before that day keeps the whole tree open until it is won. `docs/DECISIONS.md`, 2026-12-30.

**Seven nodes changed rings that day, and the tier headings below are older than that.** In the graph Tool Maintenance, Limited Knowledge, Architectural Synergy and Tax Collection stand in the third ring, Apprentice Smith in the second, and Heat Shielding and Forge Upgrades in the first. Where a heading below puts a node in another tier, the graph is right, as everywhere in this file. Every tree saved before that day has one free respec.

### The Four Branches

1. **Architect:** Focuses on city defense, population management, and the overall resilience of the empire.
2. **Explorer:** Focuses on dungeon speed, efficiency, and loot.
3. **Treasury:** Focuses on economy, gold drops, and generating resources.
4. **Artisan:** Focuses on all aspects of crafting, enchanting, and item modification.

### The Final Capstones

The final ability in each branch is a powerful capstone passive. These are not mutually exclusive; a player can acquire all four of them by investing enough points into each respective branch.

- **Architect: The Royal Engineer's Blessing** — For every city that has a defensive upgrade, all cities in your empire gain a **2%** passive defense bonus.
- **Explorer: The Cartographer's Blessing** — For every city that has an Explorer-based city upgrade, loot quantity and rarity are increased by 5%.
- **Treasury: The Golden Touch** — For every city that has an economic upgrade, all gold and crafting materials dropped from dungeons are increased by **10%**.
- **Artisan: The Alchemist's Transmutation** — Increase the stats of a crafted affix on an item by 1% per passive point allocated in the Artisan branch.

## Architect Quadrant

### Tier 1: Core Foundation

- **Foundation (Max 10 pts):** +5% city Defense per point.
- **Structural Integrity (Max 10 pts):** -3% Damage from dungeons per point.
- **Urban Planning (Max 10 pts):** +5% Base Outpost Population per point.
- **NOTABLE: Emergency Shelters:** +3 Days to Resolution Timers for Outposts.
- **NOTABLE: Scaffolding:** City upgrades cost 50% less gold, but take 2x longer to build.
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): city upgrades take 6, 12 or 24 days by their tier; this halves the price and doubles the days. Built (#2832).

### Tier 2: Expansion & Logistics

- **Masonry Techniques (Max 15 pts):** +10% max city defense for Bulwarks and Sanctuaries per point.
- **Urban Fortification (Max 15 pts):** -4% Damage from Surge Events per point.
- **Imperial Census (Max 10 pts):** +10% Base Population for Bulwarks per point.
- **NOTABLE: Public Works:** -20% Gold cost for all City Upgrades.
- **NOTABLE: Rapid Renovation:** -1 Day to city upgrade construction time (Min 1 day).
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): acts on the build times above, after Scaffolding's doubling. Built (#2832).

### Tier 3: The Adaptive Bulwark

- **Global Vigilance (Max 20 pts):** -2% Damage from all sources (Surges/Dungeons) per point.
- **Metropolitan Growth (Max 10 pts):** +15% Base City Population per point.
- **NOTABLE: Martial Law:** At <10% City Health, Dungeon Resolution Timer is extended by +5 Days.
- **NOTABLE: Imperial Decree:** +20% City Health, -10% to population.
- **NOTABLE: Scorched Earth:** You can "manually" destroy a city's upgrade to instantly reset a dungeon's resolution timer to its max value. (Sacrifice the wall to save the people.)

### Tier 4: The Imperial Rim

- **Bastion Spirit (Max 15 pts):** +1 Days to all dungeon Resolution Timers per point.
- **Sovereign's Might (Max 25 pts):** +2% Global Damage Reduction for all cities per point.
- **Manifest Destiny (Max 20 pts):** +2% Total Empire Population per point (Multiplicative).
- **NOTABLE: Imperial Command:** Cities can now have up to 5 upgrades.
- **NOTABLE: Beacon of Hope:** Cities within 2 rings of the Pillar have +50% Max Health.
- **NOTABLE: Last Stand Protocols:** Sanctuary defenses survive at 1 on first fatal dungeon resolution. (Resets every tier.)
- **NOTABLE: The Architect's Legacy:** Reclaiming a fallen city now restores it to **75%** of its original Population/Defense instead of 50%.
- **NOTABLE: The Mason's Guild:** Every 20 days, the Outpost or Bulwark with the lowest defense restores 20% of its Max Defense and 15% of its Max Population. This can target the same city multiple times.

## Treasury Quadrant

### Tier 1: The Merchant's Quarter

*Focus: Raw gold scaling and basic dungeon profit.*

- **Coinage (Max 10 pts):** +5% Gold found per point.
- **Master Trader (Max 10 pts):** +5% Gold gained when selling items in the Market per point.
- **War Funding (Max 10 pts):** -2% cost for the first upgrade in a city per point.
- **NOTABLE: Cleanup Crew:** When a dungeon is cleared, 10% of the Gold you *didn't* pick up off the ground is automatically sent to your stash.

### Tier 2: Urban Investment

*Focus: Scaling the city-gold relationship.*

- **Municipal Bonds (Max 15 pts):** -3% Gold cost for City Upgrades per point.
- **Global Credit (Max 5 pts):** Start a city upgrade even if short by up to 5% of the gold cost per point. Debt repaid from next gold drops.
- **NOTABLE: Commercial Hubs:** When running a dungeon in a city with a **Treasury Upgrade**, Gold drops are increased by 20%.
- **NOTABLE: Rapid Funding:** Pay 150% of upgrade cost to instantly complete it.
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): a Rush on each offer, at 150% of the price after every discount. Built (#2832).

### Tier 3: The High Chancellor's Office

*Focus: Spending gold to manipulate the clock and materials.*

- **Salvage Rights (Max 20 pts):** Gain 150 Gold for every "Floor" cleared in a dungeon upon completion.
- **Thrifty (Max 25 pts):** Items in the Market cost 1% less gold per point.
- **Wealth Interest (Max 10 pts):** Every 20 days, gain 0.5% interest on your total Gold Treasury, capped at 5,000 gold per tick.
- **NOTABLE: Bribery:** Once per "Surge" cycle, you can spend a large Gold fee to reset a single dungeon resolution timer back to its maximum value.
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): a map action; the fee is 20,000 gold at difficulty tier 1. Not built yet.
- **NOTABLE: Black Market:** A special tab appears in Market that allows you to buy high-tier Artisan materials directly for Gold.
- **NOTABLE: Reinvestment:** Every 25,000 Gold spent on City Upgrades grants a 1% permanent boost to your Empire XP modifier (Capped).
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): capped at 30%. Not built yet.

### Tier 4: The Sovereign's Vault

*Focus: The "Endgame" money-sinks and safety nets.*

- **Imperial Reserve (Max 25 pts):** +1% damage reduction for Outposts per 100,000 Gold in Treasury (multiplicative). 25% cap.
- **Golden Age (Max 25 pts):** +1% Total Empire Population per point (Wealth attracts people).
- **NOTABLE: Economic Bailout:** If a City's health hits 0, you can pay a massive Gold fee (that scales with your level) to prevent it from becoming a **Fallen City**. (Once per city per "Tier".)
  - Ruled 2026-11-21 (`docs/DECISIONS.md`): paid automatically; 50,000, 100,000 or 150,000 gold at difficulty tier 1 for an Outpost, a Bulwark or a Sanctuary, scaling with the difficulty tier rather than the level; once per city per run; the city keeps half its defence; never the Pillar. Not built yet.
- **NOTABLE: The Gilded Path:** +1% damage reduction for all cities per 50,000 Gold currently held (multiplicative). 20% cap.
- **NOTABLE: Stimulus Package:** If your Empire Population falls below 50% of its maximum possible value, Gold drops in dungeons are doubled until you reclaim a city.
- **NOTABLE: Pax Imperialis:** For every 1,000 surviving citizens in your Empire, you generate 5 Gold every 1 day.

## Explorer Quadrant

### Tier 1: The Scout

- **Pacing (Max 10 pts):** -1% of dungeon run time per point. Run time reductions add up, to half at most. A walk is whole days: each dungeon rolls once for the part of a day left over.
- **Eyes of the Empire (Max 10 pts):** +5% Magic Find per point.
- **NOTABLE: Fleet Footed:** -10% of dungeon run time.
- **NOTABLE: Marked Prey:** On every floor one Legendary enemy is marked on your map. It drops 2 more items.

### Tier 2: The Wayfinder

- **Bounty (Max 15 pts):** +5% Loot Quantity per point.
- **Lessons of War (Max 10 pts):** Enemies give +3% experience per point for each modifier they carry.
- **Crowded Halls (Max 10 pts):** +2% enemies on every floor per point. The Hollow's waves and the last boss stay as they are.
- **Gamble (Max 3 pts):** Every 20 days get one dungeon modifier reroll per point.
- **NOTABLE: Efficiency Premium:** +1% Loot Quantity for every 1% of run time removed (cap 50%).
- **NOTABLE: Quality over Quantity:** 25% fewer enemies on every floor. Each gives 60% more experience and loot. The Hollow's waves and the last boss stay as they are.
- **Architectural Insight (Max 10 pts):** Dungeons on a city give +1% Loot Quantity per point for each finished upgrade of that city.

### Tier 3: The Trailblazer

- **Architect of Greed (Max 20 pts):** Every dungeon is 2% of a tier stronger per point: higher power score, stronger enemies, more experience. Its enemies drop 3% more loot per point.
- **Hunting Grounds (Max 20 pts):** 2.5% of a dungeon's ordinary enemies per point become Elites, Legendaries or Heralds instead.
- **NOTABLE: Clean Sweep:** When 80% of a floor's enemies are dead, your map shows the rest. Kill them all and the floor drops a bonus item of Superb quality or better. In a Horde the last wave counts.
- **NOTABLE: Temporal Efficiency:** Every 5 points invested in the **Artisan** branch increases loot quantity by 10%.
- **NOTABLE: The High Roller:** One boss in three drops nothing. The other two drop twice as much.

### Tier 4: Master Explorer

- **Lords of the Deep (Max 25 pts):** Every floor has a 2% chance per point to end with a boss. Not in Quest dungeons or Hordes.
- **Manifest Wealth (Max 25 pts):** +3% Magic Find per floor cleared in the current dungeon.
- **NOTABLE: Surveyor's Map:** The stairs of every floor are on your map from the start.
- **DECISION NOTABLE: Auto-Seller:** Items hidden by your loot filter are automatically sold for 25% gold value **OR** **Auto-Shatter:** Items hidden by your loot filter are automatically converted into crafting materials upon drop. Infested items are left. The choice is made when Auto-Loot is bought and can be changed between dungeons (built 2026-12-30).
- **NOTABLE: One-Day Specialist:** If a dungeon's run time is reduced to half its floors in days, rounded up, all Explorer loot modifiers are doubled in that dungeon.
- **NOTABLE: Sovereign's Haste:** Gain 2% additional experience per point per active Cataclysm.

## Artisan Quadrant

### Tier 1: The Workshop Floor

- **Apprentice Smith (Max 10 pts):** 1% chance per point to upgrade a random affix to next tier when using the smith. If you don't know the next tier, this trigger learns it for you.
- **Scavenger (Max 10 pts):** Increases drop quantity of t3 and below crafting materials by 5% per point.
- **Material Conservation (Max 10 pts):** 2% chance per point to not consume t2 and below crafting materials.
- **NOTABLE: Apprentice Oversight:** Reduces the Gold cost of all Tier 1 and Tier 2 crafts by 20%.
- **NOTABLE: Limited Knowledge:** Reduces the CR gain during crafting by 10%.

### Tier 2: Guild Specialization

- **Industrial Speed (Max 5 pts):** -10% of Days required for any crafting project per point invested.
- **Refining Techniques (Max 15 pts):** +5% chance for a crafted item to roll with a "Higher Tier" base stat.
- **Salvage Protocol (Max 10 pts):** Dismantling items now yields 25% more crafting materials.
- **NOTABLE: Explorer Synergy:** Every 10 points in the **Explorer** branch increases the chance to "Double Craft" (get two items for the cost of one) by +2%.

### Tier 3: The Grand Manufactory

- **Master Craftsman (Max 10 pts):** -1 Day to crafting time per point.
- **Resource Management (Max 20 pts):** +1% chance per point to not consume **Rare** materials (Boss drops, Essence) when crafting.
- **Expanded Station (Jeweler, Max 3 pts):** Adds +1 Worker to the Jeweler station.
- **Expanded Station (Smith, Max 3 pts):** Adds +1 Worker to the Smith station.
- **Expanded Station (Enchantress, Max 3 pts):** Adds +1 Worker to the Enchantress station.
- **NOTABLE: Master's Touch:** 1% chance per 100 CR on an item to reset the CR to 0 when crafting.
- **NOTABLE: Architectural Synergy:** Every 10 points in the **Treasury** branch reduces crafting gold costs by 5%.
- **NOTABLE: Sovereign's Assembly:** Reduce total crafting time required by 50%.

### Tier 4: The Sovereign's Forge

- **Heat Shielding (Max 5 pts):** Reduces the CR gain of all crafting actions by an additional 5% per point.
- **Flawless Production (Max 25 pts):** +1% chance per point for a crafted item to become Exalted(all rolls to +50 of their max values).
- **Residue Protocols (Max 10 pts):** Ignore 5% of Cataclysmic Residue per point when crafting.
- **NOTABLE: The Hidden Stash:** 5% chance when a crafting project finishes to duplicate the item.
- **NOTABLE: Treasury Synergy:** For every 100,000 Gold spent on crafting, gain a permanent 1% discount on all future projects (Capped at 30%).
- **NOTABLE: Assembly Line:** You can now queue crafting projects. I.E. step 1: enchant an item, step 2: level the item etc.
