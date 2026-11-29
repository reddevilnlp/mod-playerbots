/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <limits>
#include <list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "AiFactory.h"
#include "AttackAction.h"
#include "CellImpl.h"
#include "DisableMgr.h"
#include "DruidShapeshiftActions.h"
#include "EncounterHelpers.h"
#include "FourHorsemen40Hazards.h"
#include "FourHorsemen40Helper.h"
#include "FourHorsemen40Opening.h"
#include "GenericSpellActions.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MoveSplineInit.h"
#include "Multiplier.h"
#include "NaxxActions.h"
#include "ObjectAccessor.h"
#include "PathGenerator.h"
#include "PetsAction.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "Strategy.h"
#include "ThreatManager.h"
#include "Timer.h"
#include "UnitScript.h"
#include "UseItemAction.h"
#include "WorldBuffAction.h"

namespace FourHorsemen40
{
AssignHorsemenAction::AssignHorsemenAction(PlayerbotAI* ai)
    : MovementAction(ai, JobName(Job::Assign)), _attack(ai), _hazards(ai)
{
}

bool AssignHorsemenAction::isUseful() { return ActiveEncounter(bot) && bot->IsAlive() && bot->IsInCombat(); }

bool AssignHorsemenAction::Execute(Event /*event*/)
{
    _tick = {};
    _zeliekWrathAvoid.clear();
    InstanceScript* instance = ActiveEncounter(bot);
    if (!instance || !bot->IsAlive() || !bot->IsInCombat() ||
        !EncounterHelpers::IsEncounterInProgress(bot, NaxxramasMap))
        return false;

    Bosses const bosses = ReadBosses(bot, *instance);
    Member* plannedMember = nullptr;
    Assignment const& assignment = _tick.assignment = AssignmentFor(*bot, bosses, plannedMember);
    _corner = assignment.corner;
    _holder = assignment.holder;
    _fighting = false;
    if (!plannedMember || _corner == NoCorner)
        return false;
    bool const soloZeliek = OnlyZeliekAlive(bosses);
    if (!soloZeliek)
        _zeliekEnteredLane = nullptr;
    bool const raidHealing =
        soloZeliek && !_holder && !assignment.sideHealer && !assignment.earlyRearHealer && PlayerbotAI::IsHeal(bot);
    if (!raidHealing)
        plannedMember->zeliekRaidHealPosition.reset();
    if (soloZeliek && assignment.managedTank)
        _tick.zeliekLane = &ZeliekMeleeLane;

    for (uint8 index = 0; index < CornerCount; ++index)
        if (bosses[index])
            _tick.bosses[index] = bosses[index]->GetGUID();

    bool const ownsLiveRider =
        assignment.managedTank &&
        std::ranges::any_of(bosses, [&](Creature const* rider) { return rider && rider->GetVictim() == bot; });
    if (assignment.tankStandby && ownsLiveRider)
    {
        _tick.position = bot->GetPosition();
        _tick.ready = true;
        _tick.markRest = true;
        return false;
    }
    bool const earlyRearTank = _holder && _corner >= BlaumeuxCorner && EarlyRearPhase(*GetPlan(*bot), bosses);
    bool const rearRelief = assignment.tankIncoming && _corner >= BlaumeuxCorner && !assignment.tankReleasedMarks &&
                            !plannedMember->centerMarks;
    if (rearRelief)
    {
        plannedMember->centerPending = false;
        plannedMember->centerInitialized = true;
        plannedMember->centerDestination = _corner;
    }
    if (assignment.managedTank && !ownsLiveRider && !earlyRearTank && !rearRelief &&
        PrepareCenter(*plannedMember, assignment.corner, assignment.tankReleasedMarks, assignment.tankStandby))
    {
        _tick.returningFromZeliek =
            soloZeliek && (_tick.centerOrigin == ZeliekCorner || (assignment.tankReleasedMarks & (1u << ZeliekCorner)));
        return false;
    }
    if (assignment.managedTank && (!plannedMember->centerInitialized || earlyRearTank) && !assignment.earlyRearSwap)
    {
        plannedMember->centerInitialized = true;
        plannedMember->centerDestination = assignment.corner;
    }
    if (assignment.reserveRearHealer && assignment.standby &&
        PrepareCenter(*plannedMember, NoCorner, assignment.clearingMarks, true))
        return false;
    if (assignment.earlyRearHealer)
    {
        if (!assignment.standby)
        {
            plannedMember->centerInitialized = true;
            plannedMember->centerDestination = _corner;
        }
        plannedMember->centerPending = false;
        plannedMember->centerMarks = 0;
    }
    if (!_holder && PlayerbotAI::IsHeal(bot) && !assignment.earlyRearHealer)
    {
        uint8 const destination = raidHealing ? ZeliekCorner : (assignment.standby ? NoCorner : _corner);
        bool const standby = !raidHealing && assignment.standby && plannedMember->centerInitialized;
        if (PrepareCenter(*plannedMember, destination, assignment.clearingMarks, standby))
        {
            plannedMember->zeliekRaidHealPosition.reset();
            return false;
        }
        if (raidHealing)
        {
            PlanZeliekRaidHealing(*plannedMember, bosses);
            return false;
        }
    }
    if (!_holder && !PlayerbotAI::IsHeal(bot))
    {
        PlanDps(*plannedMember, bosses);
        return false;
    }

    uint8 const corner = _corner;
    bool const holder = _holder;
    _tick.markRest = assignment.earlyRearHealer && assignment.standby && assignment.clearingMarks;
    _tick.ready = true;
    if (_tick.markRest)
    {
        DropAttack();
        _tick.position = bot->GetPosition();
        return false;
    }

    bool const standby = assignment.standby;
    Creature* const target = standby ? nullptr : bosses[corner];
    bool const pairAlive = target || bosses[corner ^ 1];
    bool const rearHolder = holder && corner >= 2;
    uint8 const supportCorner = corner;
    Position const& cornerSpot = !holder && corner >= 2 && assignment.supportSlot < RearSupport[0].size()
                                     ? RearSupport[supportCorner - 2][assignment.supportSlot]
                                     : Horsemen[corner].corner;
    Position position = !holder && assignment.opening ? OpeningCamp
                        : !standby && pairAlive       ? cornerSpot
                                                      : WaitingPosition;
    if (holder && corner < 2 && pairAlive)
        position = FrontHolderPads[corner];
    if (!holder && corner < 2 && !standby && pairAlive)
        position = FrontSupportPosition(corner, bot);
    if (assignment.stagedHealer)
        position = *assignment.stagedHealer;
    if (assignment.sideHealer)
        position = bot->GetPosition();
    else if (!holder && target && corner == 2 && assignment.supportSlot == NoSupportSlot && AtCorner(target, corner))
        position =
            assignment.individualArmed ? SpacedBlaumeuxPosition(target->GetPosition(), 3.0f) : target->GetPosition();
    if (rearHolder && pairAlive)
    {
        position = RearDestination(corner, RearMarkSource(bot, bosses, corner ^ 1));
        if (!_lastRearDestination || _lastRearDestination->GetExactDist(position) > CornerArrival)
        {
            _lastRearDestination = position;
            LOG_INFO("playerbots", "[Naxx40] Horsemen rear instance={} {} routes to {} pad ({:.2f}, {:.2f}, {:.2f})",
                     bot->GetInstanceId(), bot->GetName(), Horsemen[corner].name, position.GetPositionX(),
                     position.GetPositionY(), position.GetPositionZ());
        }
    }
    if (holder && target && RearFocus(bosses) == corner && target->GetVictim() == bot && AtCorner(target, corner))
        position = soloZeliek && !InZeliekTankFlank(*bot, *target) ? Horsemen[corner].corner : bot->GetPosition();
    if (holder && target)
    {
        Unit const* const victim = bot->GetVictim();
        Unit const* const cachedTarget = AI_VALUE(Unit*, "current target");
        if ((victim && victim != target) || (cachedTarget && cachedTarget != target))
            DropAttack();
    }
    if (holder && target)
    {
        TankHandoff const& handoff = GetPlan(*bot)->tankHandoffs[corner];
        bool const takingOver =
            handoff.tauntAt && target->GetVictim() && target->GetVictim()->GetGUID() == handoff.incoming;
        _fighting = assignment.earlyRearSwap ? target->GetVictim() == bot && bot->IsWithinMeleeRange(target)
                    : takingOver             ? target->GetVictim() == bot
                                             : !assignment.tankIncoming;
        if (!_fighting)
            DropAttack();
    }
    else
        _fighting = target && AtCorner(target, corner) && OwnsTarget(target, assignment.targetHolder);
    _tick.position = position;
    if (target)
        _tick.target = target->GetGUID();
    return false;
}

bool AssignHorsemenAction::IsUseful(Job job) const
{
    if (!_tick.ready || _tick.finished || !ActiveEncounter(bot) || !bot->IsAlive() || !bot->IsInCombat())
        return false;
    if (_tick.centerRetreat)
        return job == Job::ClearMarks;
    if (job == Job::VoidZone &&
        (IsMovingAlongRearExchangeHealerPath() || _hazards.HasActiveRearExchangeExit(*bot) ||
         _hazards.HasActiveRearRenditionPath(*bot) || (_tick.centerMovement && InterruptedRearTankInPool())))
        return true;
    if (_tick.centerMovement)
        return job == Job::ClearMarks || (job == Job::VoidZone && !_tick.centerRetreat &&
                                          _tick.centerOrigin >= BlaumeuxCorner && _tick.centerOrigin < CornerCount);
    if (_tick.markRest)
        return job == Job::VoidZone || job == Job::ClearMarks ||
               (_tick.dynamicDamage && !_tick.assignment.clearingMarks && job == Job::Meteor);
    switch (job)
    {
        case Job::VoidZone:
            return true;
        case Job::Position:
            return !_tick.assignment.tankIncoming && !_tick.assignment.earlyRearSwap &&
                   (_tick.movingToWaitingPosition || !_tick.dynamicDamage || (!_fighting && !_tick.target.IsEmpty()));
        case Job::Meteor:
            return !_holder && (_tick.dynamicDamage ||
                                (_corner < 2 && !_tick.assignment.standby && !_tick.assignment.clearingMarks));
        case Job::RearTankCoverage:
            return _tick.assignment.sideHealer;
        case Job::TankControl:
            return _holder && !_tick.target.IsEmpty();
        case Job::Attack:
            return _fighting && !_tick.target.IsEmpty() && !PlayerbotAI::IsHeal(bot);
        default:
            return false;
    }
}

bool AssignHorsemenAction::Execute(Job job)
{
    if (!IsUseful(job))
        return false;
    switch (job)
    {
        case Job::VoidZone:
            return AvoidVoidZone();
        case Job::ClearMarks:
            return _tick.centerMovement ? MoveThroughCenter() : ClearMarks();
        case Job::Meteor:
            return SoakMeteor();
        case Job::RearTankCoverage:
            return CoverRearTank();
        case Job::TankControl:
            return ControlTank();
        case Job::Position:
            return TakePosition();
        case Job::Attack:
            return AttackAssignedHorseman();
        default:
            return false;
    }
}

bool AssignHorsemenAction::AllowsOffense(Unit const* target) const
{
    if (_tick.centerMovement || !_fighting || !target || !target->IsAlive())
        return false;
    if (!_tick.dynamicDamage)
        return _corner != NoCorner && target->GetEntry() == Horsemen[_corner].entry;
    RaidPlan const* const plan = GetPlan(*bot);
    return target->GetGUID() == _tick.target && plan && DpsBossControlled(*plan, target->ToCreature(), _corner);
}

bool AssignHorsemenAction::HoldingCorner() const { return _holder; }

bool AssignHorsemenAction::HoldingRearCorner() const { return _holder && _corner >= 2 && _corner < CornerCount; }

bool AssignHorsemenAction::DamageWaitingAtCenter() const { return _tick.dynamicDamage && _tick.centerMovement; }

bool AssignHorsemenAction::AllowsGroupHeal(Unit const* target) const
{
    Assignment const& assignment = _tick.assignment;
    return (!assignment.dedicatedRearHealer && !assignment.reserveRearHealer) || target == bot ||
           (target && target->GetGUID() == assignment.healingTarget);
}

bool AssignHorsemenAction::PrepareCenter(Member& member, uint8 destination, uint8 marks, bool standby)
{
    bool const firstAssignment = !member.centerInitialized;
    if (destination != NoCorner)
        member.centerInitialized = true;
    bool const changed = destination != NoCorner && member.centerDestination != destination;
    if (changed && !member.centerPending)
        member.centerOrigin = member.centerDestination;
    if (destination != NoCorner)
        member.centerDestination = destination;

    uint8 const previousMarks = member.centerMarks;
    member.centerMarks |= marks;
    for (uint8 corner = 0; corner < CornerCount; ++corner)
        if ((member.centerMarks & (1u << corner)) && !bot->HasAura(Horsemen[corner].mark))
            member.centerMarks &= ~(1u << corner);

    bool const startingRetreat = member.centerMarks && !previousMarks;
    bool const atCenter = bot->GetExactDist(TransitionCenter) <= CornerArrival;
    bool const startingStandby = standby && !atCenter && !member.centerPending;
    if (startingStandby && !changed)
        member.centerOrigin = member.centerDestination;
    if ((changed && !firstAssignment) || startingRetreat || startingStandby)
    {
        member.centerPending = true;
        _centerRouteBlocked = false;
        LogCenter("starts", member);
    }
    if (previousMarks && !member.centerMarks)
        LogCenter("marks expired", member);

    if (member.centerPending && atCenter)
    {
        member.centerPending = false;
        _centerRouteBlocked = false;
        LogCenter("arrived", member);
    }
    if (!member.centerPending && !member.centerMarks && !standby)
    {
        _centerRouteBlocked = false;
        return false;
    }

    if (!PlayerbotAI::IsHeal(bot))
        DropAttack();
    _fighting = false;
    _tick.ready = true;
    _tick.centerMovement = true;
    _tick.centerRetreat = member.centerMarks != 0;
    _tick.centerOrigin = member.centerOrigin;
    return true;
}

void AssignHorsemenAction::LogCenter(char const* event, Member const& member) const
{
    char const* destination =
        member.centerDestination < CornerCount ? Horsemen[member.centerDestination].name : "standby";
    LOG_INFO("playerbots",
             "[Naxx40] Horsemen instance={} center {} {} destination={} marks={} ({:.2f}, {:.2f}, {:.2f})",
             bot->GetInstanceId(), event, bot->GetName(), destination, member.centerMarks, bot->GetPositionX(),
             bot->GetPositionY(), bot->GetPositionZ());
}

bool AssignHorsemenAction::MoveThroughCenter()
{
    bool crossesVoid = false;
    if (_hazards.ContinueCenterRetreat(*bot, _tick.centerRetreat, crossesVoid))
        return crossesVoid || !PlayerbotAI::IsHeal(bot);

    bool const atCenter = bot->GetExactDist(TransitionCenter) <= CornerArrival;
    std::span<Position const> const lane = ZeliekRetreatLane();
    auto const walkRetreatWaypoint = [&]()
    {
        if (lane.empty())
            return false;

        std::array<Position, 3> const alternatives = {lane.front(), lane.back(), TransitionCenter};
        for (Position const& waypoint : lane)
            if (_hazards.WalkToFixedPoint(*bot, waypoint, CornerArrival, true, alternatives))
                return true;
        return false;
    };
    if (_hazards.HasActiveRearExchangeExit(*bot) || !_hazards.IsSafeFromVoidDamage(*bot, bot->GetPosition()))
    {
        if (_tick.centerRetreat && !atCenter && !_hazards.IsEscapingRearExchangeVoidZone(*bot))
        {
            if (walkRetreatWaypoint() || _hazards.WalkToFixedPoint(*bot, TransitionCenter, CornerArrival, true))
                return true;
        }
        return _hazards.EscapeRearExchangeVoidZone(*bot, atCenter ? nullptr : &TransitionCenter);
    }

    if (atCenter)
    {
        if (bot->isMoving())
        {
            bot->GetMotionMaster()->Clear();
            bot->StopMoving();
        }
        bool const unsafe = !_hazards.IsSafeFromVoidZones(*bot, bot->GetPosition());
        if (unsafe && !_centerRouteBlocked)
            LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} center occupied by a Void Zone for {}",
                     bot->GetInstanceId(), bot->GetName());
        _centerRouteBlocked = unsafe;
        return false;
    }
    if (!_tick.centerRetreat && PlayerbotAI::IsHeal(bot))
        for (CurrentSpellTypes slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
            if (Spell const* spell = bot->GetCurrentSpell(slot); spell && spell->GetSpellInfo()->IsPositive())
                return false;

    // Merge the two flank routes only on the final approach to the fixed center.
    if (_tick.returningFromZeliek && _tick.zeliekLane)
    {
        if (_hazards.WalkRear(*bot, TransitionCenter, CornerArrival, true, 0.0f, {}, nullptr, true, lane))
            return true;
        if (_tick.centerRetreat && walkRetreatWaypoint())
            return true;
    }

    uint32 const previousSpline = bot->movespline->GetId();
    bool const walking = _hazards.WalkToFixedPoint(*bot, TransitionCenter, CornerArrival, _tick.centerRetreat);
    if (!walking && !_centerRouteBlocked)
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} center route blocked for {} ({:.2f}, {:.2f}, {:.2f})",
                 bot->GetInstanceId(), bot->GetName(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    _centerRouteBlocked = !walking;
    return walking && (!PlayerbotAI::IsHeal(bot) || bot->movespline->GetId() != previousSpline);
}

