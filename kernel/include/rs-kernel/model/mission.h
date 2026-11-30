/*
 *  ReSyndicated - a modernized game engine and full map/mission editor for the
 *  classic Bullfrog game, Syndicate. ReSyndicated is forked off the open source
 *  project, FreeSynd.
 *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>
 *   Copyright (C) 2010  Bohdan Stelmakh <chamel@users.sourceforge.net>
 *   Copyright (C) 2010, 2024-2026  Benoit Blancard <benblan@users.sourceforge.net>
 *   Copyright (C) 2026  mork009 <mork009resynd@gmail.com>
 *
 *   This program is free software: you can redistribute it and/or
 *  modify it under the terms of the GNU General Public License as 
 *  published by the Free Software Foundation, either version 3 of the
 *  License, or (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of 
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *  See the GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *  along with this program. If not, see <https://www.gnu.org/licenses/>. 
 * 
 */

#ifndef MISSION_H
#define MISSION_H

#include <array>
#include <string>
#include <vector>
#include <set>

#include "rs-utils/common.h"
#include "rs-kernel/model/static.h"
#include "rs-kernel/model/sfxobject.h"
#include "rs-kernel/model/map.h"
#include "rs-kernel/model/leveldata.h"
#include "rs-kernel/model/pathsurfaces.h"
#include "rs-kernel/model/ped.h"
#include "rs-kernel/model/squad.h"
#include "rs-kernel/mgr/weaponmanager.h"

namespace rs_knl {

class Vehicle;
class Agent;
class ObjectiveDesc;
class ProjectileShot;
class GaussGunShot;

/*!
 * A class that holds mission statistics.
 */
class MissionStats {
public:
    void init(size_t nbAgents);

    int nbOfShots() { return nbOfShots_; }
    int precision() { return (nbOfHits_ * 100) / nbOfShots_; }
    int enemyKilled() { return enemyKilled_;}
    int criminalKilled() { return criminalKilled_;}
    int civilKilled() { return civilKilled_;}
    int policeKilled() { return policeKilled_;}
    int guardKilled() { return guardKilled_;}
    int convinced() { return convinced_;}
    uint32_t missionDuration() { return missionDuration_; }
    size_t nbAgents() { return nbAgents_; }
    size_t nbAgentCaptured() { return nbAgentCaptured_; }

    //! Increments the number of shots by the given amount
    void incrShots(int shots) { nbOfShots_ += shots; }
    //! Increments the number of hits by one
    void incrHits() { nbOfHits_++; }
    //! Increments the number of hits by the given amount
    void incrHits(int hits) { nbOfHits_ += hits; }
    void incrEnemyKilled() { enemyKilled_++; }
    void incrCriminalKilled() { criminalKilled_++; }
    void incrCivilKilled() { civilKilled_++; }
    void incrGuardKilled() { guardKilled_++; }
    void incrPoliceKilled() { policeKilled_++; }
    //!
    void incrAgentCaptured() { nbAgentCaptured_++; }
    //!
    void incrConvinced() { convinced_++; }
    //!
    void incrMissionDuration(uint32_t elapsed) { missionDuration_ += elapsed; }
private:
    /*! How many agents participated in the mission. */
    size_t nbAgents_;
    /*! How many time did the mission last. */
    uint32_t missionDuration_;
    /*! How many opposing agents where captured.*/
    size_t nbAgentCaptured_;
    /*! How many opposing agents where killed.*/
    int enemyKilled_;
    /*! How many criminal where killed.*/
    int criminalKilled_;
    /*! How many civilian where killed.*/
    int civilKilled_;
    /*! How many policemen where killed.*/
    int policeKilled_;
    /*! How many guards where killed.*/
    int guardKilled_;
    /*! How many people where convinced.*/
    int convinced_;
    /*! How many times did agents shoot.*/
    int nbOfShots_;
    /*! How many times did agents hit.*/
    int nbOfHits_;
};

/*!
 * Contains information read from original mission data file.
 */
class Mission {
public:
    /*!
     * List of all possible mission status.
     */
    enum Status {
        /*! Mission is currently running.*/
        kMissionStatusRunning = 0,
        /*! Player left the mission without finishing it.*/
        kMissionStatusAborted = 1,
        /*! Player finished the mission with failure.*/
        kMissionStatusFailed = 2,
        /*! Player finished the mission with success.*/
        kMissionStatusCompleted = 3
    };

