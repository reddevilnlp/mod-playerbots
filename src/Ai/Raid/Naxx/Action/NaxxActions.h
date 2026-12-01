/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXACTIONS_H
#define PLAYERBOTS_NAXXACTIONS_H

#include "Action.h"
#include "AttackAction.h"
#include "FoodActions.h"
#include "FourHorsemen40Helper.h"
#include "MovementActions.h"
#include "NaxxBossHelper.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "UseItemAction.h"

class GrobbulusGoBehindAction : public MovementAction
{
public:
    GrobbulusGoBehindAction(PlayerbotAI* botAI, float distance = 24.0f, float delta_angle = M_PI / 8)
        : MovementAction(botAI, "grobbulus go behind")
    {
        this->distance = distance;
        this->delta_angle = delta_angle;
    }
    virtual bool Execute(Event event);

protected:
    float distance, delta_angle;
};

class GrobbulusRotateAction : public RotateAroundTheCenterPointAction
{
public:
    GrobbulusRotateAction(PlayerbotAI* botAI)
        : RotateAroundTheCenterPointAction(botAI, "rotate grobbulus", 3281.23f, -3310.38f, 35.0f, 8, true, M_PI) {}
    virtual bool isUseful() override
    {
        return RotateAroundTheCenterPointAction::isUseful() && PlayerbotAI::IsMainTank(bot) &&
               AI_VALUE2(bool, "has aggro", "boss target");
    }
    uint32 GetCurrWaypoint() override;
};

class GrobbulusMoveCenterAction : public MoveInsideAction
{
public:
    GrobbulusMoveCenterAction(PlayerbotAI* botAI)
        : MoveInsideAction(botAI, Grobbulus40::CenterX, Grobbulus40::CenterY, 5.0f) {}
};

class GrobbulusMoveAwayAction : public MovementAction
{
public:
    GrobbulusMoveAwayAction(PlayerbotAI* botAI, float distance = 18.0f)
        : MovementAction(botAI, "grobbulus move away"), distance(distance)
    {
    }
    bool Execute(Event event) override;

private:
    float distance;
};

// Melee out of Slime Spray: the flank of Grobbulus himself, whatever the bot is hitting.
class Grobbulus40FlankAction : public RearFlankAction
{
public:
    Grobbulus40FlankAction(PlayerbotAI* botAI)
        : RearFlankAction(botAI, 0.0f, ANGLE_90_DEG, ANGLE_120_DEG, "grobbulus 40 flank")
    {
    }
    Unit* GetTarget() override { return AI_VALUE2(Unit*, "find target", "grobbulus"); }
};

// Naxx 40: a bot in a Poison Cloud, or on a move into one, leaves on a path checked clear of every cloud. It also
// works after the kill, while clouds still stand on the room floor.
class Grobbulus40LeaveCloudAction : public MovementAction
{
public:
    Grobbulus40LeaveCloudAction(PlayerbotAI* botAI) : MovementAction(botAI, "grobbulus 40 leave cloud") {}
    bool Execute(Event event) override;

private:
    bool Escape(G3D::Vector3 const& start, Grobbulus40::Cloud const& danger,
                std::vector<Grobbulus40::Cloud> const& clouds);
};

// One action for both roles: melee (and tanks) dance every phase, ranged/healers wait on the platform during the
// slow dance and only dance the fast one.
class HeiganDanceAction : public MovementAction
{
public:
    HeiganDanceAction(PlayerbotAI* botAI, bool ranged)
        : MovementAction(botAI, ranged ? "heigan dance ranged" : "heigan dance melee"), helper(botAI), ranged(ranged)
    {
    }
    bool Execute(Event event) override;

private:
    // Move to (near) the given dance waypoint. Returns true while a move had to be issued.
    bool MoveToWaypoint(uint32 index, float distance);
    bool MoveToPlatform(float distance);

    HeiganBossHelper helper;
    bool ranged;
    int32 lastWaypoint = -1;
};