bool AssignHorsemenAction::AvoidVoidZone()
{
    if (_hazards.HasActiveRearExchangeExit(*bot) && _hazards.EscapeRearExchangeVoidZone(*bot))
        return true;
    if (InterruptedRearTank* const interrupted = InterruptedRearTankInPool())
    {
        if (_hazards.EscapeRearExchangeVoidZone(*bot))
            return true;
        StopRearExchangePath(bot, interrupted->spline);
        *interrupted = {};
    }
    if (_tick.assignment.earlyRearSwap)
    {
        if (_hazards.IsSafeFromVoidZones(*bot, bot->GetPosition()))
            return false;
        RaidPlan& plan = *GetPlan(*bot);
        uint8 const side = (_corner ^ 1) - BlaumeuxCorner;
        if (FollowingEarlyRearRoute(plan, side))
            return !_hazards.IsSafeFromVoidDamage(*bot, bot->GetPosition());
        return _hazards.EscapeRearExchangeVoidZone(*bot);
    }
    if (_hazards.HasActiveRearRenditionPath(*bot))
    {
        RaidPlan const& plan = *GetPlan(*bot);
        Player const* const healer = _tick.assignment.tankIncoming && _corner >= BlaumeuxCorner && _corner < CornerCount
                                         ? RearHandoffHealer(*bot, plan, _corner)
                                         : RearExchangeHealer(*bot, plan, *bot);
        FourHorsemenRearCrossing crossing{healer != nullptr, healer, HealerCoverageRange};
        if (_tick.zeliekLane && _tick.assignment.tankIncoming)
            if (Player const* holder = HolderInRaid(*bot, plan.holders[_corner]))
            {
                crossing.secondsToArrive = std::max(1u, TimeToRearMark(*holder, _corner)) / 1000.0f;
                crossing.allowDryApproachAcrossMark = true;
            }
        return _hazards.AvoidVoidOnRearRenditionPath(*bot, crossing);
    }
    if (_tick.assignment.tankIncoming && _corner >= BlaumeuxCorner && _corner < CornerCount &&
        !_hazards.IsSafeFromVoidDamage(*bot, bot->GetPosition()))
        return _hazards.EscapeRearExchangeVoidZone(*bot);
    if (!IsMovingAlongRearExchangeHealerPath())
        _earlyRearHealerSpline = 0;
    if (_earlyRearHealerSpline || _tick.assignment.dedicatedRearHealer || _tick.assignment.reserveRearHealer)
    {
        bool const helpingExchange = IsRearExchangeHealer(GetPlan(*bot));
        if (_earlyRearHealerSpline || helpingExchange)
            return AvoidRearExchangeHealerPool(helpingExchange);
    }
    if (_tick.assignment.reserveRearHealer && _tick.assignment.standby)
        return _hazards.EscapeVoidZones(*bot, TransitionCenter, VoidEscapeCornerRadius);
    uint8 const cornerIndex = _tick.centerMovement ? _tick.centerOrigin : _corner;
    if (cornerIndex >= BlaumeuxCorner && cornerIndex < CornerCount)
    {
        Position const& corner = !_tick.centerMovement && _tick.assignment.supportSlot < NoSupportSlot && !_holder
                                     ? RearSupport[cornerIndex - BlaumeuxCorner][_tick.assignment.supportSlot]
                                     : Horsemen[cornerIndex].corner;
        if (_tick.centerMovement && bot->GetExactDist(corner) > RearCornerRange)
            return false;
        return _hazards.EscapeCornerVoidZones(*bot, corner, TransitionCenter, RearCornerRange);
    }
    return _hazards.EscapeVoidZones(*bot, _tick.position, VoidEscapeCornerRadius);
}

Creature* AssignHorsemenAction::Resolve(ObjectGuid guid) const
{
    return guid.IsEmpty() ? nullptr : bot->GetMap()->GetCreature(guid);
}

InterruptedRearTank* AssignHorsemenAction::InterruptedRearTankInPool() const
{
    RaidPlan* const plan = GetPlan(*bot);
    if (!plan)
        return nullptr;
    auto const tank = std::ranges::find(plan->earlyRearInterruptedInPool, bot->GetGUID(), &InterruptedRearTank::guid);
    return tank != plan->earlyRearInterruptedInPool.end() ? &*tank : nullptr;
}

std::span<FourHorsemenMarkSource const> AssignHorsemenAction::ProtectedMarks() const
{
    if (!_zeliekWrathAvoid.empty())
        return _zeliekWrathAvoid;
    return {_tick.protectedMarks.data(), _tick.protectedMarkCount};
}

void AssignHorsemenAction::PrepareZeliekWrathAvoidance(RaidPlan& plan, Creature& zeliek)
{
    auto const marks = std::span(_tick.protectedMarks.data(), _tick.protectedMarkCount);
    _zeliekWrathAvoid.assign(marks.begin(), marks.end());
    ZeliekWrathSnapshot& wrath = plan.zeliekWrath;
    std::vector<Unit const*> const units = UpdateZeliekWrathChain(wrath, zeliek);
    if (units.empty() || units.front() == bot)
        return;

    // Remove this bot from the chain so its proposed move can break the connection to the players behind it.
    std::vector<uint32> hops(wrath.targets.size(), wrath.maxTargets);
    hops.front() = 0;
    std::vector<std::size_t> pending{0};
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        std::size_t const origin = pending[i];
        uint32 const nextHop = hops[origin] + 1;
        Unit const& source = *units[origin];
        float const radius = wrath.jumpRadius + source.GetObjectSize() + bot->GetObjectSize();
        _zeliekWrathAvoid.push_back({source.GetPosition(), radius, false, source.GetGUID()});
        if (nextHop == wrath.maxTargets - 1)
            continue;

        for (std::size_t next = 1; next < units.size(); ++next)
            if (hops[next] == wrath.maxTargets && units[next] != bot && CanJumpZeliekWrath(wrath, units, origin, next))
            {
                hops[next] = nextHop;
                pending.push_back(next);
            }
    }
}

void AssignHorsemenAction::PlanZeliekRaidHealing(Member& member, Bosses const& bosses)
{
    constexpr uint8 allMarks = (1u << CornerCount) - 1;
    _tick.protectedMarkCount = CollectProtectedMarks(*bot, bosses, allMarks, _tick.protectedMarks);
    RaidPlan& plan = *GetPlan(*bot);
    PrepareZeliekWrathAvoidance(plan, *bosses[ZeliekCorner]);
    auto const canUsePad = [&](Position const& pad, bool current)
    {
        float const margin = current && bot->GetExactDist(pad) <= DpsPositionArrival ? 0.0f : ZeliekWrathPositionMargin;
        if (!_hazards.IsSafeFromVoidZones(*bot, pad) ||
            FourHorsemen40Hazards::CanReceiveZeliekWrath(*bot, pad, ProtectedMarks(), margin) ||
            std::ranges::any_of(
                ProtectedMarks(), [&](FourHorsemenMarkSource const& mark)
                { return mark.isMark && pad.GetExactDist2d(&mark.location) < mark.radius + DpsPositionArrival; }))
            return false;

        for (Member const& other : plan.members)
        {
            if (other.guid == member.guid)
                continue;
            Player* const player = PlayerInRaid(*bot, other.guid);
            if (!player || !player->IsAlive())
                continue;
            // The center serves as the shared fallback when the individual posts are full.
            if (CanCoverZeliekRaid(player) && other.zeliekRaidHealPosition &&
                other.zeliekRaidHealPosition->GetExactDist(&TransitionCenter) > CornerArrival &&
                pad.GetExactDist2d(&*other.zeliekRaidHealPosition) < HolyWrathClearance)
                return false;
        }
        return true;
    };

    uint32 const now = getMSTime();
    if (CanCoverZeliekRaid(bot))
        for (std::size_t index = 0; index < ZeliekRaidHealPads.size(); ++index)
        {
            Position const& pad = ZeliekRaidHealPads[index];
            bool const current = member.zeliekRaidHealPosition &&
                                 pad.GetExactDist(&*member.zeliekRaidHealPosition) <= DpsPositionArrival;
            if ((_tick.zeliekRaidHealPad && !current) ||
                (_blockedZeliekHealAt[index] && getMSTimeDiff(_blockedZeliekHealAt[index], now) < DpsRouteRetry) ||
                !canUsePad(pad, current))
                continue;
            _tick.zeliekRaidHealPad = index;
            if (current)
                break;
        }

    if (!_tick.zeliekRaidHealPad)
    {
        member.zeliekRaidHealPosition = TransitionCenter;
        PrepareCenter(member, ZeliekCorner, 0, true);
        return;
    }

    Position const& station = ZeliekRaidHealPads[*_tick.zeliekRaidHealPad];
    if (!member.zeliekRaidHealPosition || member.zeliekRaidHealPosition->GetExactDist(station) > DpsPositionArrival)
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} takes a Zeliek raid healing position",
                 bot->GetInstanceId(), bot->GetName());
    member.zeliekRaidHealPosition = station;
    _tick.position = station;
    _tick.ready = true;
}