    //! Bit mask for methods on checking on blockers
    static const uint8_t kBMaskBlockerTargetInRange;
    static const uint8_t kBMaskBlockerTargetOutOfMap;
    static const uint8_t kBMaskBlockerTargetObjectUpdated;
    static const uint8_t kBMaskBlockerTargetPosUpdated;
    static const uint8_t kBMaskBlockerBlockedByTile;

    Mission();
    virtual ~Mission();

    //! Initialize the mission with mapInfos and a map
    bool init(Map *pMap);

    /**
     * @name Mission attibutes
     */
    ///@{
    /*!
     * Returns the map used for the mission.
     */
    Map * map() { return p_map_; }

    //! Return the minimap for this mission
    MiniMap * getMiniMap() { return p_minimap_; }
    /*!
     * Returns the current squad.
     */
    Squad * getSquad() const { return squad_.get(); }
    ///@}

    /**
     * @name Mission life cycle and objectives
     */
    ///@{
    //! Starts the mission.
    void start(WeaponManager& weaponMgr);
    //! Ends mission with the given status
    void endWithStatus(Status status);
    //! Update mission state
    void handleTick(uint32_t elapsed, uint32_t diff);

    //! Returns true if mission status is failed
    bool failed() { return status_ == kMissionStatusFailed; }
    //! Returns true if mission status is completed
    bool completed() { return status_ == kMissionStatusCompleted; }
    //! Returns true if mission is ongoing
    bool isRunning() { return status_ == kMissionStatusRunning; }
    //! Returns mission status
    Status getStatus() { return status_; }

    //! Adds an objective for the mission
    void addObjective(ObjectiveDesc *pObjective) { objectives_.push_back(pObjective); }
    //! Returns number of objectives
    size_t numObjectives() const { return objectives_.size(); }
    //! Returns objective at index
    ObjectiveDesc *objective(size_t i) { return objectives_.at(i); }
    //! Removes objective at index
    void removeObjective(size_t index);
    //! Inserts objective at index
    void insertObjective(size_t index, ObjectiveDesc *pObjective);
    //! Replaces objective at index, deleting previous objective
    void replaceObjective(size_t index, ObjectiveDesc *pObjective);
    //! Clears and deletes all objectives
    void clearObjectives();
    //! Check if objectives are completed or failed
    void checkObjectives();
    void objectiveMsg(std::string& msg);
    ///@}

    //*************************************
    // Map objects & Dynamic Spawning
    //*************************************
    size_t numPeds() { return peds_.size(); }
    PedInstance *ped(size_t i) { return peds_[i]; }
    void addPed(PedInstance *p) { peds_.push_back(p); }
    PedInstance* spawnPed(PedInstance::PedType type, const TilePoint &pos, uint8_t orientation, uint16_t baseAnim = 0, int factionId = 0);
    PedInstance* spawnPlayerAgent(size_t squadSlot, const TilePoint &pos, uint8_t orientation);
    bool removePed(PedInstance *pPed);
    int countFactionAgents(int factionId, PedInstance *pExclude = nullptr);
    int allocateFactionSlot(int factionId, PedInstance *pPed);
    int countPlayerAgents() const;
    int findNextFreePlayerSlot() const;

    size_t numVehicles() { return vehicles_.size(); }
    Vehicle *vehicle(size_t i) { return vehicles_[i]; }
    void addVehicle(Vehicle *pVehicle) { vehicles_.push_back(pVehicle); }
    Vehicle* spawnVehicle(uint8_t type, const TilePoint &pos, uint8_t orientation, uint16_t baseAnim = 0);
    bool removeVehicle(Vehicle *pVehicle);
    void moveVehicleToIndex(size_t fromIndex, size_t toIndex);

