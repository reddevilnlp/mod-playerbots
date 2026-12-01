/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include <cmath>

bool GluthChooseTargetAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    GuidVector attackers = context->GetValue<GuidVector>("possible targets")->Get();
    Unit* target = nullptr;
    Unit* target_boss = nullptr;
    std::vector<Unit*> target_zombies;
    for (GuidVector::iterator i = attackers.begin(); i != attackers.end(); ++i)
    {
        Unit* unit = botAI->GetUnit(*i);
        if (!unit)
            continue;

        if (!unit->IsAlive())
            continue;

        if (botAI->EqualLowercaseName(unit->GetName(), "zombie chow"))
            target_zombies.push_back(unit);

        if (botAI->EqualLowercaseName(unit->GetName(), "gluth"))
            target_boss = unit;
    }
    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0))
        target = target_boss;
    else if (PlayerbotAI::IsAssistTankOfIndex(bot, 1))
    {
        for (Unit* t : target_zombies)
        {
            if (t->GetHealthPct() > helper.decimatedZombiePct && t->GetVictim() != bot && t->GetDistance2d(bot) <= 10.0f)
            {
                if (!target || t->GetDistance2d(bot) < target->GetDistance2d(bot))
                    target = t;
            }
        }
    }
    else
    {
        // Naxx 40 chow have 122k HP and arrive two every 6s: they cannot all die, so every ranged DPS
        // hits the ones still walking to Gluth, which turns them onto the ranged and away from him.
        bool const hunterLane = botAI->GetClassIndex(bot, CLASS_HUNTER) == 0 ||
                                botAI->GetClassIndex(bot, CLASS_HUNTER) == 1;
        bool const interceptor = hunterLane || (IsNaxx40(bot) && PlayerbotAI::IsRangedDps(bot));

        // Decimated chow (everyone but the two lane hunters): the one nearest the tank spot first.
        if (!hunterLane)
        {
            for (Unit* t : target_zombies)
            {
                if (t->GetHealthPct() <= helper.decimatedZombiePct)
                {
                    if (target == nullptr ||
                        target->GetDistance2d(helper.mainTankPos25.first, helper.mainTankPos25.second) >
                            t->GetDistance2d(helper.mainTankPos25.first, helper.mainTankPos25.second))
                        target = t;
                }
            }
        }

        // prevent zombie go straight to gluth
        if (!target && interceptor)
        {
            for (Unit* t : target_zombies)
            {
                if (t->GetHealthPct() > helper.decimatedZombiePct && t->GetVictim() == target_boss &&
                    t->GetDistance2d(bot) <= sPlayerbotAIConfig.SpellDistance)
                {
                    if (!target || t->GetDistance2d(bot) < target->GetDistance2d(bot))
                        target = t;
                }
            }
        }
        if (!target)
            target = target_boss;
    }
    if (!target || context->GetValue<Unit*>("current target")->Get() == target)
        return false;

    if (target_boss && target == target_boss)
        return Attack(target, true);

    return Attack(target, false);
    // return Attack(target);
}

bool GluthPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    bool const largeLayout = helper.UseLargeLayout();
    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0))
    {
        if (AI_VALUE2(bool, "has aggro", "boss target"))
        {
            if (largeLayout)
            {
                if (MoveTo(NAXX_MAP_ID, helper.mainTankPos25.first, helper.mainTankPos25.second, bot->GetPositionZ(), false, false, false,
                           false, MovementPriority::MOVEMENT_COMBAT))
                    return true;

                return MoveInside(NAXX_MAP_ID, helper.mainTankPos25.first, helper.mainTankPos25.second, bot->GetPositionZ(), 2.0f,
                                  MovementPriority::MOVEMENT_COMBAT);
            }
            else
            {
                if (MoveTo(NAXX_MAP_ID, helper.mainTankPos10.first, helper.mainTankPos10.second, bot->GetPositionZ(), false, false, false,
                           false, MovementPriority::MOVEMENT_COMBAT))
                    return true;

                return MoveInside(NAXX_MAP_ID, helper.mainTankPos10.first, helper.mainTankPos10.second, bot->GetPositionZ(), 2.0f,
                                  MovementPriority::MOVEMENT_COMBAT);
            }
        }
    }
    else if (PlayerbotAI::IsAssistTankOfIndex(bot, 1))
    {
        if (helper.BeforeDecimate())
        {
            if (MoveTo(bot->GetMapId(), helper.beforeDecimatePos.first, helper.beforeDecimatePos.second, bot->GetPositionZ(), false, false,
                       false, false, MovementPriority::MOVEMENT_COMBAT))
                return true;

            return MoveInside(bot->GetMapId(), helper.beforeDecimatePos.first, helper.beforeDecimatePos.second, bot->GetPositionZ(), 2.0f,
                              MovementPriority::MOVEMENT_COMBAT);
        }
        else
        {
            if (AI_VALUE2(bool, "has aggro", "current target"))
            {
                uint32 nearest = FindNearestWaypoint();
                uint32 next_point = (nearest + 1) % intervals;
                return MoveTo(bot->GetMapId(), waypoints[next_point].first, waypoints[next_point].second, bot->GetPositionZ(),
                              false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
            }
        }
    }
    else if (PlayerbotAI::IsRangedDps(bot))
    {
        if (largeLayout)
        {
            if (botAI->GetClassIndex(bot, CLASS_HUNTER) == 0)
                return MoveInside(NAXX_MAP_ID, helper.leftSlowDownPos.first, helper.leftSlowDownPos.second, bot->GetPositionZ(), 0.0f,
                                  MovementPriority::MOVEMENT_COMBAT);

            if (botAI->GetClassIndex(bot, CLASS_HUNTER) == 1)
                return MoveInside(NAXX_MAP_ID, helper.rightSlowDownPos.first, helper.rightSlowDownPos.second, bot->GetPositionZ(), 0.0f,
                                  MovementPriority::MOVEMENT_COMBAT);
        }
        return MoveInside(NAXX_MAP_ID, helper.rangedPos.first, helper.rangedPos.second, bot->GetPositionZ(), 3.0f,
                          MovementPriority::MOVEMENT_COMBAT);
    }
    else if (PlayerbotAI::IsHeal(bot))
        return MoveInside(NAXX_MAP_ID, helper.healPos.first, helper.healPos.second, bot->GetPositionZ(), 0.0f,
                          MovementPriority::MOVEMENT_COMBAT);
    return false;
}

