# Mission 18: Ural

**Country**: Ural (`#CNTRY_18`)

**Map ID**: Map 38 (`map38.dat`)

**Map Tile Bounding Box**: Tile X [30 – 96], Tile Y [11 – 68]

**Total Entities**: 74 Active Peds (4 Player Agents, 8 Key/Scripted NPCs, 62 Generic Civilians), 0 Vehicles, 0 Weapons.

---

## 1. Briefing Summary

CLEAN SWEEP.

COMBAT SWEEP.

AN ENEMY SYNDICATE HAS BEEN EXPERIENCING PROBLEMS WITH THE POPULATION OF A NEARBY CITY. THIS IS MAINLY DUE TO SUBVERSIVE TECHNIQUES FROM OUR ESPIONAGE DEPARTMENT.

AS A RESULT OF THIS THE ENEMY SYNDICATE HAS PULLED OUT MOST OF ITS FORCES FROM THE SURROUNDING AREA AND THE CITY HAS FALLEN OPEN FOR US TO TAKE.

YOUR SQUAD IS TO CONDUCT A RECONNAISSANCE SWEEP OF THE AREA TO CLEAR OUT ANY ENEMY SYNDICATE AGENTS REMAINING INSIDE CITY LIMITS BEFORE RETURNING TO THE PICK UP POINT.

**SYNDICATE UPDATE:**

THE ENEMY SQUAD IS SERIOUSLY UNDER STRENGTH AND POORLY EQUIPPED. THE POLICE FORCE IS ALMOST NON EXISTENT AND SHOULDNT PROVIDE ANY MORE PROBLEM FOR YOU THAN IT DOES FOR THEM.

**TACTICS:**

SMALL ARMS WITH AUTOMATICS FOR SUPPORT ARE ALL THAT ARE REALLY NEEDED FOR THIS MISSION. A SQUAD OF TWO AGENTS COULD COVER THE CITY IN ALMOST NO TIME AT ALL. EITHER KEEP BOTH AGENTS TIGHT TO EACH OTHER AND CONCENTRATE FIREPOWER ON INDIVIDUAL TARGETS OR DRAG ONE AGENT FURTHER BEHIND WITH LONGER RANGED EQUIPMENT TO PROVIDE COVER FOR THE FIRST.

---

## 2. Mission Objectives

### Objective #1: Combat Sweep (Eliminate All Enemy Agents)

* **Type**: Combat Sweep (Eliminate All Enemy Agents)
* **Target**: None
* **Status**: Inactive / Pending (`0`)

### Objective #2: Evacuate to Extraction Zone

* **Type**: Evacuate to Extraction Zone
* **Target**: Extraction Zone at Tile (49, 24, 7)
* **Status**: Inactive / Pending (`0`)

---

## 3. Player Agents Deployment

| Agent Slot | Ped Index | Spawn Tile (X, Y, Z) | Location Status | Initial Health |
| :--- | :--- | :--- | :--- | :--- |
| Agent #1 | Ped #0 | (50, 21, 7) | On Map | 16 HP |
| Agent #2 | Ped #1 | (49, 21, 7) | On Map | 16 HP |
| Agent #3 | Ped #2 | (49, 22, 7) | On Map | 16 HP |
| Agent #4 | Ped #3 | (50, 21, 7) | On Map | 16 HP |

---

## 4. Key & Non-Generic NPCs

| Ped Index | Type | Health | Spawn Tile (X, Y, Z) | Assigned Vehicle | Initial State & Weapons | Scripted Actions / AI |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Ped #8 | Enemy Agent (Faction 1: Blue) | 16 HP | (79, 42, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #9 | Enemy Agent (Faction 1: Blue) | 16 HP | (83, 32, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #10 | Enemy Agent (Faction 1: Blue) | 16 HP | (99, 42, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #11 | Enemy Agent (Faction 1: Blue) | 16 HP | (99, 41, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #12 | Enemy Agent (Faction 1: Blue) | 16 HP | (100, 13, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #13 | Enemy Agent (Faction 1: Blue) | 16 HP | (101, 13, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #14 | Enemy Agent (Faction 1: Blue) | 16 HP | (63, 57, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |
| Ped #15 | Enemy Agent (Faction 1: Blue) | 16 HP | (64, 57, 0) | None | Stationary Sentry (Header Loadout: Uzi) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Timed=10) |

* **Note on Enemy Agent Loadouts & Behavior**: Enemy syndicate agents in header-controlled squads (`1 .. num_squads - 1`, up to `peds_per_squad` per squad) receive their primary weapon, cyberware tier, and optional Time Bomb or Persuadertron from **Global Faction Properties** (Section 5.1). Agents outside those slots retain their static level-data inventory with no automatic Pistol fallback. Enemy agents do not use scenario waypoint scripts; ambient movement follows their idle state (Stationary Sentry vs. Wandering Patrol), while combat mobilization is governed by their Faction AI Tactics FSM (Section 5).

---

## 5. Enemy Faction Properties

### 5.1 Global Faction Properties