class Heigan40TunnelHoldAction : public MovementAction
{
public:
    Heigan40TunnelHoldAction(PlayerbotAI* botAI) : MovementAction(botAI, "heigan 40 tunnel hold") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

// Fights only what comes to the hold spot; anything else would lead the bot back into the tunnel.
class Heigan40TunnelAttackAction : public AttackAction
{
public:
    Heigan40TunnelAttackAction(PlayerbotAI* botAI) : AttackAction(botAI, "heigan 40 tunnel attack") {}
    bool Execute(Event event) override;
};

class ThaddiusAttackNearestPetAction : public AttackAction
{
public:
    ThaddiusAttackNearestPetAction(PlayerbotAI* botAI) : AttackAction(botAI, "thaddius attack nearest pet"), helper(botAI) {}
    virtual bool Execute(Event event);
    virtual bool isUseful();

private:
    ThaddiusBossHelper helper;
};

// class ThaddiusMeleeToPlaceAction : public MovementAction
// {
// public:
//     ThaddiusMeleeToPlaceAction(PlayerbotAI* botAI) : MovementAction(botAI, "thaddius melee to place") {}
//     virtual bool Execute(Event event);
//     virtual bool isUseful();
// };

// class ThaddiusRangedToPlaceAction : public MovementAction
// {
// public:
//     ThaddiusRangedToPlaceAction(PlayerbotAI* botAI) : MovementAction(botAI, "thaddius ranged to place") {}
//     virtual bool Execute(Event event);
//     virtual bool isUseful();
// };

// Naxx 40: stop the swing, channel and pet that "thaddius 40 hold damage" found on a held add.
class Thaddius40StopDamageAction : public Action
{
public:
    Thaddius40StopDamageAction(PlayerbotAI* botAI) : Action(botAI, "thaddius 40 stop damage") {}
    bool Execute(Event event) override;
};

class ThaddiusMoveToPlatformAction : public MovementAction
{
public:
    ThaddiusMoveToPlatformAction(PlayerbotAI* botAI) : MovementAction(botAI, "thaddius move to platform") {}
    virtual bool Execute(Event event);
    virtual bool isUseful();
};

class ThaddiusMovePolarityAction : public MovementAction
{
public:
    ThaddiusMovePolarityAction(PlayerbotAI* botAI) : MovementAction(botAI, "thaddius move polarity") {}
    virtual bool Execute(Event event);
    virtual bool isUseful();
};

class RazuviousUseObedienceCrystalAction : public MovementAction
{
public:
    RazuviousUseObedienceCrystalAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "razuvious use obedience crystal"), helper(botAI)
    {
    }
    bool Execute(Event event) override;

private:
    RazuviousBossHelper helper;
};

class RazuviousTargetAction : public AttackAction
{
public:
    RazuviousTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "razuvious target"), helper(botAI) {}
    bool Execute(Event event) override;

private:
    RazuviousBossHelper helper;
};

// A roster priest keeps its own Understudy under Mind Control and fights Razuvious with it.
class Razuvious40MindControlAction : public MovementAction
{
public:
    Razuvious40MindControlAction(PlayerbotAI* botAI) : MovementAction(botAI, "razuvious 40 mind control") {}
    bool Execute(Event event) override;

private:
    bool ControlUnderstudy(Unit* understudy, Unit* razuvious);
    Unit* FindFreeUnderstudy();

    Razuvious40::MindControlRoster _roster;
    ObjectGuid _lastUnderstudy;  // freed by a refresh, so it is controlled again first
};

// The main tank stays on Razuvious as the backstop, assist tanks hold one spare Understudy each, DPS hit
// Razuvious only while he is held.
class Razuvious40ChooseTargetAction : public AttackAction
{
public:
    Razuvious40ChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "razuvious 40 choose target") {}
    bool Execute(Event event) override;
};