std::span<Position const> AssignHorsemenAction::ZeliekApproachLane()
{
    if (!_tick.zeliekLane)
    {
        _zeliekEnteredLane = nullptr;
        return {};
    }
    bool const onFlank = (bot->GetPositionX() > TransitionCenter.GetPositionX()) == _tick.zeliekRanged;
    bool const pastRamp = bot->GetPositionZ() <= PlatformExitZ &&
                          bot->GetPositionY() + DpsPositionArrival >= _tick.zeliekLane->front().GetPositionY();
    if (!pastRamp)
        _zeliekEnteredLane = nullptr;
    else if (onFlank)
        _zeliekEnteredLane = _tick.zeliekLane;
    return _zeliekEnteredLane == _tick.zeliekLane ? std::span<Position const>{}
                                                  : std::span<Position const>(*_tick.zeliekLane);
}

std::span<Position const> AssignHorsemenAction::ZeliekRetreatLane() const
{
    if (!_tick.returningFromZeliek || !_tick.zeliekLane || bot->GetPositionZ() > PlatformExitZ)
        return {};
    auto const& lane = *_tick.zeliekLane;
    bool const onFlank = (bot->GetPositionX() > TransitionCenter.GetPositionX()) == _tick.zeliekRanged;
    if (onFlank && bot->GetPositionY() <= lane.front().GetPositionY() + CornerArrival)
        return {};
    return lane;
}

std::string_view AssignHorsemenAction::ZeliekRangedRetreatReason(RaidPlan const& plan, Creature const& zeliek)
{
    Unit const* const victim = zeliek.GetVictim();
    bool const onEastSide = bot->GetPositionX() > TransitionCenter.GetPositionX();
    bool const atCenter = bot->GetExactDist(TransitionCenter) <= CornerArrival;
    if (!onEastSide && !atCenter)
        return "outside the ranged flank";
    if (!AtCorner(&zeliek, ZeliekCorner))
        return "Zeliek left the corner";
    if (!victim || !DpsBossControlled(plan, &zeliek, ZeliekCorner) || !bot->IsValidAttackTarget(&zeliek))
        return "Zeliek has no confirmed tank or is not attackable";
    if (bot->GetHealthPct() <= sPlayerbotAIConfig.LowHealth)
        return "low health";
    if (!_hazards.IsSafeFromVoidZones(*bot, *bot))
        return "Void Zone";
    if (FourHorsemen40Hazards::CanReceiveZeliekWrath(*bot, *bot, ProtectedMarks()))
        return "Holy Wrath clearance";
    return {};
}

bool AssignHorsemenAction::TryDpsTarget(RaidPlan const& plan, Member& member, Creature* target, uint8 corner,
                                        bool ranged, Unit const* wrathVictim, bool finalZeliek)
{
    if (!DpsBossControlled(plan, target, corner) || (corner == ZeliekCorner && !ranged && !finalZeliek) ||
        !bot->IsValidAttackTarget(target))
        return false;

    bool const useLanes = _tick.zeliekLane && finalZeliek;
    bool const groupRanged = useLanes && ranged;
    if (groupRanged && !AtCorner(target, corner))
        return false;

    std::vector<Position> spread;
    std::vector<Player const*> raidHealers;
    std::array<FourHorsemenMarkSource, CornerCount> allMarkSources;
    constexpr uint8 allMarks = (1u << CornerCount) - 1;
    uint8 const markCount =
        finalZeliek && ranged ? CollectProtectedMarks(*bot, ResolveBosses(), allMarks, allMarkSources) : 0;
    if (finalZeliek)
    {
        for (Member const& other : plan.members)
        {
            if (other.guid == member.guid)
                continue;
            Player* const player = PlayerInRaid(*bot, other.guid);
            if (!player || !player->IsAlive() ||
                (!ranged && target->GetVictim() != player &&
                 std::ranges::find(plan.zeliekMelee, other.guid) == plan.zeliekMelee.end()))
                continue;
            if (!groupRanged)
            {
                spread.push_back(player->GetPosition());
                if (other.damageTarget == target->GetGUID() && other.damagePosition)
                    spread.push_back(*other.damagePosition);
            }
            if (ranged && other.zeliekRaidHealPosition)
            {
                if (!groupRanged)
                    spread.push_back(*other.zeliekRaidHealPosition);
                if (CanCoverZeliekRaid(player) &&
                    player->GetExactDist(&*other.zeliekRaidHealPosition) <=
                        (other.zeliekRaidHealPosition->GetExactDist(&TransitionCenter) <= CornerArrival
                             ? CornerArrival
                             : DpsPositionArrival) &&
                    std::ranges::none_of(std::span(allMarkSources.data(), markCount),
                                         [player](FourHorsemenMarkSource const& mark)
                                         { return player->GetExactDist2d(&mark.location) < mark.radius; }))
                    raidHealers.push_back(player);
            }
        }
    }
    else if (wrathVictim && (corner == ZeliekCorner || target->GetExactDist2d(wrathVictim) < 2.0f * HolyWrathClearance))
    {
        spread.reserve(plan.members.size());
        for (Member const& other : plan.members)
        {
            if (other.guid == member.guid || other.guid == wrathVictim->GetGUID())
                continue;
            if (Player* player = PlayerInRaid(*bot, other.guid))
            {
                spread.push_back(player->GetPosition());
                if (other.damageTarget == target->GetGUID() && other.damagePosition)
                    spread.push_back(*other.damagePosition);
            }
        }
    }

    if (finalZeliek && ranged && raidHealers.empty())
        return false;

    float const range = ranged ? botAI->GetRange("spell") : bot->GetMeleeRange(target);
    float minimumRange = finalZeliek && ranged ? std::max(0.0f, range - ZeliekOuterRangeBand) : 0.0f;
    if (groupRanged)
        minimumRange = std::min(minimumRange, ZeliekRangedMinimumRange);
    if (ranged && bot->getClass() == CLASS_HUNTER)
        if (SpellInfo const* shot = sSpellMgr->GetSpellInfo(AI_VALUE2(uint32, "spell id", "auto shot")))
            minimumRange = std::max(minimumRange, bot->GetSpellMinRangeForTarget(target, shot) +
                                                      bot->GetMeleeRange(target) + DpsPositionArrival);
    float const spreadClearance = finalZeliek && !ranged ? ZeliekMeleeSpacing : HolyWrathClearance;
    auto const hasRaidHealing = [&](Position const& point)
    {
        return std::ranges::any_of(raidHealers,
                                   [&](Player const* healer)
                                   {
                                       return healer->GetExactDist(&point) <= HealerCoverageRange &&
                                              healer->IsWithinLOS(point.GetPositionX(), point.GetPositionY(),
                                                                  point.GetPositionZ() + 1.5f);
                                   });
    };
    auto const usable = [&](Position const& point)
    {
        return (!(finalZeliek && ranged) || hasRaidHealing(point)) &&
               (!useLanes || InZeliekDpsFlank(point, *target, ranged));
    };
    auto const usableDestination = [&](Position const& point)
    {
        return usable(point) && (!groupRanged || !FourHorsemen40Hazards::CanReceiveZeliekWrath(
                                                     *bot, point, ProtectedMarks(), ZeliekWrathPositionMargin));
    };
    auto const safeToFight = [&](Position const& point)
    {
        return usable(point) && _hazards.CanAttackFrom(*bot, *target, point, range, ProtectedMarks(), spread,
                                                       minimumRange, spreadClearance);
    };
    std::span<Position const> const lane = useLanes ? ZeliekApproachLane() : std::span<Position const>{};
    bool const threatened =
        groupRanged && lane.empty() && FourHorsemen40Hazards::CanReceiveZeliekWrath(*bot, *bot, ProtectedMarks());
    bool const canFight = lane.empty() && safeToFight(*bot);
    std::optional<Position> position;
    if (canFight)
        position = bot->GetPosition();
    else if (member.damageTarget == target->GetGUID() && member.damagePosition &&
             usableDestination(*member.damagePosition) && safeToFight(*member.damagePosition))
        position = member.damagePosition;
    else
    {
        uint32 const now = getMSTime();
        if (threatened || !_lastDpsSearch[corner] || getMSTimeDiff(_lastDpsSearch[corner], now) >= DpsRouteRetry)
        {
            _lastDpsSearch[corner] = now;
            if (threatened)
                DropAttack();
            if (useLanes)
            {
                auto const atOffset = [&](float dx, float dy)
                {
                    float const x = target->GetPositionX() + dx;
                    float const y = target->GetPositionY() + dy;
                    return Position(x, y, bot->GetMapHeight(x, y, target->GetPositionZ() + 2.0f, true, 5.0f));
                };
                std::array<Position, 20> pads;
                std::size_t padCount = 0;
                if (threatened)
                {
                    // A short step can break a connection while the ranged flank remains in spell range.
                    for (float distance : {CornerArrival, 2.0f * CornerArrival})
                        for (uint8 step = 0; step < 8; ++step)
                        {
                            float const angle = step * float(M_PI) / 4.0f;
                            float const x = bot->GetPositionX() + std::cos(angle) * distance;
                            float const y = bot->GetPositionY() + std::sin(angle) * distance;
                            float const z = bot->GetMapHeight(x, y, bot->GetPositionZ() + 2.0f, true, 5.0f);
                            pads[padCount++] = Position(x, y, z);
                        }
                }
                if (ranged)
                {
                    // Try the same firing area for the whole flank, relative to the live boss.
                    for (float offset : {0.0f, 2.0f, 4.0f})
                    {
                        pads[padCount++] = atOffset(21.6f - offset, -14.0f + offset * 0.25f);
                    }
                    // Leave a spot at the outer edge of spell range for farther healer posts.
                    float const rangeEdge = range - 0.2f;
                    float const east = HolyWrathClearance + 0.25f;
                    float const south = std::sqrt(std::max(0.0f, rangeEdge * rangeEdge - east * east));
                    pads[padCount++] = atOffset(east, -south);
                }
                else
                {
                    // Leave room for the second melee slot on the same side of Zeliek.
                    float const distance = range - DpsPositionArrival;
                    pads[padCount++] = atOffset(-0.97f * distance, 0.24f * distance);
                    pads[padCount++] = atOffset(-0.36f * distance, -0.93f * distance);
                    pads[padCount++] = atOffset(-0.61f * distance, 0.79f * distance);
                    pads[padCount++] = atOffset(-distance, 0.0f);
                }
                position = _hazards.FindAttackPosition(*bot, *target, range, ranged, ProtectedMarks(), spread,
                                                       minimumRange, spreadClearance, usableDestination,
                                                       std::span(pads.data(), padCount), DpsPositionArrival, lane);
            }
            else if (finalZeliek && ranged)
                position =
                    _hazards.FindAttackPosition(*bot, *target, range, ranged, ProtectedMarks(), spread, minimumRange,
                                                spreadClearance, hasRaidHealing, ZeliekRangedPads, DpsPositionArrival);
            else
                position = _hazards.FindAttackPosition(*bot, *target, range, ranged, ProtectedMarks(), spread,
                                                       minimumRange, spreadClearance);
        }
    }
    if (!position)
        return false;

    if (!_tick.bosses[KorthazzCorner].IsEmpty() && PrepareCenter(member, corner, 0))
    {
        member.damagePosition.reset();
        return true;
    }

    if (member.damagePosition && (canFight || member.damageTarget != target->GetGUID() ||
                                  member.damagePosition->GetExactDist(*position) > DpsPositionArrival))
        _hazards.StopWalkTo(*bot, *member.damagePosition, DpsPositionArrival);
    if (AI_VALUE(Unit*, "current target") != target || !canFight)
        DropAttack();

    if (member.damageTarget != target->GetGUID())
        LOG_DEBUG("playerbots", "[Naxx40] Horsemen instance={} {} targets {} from a clear position",
                  bot->GetInstanceId(), bot->GetName(), target->GetName());
    member.damageTarget = target->GetGUID();
    member.damagePosition = position;
    _corner = corner;
    _fighting = canFight;
    _tick.target = member.damageTarget;
    _tick.position = *position;
    return true;
}