| Property | Value | Raw Field |
| :--- | :--- | :--- |
| **Active Corporate Squads** | 2 total (Player + 1 rival squad(s)) | `num_squads = 2` |
| **Agents per Squad** | 8 | `peds_per_squad = 8` |
| **Enemy Cyberware** | Tier 0: Unaugmented (No Cyberware) | `cyber_tier = 0` |
| **Enemy Weapon** | Uzi | `wpn = 5` |
| **Equip Time Bomb** | No | `has_time_bomb = 0` |
| **Equip Persuadertron** | No | `has_persuadertron = 0` |
| **AI Eval Cadence** | 20 ticks (~1.92s/step) | `ai_tick_interval = 20` |
| **Enemy Targets** | Player, Police, Guards, Civilians, Criminals (`0x73`) | `enemy_target_mask = 0x73` |
| **Default Fallback (`Tactic #0`)** | Wait / Proximity Trigger (Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles) | `mode = 7, faction_id = 255, param1 = 10` |

### 5.2 Faction-Specific Properties (Execution Chains)

#### Faction 1 (Blue Syndicate) (8 agent(s): Peds #8–#15)

* **Idle Movement State**: 8 Stationary Sentry
* **Loadout Scope**: Header-Controlled Squad (first 8 agent(s) receive Section 5.1 loadout)
* **Initial Runtime Assignment**: Tactic #1 *(Wildcard (Generic Pool - Sequential Claim))*
* **Configured Chains**: None (inherits `Wildcard (Generic Pool - Sequential Claim)`: **Tactic #1 — Wait / Proximity Trigger**: Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles)

#### Wildcard (Global / All Hostile Factions) (Shared Pool)

* **Chain 1** (starts at Tactic `#1`):
  1. **[Tactic #1] Wait / Proximity Trigger** — Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles → *Falls back to Tactic #0 (Wait / Proximity Trigger (Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles))*
* **Chain 2** (starts at Tactic `#2`):
  1. **[Tactic #2] Wait / Proximity Trigger** — Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles
  2. **[Tactic #3] Eliminate Faction** — Target: Player Squad → *Falls back to Tactic #0 (Wait / Proximity Trigger (Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles))*

### 5.3 Raw AI Tactics Pool (Slots 0–127)

| Slot | Chain Role | Faction Owner | Tactic Type | Parameters & Target Details | Next | Flags |
| :---: | :--- | :--- | :--- | :--- | :---: | :--- |
| #0 | Global Fallback (Slot 0) | Wildcard (Global) | Wait / Proximity Trigger | Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles | Tactic #1 | Active |
| #1 | Chain Root | Wildcard (Global) | Wait / Proximity Trigger | Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles | Tactic #0 (Fallback) | Active |
| #2 | Chain Root | Wildcard (Global) | Wait / Proximity Trigger | Timed + Proximity — Timer = 10 (~19.2s at Eval Cadence 20) or all living player agents within 15 tiles | Tactic #3 | Active |
| #3 | Child (after #2) | Wildcard (Global) | Eliminate Faction | Target: Player Squad | Tactic #0 (Fallback) | Active |

* **Resolution Note**: Squads `1..7` sequentially claim unclaimed explicit (`1..7`) then Wildcard (`255`) chain roots in slots `1..127` (skipping self-targeted Eliminate Faction roots), advance through incomplete root chains while grouped, and fall back to `Tactic #0` when no slot `1..127` chain applies or a chain completes.

---

## 6. Detailed Scripted Actions & Paths (Non-Agent NPCs & Vehicles)

No scripted waypoint paths defined for non-agent NPCs or vehicles in this mission.

---

## 7. Significant Objects

### 7.1 Key Vehicles

No vehicles placed in map level.


### 7.2 Key Weapons & Inventory Pickups

Total Ground Pickups: 0 | Total Inventory Items: 0


---

## 8. Level Logic & Exceptions

* **Grid Tile Index Alignment**: All tile coordinates $(X, Y, Z)$ are normalized to 0-indexed map tile grid coordinates to align 1:1 with in-game debug displays.

* **Reserved Ped Slots 4–7**: Ped slots 4 through 7 are reserved for persuaded agents during gameplay and are excluded from initial level entity spawning.

* **Scenario Script Command Support**: Executed scenario steps cover Walk / Drive (`1`), Enter Vehicle (`2`), Timed Pause (`5`, `ticks * 100ms` or `5,000ms` default), Leave Vehicle (`6`), Target Escape (`7`), Proximity Ambush Trigger (`8`, 6-tile radius), Loop / Reset (`9`), and Train Station Stop (`10`, `10,000ms` dwell). Scripted NPCs ignore ambient gunfire panic, but bail out and abandon their script if their vehicle is damaged or carjacked.

* **Enemy Agent Tactical AI**: Enemy syndicate operatives do not use waypoint routes; combat activation, target selection, and cross-faction warfare are governed by Section 5's AI Tactics FSM (`AITacticsBlock`).

Follows standard data-driven level loading.

---

## 9. Gameplay & Tactical Considerations

* **Squad Positioning**: Spawn squad members at Tile (50, 21, 0) and establish perimeter control.
* **Enemy Composition**: 8 enemy syndicate agents across 1 active faction(s) plus 0 key/scripted non-agent NPCs (police, guards, scripted targets).
* **Evacuation Protocol**: Assemble squad and target peds at extraction zone upon objective completion.