class Razuvious40HoldAttackAction : public Action
{
public:
    Razuvious40HoldAttackAction(PlayerbotAI* botAI) : Action(botAI, "razuvious 40 hold attack") {}
    bool Execute(Event event) override;
};

// Healers stand outside Mana Burn, on the side that keeps the most tanks in heal range.
class Razuvious40AvoidManaBurnAction : public MovementAction
{
public:
    Razuvious40AvoidManaBurnAction(PlayerbotAI* botAI) : MovementAction(botAI, "razuvious 40 avoid mana burn") {}
    bool Execute(Event event) override;
};

class FourHorsemenAttractAlternativelyAction : public AttackAction
{
public:
    FourHorsemenAttractAlternativelyAction(PlayerbotAI* botAI) : AttackAction(botAI, "four horsemen attract alternatively"), helper(botAI)
    {
    }
    bool Execute(Event event) override;

protected:
    FourHorsemenBossHelper helper;
};

class FourHorsemenAttackInOrderAction : public AttackAction
{
public:
    FourHorsemenAttackInOrderAction(PlayerbotAI* botAI) : AttackAction(botAI, "four horsemen attack in order"), helper(botAI) {}
    bool Execute(Event event) override;

protected:
    FourHorsemenBossHelper helper;
};

// class SapphironGroundMainTankPositionAction : public MovementAction
// {
// public:
//     SapphironGroundMainTankPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, "sapphiron ground main tank
//     position") {} virtual bool Execute(Event event);
// };

class SapphironGroundPositionAction : public MovementAction
{
public:
    SapphironGroundPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, "sapphiron ground position"), helper(botAI) {}
    bool Execute(Event event) override;

protected:
    SapphironBossHelper helper;
    bool Naxx40Position();
    bool MoveToLandingSpot();
    bool MoveToSpot(Position const& spot, MovementPriority priority)
    {
        return MoveTo(NAXX_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                      false, priority, true);
    }
};

class SapphironFlightPositionAction : public MovementAction
{
public:
    SapphironFlightPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, "sapphiron flight position"), helper(botAI) {}
    bool Execute(Event event) override;

protected:
    SapphironBossHelper helper;
    bool Naxx40Flight();
    bool StopCurrentMove();
    bool MoveToSpot(Position const& spot, MovementPriority priority)
    {
        return MoveTo(NAXX_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                      false, priority, true);
    }
};

// Naxx 40: out of a Blizzard or its Chill patches before the Chill aura lands, in either phase.
class Sapphiron40LeaveBlizzardAction : public MovementAction
{
public:
    Sapphiron40LeaveBlizzardAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "sapphiron 40 leave blizzard"), helper(botAI)
    {
    }
    bool isUseful() override;
    bool Execute(Event event) override;

private:
    SapphironBossHelper helper;
};

// class SapphironAvoidChillAction : public MovementAction
// {
// public:
//     SapphironAvoidChillAction(PlayerbotAI* botAI) : MovementAction(botAI, "sapphiron avoid chill") {}
//     virtual bool Execute(Event event);
// };

class KelthuzadChooseTargetAction : public AttackAction
{
public:
    KelthuzadChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "kel'thuzad choose target"), helper(botAI) {}
    virtual bool Execute(Event event);

private:
    bool HealFrostBlast();

    KelthuzadBossHelper helper;
    Kelthuzad40::ShackleRoster _shackleRoster;
};

class KelthuzadPositionAction : public MovementAction
{
public:
    KelthuzadPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, "kel'thuzad position"), helper(botAI) {}
    virtual bool Execute(Event event);

private:
    KelthuzadBossHelper helper;
    void GetRangedSpot(int32 index, float& distance, float& angle) const;
    bool Naxx40Escape();
    bool LaunchEscape(Movement::PointsArray points);
};

// Detonate Mana burns 10% of the target's mana and hits everyone around it for ten times that.
class KelthuzadDetonateManaAction : public MovementAction
{
public:
    KelthuzadDetonateManaAction(PlayerbotAI* botAI) : MovementAction(botAI, "kel'thuzad detonate mana") {}
    bool Execute(Event event) override;
};