void AssignHorsemenAction::PlanDps(Member& member, Bosses const& bosses)
{
    _tick.dynamicDamage = true;
    _tick.ready = true;
    _tick.position = bot->GetPosition();
    uint8 const focus = RearFocus(bosses);
    uint8 const marks = DpsMarksToClear(*bot, bosses, member.damageMarks);
    if (member.damageMarks && !marks)
    {
        _hazards.StopMarkRetreat(*bot);
        _lastDpsSearch = {};
    }
    member.damageMarks = marks;
    _tick.assignment.clearingMarks = marks;
    _tick.protectedMarkCount = CollectProtectedMarks(*bot, bosses, marks, _tick.protectedMarks);

    Creature const* const zeliek = bosses[ZeliekCorner];
    bool const ranged = PlayerbotAI::IsRangedDps(bot);
    bool const finalZeliek = OnlyZeliekAlive(bosses);
    bool const finalRanged = _tick.zeliekRanged = ranged && finalZeliek;
    if (finalZeliek && !_tick.assignment.managedTank)
    {
        _tick.zeliekLane = ranged ? &ZeliekRangedLane : &ZeliekMeleeLane;
        _tick.returningFromZeliek = member.damageTarget == zeliek->GetGUID();
    }
    Unit const* const wrathVictim = zeliek && focus != ZeliekCorner ? zeliek->GetVictim() : nullptr;
    if (wrathVictim && wrathVictim != bot)
        _tick.protectedMarks[_tick.protectedMarkCount++] = {wrathVictim->GetPosition(), HolyWrathClearance, false};

    uint8 const firstLivingCorner = FirstLivingCorner(bosses);
    bool const openingFocus = firstLivingCorner == KorthazzCorner;
    uint8 const destination = openingFocus && member.centerDestination < CornerCount && bosses[member.centerDestination]
                                  ? member.centerDestination
                                  : firstLivingCorner;
    if (marks && member.returnDamageTarget.IsEmpty())
        member.returnDamageTarget = member.damageTarget;
    if ((!openingFocus || marks || member.centerPending || member.centerMarks) &&
        PrepareCenter(member, destination, marks))
    {
        member.damagePosition.reset();
        return;
    }

    if (!openingFocus || (!member.returnDamageTarget.IsEmpty() &&
                          std::ranges::none_of(bosses, [&](Creature const* boss)
                                               { return boss && boss->GetGUID() == member.returnDamageTarget; })))
        member.returnDamageTarget.Clear();

    RaidPlan& plan = *GetPlan(*bot);
    if (finalRanged)
        PrepareZeliekWrathAvoidance(plan, *bosses[ZeliekCorner]);
    if (focus == ZeliekCorner && !ranged && std::ranges::find(plan.zeliekMelee, member.guid) == plan.zeliekMelee.end())
    {
        if (member.damagePosition)
            _hazards.StopWalkTo(*bot, *member.damagePosition, DpsPositionArrival);
        member.damagePosition.reset();
        if (_tick.zeliekLane)
            PrepareCenter(member, ZeliekCorner, 0, true);
        else
        {
            _tick.movingToWaitingPosition = true;
            _tick.position = plan.zeliekMeleeWait;
            DropAttack();
        }
        return;
    }

    for (uint8 corner = 0; corner < CornerCount; ++corner)
        if ((openingFocus || corner == firstLivingCorner) &&
            (member.returnDamageTarget.IsEmpty() ||
             (bosses[corner] && bosses[corner]->GetGUID() == member.returnDamageTarget)) &&
            TryDpsTarget(plan, member, bosses[corner], corner, ranged, wrathVictim, focus == ZeliekCorner))
            return;

    _tick.markRest = wrathVictim && wrathVictim != bot && bot->GetExactDist2d(wrathVictim) < HolyWrathClearance;
    if (member.damagePosition)
        _hazards.StopWalkTo(*bot, *member.damagePosition, DpsPositionArrival);
    if (finalRanged && _tick.zeliekLane)
    {
        std::string_view const reason = ZeliekRangedRetreatReason(plan, *zeliek);
        if (reason.empty())
        {
            // Retry the reserved position when a healer settles or a temporary obstruction clears.
            DropAttack();
            return;
        }
        if (bot->GetExactDist(TransitionCenter) > CornerArrival)
            LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} leaves Zeliek ranged flank: {}",
                     bot->GetInstanceId(), bot->GetName(), reason);
    }
    member.damagePosition.reset();
    if (finalRanged || _tick.zeliekLane)
    {
        PrepareCenter(member, ZeliekCorner, 0, true);
        return;
    }
    DropAttack();
}

Bosses AssignHorsemenAction::ResolveBosses() const
{
    Bosses bosses = {};
    for (uint8 i = 0; i < CornerCount; ++i)
        bosses[i] = Resolve(_tick.bosses[i]);
    return bosses;
}

bool AssignHorsemenAction::ClearMarks()
{
    if (_tick.assignment.earlyRearHealer)
    {
        std::array<FourHorsemenMarkSource, CornerCount> marks;
        uint8 const count = CollectProtectedMarks(*bot, ResolveBosses(), _tick.assignment.clearingMarks, marks);
        return _hazards.EscapeMarks(*bot, std::span(marks.data(), count), false);
    }
    return _hazards.EscapeMarks(*bot, ProtectedMarks(), false);
}

bool AssignHorsemenAction::SoakMeteor()
{
    MeteorResponse const meteor = RespondToMeteor(_tick.assignment, ResolveBosses());
    if (meteor == MeteorResponse::Ignore)
        return false;
    DropAttack();
    _fighting = false;
    _tick.finished = true;
    return meteor == MeteorResponse::Move;
}

bool AssignHorsemenAction::CoverRearTank()
{
    _tick.finished = true;
    Assignment const& assignment = _tick.assignment;
    DropAttack();
    _fighting = false;
    if (assignment.dedicatedRearHealer || assignment.reserveRearHealer)
        return CoverEarlyRearTank();
    Player* const tank = RearHealingTarget(*bot, ObjectAccessor::GetPlayer(*bot, assignment.healingTarget));
    if (!tank)
        return false;
    bool const finalZeliek = assignment.corner == ZeliekCorner && OnlyZeliekAlive(ResolveBosses());
    if (RearTankCanBeHealedBy(*bot, tank))
    {
        if (finalZeliek && tank->GetHealthPct() >= RearTankUrgentHealth && MoveToZeliekHealingRange(*tank))
            return true;
        if (assignment.corner == ZeliekCorner && !finalZeliek && tank->GetHealthPct() >= RearTankUrgentHealth &&
            bot->GetExactDist2d(tank) < HolyWrathClearance + DpsPositionArrival && CanSustainHealingCoverage(bot) &&
            !bot->IsNonMeleeSpellCast(true))
            if (Creature const* const zeliek = Resolve(_tick.bosses[ZeliekCorner]);
                zeliek && zeliek->GetVictim() == tank)
            {
                Bosses const bosses = ResolveBosses();
                std::array<FourHorsemenMarkSource, CornerCount> marks;
                uint8 const count = CollectProtectedMarks(*bot, bosses, MarksToClear(*bot), marks);
                constexpr float healingSpreadRange = 25.0f;
                if (_hazards.ApproachRear(*bot, *tank, healingSpreadRange, DpsPositionArrival,
                                          HolyWrathClearance + DpsPositionArrival, LocalAnchorAdjustment,
                                          std::span(marks.data(), count)))
                    return true;
            }
        if (bot->isMoving())
            bot->StopMoving();
        return HealRearTank(*tank);
    }
    if (finalZeliek && MoveToZeliekHealingRange(*tank))
        return true;
    return _hazards.ApproachRear(*bot, *tank, HealerCoverageRange, CornerArrival);
}

bool AssignHorsemenAction::IsRearExchangeHealer(RaidPlan const* plan) const
{
    Assignment const& assignment = _tick.assignment;
    return plan && (assignment.dedicatedRearHealer || assignment.reserveRearHealer) && assignment.sideHealer &&
           !assignment.standby && !assignment.healingTarget.IsEmpty();
}

bool AssignHorsemenAction::CheckRearHealerMarks(Bosses const& bosses, RaidPlan const* plan) const
{
    // The first tank exchange can use a temporary meeting point.
    return bosses[BlaumeuxCorner] && bosses[ZeliekCorner] &&
           (_tick.assignment.reserveRearHealer ||
            (plan && (plan->earlyRearSecuredAt || !EarlyRearPhase(*plan, bosses))));
}

bool AssignHorsemenAction::FollowingRearExchangeHealerPath(std::span<FourHorsemenMarkSource const> avoid)
{
    if (!IsMovingAlongRearExchangeHealerPath())
        return false;
    Bosses const bosses = ResolveBosses();
    if ((_tick.assignment.reserveRearHealer && !IsOnRearHealingFloor(_earlyRearHealerDestination)) ||
        (CheckRearHealerMarks(bosses, GetPlan(*bot)) &&
         UnsafeRearHealingPosition(_earlyRearHealerDestination, bosses, MarksToClear(*bot, RearPrepareStacks))))
    {
        StopRearExchangePath(bot, _earlyRearHealerSpline);
        _earlyRearHealerSpline = 0;
        return false;
    }

    bool crossesPool = false;
    if (!_hazards.IsFollowingRearExchangePath(*bot, _earlyRearHealerDestination, CornerArrival, _earlyRearHealerSpline,
                                              {true}, &crossesPool, nullptr, avoid))
        return false;
    if (crossesPool && !_earlyRearHealerCrossing)
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} healer crosses a pool during rear exchange",
                 bot->GetInstanceId(), bot->GetName());
    _earlyRearHealerCrossing = crossesPool;
    return true;
}

bool AssignHorsemenAction::IsMovingAlongRearExchangeHealerPath() const
{
    return _earlyRearHealerSpline && bot->isMoving() && !bot->movespline->Finalized() &&
           bot->movespline->GetId() == _earlyRearHealerSpline;
}

Player* AssignHorsemenAction::DoubleTargetedRearTank(ObjectGuid const& assignedTank) const
{
    RaidPlan const* const plan = GetPlan(*bot);
    if (!plan || !plan->earlyRearSwapAt)
        return nullptr;
    Creature const* const blaumeux = Resolve(_tick.bosses[BlaumeuxCorner]);
    Creature const* const zeliek = Resolve(_tick.bosses[ZeliekCorner]);
    Player* const victim = zeliek ? RearHealingTarget(*bot, zeliek->GetVictim()) : nullptr;
    return victim && victim->GetGUID() != assignedTank && blaumeux && blaumeux->GetVictim() == victim &&
                   RearTankCanBeHealedBy(*bot, victim)
               ? victim
               : nullptr;
}

bool AssignHorsemenAction::AvoidRearExchangeHealerPool(bool helpingExchange)
{
    ObjectGuid const patient = _tick.assignment.healingTarget;
    bool const sameAssignment = helpingExchange && patient == _earlyRearHealerPatient;
    if (_hazards.IsSafeFromVoidZones(*bot, bot->GetPosition()))
    {
        if (!sameAssignment && _earlyRearHealerSpline)
        {
            StopRearExchangePath(bot, _earlyRearHealerSpline);
            _earlyRearHealerSpline = 0;
        }
        return false;
    }
    if (sameAssignment)
    {
        Creature const* const zeliek = Resolve(_tick.bosses[ZeliekCorner]);
        Unit const* const victim = zeliek ? zeliek->GetVictim() : nullptr;
        FourHorsemenMarkSource const wrath = {victim ? victim->GetPosition() : Position{}, HolyWrathClearance, false};
        if (FollowingRearExchangeHealerPath(std::span(&wrath, victim ? 1u : 0u)))
        {
            if (Player* const tank = RearHealingTarget(*bot, ObjectAccessor::GetPlayer(*bot, patient));
                tank && RearTankCanBeHealedBy(*bot, tank) &&
                HealRearTank(*tank, RearHealCast::InstantOnly, _tick.assignment.reserveRearHealer))
                return true;
            if (Player* const doubleTarget = DoubleTargetedRearTank(patient))
                HealRearTank(*doubleTarget, RearHealCast::InstantOnly);
            return true;
        }
    }
    return _hazards.EscapeRearExchangeVoidZone(*bot);
}