    size_t numWeaponsOnGround() const { return weaponsOnGround_.size(); }
    WeaponInstance *weaponOnGround(size_t i) const { return weaponsOnGround_[i]; }
    const std::vector<WeaponInstance *>& weaponsOnGround() const { return weaponsOnGround_; }
    std::vector<WeaponInstance *>& weaponsOnGround() { return weaponsOnGround_; }
    void addWeaponToGround(WeaponInstance *w);
    void removeWeaponOnGround(WeaponInstance *pWeapon);
    WeaponInstance* spawnGroundWeapon(Weapon::WeaponType wType, const TilePoint &pos);
    WeaponInstance* spawnGroundWeapon(Weapon *pWeapon, const TilePoint &pos);
    bool removeGroundWeapon(WeaponInstance *pWeapon);

    //! Return the numbers of Static
    size_t numStatics() { return statics_.size(); }
    //! Return a raw pointer to the Static at given position
    Static *statics(size_t i) { return statics_.at(i).get(); }
    //! Add a Static object to manage
    void addStatic(std::unique_ptr<Static> aStatic);
    Static* spawnStatic(uint16_t staticId, const TilePoint &pos, uint16_t baseAnim = 0, uint8_t orientation = 0);
    bool removeStatic(Static *pStatic);

    //! Squad spawn points
    void setSquadSpawnPoint(size_t agentIndex, const TilePoint &pos, uint8_t orientation);
    TilePoint getSquadSpawnPoint(size_t agentIndex) const;
    uint8_t getSquadSpawnOrientation(size_t agentIndex) const;

    //! Raw level data access
    const LevelData::LevelDataAll & getRawLevelData() const { return rawLevelData_; }
    LevelData::LevelDataAll & getRawLevelData() { return rawLevelData_; }
    void setRawLevelData(const LevelData::LevelDataAll &data) {
        rawLevelData_ = data;
        techLevel_ = std::clamp<int>(data.tactics.header.cyber_tier, 0, 3);
    }
    bool isCombatSweep() const;

    //! Collects enemy agents controlled by AIMissionHeader (squads 1..num_squads-1, up to peds_per_squad per squad)
    std::vector<PedInstance*> collectHeaderControlledEnemyAgents() const;
    //! Returns true if this enemy agent is equipped/upgraded by AIMissionHeader
    bool isHeaderControlledEnemyAgent(const PedInstance *pPed) const;

    //! Mission cyberware tech level (0..3) in AIMissionHeader.cyber_tier for hostile syndicate agents
    int techLevel() const { return techLevel_; }
    void setTechLevel(int level) {
        if (level < 0) level = 0;
        if (level > 3) level = 3;
        techLevel_ = level;
        rawLevelData_.tactics.header.cyber_tier = static_cast<uint8_t>(level);
    }

    //! AI Tactics Accessors & Helpers
    const LevelData::AITacticsBlock & tactics() const { return rawLevelData_.tactics; }
    LevelData::AITacticsBlock & tactics() { return rawLevelData_.tactics; }
    bool hasCustomTactics() const;
    size_t numTactics() const;
    int getRootTacticIndex(uint8_t factionId) const;
    std::vector<int> getTacticChain(uint8_t factionId) const;
    int addTactic(uint8_t factionId, uint8_t mode, uint16_t p1 = 0, uint16_t p2 = 0, uint16_t p3 = 0, int prevIndex = 0);
    bool deleteTactic(int index);
    void clearTactics(int factionId = -1);
    void initDefaultTactics();
    void updateSquadTactic(uint8_t factionId, int nextTacticIdx);
    void resetSquadTacticState();
    void setSquadGrouped(uint8_t factionId, bool grouped);
    bool isSquadGrouped(uint8_t factionId) const;
    void markRootTacticClaimed(int rootSlot);
    int claimNextRootTactic(uint8_t factionId, int completedRootSlot = -1);
    PedInstance *resolveTacticPed(uint16_t rawParam) const;
    Vehicle *resolveTacticVehicle(uint16_t rawParam) const;