// Naxx 40: a roster priest keeps the Guardian of its slot shackled, recasting before the Shackle runs out.
class Kelthuzad40ShackleAction : public MovementAction
{
public:
    Kelthuzad40ShackleAction(PlayerbotAI* botAI) : MovementAction(botAI, "kel'thuzad 40 shackle") {}
    bool isUseful() override;
    bool Execute(Event event) override;

private:
    Unit* FindGuardian();

    Kelthuzad40::ShackleRoster _roster;
};

class AnubrekhanChooseTargetAction : public AttackAction
{
public:
    AnubrekhanChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "anub'rekhan choose target") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

class AnubrekhanPositionAction : public RotateAroundTheCenterPointAction
{
public:
    AnubrekhanPositionAction(PlayerbotAI* botAI)
        : RotateAroundTheCenterPointAction(botAI, "anub'rekhan position", 3272.49f, -3476.27f, 45.0f, 16) {}
    bool Execute(Event event) override;

private:
    bool PositionNaxx40(Unit* boss);
    bool LaunchNaxx40(Unit* boss, float x, float y, float startDistance, bool swarm, bool tank);
};

class Naxx40SpiderTrashChooseTargetAction : public AttackAction
{
public:
    Naxx40SpiderTrashChooseTargetAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "naxx 40 spider trash choose target") {}
    bool Execute(Event event) override;
};

class Naxx40InterruptSpiderAcolyteAction : public Action
{
public:
    Naxx40InterruptSpiderAcolyteAction(PlayerbotAI* botAI) : Action(botAI, "naxx 40 interrupt spider acolyte") {}
    bool Execute(Event event) override;
};

// Steps out of a Deathknight Captain's or Unholy Axe's whirl to the nearest spot clear of it.
class Naxx40MilitaryStayClearAction : public MovementAction
{
public:
    Naxx40MilitaryStayClearAction(PlayerbotAI* botAI) : MovementAction(botAI, "naxx 40 military stay clear") {}
    bool Execute(Event event) override;
};

class Faerlina40ChooseTargetAction : public AttackAction
{
public:
    Faerlina40ChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "faerlina 40 choose target") {}
    bool Execute(Event event) override;
};

class Faerlina40HoldWorshipperAction : public MovementAction
{
public:
    Faerlina40HoldWorshipperAction(PlayerbotAI* botAI) : MovementAction(botAI, "faerlina 40 hold worshipper") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

class Maexxna40AttackWebWrapAction : public AttackAction
{
public:
    Maexxna40AttackWebWrapAction(PlayerbotAI* botAI) : AttackAction(botAI, "maexxna 40 attack web wrap") {}
    bool isUseful() override;
    bool Execute(Event event) override;

private:
    ObjectGuid _webWrap;
};

class Maexxna40WebSprayHotAction : public Action
{
public:
    Maexxna40WebSprayHotAction(PlayerbotAI* botAI) : Action(botAI, "maexxna 40 web spray hot") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

// Tanks: the main tank holds Noth, the assist tanks one add each. DPS kill the adds first.
class Noth40ChooseTargetAction : public AttackAction
{
public:
    Noth40ChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "noth 40 choose target") {}
    bool Execute(Event event) override;

private:
    Noth40::ThreatResetWindow _threatReset;
};

// Each decurser starts from its own slot in the cursed list, so 20 curses are not all cleansed on one player.
class Noth40RemoveCurseAction : public Action
{
public:
    Noth40RemoveCurseAction(PlayerbotAI* botAI) : Action(botAI, "noth 40 remove curse") {}
    bool Execute(Event event) override;
};

class Noth40HoldAttackAction : public Action
{
public:
    Noth40HoldAttackAction(PlayerbotAI* botAI) : Action(botAI, "noth 40 hold attack") {}
    bool Execute(Event event) override;
};

class GluthChooseTargetAction : public AttackAction
{
public:
    GluthChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "gluth choose target"), helper(botAI) {}
    bool Execute(Event event) override;

private:
    GluthBossHelper helper;
};