bool AssignHorsemenAction::MoveRearExchangeHealer(Player& tank, Position const* station, bool preparingExchange,
                                                  bool needsApproach, float range,
                                                  std::span<FourHorsemenMarkSource const> avoid,
                                                  std::function<bool(Position const&)> const& usable)
{
    if (_earlyRearHealerSpline && _earlyRearHealerPatient == tank.GetGUID() &&
        ((station && _earlyRearHealerDestination.GetExactDist(*station) <= CornerArrival) ||
         (!preparingExchange &&
          _hazards.CanAttackFrom(*bot, tank, _earlyRearHealerDestination, range, avoid, {}, HolyWrathClearance))) &&
        FollowingRearExchangeHealerPath(avoid))
        return true;
    if (!station && !needsApproach)
        return false;
    uint32 const now = getMSTime();
    if (_earlyRearHealerProbeAt && getMSTimeDiff(_earlyRearHealerProbeAt, now) < EarlyRearProbeInterval)
        return false;
    _earlyRearHealerProbeAt = now;
    StopRearExchangePath(bot, _earlyRearHealerSpline);
    _earlyRearHealerSpline = 0;
    _rearHealerDescentCorner = NoCorner;

    Movement::PointsArray path;
    bool stationCrossesPool = false;
    bool const hasStationPath = station && bot->GetExactDist(station) > CornerArrival &&
                                _hazards.PrepareRearExchangePath(*bot, *station, CornerArrival, path, {true},
                                                                 &stationCrossesPool, nullptr, avoid);
    auto const startStation = [&]
    {
        if (!_hazards.StartRearExchangePath(*bot, path, _earlyRearHealerSpline))
            return false;
        _earlyRearHealerDestination = *station;
        return true;
    };
    bool moving = hasStationPath && !stationCrossesPool && startStation();
    if (!moving && (needsApproach || hasStationPath))
        moving = _hazards.ApproachRear(*bot, tank, range, CornerArrival, HolyWrathClearance, 0.0f, avoid,
                                       &_earlyRearHealerDestination, &_earlyRearHealerSpline, !hasStationPath, usable);
    if (!moving && !(hasStationPath && stationCrossesPool && needsApproach && startStation()))
        return false;
    _earlyRearHealerPatient = tank.GetGUID();
    _earlyRearHealerCrossing = false;
    return FollowingRearExchangeHealerPath(avoid);
}

bool AssignHorsemenAction::DescendRearHealerReserve(Player& tank, std::span<FourHorsemenMarkSource const> avoid,
                                                    Bosses const& bosses)
{
    bool const onFloor = IsOnRearHealingFloor(*bot);
    if (_earlyRearHealerPatient == tank.GetGUID() && IsMovingAlongRearExchangeHealerPath() &&
        (_rearHealerDescentCorner == _corner ||
         (!onFloor && _hazards.CanAttackFrom(*bot, tank, _earlyRearHealerDestination, RearHealerFollowRange, avoid, {},
                                             HolyWrathClearance))) &&
        FollowingRearExchangeHealerPath(avoid))
        return true;
    _rearHealerDescentCorner = NoCorner;
    if (onFloor)
        return false;

    uint32 const now = getMSTime();
    if (_earlyRearHealerProbeAt && getMSTimeDiff(_earlyRearHealerProbeAt, now) < EarlyRearProbeInterval)
        return false;
    _earlyRearHealerProbeAt = now;
    StopRearExchangePath(bot, _earlyRearHealerSpline);
    _earlyRearHealerSpline = 0;

    Movement::PointsArray bestPath;
    Position const* bestPad = nullptr;
    float bestLength = std::numeric_limits<float>::max();
    bool bestCrosses = true;
    uint8 const highMarks = MarksToClear(*bot, RearPrepareStacks);
    for (Position const& pad : RearSupport[_corner - BlaumeuxCorner])
    {
        if (UnsafeRearHealingPosition(pad, bosses, highMarks))
            continue;
        Movement::PointsArray path;
        bool crossesPool = false;
        if (!_hazards.PrepareRearExchangePath(*bot, pad, CornerArrival, path, {true}, &crossesPool, nullptr, avoid))
            continue;
        float length = 0.0f;
        for (std::size_t i = 1; i < path.size(); ++i)
            length += (path[i] - path[i - 1]).length();
        if (bestPad && (crossesPool != bestCrosses ? crossesPool : length >= bestLength))
            continue;
        bestPad = &pad;
        bestPath = std::move(path);
        bestLength = length;
        bestCrosses = crossesPool;
    }
    if (!bestPad || !_hazards.StartRearExchangePath(*bot, bestPath, _earlyRearHealerSpline))
        return false;
    _earlyRearHealerDestination = *bestPad;
    _earlyRearHealerPatient = tank.GetGUID();
    _earlyRearHealerCrossing = false;
    _rearHealerDescentCorner = _corner;
    LOG_INFO("playerbots",
             "[Naxx40] Horsemen instance={} reserve healer {} descends toward {} ({:.1f}, {:.1f}, {:.2f})",
             bot->GetInstanceId(), bot->GetName(), Horsemen[_corner].name, bestPad->GetPositionX(),
             bestPad->GetPositionY(), bestPad->GetPositionZ());
    return true;
}

bool AssignHorsemenAction::CoverEarlyRearTank()
{
    RaidPlan const* const plan = GetPlan(*bot);
    Bosses const bosses = ResolveBosses();
    bool const protectPosition = CheckRearHealerMarks(bosses, plan);
    bool const confirmCoverage = _tick.assignment.reserveRearHealer;
    uint8 const highMarks = protectPosition ? MarksToClear(*bot, RearPrepareStacks) : 0;
    auto const usable = [&](Position const& position)
    {
        return (!confirmCoverage || IsOnRearHealingFloor(position)) &&
               (!protectPosition || !UnsafeRearHealingPosition(position, bosses, highMarks));
    };
    if (IsMovingAlongRearExchangeHealerPath() && !usable(_earlyRearHealerDestination))
    {
        StopRearExchangePath(bot, _earlyRearHealerSpline);
        _earlyRearHealerSpline = 0;
    }
    if (bot->IsNonMeleeSpellCast(true))
        return false;
    Assignment const& assignment = _tick.assignment;
    Player* const tank = RearHealingTarget(*bot, ObjectAccessor::GetPlayer(*bot, assignment.healingTarget));
    if (!tank)
        return false;

    bool const covered = RearTankCanBeHealedBy(*bot, tank);
    Creature const* const zeliek = bosses[ZeliekCorner];
    Unit* const wrathTarget = zeliek ? zeliek->GetVictim() : nullptr;
    bool const tooClose = wrathTarget && bot->GetExactDist2d(wrathTarget) < HolyWrathClearance;
    bool const critical = tank->GetHealthPct() <= sPlayerbotAIConfig.CriticalHealth;
    constexpr float castWhileFollowingRange = 23.0f;
    std::array<FourHorsemenMarkSource, 1> avoid;
    uint8 count = 0;
    if (wrathTarget)
        avoid[count++] = {wrathTarget->GetPosition(), HolyWrathClearance, false};
    std::span const protectedPositions(avoid.data(), count);
    bool const needsSaferPosition = protectPosition && UnsafeRearHealingPosition(*bot, bosses, highMarks);
    if (confirmCoverage && _corner >= BlaumeuxCorner && _corner < CornerCount)
    {
        if (DescendRearHealerReserve(*tank, protectedPositions, bosses))
        {
            if (covered && !tooClose)
                HealRearTank(*tank, RearHealCast::InstantOnly, true);
            return true;
        }
        if (!IsOnRearHealingFloor(*bot) && covered && !tooClose && HealRearTank(*tank, RearHealCast::InstantOnly, true))
            return true;
    }
    Player* const doubleTarget = DoubleTargetedRearTank(tank->GetGUID());
    if (IsMovingAlongRearExchangeHealerPath() && _earlyRearHealerPatient == tank->GetGUID() &&
        FollowingRearExchangeHealerPath(protectedPositions) && _earlyRearHealerCrossing)
    {
        if (covered && !tooClose && HealRearTank(*tank, RearHealCast::InstantOnly, confirmCoverage))
            return true;
        if (doubleTarget && !tooClose)
            HealRearTank(*doubleTarget, RearHealCast::InstantOnly);
        return true;
    }

    if (covered && (!needsSaferPosition || critical) &&
        (critical || (!tooClose && (confirmCoverage || bot->GetExactDist(tank) <= castWhileFollowingRange))) &&
        HealRearTank(*tank, RearHealCast::StopIfNeeded, confirmCoverage))
        return true;
    if (doubleTarget && (!tooClose || doubleTarget->GetHealthPct() <= sPlayerbotAIConfig.CriticalHealth) &&
        HealRearTank(*doubleTarget, RearHealCast::StopIfNeeded))
        return true;

    if (IsRearExchangeHealer(plan))
    {
        Position const* station = nullptr;
        bool preparingExchange = false;
        auto const binding =
            std::ranges::find(plan->earlyRearHealing, tank->GetGUID(), &EarlyRearHealerAssignment::tank);
        if (binding != plan->earlyRearHealing.end() && binding->preparedHealer == bot->GetGUID() &&
            binding->exchangePosition)
        {
            Position const& prepared = *binding->exchangePosition;
            if (usable(prepared) && (!wrathTarget || prepared.GetExactDist2d(wrathTarget) >= HolyWrathClearance) &&
                prepared.GetExactDist(tank) <= RearHealerFollowRange &&
                tank->IsWithinLOS(prepared.GetPositionX(), prepared.GetPositionY(), prepared.GetPositionZ()))
            {
                station = &prepared;
                preparingExchange = binding->preparingExchange;
            }
        }
        // Follow ahead of the 35 yd coverage limit so a moving tank stays in range.
        bool const needsApproach = needsSaferPosition || !covered || tooClose ||
                                   bot->GetExactDist(tank) > RearHealerFollowRange ||
                                   (confirmCoverage && !IsOnRearHealingFloor(*bot));
        if (MoveRearExchangeHealer(*tank, station, preparingExchange, needsApproach, RearHealerFollowRange,
                                   protectedPositions, usable))
            return true;
    }

    return covered && !tooClose && bot->GetExactDist(tank) <= RearHealerFollowRange &&
           HealRearTank(*tank, RearHealCast::StopIfNeeded, confirmCoverage);
}

bool AssignHorsemenAction::MoveToZeliekHealingRange(Player& tank)
{
    constexpr float innerRange = HealerCoverageRange - ZeliekOuterRangeBand;
    bool const inRange = bot->IsWithinDistInMap(&tank, HealerCoverageRange) && bot->IsWithinLOSInMap(&tank);
    if (bot->IsNonMeleeSpellCast(true) || (inRange && bot->GetExactDist2d(&tank) >= innerRange))
        return false;

    std::vector<FourHorsemenMarkSource> avoid;
    for (Member const& member : GetPlan(*bot)->members)
        if (Player* const other = PlayerInRaid(*bot, member.guid); other && other != bot && PlayerbotAI::IsHeal(other))
            avoid.push_back({other->GetPosition(), ZeliekHealerSpacing, false});
    return _hazards.ApproachRear(*bot, tank, HealerCoverageRange, CornerArrival, innerRange, 0.0f, avoid);
}

