/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_FOURHORSEMEN40HELPER_H
#define PLAYERBOTS_FOURHORSEMEN40HELPER_H

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Creature.h"
#include "FourHorsemen40Hazards.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "Position.h"

class Action;
class InstanceScript;
class PlayerbotAI;

// Naxxramas 40 Four Horsemen raid plan: corner holders, tank and healer rotation, opening, Zeliek.
// Adapted from reddevilnlp/mod-playerbots at 13492578.
namespace FourHorsemen40
{
enum class Preparation
{
    Inactive,
    Staging,
    Ready
};

Preparation PrepareOpening(PlayerbotAI& leader);
bool PullOpening(PlayerbotAI& leader);
bool RestoreWarriorStance(PlayerbotAI& ai);
bool HasTemporaryStance(Player const& player);
bool ProtectsTankSupplies(Player* player);
bool ConflictsWithTankSupplies(uint32 spell);
ObjectGuid GetOpeningHolder(Player const& member);
bool StagePullHolder(PlayerbotAI& holder);
void AddRearHealingScript();
void ObserveVoidExposure(Player& bot);

constexpr uint32 NaxxramasMap = 533;
inline std::string const PlanKey = "playerbots.naxx40.horsemen.plan";
inline std::string const CreatureCacheKey = "playerbots.naxx40.horsemen.creatures";
inline std::string const StanceKey = "playerbots.naxx40.horsemen.stance";
enum class Job : uint8
{
    Assign,
    VoidZone,
    Meteor,
    ClearMarks,
    RearTankCoverage,
    TankControl,
    Position,
    Attack,
    Count
};

constexpr std::array<char const*, static_cast<std::size_t>(Job::Count)> JobNames = {
    "four horsemen 40 assign",      "four horsemen 40 avoid void zone", "four horsemen 40 soak meteor",
    "four horsemen 40 clear marks", "four horsemen 40 cover rear tank", "four horsemen 40 control tank",
    "four horsemen 40 position",    "four horsemen 40 attack"};

char const* JobName(Job job);
constexpr uint32 Encounter = 12;
constexpr uint8 CornerCount = 4;
constexpr uint8 NoCorner = CornerCount;
constexpr uint8 KorthazzCorner = 0;
constexpr uint8 MograineCorner = 1;
constexpr uint8 BlaumeuxCorner = 2;
constexpr uint8 ZeliekCorner = 3;
constexpr uint8 NoSupportSlot = 5;
constexpr uint32 RotationStacks = 2;
constexpr uint32 TankSwapStacks = 6;
constexpr uint32 RearPrepareStacks = 3;
constexpr uint32 RearSwapStacks = 4;
constexpr uint32 RearMarkInterval = 12000;
constexpr uint32 EarlyRearReserveLead = 3000;
constexpr uint32 EarlyRearProbeInterval = 1000;
constexpr uint32 EarlyRearTimeout = 20000;
constexpr uint32 EarlyRearCoverageGrace = 4000;
constexpr float RearExchangePadFallback = 6.0f;
constexpr uint32 DpsRetreatStacks = 5;
constexpr uint32 BlaumeuxDpsRetreatStacks = 4;
constexpr uint32 ZeliekMeleeRetreatStacks = 3;
constexpr float ZeliekMeleeSpacing = 4.0f;
constexpr float ZeliekHealerSpacing = 8.0f;
constexpr float ZeliekOuterRangeBand = 8.0f;
constexpr uint32 SnapshotInterval = 200;
constexpr uint32 RearReliefRetryInterval = 1000;
constexpr uint32 RearReserveRouteGrace = 3000;
constexpr uint32 LocalTauntConfirmWindow = 2000;
constexpr uint32 RetryDelay = 5000;
constexpr uint32 OpeningThreatWindow = 12000;
constexpr uint32 OpeningRearHealingWindow = 45000;
constexpr uint32 FrontOpeningThreatWindow = 8000;
constexpr uint32 FrontOpeningShotWait = 900;
constexpr uint32 FrontHandoffThreatWindow = 2000;
constexpr float FrontThreatLead = 500.0f;
constexpr uint32 ITEM_SHADOW_PROTECTION = 13459;
constexpr uint32 SPELL_SHADOW_PROTECTION = 17548;
constexpr uint32 ITEM_FLASK = 13510;
constexpr uint32 SPELL_FLASK = 17626;
constexpr uint32 ITEM_FOOD = 21023;
constexpr uint32 SPELL_FOOD = 25661;
constexpr uint32 SPELL_EATING = 25660;
constexpr int32 MinimumFlaskMs = 180000;
constexpr int32 MinimumFoodMs = 180000;
constexpr uint32 TankSuppliesWaitMs = 20000;
constexpr uint32 TankFoodWaitMs = 11500;
constexpr uint32 ShadowProtectionWaitMs = 2500;
constexpr uint32 ItemRetryMs = 1000;
constexpr float CornerArrival = 2.0f;
constexpr float LocalAnchorAdjustment = 12.0f;
constexpr float BossCornerRange = 9.0f;
constexpr float AttackRange = 28.0f;
constexpr uint32 DpsRouteRetry = 750;
constexpr float DpsPositionArrival = 0.5f;
constexpr float HolyWrathClearance = 15.0f;
constexpr uint32 ZeliekHolyWrath = 28883;
constexpr float ZeliekWrathDefaultJump = 10.0f;
constexpr float ZeliekWrathPositionMargin = 1.0f;
constexpr float ZeliekRangedMinimumRange = 20.5f;
constexpr float TauntRange = 29.0f;
constexpr float PlatformExitZ = 243.5f;
constexpr float VoidEscapeCornerRadius = 6.0f;
constexpr float RearCornerRange = 14.0f;
constexpr float HealerCoverageRange = 35.0f;
constexpr float RearHealerFollowRange = 30.0f;
constexpr float RearHealerFloorTolerance = 1.0f;
constexpr float HealerCoverageMana = 10.0f;
constexpr float RearTankUrgentHealth = 85.0f;
constexpr uint32 RearHealerConfirmationWindow = 5000;
constexpr float SupportTransferRange = 40.0f;
constexpr float MeteorSoakRange = 8.0f;
constexpr uint8 MinimumMeteorSoak = 5;
constexpr uint32 KorthMeteor = 28884;
constexpr float MeteorHoldRadius = 6.75f;
constexpr float MeteorApproachRadius = 5.75f;
constexpr uint32 MeteorArrivalMarginMs = 150;
// The two rear marks have a 45-yard radius. Leave room for combat reach.
constexpr float RearMarkClearance = 48.0f;
constexpr uint32 SPELL_TAUNT = 355;
constexpr uint32 SPELL_MOCKING_BLOW = 694;
constexpr uint32 SPELL_SHOOT_RANGED_WEAPON = 3018;
constexpr uint32 SPELL_BLOODRAGE = 2687;
constexpr uint32 SPELL_DEFENSIVE_STANCE = 71;
constexpr uint32 SPELL_BATTLE_STANCE = 2457;
constexpr uint32 SPELL_BERSERKER_STANCE = 2458;
constexpr uint32 SPELL_GROWL = 6795;
constexpr uint32 SPELL_FERAL_FAERIE_FIRE = 16857;
constexpr uint32 SPELL_BEAR_FORM = 5487;
constexpr uint32 SPELL_DIRE_BEAR_FORM = 9634;
constexpr uint32 SPELL_HAND_OF_RECKONING = 62124;
constexpr uint32 SPELL_RIGHTEOUS_DEFENSE = 31789;
constexpr uint32 SPELL_HAMMER_OF_THE_RIGHTEOUS = 53595;
constexpr uint32 SPELL_RIGHTEOUS_FURY = 25780;
constexpr uint32 SPELL_DARK_COMMAND = 56222;
constexpr uint32 SPELL_FROST_PRESENCE = 48263;
constexpr uint32 SPELL_BLOOD_PRESENCE = 48266;
constexpr uint32 SPELL_UNHOLY_PRESENCE = 48265;

struct Horseman
{
    char const* name;
    uint32 data;
    uint32 entry;
    uint32 mark;
    Position corner;
};

// Individual Progression instance data keys and the final floor waypoints
// from the encounter script in the same Naxxramas WMO.
std::array<Horseman, CornerCount> const Horsemen = {{
    {"Korth'azz", 109, 351039, 28832, {2542.9f, -3015.0f, 241.35f}},
    {"Mograine", 106, 351037, 28834, {2583.9f, -2971.6f, 241.35f}},
    {"Blaumeux", 108, 351040, 28833, {2469.4f, -2947.6f, 241.28f}},
    {"Zeliek", 107, 351038, 28835, {2517.8f, -2896.6f, 241.28f}},
}};

// Both dry paths from the front exchange keep the marks apart even when
// the two riders stop within melee reach of their tanks.
std::array<Position, 2> const FrontHolderPads = {{{2534.5f, -3014.7f, 241.33f}, {2591.5f, -2964.0f, 241.3401f}}};
// Dry MMAP approaches from the rear exchange point. Try the side that walks
// around a pool at the nominal corner before the outward pads.
std::array<std::array<Position, 6>, 2> const RearHolderPads = {{
    {{{2460.92f, -2947.82f, 241.28f},
      {2466.30f, -2950.86f, 241.28f},
      {2465.27f, -2951.95f, 241.28f},
      {2463.55f, -2953.77f, 241.28f},
      {2461.14f, -2956.30f, 241.28f},
      {2469.62f, -2956.08f, 241.28f}}},
    {{{2517.95f, -2888.62f, 241.28f},
      {2526.28f, -2896.38f, 241.28f},
      {2520.90f, -2893.34f, 241.28f},
      {2521.93f, -2892.25f, 241.28f},
      {2523.65f, -2890.43f, 241.28f},
      {2525.99f, -2888.06f, 241.28f}}},
}};
inline std::array<uint32, CornerCount> constexpr MarkSpirits = {16778, 16775, 16776, 16777};
// The four starting spots are 19 yards from the holder. Use the last slot
// only for a reinforcement after filling the established formation.
std::array<std::array<Position, NoSupportSlot>, 2> const RearSupport = {{
    {{{2459.90f, -2931.15f, 241.28f},
      {2469.40f, -2966.60f, 241.28f},
      {2488.40f, -2947.60f, 241.28f},
      {2478.90f, -2931.15f, 241.28f},
      {2478.90f, -2964.05f, 241.28f}}},
    {{{2501.35f, -2887.10f, 241.28f},
      {2536.80f, -2896.60f, 241.28f},
      {2501.35f, -2906.10f, 241.28f},
      {2527.30f, -2913.05f, 241.28f},
      {2511.85f, -2918.82f, 241.28f}}},
}};
inline Position const RoomCenter(2540.0f, -2955.0f, 241.30f);
inline Position const TransitionCenter(2522.6848f, -2952.8777f, 245.5518f);
inline std::array<Position, 6> const ZeliekRaidHealPads = {
    Position(2531.0f, -2946.5f, 245.90f), Position(2528.0f, -2949.5f, 245.86f), Position(2532.0f, -2943.4f, 245.31f),
    Position(2532.5f, -2945.0f, 245.95f), Position(2510.0f, -2947.5f, 245.80f), Position(2530.0f, -2945.0f, 245.91f)};
inline std::array<Position, 4> const ZeliekRangedPads = {
    Position(2528.75f, -2923.75f, 241.42f), Position(2541.25f, -2913.75f, 241.47f),
    Position(2512.5f, -2925.0f, 241.42f), Position(2498.75f, -2917.5f, 241.42f)};
// Ground-level points at the feet of the two ramps leading to the center platform.
std::array<Position, 2> const ZeliekRangedLane = {{{2532.20f, -2937.0f, 241.62f}, {2535.0f, -2933.5f, 241.54f}}};
inline std::array<Position, 2> const ZeliekMeleeLane = {{{2506.0f, -2937.0f, 241.68f}, {2504.8f, -2933.0f, 241.62f}}};
inline std::array<Position, 2> const ZeliekWestTankPads = {
    {{2514.93f, -2899.94f, 241.28f}, {2515.0f, -2896.75f, 241.28f}}};
inline std::array<Position, 2> const RearExchangePads = {{{2484.9f, -2927.4f, 241.28f}, {2499.0f, -2914.0f, 241.28f}}};
inline Position const WaitingPosition(2535.0f, -2941.0f, 241.48f);
inline Position const OpeningCamp(2555.9f, -2996.4f, 241.4f);
inline Position const ZeliekOpeningHealPad(2546.0f, -2902.0f, 241.28f);
inline std::array<Position, 2> const FrontSupportPads = {{{2537.5f, -3015.5f, 241.34f}, {2588.0f, -2968.0f, 241.34f}}};
inline Position const KorthPullPoint(2516.0f, -2983.0f, 241.276f);
inline Position const MograinePullPoint(2538.50f, -2970.00f, 241.2943f);

struct OpeningFlank
{
    std::array<Position, 2> waypoints;
    std::array<Position, 2> healers;
    Position pull;
};

inline std::array<OpeningFlank, 2> const OpeningFlanks = {{
    {{{{2519.0f, -2995.0f, 241.29f}, {2484.0f, -2978.0f, 241.28f}}},
     {{{2474.0f, -2968.0f, 241.28f}, {2468.0f, -2935.0f, 241.28f}}},
     {2488.50f, -2958.25f, 241.28f}},
    {{{{2561.0f, -2947.0f, 241.28f}, {2550.0f, -2914.0f, 241.28f}}},
     {{{2550.0f, -2914.0f, 241.28f}, {2532.0f, -2916.0f, 241.28f}}},
     {2552.50f, -2940.50f, 241.28f}},
}};
constexpr float OpeningArrival = 2.5f;
constexpr float MograinePullArrival = 0.20f;
constexpr float OpeningAggroMargin = 5.0f;
constexpr float OpeningTauntRange = 30.0f;
constexpr uint8 BothFlanks = 0x3;

using Bosses = std::array<Creature*, CornerCount>;

struct OpeningMember
{
    ObjectGuid guid;
    uint8 corner;
    uint8 healerSlot;
    std::size_t waypoint = 0;
    uint32 spline = 0;
    uint32 lastMove = 0;
    bool arrived = false;
};

struct OpeningPlan
{
    ObjectGuid leader;
    std::vector<OpeningMember> members;
    OpeningMember pullHolder{};
    std::array<uint32, CornerCount> suppliesAttempt{};
    std::array<uint8, CornerCount> suppliesUsed{};
    std::array<uint32, CornerCount> eatingStarted{};
    uint32 suppliesStarted = 0;
    bool suppliesChecked = false;
    uint32 startedAt = 0;
    uint32 lastDrive = 0;
    uint32 lastReport = 0;
    uint32 pullRequestedAt = 0;
    uint8 firstTag = NoCorner;
    uint8 readyFlanks = 0;
    bool mograineReady = false;
    bool pulled = false;
};

struct RearProtection
{
    ObjectGuid tank;
    uint32 startedAt = 0;
    uint32 attemptedAt = 0;
    int32 remaining = -1;
};

struct Member
{
    ObjectGuid guid;
    uint8 home;
    uint8 supportSlot = NoSupportSlot;
    uint8 assignedCorner = NoCorner;
    uint8 assignedSlot = NoSupportSlot;
    uint8 clearingMarks = 0;
    uint8 reinforcementHome = NoCorner;
    ObjectGuid coveringTank{};
    ObjectGuid damageTarget{};
    ObjectGuid returnDamageTarget{};
    std::optional<Position> damagePosition{};
    std::optional<Position> zeliekRaidHealPosition{};
    uint8 damageMarks = 0;
    uint8 centerDestination = NoCorner;
    uint8 centerOrigin = NoCorner;
    uint8 centerMarks = 0;
    bool centerInitialized = false;
    bool centerPending = false;
    uint8 releasedTankMarks = 0;
};

struct TankHandoff
{
    ObjectGuid boss{};
    ObjectGuid incoming{};
    std::optional<Position> approach{};
    uint32 checkedAt = 0;
    uint32 tauntAt = 0;
    uint32 releasedAt = 0;
    uint32 preparedAt = 0;
    bool protectionReady = false;
    bool active = false;
    bool returning = false;
};

struct TankHealerAssignment
{
    ObjectGuid healer;
    ObjectGuid target;
};

struct EarlyRearHealerAssignment
{
    ObjectGuid healer;
    ObjectGuid tank;
    ObjectGuid preparedHealer;
    ObjectGuid reserve;
    ObjectGuid reserveTarget;
    uint32 reserveHealAt = 0;
    bool rotated = false;
    bool rotationPending = false;
    bool preparingExchange = false;
    std::optional<Position> exchangePosition;
    uint8 corner = NoCorner;
};

struct InterruptedRearTank
{
    ObjectGuid guid;
    uint32 spline = 0;
};

enum class ZeliekWrathJump : uint8
{
    Unknown,
    Blocked,
    Clear
};

struct ZeliekWrathTarget
{
    ObjectGuid guid;
    std::array<float, 6> geometry;
    std::vector<ZeliekWrathJump> jumps;
};

struct ZeliekWrathSnapshot
{
    std::vector<ZeliekWrathTarget> targets;
    float jumpRadius = 0.0f;
    uint32 maxTargets = 0;
};

struct RaidPlan : DataMap::Base
{
    ObjectGuid group;
    ObjectGuid explicitMainTank;
    std::vector<Member> members;
    std::array<ObjectGuid, CornerCount> holders;
    std::array<ObjectGuid, CornerCount> openingHolders;
    std::array<TankHandoff, CornerCount> tankHandoffs;
    uint32 earlyRearSwapAt = 0;
    uint32 earlyRearMarkWindow = 0;
    uint32 earlyRearSecuredAt = 0;
    uint32 earlyRearProbeAt = 0;
    uint32 earlyRearProbeMarks = 0;
    uint32 earlyRearUncoveredAt = 0;
    std::array<uint32, 2> earlyRearSplines{};
    std::array<Position, 2> earlyRearDestinations{};
    std::array<bool, 2> earlyRearCrossings{};
    std::array<std::string_view, 2> earlyRearRouteBlocks{};
    std::array<InterruptedRearTank, 2> earlyRearInterruptedInPool{};
    std::array<uint32, 2> earlyRearReplanAt{};
    std::array<uint32, 2> earlyRearTaunts{};
    uint8 earlyRearReady = 0xff;
    uint8 earlyRearBlocked = 0;
    uint32 combatStartedAt = 0;
    uint32 sampledAt = 0;
    std::array<bool, CornerCount> reached = {};
    bool rearReleased = false;
    bool individualArmed = false;
    std::array<TankHealerAssignment, 2> rearHealing = {};
    std::array<EarlyRearHealerAssignment, 2> earlyRearHealing{};
    TankHealerAssignment mograineHealing{};
    std::array<ObjectGuid, 2> zeliekMelee;
    ZeliekWrathSnapshot zeliekWrath;
    std::size_t nextZeliekMelee = 0;
    Position zeliekMeleeWait = WaitingPosition;
    std::optional<OpeningPlan> opening;
    RearProtection rearProtection;
};

struct Assignment
{
    uint8 corner = NoCorner;
    uint8 supportSlot = NoSupportSlot;
    bool holder = false;
    bool opening = false;
    ObjectGuid targetHolder{};
    bool standby = false;
    uint8 clearingMarks = 0;
    bool individualArmed = false;
    std::optional<Position> stagedHealer{};
    bool stagedTank = false;
    bool openingThreat = false;
    bool sideHealer = false;
    ObjectGuid healingTarget{};
    uint32 frontOpeningAt = 0;
    bool frontHandoffThreat = false;
    bool managedTank = false;
    bool tankStandby = false;
    bool tankIncoming = false;
    uint8 tankReleasedMarks = 0;
    bool earlyRearSwap = false;
    bool earlyRearHealer = false;
    bool dedicatedRearHealer = false;
    bool reserveRearHealer = false;
};

struct WarriorStanceChange : DataMap::Base
{
    ShapeshiftForm original = FORM_NONE;
    uint32 instanceId = 0;
    uint32 openingStartedAt = 0;
};

RaidPlan* GetPlan(Player const& player);

struct CreatureLookup
{
    ObjectGuid guid;
    uint32 sampledAt = 0;
    uint32 seenAt = 0;
};

struct CreatureCache : DataMap::Base
{
    std::array<CreatureLookup, CornerCount * 2> entries;
};

Creature* FindEncounterCreature(Player& player, uint8 slot, uint32 entry);

bool IsAutonomousBot(Player* player);

bool CanAssign(Player* member, Player const& anchor);

InstanceScript* ActiveEncounter(Player* bot);

InstanceScript* OpeningInstance(Player* bot);

Bosses ReadBosses(Player* bot, InstanceScript& instance);

bool IsTank(Player* player, ObjectGuid explicitMainTank);

bool CanHold(Player* player);

uint32 RequiredHolderBuff(Player const& player);

Player* PlayerInRaid(Player& bot, ObjectGuid guid);

Player* HolderInRaid(Player& bot, ObjectGuid guid);

Player* RearHealingTarget(Player const& observer, Unit* victim);

bool RearTankCanBeHealedBy(Player const& healer, Player const* tank);

bool CanSustainHealingCoverage(Player const* healer);

bool CanCoverZeliekRaid(Player const* healer);

bool ApplyHolderBuff(PlayerbotAI& ai, uint32 spell, uint32 openingStartedAt = 0);

bool PrepareWarriorStances(Player& leader, RaidPlan const& plan, OpeningPlan const& opening);

Creature const* MarkCaster(Player* bot, Bosses const& bosses, uint8 corner);
float MarkRadius(uint8 corner);
uint8 MarksToClear(Player const& player, uint32 threshold = RotationStacks, uint8 clearing = 0);
bool OnlyMograineInFront(Bosses const& bosses);
bool OnlyZeliekAlive(Bosses const& bosses);

uint8 CollectProtectedMarks(Player& bot, Bosses const& bosses, uint8 marks, std::span<FourHorsemenMarkSource> sources);

std::optional<Position> TankReliefPosition(Player& tank, Creature const& boss, Bosses const& bosses);

struct RosterMember
{
    ObjectGuid guid;
    bool assistant;
};

struct OpeningRoster
{
    ObjectGuid mainTank;
    std::vector<RosterMember> members;
    std::atomic<bool> ready{false};
};

constexpr uint32 RosterRetryMs = 250;
constexpr uint32 RosterLifetimeMs = 1000;

OpeningRoster const* GetOpeningRoster(Player& bot);
void SelectOpeningHolders(Player& bot, RaidPlan& plan, OpeningRoster const& roster);

bool StartPlan(Player& bot, RaidPlan& plan, bool preparing = false);

void JoinLivePlan(Player& bot, RaidPlan& plan);

bool StartOpening(Player& coordinator, RaidPlan& plan, uint32 now);

bool NeedsAdditionalOpeningHealers(Player& coordinator, OpeningPlan const& opening);

bool OpeningExpired(OpeningPlan const& opening, uint32 now);

bool HasTimeRemaining(Player const& player, uint32 auraId, int32 minimumMs);

bool PrepareTankSupplies(Player& leader, RaidPlan const& plan, OpeningPlan& opening, uint32 now);

bool ConfirmFirstShadowProtection(Player& tank, RearProtection& protection, uint32 now);

void MeasureShadowProtection(Player& bot, RearProtection& protection);

bool OutsideOpeningAggro(Player const& member, Bosses const& bosses, G3D::Vector3 const& from, G3D::Vector3 const& to,
                         float margin);

bool WalkOpeningLeg(PlayerbotAI& ai, Player& member, Position const& destination, Bosses const& bosses,
                    OpeningMember& moving, float margin);

bool PlaceOpeningMember(OpeningMember& moving, Player& member, Bosses const& bosses, uint32 now);

bool HealsFromFlank(Player const& healer, Player const& tank, Position const& corner, bool& reachesCorner);

FourHorsemen40::Preparation DriveOpening(Player& leader, RaidPlan& plan, Bosses const& bosses, uint32 now);

struct OpeningTag
{
    Player* tank;
    Creature* boss;
    uint32 taunt;
    uint32 attack;
    uint8 corner;
};

inline std::array<uint8, CornerCount> constexpr OpeningTankCorners = {0, 1, 2, 3};

OpeningTag OpeningTagFor(Player& leader, RaidPlan const& plan, Bosses const& bosses, uint8 corner);

bool BuildFeralOpeningThreat(PlayerbotAI& ai, Creature& boss);

void StartFrontOpeningShot(OpeningTag const& tag);

void FinishOpeningTags(Player& leader, RaidPlan& plan, Bosses const& bosses);

bool TauntHorseman(PlayerbotAI& ai, Unit& target);

bool CanRetakeWithRighteousDefense(Unit const& victim, Creature& target);

bool CastRearTaunt(PlayerbotAI& ai, Creature& boss);

bool IsIsolatedForHammer(Creature const& target, Bosses const& bosses);

bool IsTauntAction(Action* action);

bool OnlyMograineInFront(Bosses const& bosses);

bool EarlyRearPhase(RaidPlan const& plan, Bosses const& bosses);

bool OnlyZeliekAlive(Bosses const& bosses);

uint8 FirstLivingCorner(Bosses const& bosses);

uint8 RearFocus(Bosses const& bosses);

Creature const* MarkCaster(Player* bot, Bosses const& bosses, uint8 corner);

float MarkRadius(uint8 corner);

uint8 MarksToClear(Player const& player, uint32 threshold, uint8 clearing);

uint8 DpsMarksToClear(Player& player, Bosses const& bosses, uint8 clearing);

bool DpsBossControlled(RaidPlan const& plan, Creature const* boss, uint8 corner);

Position const& FrontSupportPosition(uint8 corner, Player* player);

bool AtCorner(Creature const* boss, uint8 corner);

void StopRiderDamage(Player& player, Creature const* permitted);

bool IsEarlyRearHealer(RaidPlan const& plan, ObjectGuid guid);

bool HasDedicatedRearHealing(RaidPlan const& plan);

Player* ResolveEarlyHealer(Player& observer, ObjectGuid guid);

std::array<char const*, 2> RearHealingSpells(Player const& healer);

bool RearHealerReadyToCast(Player& healer, Player& tank);

bool RearReserveHealedRecently(EarlyRearHealerAssignment const& binding);

bool IsOnRearHealingFloor(Position const& position);

bool UnsafeRearHealingPosition(Position const& position, Bosses const& bosses, uint8 highMarks = 0);

bool IsEarlyRearReplacement(RaidPlan const& plan, uint8 corner, Unit const* victim);

ObjectGuid EarlyRearHealingPatient(Player& observer, RaidPlan const& plan, EarlyRearHealerAssignment const& binding,
                                   Unit const* originalVictim);

ObjectGuid RearHealingPatient(Player& observer, RaidPlan const& plan, Bosses const& bosses,
                              EarlyRearHealerAssignment const& binding);

Player* RearExchangeHealer(Player& observer, RaidPlan const& plan, Player const& tank);

Player* RearHandoffHealer(Player& observer, RaidPlan const& plan, uint8 corner);

bool RearExchangeCovered(Player& observer, RaidPlan const& plan, Player const& tank);

enum class RearHealerCoverage
{
    Unavailable,
    Planned,
    Live
};

RearHealerCoverage PrepareRearExchangeHealer(Player& observer, RaidPlan& plan, Player const& tank,
                                             Position const& exchangePad, Creature const* zeliek);

uint8 EarlyHealerHighMarks(Player& healer, Bosses const& bosses);

bool UnsafeRearHealingPosition(Position const& position, Bosses const& bosses, uint8 highMarks);

bool IsRearSpareHealer(Member const& member, RaidPlan const& plan, Bosses const& bosses);

void UpdateEarlyRearHealing(Player& observer, RaidPlan& plan, Bosses const& bosses);

void AllocateSupport(Player& bot, RaidPlan& plan, Bosses const& bosses);

bool OwnsTarget(Creature const* boss, ObjectGuid holder);

bool AtCorner(Creature const* boss, uint8 corner);

bool InZeliekDpsFlank(Position const& position, Unit const& zeliek, bool ranged);

bool InZeliekTankFlank(Position const& position, Creature const& zeliek);

Creature const* RearMarkSource(Player* bot, Bosses const& bosses, uint8 corner);

float MarkDistance(Position const& position, Creature const* source);

bool OutsideRearMark(Position const& position, Creature const* source);

bool InHandoffCorner(Position const& position, Creature const& boss, uint8 corner);

bool HealerCoversHandoffPad(Player const* healer, Player const& holder, Position const& pad,
                            Player const* incoming = nullptr);

Player* LocalHolderHealer(Player& observer, RaidPlan const& plan, Player const& holder, uint8 corner);

bool LocalIncomingHealthy(Player const& incoming, Player const& holder);

bool LocalHandoffReady(Player const& incoming, Player const& holder, Player const* healer, Position const& pad,
                       bool spreadForWrath);

void ReleaseTank(RaidPlan& plan, ObjectGuid guid, uint8 corner);

ObjectGuid ScheduledFrontReserve(RaidPlan const& plan, Bosses const& bosses, uint8 corner, ObjectGuid holder);

bool TankAvailable(RaidPlan const& plan, ObjectGuid guid, uint8 corner);

void RecoverHolder(Player& bot, RaidPlan& plan, Bosses const& bosses, uint8 corner);

void StopRearExchangePath(Player* tank, uint32 splineId);

void CloseEarlyRearExchange(RaidPlan& plan, uint32 now);

bool AtRearExchangePad(Player const& tank, RaidPlan const& plan, uint8 side);

struct EarlyRearRoute
{
    Position destination;
    Movement::PointsArray path;
    std::string_view block;
    bool crossesPool = false;
};

EarlyRearRoute PrepareEarlyRearRoute(Player& tank, FourHorsemen40Hazards& hazards, uint8 side, Position const& current,
                                     Player const* healer, float secondsToArrive = 0.0f);

void LogEarlyRearRouteBlock(Player const& tank, RaidPlan& plan, uint8 side, std::string_view reason);

void SetEarlyRearRoute(Player const& tank, RaidPlan& plan, uint8 side, EarlyRearRoute const& route);

bool HasSustainedHorsemanAggro(Creature const& rider, Player const& tank);

uint32 TimeToRearMark(Player const& tank, uint8 corner);

uint32 RearExchangeTimeRemaining(RaidPlan const& plan, uint32 now);

Player* FindRearReserve(Player& bot, RaidPlan const& plan, Bosses const& bosses, uint8 corner, ObjectGuid skip);
bool RearReserveAvailable(RaidPlan const& plan, Bosses const& bosses, Player* candidate, uint8 corner);

void PreparePartialRearRelief(Player& bot, RaidPlan& plan, Bosses const& bosses, uint8 corner, uint32 now);

void UpdateEarlyRearSwap(Player& bot, RaidPlan& plan, Bosses const& bosses, uint32 now);

bool RearReserveAvailable(RaidPlan const& plan, Bosses const& bosses, Player* candidate, uint8 corner,
                          Member const& member);

bool RearReserveAvailable(RaidPlan const& plan, Bosses const& bosses, Player* candidate, uint8 corner);

Player* FindRearReserve(Player& bot, RaidPlan const& plan, Bosses const& bosses, uint8 corner,
                        ObjectGuid skip = ObjectGuid::Empty);

void UpdateRearTankAssignments(Player& bot, RaidPlan& plan, Bosses const& bosses, uint32 now);

void UpdateTankAssignments(Player& bot, RaidPlan& plan, Bosses const& bosses, uint32 now);

void UpdateZeliekMelee(Player& bot, RaidPlan& plan, Bosses const& bosses);

std::vector<Unit const*> UpdateZeliekWrathChain(ZeliekWrathSnapshot& wrath, Creature& zeliek);

bool CanJumpZeliekWrath(ZeliekWrathSnapshot& wrath, std::span<Unit const* const> units, std::size_t origin,
                        std::size_t next);

std::optional<Position> RearOpeningHealPosition(Player& healer, RaidPlan const& plan, uint8 corner, uint8 slot);

Assignment AssignmentFor(Player& bot, Bosses const& bosses, Member*& plannedMember);
}  // namespace FourHorsemen40

#endif