class GluthPositionAction : public RotateAroundTheCenterPointAction
{
public:
    GluthPositionAction(PlayerbotAI* botAI)
        : RotateAroundTheCenterPointAction(botAI, "gluth position", 3293.61f, -3149.01f, 12.0f, 12), helper(botAI) {}
    bool Execute(Event event) override;

private:
    GluthBossHelper helper;
};

class GluthSlowdownAction : public Action
{
public:
    GluthSlowdownAction(PlayerbotAI* botAI) : Action(botAI, "gluth slowdown"), helper(botAI) {}
    bool Execute(Event event) override;

private:
    GluthBossHelper helper;
};

// Walks into reach when needed, so it does not depend on the current target.
class Gluth40TranquilizingShotAction : public MovementAction
{
public:
    Gluth40TranquilizingShotAction(PlayerbotAI* botAI) : MovementAction(botAI, "gluth 40 tranquilizing shot") {}
    bool Execute(Event event) override;
};

class Gluth40FearWardAction : public MovementAction
{
public:
    Gluth40FearWardAction(PlayerbotAI* botAI) : MovementAction(botAI, "gluth 40 fear ward") {}
    bool Execute(Event event) override;

private:
    Gluth40::FearWardRoster _roster;
};

class LoathebPositionAction : public MovementAction
{
public:
    LoathebPositionAction(PlayerbotAI* botAI) : MovementAction(botAI, "loatheb position"), helper(botAI) {}
    virtual bool Execute(Event event);

private:
    LoathebBossHelper helper;
};

class LoathebChooseTargetAction : public AttackAction
{
public:
    LoathebChooseTargetAction(PlayerbotAI* botAI) : AttackAction(botAI, "loatheb choose target"), helper(botAI) {}
    virtual bool Execute(Event event);

private:
    Unit* FindBloomSpore(GuidVector const& attackers, Unit* boss);
    LoathebBossHelper helper;
};

class Loatheb40HealerAttackAction : public Action
{
public:
    Loatheb40HealerAttackAction(PlayerbotAI* botAI) : Action(botAI, "loatheb 40 healer attack"), helper(botAI) {}
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    LoathebBossHelper helper;
};

class Loatheb40ShadowProtectionPotionAction : public UseItemAction
{
public:
    Loatheb40ShadowProtectionPotionAction(PlayerbotAI* botAI)
        : UseItemAction(botAI, "loatheb 40 shadow protection potion", true, "shadow protection potion")
    {
    }
    bool isUseful() override;
};

class Patchwerk40SoakAction : public AttackAction
{
public:
    Patchwerk40SoakAction(PlayerbotAI* botAI) : AttackAction(botAI, "patchwerk 40 soak") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// A melee DPS too close to the tanks' threat stops hitting and stands just out of melee range.
class Patchwerk40StepOutAction : public MovementAction
{
public:
    Patchwerk40StepOutAction(PlayerbotAI* botAI) : MovementAction(botAI, "patchwerk 40 step out") {}
    bool Execute(Event event) override;
};

// Naxxramas 40 Four Horsemen. One planner per bot computes the tick's assignment; the job actions
// run one part of it each, in their own relevance.
namespace FourHorsemen40
{
class AssignHorsemenAction final : public MovementAction
{
    class HorsemenAttack final : public AttackAction
    {
    public:
        explicit HorsemenAttack(PlayerbotAI* ai) : AttackAction(ai, JobName(Job::Attack)) {}
        using AttackAction::Attack;
    };

    enum class MeteorResponse
    {
        Ignore,
        Hold,
        Move
    };

    enum class RearHealCast
    {
        Normal,
        StopIfNeeded,
        InstantOnly
    };