    /**
     * @name Viewport & audio culling
     */
    ///@{
    //! Set current viewport and margins for rendering and audio culling
    void setViewport(const Point2D &origin, int width, int height, int marginX = 256, int marginY = 384);
    void clearViewport();
    bool hasViewport() const { return hasViewport_; }
    const Point2D & getViewportOrigin() const { return viewportOriginPt_; }
    int getViewportWidth() const { return viewportWidth_; }
    int getViewportHeight() const { return viewportHeight_; }
    int getViewportMarginX() const { return viewportMarginX_; }
    int getViewportMarginY() const { return viewportMarginY_; }
    bool isObjectInView(const MapObject *pObj) const;
    bool isObjectInView(const MapObject *pObj, int marginX, int marginY) const;
    ///@}

    //! Return the numbers of SfxObjects
    size_t numSfxObjects() {return sfx_objects_.size(); }
    //! Return a raw pointer to the SfXObject at given position
    SFXObject *sfxObjects(size_t i) { return sfx_objects_.at(i).get(); }
    //! Add an SfxObject to manage
    void addSfxObject(std::unique_ptr<SFXObject> so);

    //! Adds the given ProjectileShot to the list of animated shots.
    void addProjectileShot(std::unique_ptr<ProjectileShot> shot);

    /**
     * @name Ambient wind state (affecting Flamer streams and rising smoke)
     */
    ///@{
    uint8_t windAngle() const { return windAngle_; }
    uint8_t windSpeed() const { return windSpeed_; }
    void setWind(uint8_t angle, uint8_t speed) {
        windAngle_ = angle;
        windSpeed_ = speed;
    }
    void windDeltaPerSubstep(double &dx, double &dy) const;
    ///@}
    //! Return the number of active ProjectileShots
    size_t numProjectileShots() const { return projectileShots_.size(); }
    //! Return a raw pointer to the ProjectileShot at given index
    ProjectileShot *projectileShot(size_t i) const { return projectileShots_.at(i).get(); }

    /*!
     * Adds the given PedInstance to the list of armed peds.
     * \param pPed The ped to add
     */
    void addArmedPed(PedInstance *pPed) {
        if (std::find(armedPedsVec_.begin(), armedPedsVec_.end(), pPed) == armedPedsVec_.end()) {
            armedPedsVec_.push_back(pPed);
        }
    }
    /*!
     * Returns the number of currently armed peds.
     */
    size_t numArmedPeds() { return armedPedsVec_.size(); }
    /*!
     * Return the PedInstance at the given index.
     * \param i Index of the projectile
     * \return The ped found.
     */
    PedInstance *armedPedAtIndex(size_t i) { return armedPedsVec_[i]; }
    /*!
     * Removes given ped from the list of armed peds.
     * \param pPed The ped to remove
     */
    void removeArmedPed(PedInstance *pPed);

    //! Return true if ped has escaped the map
    bool hasEscaped(rs_knl::PedInstance *pPed);
    //! Indicate that the ped has escaped
    void escape(rs_knl::PedInstance *pPed);

    //! Search for an object of given nature and given position
    MapObject * findObjectWithNatureAtPos(int tilex, int tiley, int tilez,
        MapObject::ObjectNature nature, size_t *searchIndex);

    /*! Return the mission statistics. */
    MissionStats *stats() { return &stats_; }

    //! Build the walkability graph used for pedestrian pathfinding.
    bool buildNavigationGraph();
    void clrNavigationGraph();
    //! Return true if we can find a tile that is reachable by ped
    bool findReachableTileFromBase(TilePoint &mtp);
    bool getWalkableClosestByZ(TilePoint &mtp);

    /**
     * @name Shooting verification
     */
    ///@{
    //! A list of criterias to search for a blocker
    struct BlockerCriteria {
        //! Set to true to get the blocker in return
        bool setBlocker;
        //! Check blockers only for map elements not objects.
        bool checkTileOnly;
        //! maximum distance to check for blockers
        double maxr;
        //! The object that is at the origin of the shoot
        ShootableMapObject *pOrigin;
        //! Constructor
        BlockerCriteria() : setBlocker(false), checkTileOnly(false), maxr(-1.0), pOrigin(nullptr) {}
    };

