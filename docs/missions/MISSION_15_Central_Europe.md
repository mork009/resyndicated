# Mission 15: Central Europe

**Country**: Central Europe (`#CNTRY_15`)

**Map ID**: Map 18 (`map18.dat`)

**Map Tile Bounding Box**: Tile X [28 – 74], Tile Y [8 – 65]

**Total Entities**: 57 Active Peds (4 Player Agents, 11 Key/Scripted NPCs, 42 Generic Civilians), 3 Vehicles, 17 Weapons.

---

## 1. Briefing Summary

URBAN ASSAULT.

COMBAT SWEEP.

A SMALL TOWN IS HOLDING OUT AGAINST ALL OUR ADVERTISING CAMPAIGNS THANKS TO ENEMY SYNDICATE INFLUENCE. THIS IS HAVING A DETRIMENTAL EFFECT ON OUR PROFITS AND SO WE HAVE DECIDED TO STEP UP THE CAMPAIGN.

AN ASSAULT SQUAD SHOULD ENTER THE TOWN AND ELIMINATE ALL ENEMY SYNDICATE ACTIVITY IN THE AREA. THIS WILL LEAVE THE TOWN OPEN FOR OUR MARKETING BOYS.

**CITY UPDATE:**

THE TOWN IS VERY SMALL AND THE MAIN ENTRANCE IS ONLY ACCESSIBLE BY VEHICLE. THE TRANSPORT DIVISION HAS PROVIDED A GROUND CAR FOR THIS MISSION. PLEASE TRY TO BRING IT BACK.

**DEFENCE UPDATE:**

THERE IS LITTLE OR NO POLICE INFLUENCE IN THE TOWN AND THE ENEMY SYNDICATE FORCES ARE SERIOUSLY UNDER STRENGTH. NOW IS THE IDEAL TIME TO STRIKE.

**TACTICS:**

A WELL EQUIPPED SQUAD SHOULD HAVE NO PROBLEMS WITH THIS ONE. STICK TOGETHER AND THE ENEMY SQUAD SHOULD FALL BEFORE YOU. SHOTGUNS AND A FEW MEDIKITS JUST IN CASE ARE ALL THAT IS REALLY NEEDED.

---

## 2. Mission Objectives

### Objective #1: Combat Sweep (Eliminate All Enemy Agents)

* **Type**: Combat Sweep (Eliminate All Enemy Agents)
* **Target**: None
* **Status**: Inactive / Pending (`0`)

### Objective #2: Evacuate to Extraction Zone

* **Type**: Evacuate to Extraction Zone
* **Target**: Extraction Zone at Tile (63, 7, 0)
* **Status**: Inactive / Pending (`0`)

---

## 3. Player Agents Deployment

| Agent Slot | Ped Index | Spawn Tile (X, Y, Z) | Location Status | Initial Health |
| :--- | :--- | :--- | :--- | :--- |
| Agent #1 | Ped #0 | (61, 8, 0) | On Map | 16 HP |
| Agent #2 | Ped #1 | (61, 7, 0) | On Map | 16 HP |
| Agent #3 | Ped #2 | (61, 7, 0) | On Map | 16 HP |
| Agent #4 | Ped #3 | (61, 6, 0) | On Map | 16 HP |

---

## 4. Key & Non-Generic NPCs