bool AssignHorsemenAction::ControlScheduledRearTank(Creature& target, RaidPlan& plan)
{
    uint8 const corner = _corner;
    TankHandoff& handoff = plan.tankHandoffs[corner];
    Player* const holder = HolderInRaid(*bot, plan.holders[corner]);
    if (handoff.incoming != bot->GetGUID() || handoff.boss != target.GetGUID() || !CanHold(holder) || holder == bot ||
        target.GetVictim() != holder || bot->GetAuraCount(Horsemen[corner].mark) >= RotationStacks)
        return false;

    uint32 const now = getMSTime();
    if (handoff.tauntAt && getMSTimeDiff(handoff.tauntAt, now) <= LocalTauntConfirmWindow)
        return false;
    if (uint32 const buff = RequiredHolderBuff(*bot))
        return ApplyHolderBuff(*botAI, buff);

    bool const partialRearExchange = plan.earlyRearSwapAt && handoff.active;
    Player const* const healer = RearHandoffHealer(*bot, plan, corner);
    bool const soloZeliek = corner == ZeliekCorner && _tick.zeliekLane;
    bool const spreadForWrath = corner == ZeliekCorner && !soloZeliek;
    std::span<Position const> const lane = soloZeliek ? ZeliekApproachLane() : std::span<Position const>{};
    bool const urgent = holder->GetHealthPct() <= sPlayerbotAIConfig.CriticalHealth;
    auto const inReliefZone = [&](Position const& point)
    {
        if (soloZeliek && (!InZeliekTankFlank(point, target) ||
                           (!urgent && point.GetExactDist(&target) > bot->GetMeleeRange(&target))))
            return false;
        return InHandoffCorner(point, target, corner) ||
               (partialRearExchange &&
                std::ranges::any_of(RearExchangePads, [&](Position const& pad)
                                    { return point.GetExactDist(pad) <= RearExchangePadFallback + CornerArrival; }));
    };
    auto const canCover = [&](Position const& point)
    {
        return healer &&
               healer->GetExactDist(point) < HealerCoverageRange + healer->GetObjectSize() + bot->GetObjectSize() &&
               (!spreadForWrath || healer->GetExactDist2d(point) >= HolyWrathClearance) &&
               healer->IsWithinLOS(point.GetPositionX(), point.GetPositionY(), point.GetPositionZ());
    };
    auto const legal = [&](Position const& point)
    {
        return inReliefZone(point) && (partialRearExchange ? healer != nullptr : canCover(point)) &&
               _hazards.CanAttackFrom(*bot, target, point, TauntRange, {}, {});
    };
    bool const safe = _hazards.IsSafeFromVoidDamage(*bot, *bot);
    if (safe && lane.empty() && inReliefZone(*bot) && canCover(*bot) && handoff.active &&
        LocalIncomingHealthy(*bot, *holder) &&
        (partialRearExchange ? RearExchangeCovered(*bot, plan, *holder) : RearTankCanBeHealedBy(*healer, holder)) &&
        RearTankCanBeHealedBy(*healer, bot) && CastRearTaunt(*botAI, target))
    {
        handoff.tauntAt = now;
        LOG_INFO("playerbots",
                 "[Naxx40] Horsemen instance={} {} taunts {} at rear corner from ({:.1f}, {:.1f}), holder marks={}",
                 bot->GetInstanceId(), bot->GetName(), target.GetName(), bot->GetPositionX(), bot->GetPositionY(),
                 holder->GetAuraCount(Horsemen[corner].mark));
        return true;
    }
    if (safe && lane.empty() && legal(*bot) && bot->IsWithinMeleeRange(&target))
    {
        handoff.approach = bot->GetPosition();
        return false;
    }

    uint32 const timeToArrive =
        partialRearExchange
            ? EarlyRearTimeout - std::min(EarlyRearTimeout - 1, getMSTimeDiff(plan.earlyRearSwapAt, now))
            : std::max(1u, TimeToRearMark(*holder, corner));
    // Keep a dry western approach moving even when the next mark is too close to reach the corner in time.
    FourHorsemenRearCrossing const crossing{healer != nullptr, healer, HealerCoverageRange,
                                            static_cast<float>(timeToArrive) / 1000.0f, soloZeliek};
    auto const reach = [&](Position const& point)
    {
        if (!legal(point) || !_hazards.WalkRearExchangeToPoint(*bot, point, DpsPositionArrival, crossing, lane))
            return false;
        handoff.approach = point;
        return true;
    };
    if (handoff.approach && reach(*handoff.approach))
        return true;
    if (handoff.checkedAt && getMSTimeDiff(handoff.checkedAt, now) < RearReliefRetryInterval)
        return false;
    handoff.checkedAt = now;
    handoff.approach.reset();
    if (reach(*holder))
        return true;
    if (soloZeliek)
    {
        for (Position const& pad : ZeliekWestTankPads)
            if (reach(pad))
                return true;
        float const x = target.GetPositionX() - CornerArrival;
        for (float const y : {target.GetPositionY(), target.GetPositionY() - CornerArrival})
        {
            float const z = bot->GetMapHeight(x, y, target.GetPositionZ() + CornerArrival, true, CornerArrival);
            if (reach(Position(x, y, z)))
                return true;
        }
    }
    if (partialRearExchange)
        for (Position const& position : plan.earlyRearDestinations)
            if (reach(position))
                return true;
    for (Position const& pad : RearHolderPads[corner - BlaumeuxCorner])
        if (reach(pad))
            return true;
    return reach(Horsemen[corner].corner);
}

bool AssignHorsemenAction::ControlScheduledTank(Creature& target, RaidPlan& plan)
{
    uint8 const corner = _corner;
    TankHandoff& handoff = plan.tankHandoffs[corner];
    if (handoff.incoming != bot->GetGUID() || handoff.boss != target.GetGUID() || target.GetVictim() == bot)
        return false;

    Player* const holder = HolderInRaid(*bot, plan.holders[corner]);
    if (!CanHold(holder) || target.GetVictim() != holder || !LocalIncomingHealthy(*bot, *holder) ||
        !AtCorner(&target, corner))
        return false;

    uint32 const now = getMSTime();
    if (handoff.tauntAt && getMSTimeDiff(handoff.tauntAt, now) <= LocalTauntConfirmWindow)
        return false;
    if (uint32 const buff = RequiredHolderBuff(*bot))
        return ApplyHolderBuff(*botAI, buff);
    if (corner == BlaumeuxCorner && !handoff.releasedAt && !handoff.protectionReady)
    {
        handoff.protectionReady = ConfirmFirstShadowProtection(*bot, plan.rearProtection, now);
        if (!handoff.protectionReady)
            return true;
    }

    Player const* const healer = LocalHolderHealer(*bot, plan, *holder, corner);
    bool const spreadForWrath = corner == ZeliekCorner && !OnlyZeliekAlive(ResolveBosses());
    auto const covered = [&](Position const& point)
    {
        return holder->GetHealthPct() <= sPlayerbotAIConfig.CriticalHealth ||
               (HealerCoversHandoffPad(healer, *holder, point, bot) &&
                (!spreadForWrath || healer->GetExactDist2d(&point) >= HolyWrathClearance));
    };
    auto const legal = [&](Position const& point)
    {
        return InHandoffCorner(point, target, corner) && covered(point) &&
               _hazards.CanAttackFrom(*bot, target, point, bot->GetMeleeRange(&target), {}, {});
    };
    if (bot->IsWithinMeleeRange(&target) && legal(*bot) &&
        LocalHandoffReady(*bot, *holder, healer, *bot, spreadForWrath))
    {
        if (bot->isMoving())
            bot->StopMoving();
        if (TauntHorseman(*botAI, target) ||
            (bot->getClass() == CLASS_PALADIN && CanRetakeWithRighteousDefense(*holder, target) &&
             botAI->CanCastSpell(SPELL_RIGHTEOUS_DEFENSE, holder) && botAI->CastSpell(SPELL_RIGHTEOUS_DEFENSE, holder)))
        {
            handoff.tauntAt = now;
            LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} taunt requested by {} at corner",
                     bot->GetInstanceId(), Horsemen[corner].name, bot->GetName());
            return true;
        }
        return false;
    }

    auto const reach = [&](Position const& point)
    {
        if (!legal(point) || !_hazards.WalkRear(*bot, point, DpsPositionArrival, true))
            return false;
        handoff.approach = point;
        return true;
    };
    if (handoff.approach && reach(*handoff.approach))
        return true;
    if (handoff.checkedAt && getMSTimeDiff(handoff.checkedAt, now) < RearReliefRetryInterval)
        return false;
    handoff.checkedAt = now;
    handoff.approach.reset();
    if (reach(*holder))
        return true;

    float const baseAngle = target.GetAbsoluteAngle(&TransitionCenter) + float(M_PI);
    float const radius = bot->GetMeleeRange(&target) * 0.75f;
    for (int const step : {0, 1, -1, 2, -2, 3, -3, 4})
    {
        float const angle = baseAngle + step * float(M_PI) / 4.0f;
        float const x = target.GetPositionX() + std::cos(angle) * radius;
        float const y = target.GetPositionY() + std::sin(angle) * radius;
        float const z = bot->GetMapHeight(x, y, target.GetPositionZ() + 2.0f, true, 4.0f);
        if (std::abs(z - target.GetPositionZ()) <= 1.5f && reach(Position(x, y, z)))
            return true;
    }
    return false;
}

bool AssignHorsemenAction::FollowingEarlyRearRoute(RaidPlan& plan, uint8 side)
{
    if (!plan.earlyRearSwapAt)
        return false;
    bool crossesPool = false;
    std::string_view reason;
    Player const* const healer = RearExchangeHealer(*bot, plan, *bot);
    bool const following = _hazards.IsFollowingRearExchangePath(
        *bot, plan.earlyRearDestinations[side], CornerArrival, plan.earlyRearSplines[side],
        {healer != nullptr, healer, HealerCoverageRange, EarlyRearApproachSeconds(plan)}, &crossesPool, &reason);
    if (!following)
    {
        // The route naturally ends at the meeting point.
        if (bot->isMoving() && !bot->movespline->Finalized() && bot->movespline->GetId() == plan.earlyRearSplines[side])
            LogEarlyRearRouteBlock(*bot, plan, side, reason);
        return false;
    }
    if (crossesPool && !plan.earlyRearCrossings[side])
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} continues rear exchange through a pool",
                 bot->GetInstanceId(), bot->GetName());
    plan.earlyRearCrossings[side] = crossesPool;
    LogEarlyRearRouteBlock(*bot, plan, side, {});
    return true;
}

bool AssignHorsemenAction::ResumeEarlyRearApproach(RaidPlan& plan, uint8 side)
{
    if (FollowingEarlyRearRoute(plan, side))
        return true;
    uint32& spline = plan.earlyRearSplines[side];
    StopRearExchangePath(bot, spline);
    uint32 const now = getMSTime();
    uint32& lastAttempt = plan.earlyRearReplanAt[side];
    if (lastAttempt && getMSTimeDiff(lastAttempt, now) < EarlyRearProbeInterval)
        return false;
    lastAttempt = now;

    Position const& previous = plan.earlyRearDestinations[side];
    EarlyRearRoute const route = PrepareEarlyRearRoute(
        *bot, _hazards, side, previous, RearExchangeHealer(*bot, plan, *bot), EarlyRearApproachSeconds(plan));
    if (!route.block.empty())
    {
        LogEarlyRearRouteBlock(*bot, plan, side, route.block);
        return false;
    }
    bool const destinationChanged = previous.GetExactDist(route.destination) > 0.01f;
    if (destinationChanged &&
        PrepareRearExchangeHealer(*bot, plan, *bot, route.destination, Resolve(_tick.bosses[ZeliekCorner])) ==
            RearHealerCoverage::Unavailable)
    {
        LogEarlyRearRouteBlock(*bot, plan, side, "healer cannot cover the new meeting point");
        return false;
    }
    if (bot->GetExactDist(route.destination) > CornerArrival &&
        !_hazards.StartRearExchangePath(*bot, route.path, spline))
    {
        LogEarlyRearRouteBlock(*bot, plan, side, "could not resume movement");
        return false;
    }
    SetEarlyRearRoute(*bot, plan, side, route);
    LogEarlyRearRouteBlock(*bot, plan, side, {});
    return true;
}

float AssignHorsemenAction::EarlyRearApproachSeconds(RaidPlan const& plan) const
{
    Creature const* const rider = Resolve(_tick.target);
    if (rider && rider->GetVictim() == bot)
        return 0.0f;
    return static_cast<float>(std::max(1u, RearExchangeTimeRemaining(plan, getMSTime()))) / 1000.0f;
}

bool AssignHorsemenAction::ControlEarlyRearExchange(Creature& target, RaidPlan& plan)
{
    uint8 const side = (_corner ^ 1) - BlaumeuxCorner;
    if (!plan.earlyRearSwapAt)
        return false;
    if (!_hazards.IsSafeFromVoidDamage(*bot, *bot))
        return FollowingEarlyRearRoute(plan, side) || _hazards.EscapeRearExchangeVoidZone(*bot);
    if (IsEarlyRearReplacement(plan, _corner, target.GetVictim()))
        return false;
    Player const* const other = HolderInRaid(*bot, plan.holders[_corner]);
    bool const inExchange = bot->GetExactDist(RearExchangePads[side]) <= RearExchangePadFallback + CornerArrival;
    uint32 const now = getMSTime();
    uint32& attemptedAt = plan.earlyRearTaunts[_corner - BlaumeuxCorner];
    if (target.GetVictim() != bot && inExchange && other &&
        (!attemptedAt || getMSTimeDiff(attemptedAt, now) > LocalTauntConfirmWindow) &&
        RearExchangeCovered(*bot, plan, *bot) && RearExchangeCovered(*bot, plan, *other) &&
        CastRearTaunt(*botAI, target))
    {
        attemptedAt = now;
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} early rear exchange {} taunts {} from ({:.1f}, {:.1f})",
                 bot->GetInstanceId(), bot->GetName(), target.GetName(), bot->GetPositionX(), bot->GetPositionY());
        return true;
    }
    if (AtRearExchangePad(*bot, plan, side) && _hazards.IsSafeFromVoidZones(*bot, plan.earlyRearDestinations[side]))
        return false;
    return ResumeEarlyRearApproach(plan, side);
}