    //! Check if a tile is blocking the line between originLoc and pTargetPosW
    uint8_t checkBlockedByTile(const WorldPoint & originLoc, WorldPoint *pTargetPosW, bool updateLoc, double distanceMax, double *pFinalDest = NULL);
    //! Check if an object is blocking the line between originLoc and pTargetPosW
    MapObject * checkBlockedByObject(WorldPoint * originLoc, WorldPoint * pTargetPosW,
        double *dist, const ShootableMapObject *pOrigin);
    //! Check if tile or object blocks the line between originLoc and pTarget
    uint8_t checkIfBlockersInShootingLine(const WorldPoint & originLoc, const BlockerCriteria crits, 
        ShootableMapObject **pTarget, WorldPoint *pTargetPosW = nullptr, double * distTo = nullptr);
    //! Returns the distance between a ped and a object if a path exists between the two
    uint8_t getPathLengthBetween(PedInstance *pPed, ShootableMapObject* objectToReach, double distanceMax, double *length);
    //! Returns all dynamic objects present at tile this tick.
    const std::vector<MapObject*>& getObjectsAtTile(const TilePoint & tile) const;
    bool findShootableTileFromBase(TilePoint &basePt);

    SurfaceType surfaceAt(int x, int y, int z) const;
    int resolveNavigableTileZ(int x, int y, int z) const;
    bool isTileReachable(int tileIndex) const;
    bool isTileWalkable(int x, int y, int z) const {
        if (x < 0 || y < 0 || z < 0 || x >= mmax_x_ || y >= mmax_y_ || z >= mmax_z_) return false;
        return isTileReachable(x + y * mmax_x_ + z * mmax_m_xy);
    }
    ///@}

    // map-directions points
    FloodNode *mdpoints_;
    // for copy in pathfinding
    FloodNode *mdpoints_cp_;
    // initialized in set_map, used for in-class calculations
    // map maximum x,y,z values
    int mmax_x_, mmax_y_, mmax_z_;
    // initialized in buildNavigationGraph, used for in-class calculations
    int mmax_m_xy;

protected:
    void buildSurfaces();
    int getTileIndex(const TilePoint &point) const;

    //! Build the spatial grid for dynamic objects (called at the start of each tick)
    void buildDynamicSpatialGrid();
    //! Insert an object into all cells of a spatial grid that its bounding box overlaps
    void insertIntoSpatialGrid(std::vector<std::vector<MapObject*>>& grid, MapObject* obj);

    //! Run a flood fill of the walkability graph from a single seed tile.
    void floodFillFromSeed(const TilePoint &seed);
    /*! @brief fp is undefined, mark it as pending and push raw tile coords onto the flood-fill queue.
     * x is a raw tile index; y and z are stride-multiplied (y*mmax_x_ and z*mmax_m_xy).*/
    void enqueueIfUndefined(FloodNode *fp, int x, int y, int z, std::vector<WorldPoint>& queue);
    //! Classify a single tile during the flood-fill pass of buildNavigationGraph().
    void classifyTile(int x, int y, int z,
                      int xm, int xp, int ym, int yp, int zm, int zp,
                      SurfaceType this_s, int mmax_m_all,
                      FloodNode* cfp, std::vector<WorldPoint>& vtodefine);

    //! Equips header-controlled enemy syndicate squads per DOS AIMissionHeader rules
    void assignSquadLoadoutsFromHeader(WeaponManager &weaponMgr);

    bool tryShiftX(int &bx, int by, int bzm, int &box, int &boy, int shift, int newBox, int newBoy, SurfaceType expected);
    bool tryShiftY(int bx, int &by, int bzm, int &box, int &boy, int shift, int newBox, int newBoy, SurfaceType expected);
    bool tryNeighbourAdjustments(int &bx, int &by, int bzm, int &box, int &boy);
    void finalizeTile(TilePoint tempTile, TilePoint &pLocT);
    void finalizeDefault(TilePoint &tempTile, TilePoint &pLocT);