| Ped Index | Type | Health | Spawn Tile (X, Y, Z) | Assigned Vehicle | Initial State & Weapons | Scripted Actions / AI |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Ped #8 | Enemy Agent (Faction 1: Blue) | 16 HP (Default) | (53, 62, 1) | None | Stationary Sentry (Header Loadout: Shotgun) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Proximity Only) |
| Ped #9 | Enemy Agent (Faction 1: Blue) | 16 HP (Default) | (58, 54, 1) | None | Stationary Sentry (Header Loadout: Shotgun) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Proximity Only) |
| Ped #10 | Enemy Agent (Faction 1: Blue) | 16 HP (Default) | (76, 60, 1) | None | Stationary Sentry (Header Loadout: Shotgun) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Proximity Only) |
| Ped #11 | Enemy Agent (Faction 1: Blue) | 16 HP (Default) | (75, 40, 0) | None | Stationary Sentry (Header Loadout: Shotgun) | Faction 1 AI Tactics: Tactic #1 (Wait / Proximity Trigger — Proximity Only) |
| Ped #12 | Police Officer | 6 HP (Default) | (63, 47, 0) | Car #1 (Police Cruiser) | In Vehicle (Car #1 (Police Cruiser)) (Equipped: Uzi (#5)) | Enter vehicle #1; Drive vehicle #1 to (46, 68, 2); Drive vehicle #1 to (83, 33, 2) |
| Ped #55 | Police Officer | 6 HP (Default) | (87, 29, 0) | None | Walking (Equipped: Pistol (#6), Pistol (#7)) | None (Wandering) |
| Ped #56 | Police Officer | 6 HP (Default) | (81, 34, 0) | None | Walking (Equipped: Pistol (#8), Pistol (#9)) | None (Wandering) |
| Ped #57 | Police Officer | 6 HP (Default) | (61, 40, 0) | None | Walking (Equipped: Pistol (#10), Pistol (#11)) | None (Wandering) |
| Ped #58 | Police Officer | 6 HP (Default) | (89, 51, 0) | None | Walking (Equipped: Pistol (#12), Pistol (#13)) | None (Wandering) |
| Ped #59 | Police Officer | 6 HP (Default) | (88, 64, 0) | None | Walking (Equipped: Pistol (#14), Pistol (#15)) | None (Wandering) |
| Ped #60 | Police Officer | 6 HP (Default) | (60, 45, 0) | None | Walking (Equipped: Pistol (#16), Pistol (#17)) | None (Wandering) |

* **Note on Enemy Agent Loadouts & Behavior**: Enemy syndicate agents in header-controlled squads (`1 .. num_squads - 1`, up to `peds_per_squad` per squad) receive their primary weapon, cyberware tier, and optional Time Bomb or Persuadertron from **Global Faction Properties** (Section 5.1). Agents outside those slots retain their static level-data inventory with no automatic Pistol fallback. Enemy agents do not use scenario waypoint scripts; ambient movement follows their idle state (Stationary Sentry vs. Wandering Patrol), while combat mobilization is governed by their Faction AI Tactics FSM (Section 5).

---

## 5. Enemy Faction Properties

### 5.1 Global Faction Properties

| Property | Value | Raw Field |
| :--- | :--- | :--- |
| **Active Corporate Squads** | 2 total (Player + 1 rival squad(s)) | `num_squads = 2` |
| **Agents per Squad** | 4 | `peds_per_squad = 4` |
| **Enemy Cyberware** | Tier 0: Unaugmented (No Cyberware) | `cyber_tier = 0` |
| **Enemy Weapon** | Shotgun | `wpn = 4` |
| **Equip Time Bomb** | No | `has_time_bomb = 0` |
| **Equip Persuadertron** | No | `has_persuadertron = 0` |
| **AI Eval Cadence** | 14 ticks (~1.34s/step) | `ai_tick_interval = 14` |
| **Enemy Targets** | Player (`0x02`) | `enemy_target_mask = 0x02` |
| **Default Fallback (`Tactic #0`)** | Eliminate Faction (Target: Player Squad) | `mode = 3, faction_id = 255, param1 = 0` |

### 5.2 Faction-Specific Properties (Execution Chains)

#### Faction 1 (Blue Syndicate) (4 agent(s): Peds #8–#11)