bool AssignHorsemenAction::ControlTank()
{
    Creature* const target = Resolve(_tick.target);
    if (!target)
        return false;

    Assignment const& assignment = _tick.assignment;
    uint8 const corner = _corner;
    bool const rearHolder = corner >= BlaumeuxCorner;
    Position const& position = _tick.position;
    RaidPlan& plan = *GetPlan(*bot);
    if (assignment.earlyRearSwap)
        return ControlEarlyRearExchange(*target, plan);
    TankHandoff const& handoff = plan.tankHandoffs[corner];
    if (assignment.tankIncoming)
        return rearHolder ? ControlScheduledRearTank(*target, plan) : ControlScheduledTank(*target, plan);
    if (handoff.tauntAt && OwnsTarget(target, handoff.incoming))
        return false;

    uint32 const holderBuff = RequiredHolderBuff(*bot);
    if (holderBuff && (holderBuff != SPELL_RIGHTEOUS_FURY && holderBuff != SPELL_FROST_PRESENCE) &&
        ApplyHolderBuff(*botAI, holderBuff))
    {
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} prepares for {} with spell {}", bot->GetInstanceId(),
                 bot->GetName(), Horsemen[corner].name, holderBuff);
        return true;
    }

    Unit const* const actualVictim = target->GetVictim();
    bool const needsTaunt = actualVictim != bot;
    if (needsTaunt && _tick.zeliekLane && AtCorner(target, corner))
    {
        std::span<Position const> const lane = ZeliekApproachLane();
        if (!lane.empty() || !InZeliekTankFlank(*bot, *target) || bot->GetExactDist(target) > TauntRange ||
            !bot->IsWithinLOSInMap(target))
        {
            _tick.finished = true;
            auto const walkWest = [&](Position const& pad)
            {
                return InZeliekTankFlank(pad, *target) &&
                       _hazards.WalkRear(*bot, pad, CornerArrival, true, 0.0f, {}, nullptr, true, lane);
            };
            if (walkWest(Horsemen[corner].corner))
                return true;
            for (Position const& pad : ZeliekWestTankPads)
                if (walkWest(pad))
                    return true;
            float const x = target->GetPositionX() - CornerArrival;
            float const y = target->GetPositionY();
            float const z = bot->GetMapHeight(x, y, target->GetPositionZ() + CornerArrival, true, CornerArrival);
            return walkWest(Position(x, y, z));
        }
    }
    if (needsTaunt && TauntHorseman(*botAI, *target))
        return true;
    if (rearHolder && bot->getClass() == CLASS_PALADIN)
    {
        if (needsTaunt)
        {
            Player* const victim = RearHealingTarget(*bot, target->GetVictim());
            if (victim && CanRetakeWithRighteousDefense(*victim, *target) &&
                botAI->CanCastSpell(SPELL_RIGHTEOUS_DEFENSE, victim) &&
                botAI->CastSpell(SPELL_RIGHTEOUS_DEFENSE, victim))
            {
                LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} uses Righteous Defense on {} for {}",
                         bot->GetInstanceId(), bot->GetName(), victim->GetName(), target->GetName());
                return true;
            }
        }
        else if (bot->IsWithinMeleeRange(target))
        {
            if ((bot->GetVictim() != target || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING)) &&
                _attack.Attack(target))
                return true;
            if (!bot->HasSpellCooldown(SPELL_HAMMER_OF_THE_RIGHTEOUS) && bot->HasSpell(SPELL_HAMMER_OF_THE_RIGHTEOUS) &&
                IsIsolatedForHammer(*target, ResolveBosses()) &&
                botAI->CanCastSpell(SPELL_HAMMER_OF_THE_RIGHTEOUS, target) &&
                botAI->CastSpell(SPELL_HAMMER_OF_THE_RIGHTEOUS, target))
                return true;
        }
    }
    if (needsTaunt && actualVictim && corner < 2 && bot->getClass() == CLASS_WARRIOR &&
        bot->IsWithinMeleeRange(target) && bot->IsWithinLOSInMap(target))
    {
        ShapeshiftForm const form = bot->GetShapeshiftForm();
        if ((form == FORM_BATTLESTANCE || form == FORM_DEFENSIVESTANCE) &&
            botAI->CanCastSpell(SPELL_MOCKING_BLOW, target) && botAI->CastSpell(SPELL_MOCKING_BLOW, target))
        {
            LOG_INFO("playerbots", "[Naxx40] Horsemen front instance={} {} uses Mocking Blow on {} (victim {})",
                     bot->GetInstanceId(), bot->GetName(), target->GetName(), actualVictim->GetName());
            return true;
        }
    }
    if (assignment.openingThreat && BuildFeralOpeningThreat(*botAI, *target))
        return true;
    if ((assignment.frontOpeningAt || assignment.frontHandoffThreat) &&
        BuildFrontWarriorThreat(*target, assignment.frontOpeningAt))
        return true;

    if (needsTaunt)
    {
        _tick.finished = true;
        if (bot->GetExactDist(target) > TauntRange || !bot->IsWithinLOSInMap(target))
        {
            // Follow the active rider once it has left the platform, including after a missed opening taunt.
            if (rearHolder && assignment.stagedTank && target->GetPositionZ() > PlatformExitZ &&
                WalkTo(OpeningFlanks[corner - 2].pull, true))
                return true;
            return _hazards.ApproachRear(*bot, *target, TauntRange, CornerArrival) || WalkTo(position, true);
        }

        return AI_VALUE(Unit*, "current target") != target && _attack.Attack(target);
    }

    return (holderBuff == SPELL_RIGHTEOUS_FURY || holderBuff == SPELL_FROST_PRESENCE) &&
           botAI->CastSpell(holderBuff, bot);
}

bool AssignHorsemenAction::TakePosition()
{
    Assignment const& assignment = _tick.assignment;
    Position const& position = _tick.position;
    if (assignment.tankIncoming)
        return false;
    if (_holder)
        if (Creature const* const target = Resolve(_tick.target))
        {
            TankHandoff const& handoff = GetPlan(*bot)->tankHandoffs[_corner];
            if (handoff.tauntAt && OwnsTarget(target, handoff.incoming))
                return false;
        }
    if (_tick.movingToWaitingPosition)
        return _hazards.WalkRear(*bot, position, CornerArrival, true, 0.0f, ProtectedMarks());
    if (_tick.zeliekRaidHealPad)
    {
        if (bot->GetExactDist(position) <= DpsPositionArrival || bot->IsNonMeleeSpellCast(true))
            return false;
        if (_hazards.WalkRear(*bot, position, DpsPositionArrival, true, 0.0f, ProtectedMarks(), nullptr, true))
            return true;
        _blockedZeliekHealAt[*_tick.zeliekRaidHealPad] = getMSTime();
        if (RaidPlan* plan = GetPlan(*bot))
            if (auto member = std::ranges::find(plan->members, bot->GetGUID(), &Member::guid);
                member != plan->members.end())
                member->zeliekRaidHealPosition.reset();
        return false;
    }
    if (!_holder && !assignment.standby && !assignment.sideHealer && PlayerbotAI::IsHeal(bot))
    {
        Bosses const bosses = ResolveBosses();
        if (RearFocus(bosses) == _corner)
            if (Player* const tank = RearHealingTarget(*bot, bosses[_corner]->GetVictim()))
            {
                _tick.finished = true;
                if (_corner == ZeliekCorner && MoveToZeliekHealingRange(*tank))
                    return true;
                return !RearTankCanBeHealedBy(*bot, tank) &&
                       _hazards.ApproachRear(*bot, *tank, HealerCoverageRange, CornerArrival);
            }
    }
    if (_tick.dynamicDamage)
    {
        if (_hazards.WalkRear(*bot, position, DpsPositionArrival, true, 0.0f, ProtectedMarks(), nullptr,
                              _tick.zeliekRanged || _tick.zeliekLane, ZeliekApproachLane()))
            return true;

        // Replan the route without forgetting which rider the bot was attacking.
        if (RaidPlan* plan = GetPlan(*bot))
            for (Member& member : plan->members)
                if (member.guid == bot->GetGUID())
                {
                    member.damagePosition.reset();
                    break;
                }
        _lastDpsSearch[_corner] = getMSTime();
        return false;
    }
    if (!_holder && (assignment.opening || assignment.stagedHealer))
    {
        _tick.finished = true;
        DropAttack();
        if (assignment.stagedHealer && !assignment.opening)
        {
            if (bot->GetExactDist(position) <= CornerArrival)
            {
                if (bot->isMoving())
                    bot->StopMoving();
                return false;
            }
            return WalkTo(position, true);
        }
        return WalkTo(position);
    }

    if (!_fighting || _tick.target.IsEmpty())
    {
        _tick.finished = true;
        DropAttack();
    }
    if (_holder && _corner >= BlaumeuxCorner)
    {
        RaidPlan const& plan = *GetPlan(*bot);
        Bosses const bosses = ResolveBosses();
        Creature const* const rider = bosses[_corner];
        Creature const* const opposite = bosses[_corner ^ 1];
        if (rider && _tick.zeliekLane && rider->GetVictim() != bot && AtCorner(rider, _corner))
            return false;
        if (plan.earlyRearSecuredAt && EarlyRearPhase(plan, bosses) && rider && opposite && rider->GetVictim() == bot &&
            OwnsTarget(opposite, plan.holders[_corner ^ 1]) &&
            bot->GetAuraCount(Horsemen[_corner ^ 1].mark) >= RotationStacks)
        {
            constexpr float separation = RearMarkClearance + 5.0f;
            if (_hazards.KeepRearMarkSeparation(*bot, *opposite, separation))
                return true;
            bool const clearOfOldMark = OutsideRearMark(*bot, opposite);
            if (clearOfOldMark && !OutsideRearMark(position, opposite))
            {
                _hazards.StopWalkTo(*bot, position, CornerArrival);
                return false;
            }
            bool const returning = plan.tankHandoffs[_corner].returning;
            return (returning ? WalkRearReturn(plan, position) : WalkTo(position, true)) ||
                   (!clearOfOldMark && _hazards.WalkRearOutsideMark(*bot, *opposite, separation));
        }
        if (plan.tankHandoffs[_corner].returning)
            return WalkRearReturn(plan, position);
    }
    return WalkTo(position, _holder);
}

bool AssignHorsemenAction::WalkRearReturn(RaidPlan const& plan, Position const& point)
{
    Player const* const healer = RearExchangeHealer(*bot, plan, *bot);
    return _hazards.WalkRearExchangeToPoint(*bot, point, CornerArrival,
                                            {healer != nullptr, healer, HealerCoverageRange});
}

bool AssignHorsemenAction::AttackAssignedHorseman()
{
    Creature* const target = Resolve(_tick.target);
    if (!AllowsOffense(target))
        return false;
    if ((_tick.dynamicDamage || target->GetExactDist(bot) <= AttackRange) &&
        AI_VALUE(Unit*, "current target") != target)
        return _attack.Attack(target);
    if (_holder && bot->getClass() == CLASS_DRUID && bot->IsWithinMeleeRange(target))
        return botAI->CastSpell("mangle (bear)", target) || botAI->CastSpell("maul", target);
    return false;
}

bool AssignHorsemenAction::HealRearTank(Player& tank, RearHealCast cast, bool confirmCoverage)
{
    if ((confirmCoverage ? tank.IsFullHealth() : tank.GetHealthPct() >= RearTankUrgentHealth) ||
        bot->IsNonMeleeSpellCast(true))
        return false;
    for (char const* spell : RearHealingSpells(*bot))
    {
        if (!spell)
            return false;
        if (cast == RearHealCast::InstantOnly || (cast == RearHealCast::StopIfNeeded && bot->isMoving()))
        {
            uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
            SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
            if (cast == RearHealCast::InstantOnly && (!info || info->IsChanneled() || info->CalcCastTime(bot) > 0))
                continue;
            if (cast == RearHealCast::StopIfNeeded && info &&
                (info->IsChanneled() ? info->GetDuration() != 0 : info->CalcCastTime(bot) > 0))
            {
                if (!bot->HasSpell(spellId) || bot->HasSpellCooldown(spellId) ||
                    bot->HasUnitState(UNIT_STATE_LOST_CONTROL | UNIT_STATE_IN_FLIGHT) || bot->IsFlying() ||
                    !tank.IsInWorld() || tank.IsDuringRemoveFromWorld() || tank.IsImmunedToSpell(info) ||
                    sDisableMgr->IsDisabledFor(DISABLE_TYPE_SPELL, spellId, bot))
                    continue;

                // Check mana separately so the probe does not register charged spell modifiers.
                if (!bot->GetCommandStatus(CHEAT_POWER) &&
                    int32(bot->GetPower(POWER_MANA)) < info->CalcPowerCost(bot, info->GetSchoolMask()))
                    continue;

                // CanCastSpell rejects timed heals in motion. Check the spell before stopping.
                Spell check(bot, info, TRIGGERED_IGNORE_POWER_AND_REAGENT_COST);
                check.m_targets.SetUnitTarget(&tank);
                if (check.CheckCast(true) != SPELL_CAST_OK)
                    continue;

                bot->StopMoving();
            }
        }
        if (botAI->CanCastSpell(spell, &tank) && botAI->CastSpell(spell, &tank))
            return true;
    }
    return false;
}