    TilePoint adjustPositionForSurface(const TilePoint &point, int tileIndex);
    TilePoint adjustForSlopeSN(const TilePoint &point);
    TilePoint adjustForSlopeNS(const TilePoint &point);
    TilePoint adjustForSlopeEW(const TilePoint &point);
    TilePoint adjustForSlopeWE(const TilePoint &point);
    TilePoint tryProjectOntoLowerSlope(const TilePoint &point);
    TilePoint projectOntoSlopeSN(const TilePoint &point, int lowerZ);
    TilePoint projectOntoSlopeNS(const TilePoint &point, int lowerZ);
    TilePoint projectOntoSlopeEW(const TilePoint &point, int lowerZ);
    TilePoint projectOntoSlopeWE(const TilePoint &point, int lowerZ);
    TilePoint tryAdjacentTile(const TilePoint &point, int deltaX, int deltaY,
                             int newOffsetX, int newOffsetY, 
                             SurfaceType expectedSurfaceType);

    //! At the end of the mission calculate all stats
    void updateStats();

protected:

    /*! List of all vehicles, cars and train.*/
    std::vector<Vehicle *> vehicles_;
    std::vector<PedInstance *> peds_;
    //! List of all weapons that have no owner
    std::vector<WeaponInstance *> weaponsOnGround_;
    //! List of all Static to animate
    std::vector<std::unique_ptr<Static>> statics_;
    //! List of SFXObject that need to be animated
    std::vector<std::unique_ptr<SFXObject>> sfx_objects_;
    //! List of ProjectileShot that need to be animated
    std::vector<std::unique_ptr<ProjectileShot>> projectileShots_;
    /*!
     * A vector constantly updated with the peds that hold a weapon.
     * It's used for performance reasons.
     */
    std::vector<PedInstance *> armedPedsVec_;

    /*!
     * Spatial grids for checkBlockedByObject() optimisation.
     * Index: tx + ty * mmax_x_ + tz * mmax_m_xy (same as mtsurfaces_).
     * staticSpatialGrid_ is built once in buildNavigationGraph(); statics never move.
     * dynamicSpatialGrid_ is rebuilt each tick in handleTick().
     */
    std::vector<std::vector<MapObject*>> staticSpatialGrid_;
    std::vector<std::vector<MapObject*>> dynamicSpatialGrid_;

    std::vector <ObjectiveDesc *> objectives_;
    /*!
     * Stores peds that have escaped and checked for objective success.
     */
    std::vector <PedInstance *> escapedPeds_;
    uint16_t cur_objective_;
    /*!
     * Mission status.
     * By default, a mission is running but it can be
     * aborted if user escapes the mission, failed if
     * missions objectives are not fullfilled or completed.
     */
    Status status_;

    /*!
     * A pointer to the map.
     */
    Map *p_map_;

    /*! Statistics : time, shots, ...*/
    MissionStats stats_;
    /*!
     * minimap in colours, map z = 0 tiles transformed based on
     * walkdata->minimap_colours_ in function createMinimap
     */
    MiniMap *p_minimap_;
    /*!
     * The squad selected for the mission. It contains only active agents.
     */
    std::unique_ptr<Squad> squad_;

    //! map-tile surfaces : x + y * mmax_x_ + z * mmax_m_xy
    SurfaceType *mtsurfaces_;

    //! Squad spawn locations
    TilePoint squadSpawnPoints_[4];
    uint8_t squadSpawnOrientation_[4]{0, 0, 0, 0};

    //! Raw original level data snapshot
    LevelData::LevelDataAll rawLevelData_{};

    //! Mission cyberware tech level (0..3)
    int techLevel_{0};

    //! Viewport tracking for sound and rendering culling
    Point2D viewportOriginPt_{0, 0};
    int viewportWidth_{0};
    int viewportHeight_{0};
    int viewportMarginX_{256};
    int viewportMarginY_{384};
    bool hasViewport_{false};

    //! Ambient wind (speed=16 units/substep, rotating angle 0..255)
    uint8_t windAngle_{16};
    uint8_t windSpeed_{16};
    uint32_t windTickAccumMs_{0};

    //! Per-faction squad grouping state and root tactic claims (for Split/Regroup Mode 5)
    std::array<bool, 8> squadGrouped_{};
    std::array<int, 8> squadSharedRoot_{};
    std::array<bool, 128> claimedTacticRoots_{};
    std::array<bool, 128> completedTacticRoots_{};
};

/** \brief Event sent when a mission has ended.
 */
struct MissionEndedEvent {
    // mission status
    Mission::Status status;
};

}
#endif