* **Idle Movement State**: 4 Stationary Sentry
* **Loadout Scope**: Header-Controlled Squad (first 4 agent(s) receive Section 5.1 loadout)
* **Initial Runtime Assignment**: Tactic #1 *(Wildcard (Generic Pool - Sequential Claim))*
* **Configured Chains**: None (inherits `Wildcard (Generic Pool - Sequential Claim)`: **Tactic #1 — Wait / Proximity Trigger**: Proximity Only — waits indefinitely until all living player agents enter 15-tile perimeter (param1 = 200))

#### Wildcard (Global / All Hostile Factions) (Shared Pool)

* **Chain 1** (starts at Tactic `#1`):
  1. **[Tactic #1] Wait / Proximity Trigger** — Proximity Only — waits indefinitely until all living player agents enter 15-tile perimeter (param1 = 200)
  2. **[Tactic #2] Eliminate Faction** — Target: Player Squad → *Falls back to Tactic #0 (Eliminate Faction (Target: Player Squad))*

### 5.3 Raw AI Tactics Pool (Slots 0–127)

| Slot | Chain Role | Faction Owner | Tactic Type | Parameters & Target Details | Next | Flags |
| :---: | :--- | :--- | :--- | :--- | :---: | :--- |
| #0 | Global Fallback (Slot 0) | Wildcard (Global) | Eliminate Faction | Target: Player Squad | Terminal | Active |
| #1 | Chain Root | Wildcard (Global) | Wait / Proximity Trigger | Proximity Only — waits indefinitely until all living player agents enter 15-tile perimeter (param1 = 200) | Tactic #2 | Active |
| #2 | Child (after #1) | Wildcard (Global) | Eliminate Faction | Target: Player Squad | Tactic #0 (Fallback) | Active |

* **Resolution Note**: Squads `1..7` sequentially claim unclaimed explicit (`1..7`) then Wildcard (`255`) chain roots in slots `1..127` (skipping self-targeted Eliminate Faction roots), advance through incomplete root chains while grouped, and fall back to `Tactic #0` when no slot `1..127` chain applies or a chain completes.

---

## 6. Detailed Scripted Actions & Paths (Non-Agent NPCs & Vehicles)

### Ped #12 (Police Officer)

* **Script Entry**: Scenario Script #12

**Scenario Chain**:
1. Enter vehicle #1
1. Drive vehicle #1 to (46, 68, 2)
1. Drive vehicle #1 to (83, 33, 2)

---

## 7. Significant Objects

### 7.1 Key Vehicles

| Vehicle Index | Vehicle Type | Spawn Tile (X, Y, Z) | Speed | Driver Ped |
| :--- | :--- | :--- | :--- | :--- |
| Car #0 | Civilian Sedan | (62, 7, 0) | 1024 | None |
| Car #1 | Police Cruiser | (63, 47, 0) | 1280 | Ped #12 |
| Car #2 | Civilian Sedan | (53, 66, 0) | 1024 | None |

### 7.2 Key Weapons & Inventory Pickups

Total Ground Pickups: 0 | Total Inventory Items: 17


---

## 8. Level Logic & Exceptions

* **Grid Tile Index Alignment**: All tile coordinates $(X, Y, Z)$ are normalized to 0-indexed map tile grid coordinates to align 1:1 with in-game debug displays.

* **Reserved Ped Slots 4–7**: Ped slots 4 through 7 are reserved for persuaded agents during gameplay and are excluded from initial level entity spawning.

* **Scenario Script Command Support**: Executed scenario steps cover Walk / Drive (`1`), Enter Vehicle (`2`), Timed Pause (`5`, `ticks * 100ms` or `5,000ms` default), Leave Vehicle (`6`), Target Escape (`7`), Proximity Ambush Trigger (`8`, 6-tile radius), Loop / Reset (`9`), and Train Station Stop (`10`, `10,000ms` dwell). Scripted NPCs ignore ambient gunfire panic, but bail out and abandon their script if their vehicle is damaged or carjacked.

* **Enemy Agent Tactical AI**: Enemy syndicate operatives do not use waypoint routes; combat activation, target selection, and cross-faction warfare are governed by Section 5's AI Tactics FSM (`AITacticsBlock`).

Follows standard data-driven level loading.

---

## 9. Gameplay & Tactical Considerations

* **Squad Positioning**: Spawn squad members at Tile (61, 8, 0) and establish perimeter control.
* **Enemy Composition**: 4 enemy syndicate agents across 1 active faction(s) plus 7 key/scripted non-agent NPCs (police, guards, scripted targets).
* **Evacuation Protocol**: Assemble squad and target peds at extraction zone upon objective completion.