AssignHorsemenAction::MeteorResponse AssignHorsemenAction::RespondToMeteor(Assignment const& assignment,
                                                                           Bosses const& bosses)
{
    Creature const* korth = bosses[0];
    if (!korth || assignment.holder ||
        (!_tick.dynamicDamage && (assignment.corner >= 2 || assignment.standby || assignment.clearingMarks)))
        return MeteorResponse::Ignore;
    Spell* const cast = korth->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!cast || cast->GetSpellInfo()->Id != KorthMeteor || cast->getState() != SPELL_STATE_PREPARING ||
        !cast->m_targets.HasDst())
        return MeteorResponse::Ignore;

    Position const& impact = *cast->m_targets.GetDstPos();
    float const distance = bot->GetExactDist(impact);
    if (assignment.corner != 0 && _corner != 0 && distance > MeteorSoakRange + CornerArrival)
        return MeteorResponse::Ignore;
    Creature const* const zeliek = bosses[ZeliekCorner];
    Unit const* const wrathVictim = zeliek ? zeliek->GetVictim() : nullptr;
    FourHorsemenMarkSource const wrath = {wrathVictim ? wrathVictim->GetPosition() : Position{}, HolyWrathClearance};
    bool const spreadForWrath = wrathVictim && wrathVictim != bot;
    auto safeToSoak = [&](Position const& point)
    {
        if (spreadForWrath && point.GetExactDist2d(&wrath.location) < wrath.radius)
            return false;
        if (_tick.dynamicDamage)
            return _hazards.IsSafeFromVoidZones(*bot, point);

        uint8 nearbyMarks = 0;
        for (uint8 mark = 0; mark < CornerCount; ++mark)
        {
            uint32 const stacks = bot->GetAuraCount(Horsemen[mark].mark);
            if (stacks < RotationStacks)
                continue;
            if (Creature const* source = MarkCaster(bot, bosses, mark);
                source && point.GetExactDist(source) < MarkRadius(mark) + CornerArrival &&
                (stacks > RotationStacks || ++nearbyMarks >= 2))
                return false;
        }
        return _hazards.IsSafeFromVoidZones(*bot, point);
    };
    if (distance <= MeteorHoldRadius)
    {
        if (!safeToSoak(bot->GetPosition()))
            return MeteorResponse::Ignore;
        if (bot->isMoving())
            bot->StopMoving();
        return MeteorResponse::Hold;
    }

    int32 const remaining = cast->GetCastTimeRemaining();
    if (remaining <= int32(MeteorArrivalMarginMs))
        return MeteorResponse::Ignore;
    float const maxWalk = bot->GetSpeed(MOVE_RUN) * float(remaining - MeteorArrivalMarginMs) / 1000.0f;
    float const distance2d = bot->GetExactDist2d(impact);
    if (distance2d <= MeteorApproachRadius || distance2d - MeteorApproachRadius > maxWalk)
        return MeteorResponse::Ignore;

    if (PlayerbotAI::IsHeal(bot))
    {
        Spell const* const healing = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        Player const* const tank = PlayerInRaid(*bot, assignment.targetHolder);
        if ((healing && healing->GetSpellInfo()->IsPositive()) ||
            (tank && tank->GetHealthPct() < 70.0f && bot->IsWithinDistInMap(tank, HealerCoverageRange) &&
             bot->IsWithinLOSInMap(tank)))
            return MeteorResponse::Ignore;
    }

    float const ratio = MeteorApproachRadius / distance2d;
    float const x = impact.GetPositionX() + ratio * (bot->GetPositionX() - impact.GetPositionX());
    float const y = impact.GetPositionY() + ratio * (bot->GetPositionY() - impact.GetPositionY());
    float const impactZ = impact.GetPositionZ();
    float const z = bot->GetMapHeight(x, y, impactZ + CornerArrival, true, 4.0f);
    Position const destination(x, y, z);
    if (destination.GetExactDist(impact) > MeteorHoldRadius || !safeToSoak(destination) ||
        !_hazards.WalkRear(*bot, destination, 0.75f, false, maxWalk, std::span(&wrath, spreadForWrath ? 1 : 0)))
        return MeteorResponse::Ignore;

    uint32 const now = getMSTime();
    if (!_lastMeteorMove || now - _lastMeteorMove > 2000)
    {
        _lastMeteorMove = now;
        LOG_INFO("playerbots", "[Naxx40] Horsemen instance={} {} closes to soak Meteor at {:.1f}yd ({}ms left)",
                 bot->GetInstanceId(), bot->GetName(), distance, remaining);
    }
    return MeteorResponse::Move;
}

bool AssignHorsemenAction::BuildFrontWarriorThreat(Creature& target, uint32 openingAt)
{
    ThreatManager const& threat = target.GetThreatMgr();
    float const ownThreat = threat.GetThreat(bot);
    float nextThreat = 0.0f;
    for (ThreatReference const* reference : threat.GetUnsortedThreatList())
        if (reference->IsOnline() && reference->GetVictim() != bot)
            nextThreat = std::max(nextThreat, reference->GetThreat());
    if (target.GetVictim() == bot && ownThreat >= nextThreat + FrontThreatLead)
        return false;

    bool const meleeRange = bot->IsWithinMeleeRange(&target);
    if (bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
    {
        if (!meleeRange && openingAt && getMSTimeDiff(openingAt, getMSTime()) < FrontOpeningShotWait)
            return true;
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
    }

    bool const castBloodrage = bot->GetPower(POWER_RAGE) < 150 && botAI->CanCastSpell(SPELL_BLOODRAGE, bot) &&
                               botAI->CastSpell(SPELL_BLOODRAGE, bot);
    if (!meleeRange)
    {
        float const contactRange = std::max(8.0f, bot->GetMeleeRange(&target));
        if (_hazards.ApproachRear(*bot, target, contactRange, 1.0f))
            return true;
    }

    // AttackAction can accept the target even if the attack did not start.
    bool const startedAttack = bot->GetVictim() != &target && _attack.Attack(&target) && bot->GetVictim() == &target;
    if (meleeRange)
        for (char const* ability : {"shield slam", "devastate"})
            if (botAI->CanCastSpell(ability, &target) && botAI->CastSpell(ability, &target))
            {
                LOG_INFO("playerbots", "[Naxx40] Horsemen {} instance={} {} uses {} on {} threat {:.0f}->{:.0f}",
                         openingAt ? "opening" : "front handoff", bot->GetInstanceId(), bot->GetName(), ability,
                         target.GetName(), ownThreat, threat.GetThreat(bot));
                return true;
            }
    return castBloodrage || startedAttack;
}

Position AssignHorsemenAction::SpacedBlaumeuxPosition(Position const& center, float radius)
{
    float const angle = float(static_cast<uint32>(bot->GetGUID().GetRawValue()) % 12) * float(M_PI) / 6.0f;
    float const x = center.GetPositionX() + std::cos(angle) * radius;
    float const y = center.GetPositionY() + std::sin(angle) * radius;
    float const z = bot->GetMapHeight(x, y, center.GetPositionZ() + 2.0f, true, 4.0f);
    if (std::abs(z - center.GetPositionZ()) <= 1.5f)
    {
        Position const position(x, y, z);
        if (_hazards.IsSafeFromVoidZones(*bot, position))
            return position;
    }
    return center;
}

Position AssignHorsemenAction::RearDestination(uint8 corner, Creature const* otherMark)
{
    Position const& nominal = Horsemen[corner].corner;
    Position const* best = nullptr;
    float bestDistance = -1.0f;
    auto tryPad = [&](Position const& pad)
    {
        if (!_hazards.IsSafeFromVoidZones(*bot, pad))
            return false;
        float const distance = MarkDistance(pad, otherMark);
        if (!best || distance > bestDistance)
        {
            best = &pad;
            bestDistance = distance;
        }
        return OutsideRearMark(pad, otherMark);
    };

    if (tryPad(nominal))
        return nominal;
    for (Position const& pad : RearHolderPads[corner - 2])
        if (tryPad(pad))
            return pad;

    // Advance even if the opposite boss has not cleared the crossing yet.
    // The next snapshot measures both holders against the actual mark casters.
    return best ? *best : nominal;
}

bool AssignHorsemenAction::WalkTo(Position const& position, bool checkedGround)
{
    if (checkedGround || (_corner >= 2 && _corner < CornerCount && _hazards.HasVoidZones(*bot)))
        return _hazards.WalkRear(*bot, position, CornerArrival);
    if (bot->GetExactDist(position) <= CornerArrival || !_hazards.IsSafeFromVoidZones(*bot, position))
        return false;
    return MoveTo(NaxxramasMap, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}

void AssignHorsemenAction::DropAttack()
{
    StopRiderDamage(*bot, nullptr);
    context->GetValue<Unit*>("current target")->Set(nullptr);
}
}  // namespace FourHorsemen40

using namespace FourHorsemen40Opening;

FourHorsemen40::AssignHorsemenAction* FourHorsemen40JobAction::GetPlanner() const
{
    return static_cast<FourHorsemen40::AssignHorsemenAction*>(
        context->GetAction(FourHorsemen40::JobName(FourHorsemen40::Job::Assign)));
}

bool FourHorsemen40JobAction::isUseful()
{
    FourHorsemen40::AssignHorsemenAction* const planner = GetPlanner();
    return planner && planner->IsUseful(_job);
}

bool FourHorsemen40JobAction::Execute(Event /*event*/)
{
    FourHorsemen40::AssignHorsemenAction* const planner = GetPlanner();
    return planner && planner->Execute(_job);
}

bool FourHorsemen40PrepareOpeningAction::isUseful() { return CanDriveOpening(bot); }

bool FourHorsemen40PrepareOpeningAction::Execute(Event /*event*/)
{
    if (!CanDriveOpening(bot))
        return false;

    OpeningControl* control = GetOpeningControl(bot);
    if (!control)
    {
        control = bot->GetMap()->CustomData.GetDefault<OpeningControl>(OPENING_KEY);
        ObjectGuid const group = bot->GetGroup()->GetGUID();
        bool const continuingMuster =
            control->group == group && control->coordinator && control->phase == OpeningPhase::Muster;
        uint32 const restingSince = continuingMuster ? control->restingSince : 0;
        bool const rebuffStarted = continuingMuster && control->rebuffStarted;
        bool const roomReached = continuingMuster && control->roomReached;
        *control = {};
        control->group = group;
        control->coordinator = bot->GetGUID();
        control->restingSince = restingSince;
        control->rebuffStarted = rebuffStarted;
        control->roomReached = roomReached;
    }
    uint32 const now = getMSTime();
    control->lastDrive = now;

    if (control->phase == OpeningPhase::Muster)
    {
        if (control->lastMusterPoll && getMSTimeDiff(control->lastMusterPoll, now) < MUSTER_POLL_INTERVAL)
            return false;

        control->lastMusterPoll = now;
        MusterStatus const muster = ReadMuster(bot);
        control->rebuffStarted |= muster.rebuffing;
        control->roomReached |= muster.roomReady;
        if (!muster.roomReady || muster.rebuffing)
            return false;

        if (!control->rebuffStarted && HasActiveMusterDriver(*botAI))
        {
            if (!control->restingSince)
                control->restingSince = now;
            if (!muster.rested && getMSTimeDiff(control->restingSince, now) < OPENING_REST_LIMIT)
                return false;

            // Generic objective arrival can engage a rider without a rebuff signal.
            // Use the normal Playerbots rebuff window before hand-placing the raid.
            BeginOpeningRebuff(bot);
            control->rebuffStarted = true;
            return false;
        }
        control->phase = OpeningPhase::Staging;
    }

    FourHorsemen40::Preparation const preparation = FourHorsemen40::PrepareOpening(*botAI);
    control->phase = preparation == FourHorsemen40::Preparation::Ready ? OpeningPhase::Ready : OpeningPhase::Staging;
    control->holder = FourHorsemen40::GetOpeningHolder(*bot);
    // Another action may need to restore this bot's stance before staging can finish.
    return false;
}

bool FourHorsemen40StagePullHolderAction::isUseful() { return ShouldStagePullHolder(bot); }

bool FourHorsemen40StagePullHolderAction::Execute(Event /*event*/)
{
    return isUseful() && FourHorsemen40::StagePullHolder(*botAI);
}

bool FourHorsemen40CoordinatedPullAction::isUseful() { return IsOpeningReadyForPull(bot); }

bool FourHorsemen40CoordinatedPullAction::Execute(Event /*event*/)
{
    if (!isUseful() || !FourHorsemen40::PullOpening(*botAI))
        return false;

    if (IsHorsemenActive(bot))
    {
        // A persistent objective may already have completed its muster on a retry.
        OpeningControl* control = GetOpeningControl(bot);
        if (control)
            control->coordinator.Clear();
    }
    return true;
}

bool FourHorsemen40RestoreStanceAction::isUseful() { return HasStanceToRestore(bot); }

bool FourHorsemen40RestoreStanceAction::Execute(Event /*event*/)
{
    return isUseful() && FourHorsemen40::RestoreWarriorStance(*botAI);
}

bool FourHorsemen40TankWorldBuffsAction::isUseful() { return HasTankWorldBuffs(bot); }

bool FourHorsemen40TankWorldBuffsAction::Execute(Event /*event*/)
{
    if (isUseful())
        for (uint32 spell : WorldBuffAction::NeedWorldBuffs(bot))
            if (!FourHorsemen40::ConflictsWithTankSupplies(spell))
                bot->AddAura(spell, bot);
    return false;
}