    struct TickPlan
    {
        Assignment assignment;
        std::array<ObjectGuid, CornerCount> bosses;
        ObjectGuid target;
        Position position;
        std::array<FourHorsemenMarkSource, CornerCount + 4> protectedMarks;
        uint8 protectedMarkCount = 0;
        bool dynamicDamage = false;
        bool movingToWaitingPosition = false;
        bool zeliekRanged = false;
        std::array<Position, 2> const* zeliekLane = nullptr;
        bool returningFromZeliek = false;
        std::optional<std::size_t> zeliekRaidHealPad;
        bool markRest = false;
        bool centerMovement = false;
        bool centerRetreat = false;
        uint8 centerOrigin = NoCorner;
        bool ready = false;
        bool finished = false;
    };

public:
    explicit AssignHorsemenAction(PlayerbotAI* ai);

    bool isUseful() override;

    bool Execute(Event /*event*/) override;

    bool IsUseful(Job job) const;

    bool Execute(Job job);

    bool AllowsOffense(Unit const* target) const;

    bool HoldingCorner() const;
    bool HoldingRearCorner() const;
    bool DamageWaitingAtCenter() const;
    bool AllowsGroupHeal(Unit const* target) const;

private:
    bool PrepareCenter(Member& member, uint8 destination, uint8 marks, bool standby = false);

    void LogCenter(char const* event, Member const& member) const;

    bool MoveThroughCenter();

    bool AvoidVoidZone();

    Creature* Resolve(ObjectGuid guid) const;

    InterruptedRearTank* InterruptedRearTankInPool() const;

    std::span<FourHorsemenMarkSource const> ProtectedMarks() const;

    void PrepareZeliekWrathAvoidance(RaidPlan& plan, Creature& zeliek);

    void PlanZeliekRaidHealing(Member& member, Bosses const& bosses);

    std::span<Position const> ZeliekApproachLane();

    std::span<Position const> ZeliekRetreatLane() const;

    std::string_view ZeliekRangedRetreatReason(RaidPlan const& plan, Creature const& zeliek);

    bool TryDpsTarget(RaidPlan const& plan, Member& member, Creature* target, uint8 corner, bool ranged,
                      Unit const* wrathVictim, bool finalZeliek);

    void PlanDps(Member& member, Bosses const& bosses);

    Bosses ResolveBosses() const;

    bool ClearMarks();

    bool SoakMeteor();

    bool CoverRearTank();

    bool IsRearExchangeHealer(RaidPlan const* plan) const;

    bool CheckRearHealerMarks(Bosses const& bosses, RaidPlan const* plan) const;

    bool FollowingRearExchangeHealerPath(std::span<FourHorsemenMarkSource const> avoid);

    bool IsMovingAlongRearExchangeHealerPath() const;

    Player* DoubleTargetedRearTank(ObjectGuid const& assignedTank) const;

    bool AvoidRearExchangeHealerPool(bool helpingExchange);

    bool MoveRearExchangeHealer(Player& tank, Position const* station, bool preparingExchange, bool needsApproach,
                                float range, std::span<FourHorsemenMarkSource const> avoid,
                                std::function<bool(Position const&)> const& usable);

    bool DescendRearHealerReserve(Player& tank, std::span<FourHorsemenMarkSource const> avoid, Bosses const& bosses);

    bool CoverEarlyRearTank();

    bool MoveToZeliekHealingRange(Player& tank);

    bool ControlScheduledRearTank(Creature& target, RaidPlan& plan);

    bool ControlScheduledTank(Creature& target, RaidPlan& plan);

    bool FollowingEarlyRearRoute(RaidPlan& plan, uint8 side);

    bool ResumeEarlyRearApproach(RaidPlan& plan, uint8 side);

    float EarlyRearApproachSeconds(RaidPlan const& plan) const;

    bool ControlEarlyRearExchange(Creature& target, RaidPlan& plan);

    bool ControlTank();