bool GluthSlowdownAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    bool const largeLayout = helper.UseLargeLayout();
    if (!largeLayout)
        return false;

    if (helper.JustStartCombat())
        return false;

    if (bot->getClass() == CLASS_HUNTER)
        return botAI->CastSpell("frost trap", bot);

    if (!IsNaxx40(bot) || PlayerbotAI::IsHeal(bot))
        return false;

    // Naxx 40: decimated chow walk to Gluth to heal him. Slow or stun the nearest one with an area spell.
    char const* spell = nullptr;
    float range = Gluth40::ChowControlRange;
    switch (bot->getClass())
    {
        case CLASS_MAGE:
            spell = "frost nova";
            break;
        case CLASS_PALADIN:
            spell = "holy wrath";
            break;
        case CLASS_WARRIOR:
            spell = "piercing howl";
            break;
        case CLASS_WARLOCK:
            spell = "shadowfury";
            range = Gluth40::ShadowfuryRange;
            break;
        default:
            return false;
    }

    Unit* chow = nullptr;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetHealthPct() > helper.decimatedZombiePct ||
            !botAI->EqualLowercaseName(unit->GetName(), "zombie chow") || bot->GetDistance(unit) > range)
            continue;
        if (!chow || bot->GetDistance(unit) < bot->GetDistance(chow))
            chow = unit;
    }
    if (!chow)
        return false;

    // Shadowfury lands on its target; the others go off around the bot.
    Unit* const on = bot->getClass() == CLASS_WARLOCK ? chow : bot;
    return botAI->CanCastSpell(spell, on) && botAI->CastSpell(spell, on);
}

namespace
{
// A point at reach from the target, on the bot's side of it.
Position PointInReach(Unit const* target, Unit const* bot, float reach)
{
    float const distance = reach + target->GetCombatReach();
    float const angle = target->GetAngle(bot);
    return Position(target->GetPositionX() + std::cos(angle) * distance,
                    target->GetPositionY() + std::sin(angle) * distance, bot->GetPositionZ());
}
}  // namespace

bool Gluth40TranquilizingShotAction::Execute(Event /*event*/)
{
    Unit* gluth = AI_VALUE2(Unit*, "find target", "gluth");
    if (!gluth)
        return false;

    if (bot->GetDistance(gluth) > Gluth40::TranquilizingShotReach)
    {
        Position const pos = PointInReach(gluth, bot, Gluth40::TranquilizingShotReach - 2.0f);
        return MoveTo(NAXX_MAP_ID, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), false, false, false,
                      false, MovementPriority::MOVEMENT_COMBAT);
    }
    return botAI->CastSpell(Gluth40::SpellTranquilizingShot, gluth);
}

bool Gluth40FearWardAction::Execute(Event /*event*/)
{
    Player* tank = _roster.TankToWard(bot, AI_VALUE2(Unit*, "find target", "gluth"));
    if (!tank)
        return false;

    if (bot->GetDistance(tank) > Gluth40::FearWardReach)
    {
        Position const pos = PointInReach(tank, bot, Gluth40::FearWardReach - 2.0f);
        return MoveTo(NAXX_MAP_ID, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), false, false, false,
                      false, MovementPriority::MOVEMENT_COMBAT);
    }
    return botAI->CastSpell(Gluth40::SpellFearWard, tank);
}