    bool TakePosition();

    bool WalkRearReturn(RaidPlan const& plan, Position const& point);

    bool AttackAssignedHorseman();

    bool HealRearTank(Player& tank, RearHealCast cast = RearHealCast::Normal, bool confirmCoverage = false);

    MeteorResponse RespondToMeteor(Assignment const& assignment, Bosses const& bosses);

    bool BuildFrontWarriorThreat(Creature& target, uint32 openingAt);

    Position SpacedBlaumeuxPosition(Position const& center, float radius);

    Position RearDestination(uint8 corner, Creature const* otherMark);

    bool WalkTo(Position const& position, bool checkedGround = false);

    void DropAttack();

    TickPlan _tick;
    uint8 _corner = NoCorner;
    bool _holder = false;
    bool _fighting = false;
    bool _centerRouteBlocked = false;
    uint32 _lastMeteorMove = 0;
    std::optional<Position> _lastRearDestination;
    Position _earlyRearHealerDestination;
    ObjectGuid _earlyRearHealerPatient;
    uint32 _earlyRearHealerSpline = 0;
    uint32 _earlyRearHealerProbeAt = 0;
    bool _earlyRearHealerCrossing = false;
    uint8 _rearHealerDescentCorner = NoCorner;
    std::array<uint32, ZeliekRaidHealPads.size()> _blockedZeliekHealAt{};
    std::array<uint32, CornerCount> _lastDpsSearch{};
    std::vector<FourHorsemenMarkSource> _zeliekWrathAvoid;
    std::array<Position, 2> const* _zeliekEnteredLane = nullptr;
    HorsemenAttack _attack;
    FourHorsemen40Hazards _hazards;
};
}  // namespace FourHorsemen40

class FourHorsemen40JobAction : public Action
{
public:
    FourHorsemen40JobAction(PlayerbotAI* botAI, FourHorsemen40::Job job)
        : Action(botAI, FourHorsemen40::JobName(job)), _job(job)
    {
    }
    bool isUseful() override;
    bool Execute(Event event) override;

private:
    FourHorsemen40::AssignHorsemenAction* GetPlanner() const;

    FourHorsemen40::Job const _job;
};

class FourHorsemen40PrepareOpeningAction : public Action
{
public:
    FourHorsemen40PrepareOpeningAction(PlayerbotAI* botAI) : Action(botAI, "naxx40 horsemen prepare opening") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

class FourHorsemen40StagePullHolderAction : public Action
{
public:
    FourHorsemen40StagePullHolderAction(PlayerbotAI* botAI) : Action(botAI, "naxx40 horsemen stage pull holder") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

class FourHorsemen40CoordinatedPullAction : public Action
{
public:
    FourHorsemen40CoordinatedPullAction(PlayerbotAI* botAI) : Action(botAI, "naxx40 horsemen coordinated pull") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

class FourHorsemen40RestoreStanceAction : public Action
{
public:
    FourHorsemen40RestoreStanceAction(PlayerbotAI* botAI) : Action(botAI, "naxx40 horsemen restore stance") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

class FourHorsemen40TankWorldBuffsAction : public Action
{
public:
    FourHorsemen40TankWorldBuffsAction(PlayerbotAI* botAI) : Action(botAI, "naxx40 horsemen tank world buffs") {}
    bool isUseful() override;
    bool Execute(Event event) override;
};

// Eat or drink to full inside the gate while the opening muster rests.
template <class NativeAction>
class FourHorsemen40OpeningRestAction : public NativeAction
{
public:
    FourHorsemen40OpeningRestAction(PlayerbotAI* botAI, std::string const name, bool (*condition)(Player*))
        : NativeAction(botAI), _name(name), _condition(condition)
    {
    }
    std::string const getName() override { return _name; }
    bool isUseful() override { return _condition(this->bot) && NativeAction::isUseful(); }

private:
    std::string const _name;
    bool (*const _condition)(Player*);
};

#endif
