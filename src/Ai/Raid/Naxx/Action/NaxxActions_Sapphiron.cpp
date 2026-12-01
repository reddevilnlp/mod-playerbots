/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "NaxxActions.h"
#include "NaxxBossHelper.h"
#include "NaxxSpellIds.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include <algorithm>

namespace
{
    constexpr float HIDE_SPOT_REACHED = 1.0f;
}

bool SapphironGroundPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        if (AI_VALUE2(bool, "has aggro", "current target"))
            return MoveTo(NAXX_MAP_ID, helper.mainTankPos.first, helper.mainTankPos.second, helper.GENERIC_HEIGHT, false, false, false,
                          false, MovementPriority::MOVEMENT_COMBAT);

        return false;
    }
    if (IsNaxx40(bot))
        return Naxx40Position();

    if (helper.JustLanded())
        return MoveToLandingSpot();
    else
    {
        std::vector<float> dest;
        if (helper.FindPosToAvoidChill(dest))
            return MoveTo(NAXX_MAP_ID, dest[0], dest[1], dest[2], false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
    }
    return false;
}

bool SapphironGroundPositionAction::Naxx40Position()
{
    // Blizzard ticks for 3-4k on Naxx 40, so leaving it comes before everything else: first its creature and
    // patches, seen before the Chill aura lands, then the aura itself.
    Creature* boss = helper.GetBoss() ? helper.GetBoss()->ToCreature() : nullptr;
    if (!boss)
        return false;

    Sapphiron40::Observation const& state = Sapphiron40::Observe(*boss);
    Position spot;
    if (Sapphiron40::EscapeBlizzard(bot, *boss, state, spot))
        return MoveToSpot(spot, MovementPriority::MOVEMENT_FORCED);

    std::vector<float> dest;
    if (helper.FindPosToAvoidChill(dest))
        return MoveTo(NAXX_MAP_ID, dest[0], dest[1], dest[2], false, false, false, false,
                      MovementPriority::MOVEMENT_COMBAT);

    if (!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot))
    {
        if (boss->GetVictim() == bot)
            return false;

        Position flank;
        if (helper.FindFlankSpot(flank))
            return MoveTo(NAXX_MAP_ID, flank.GetPositionX(), flank.GetPositionY(), flank.GetPositionZ(), false,
                          false, false, false, MovementPriority::MOVEMENT_COMBAT);

        return false;
    }

    // Once the tank holds Sapphiron, ranged and healers take a flank, clear of Cleave and Tail Sweep.
    Unit* tank = boss->GetVictim();
    if (tank && tank != bot && boss->IsWithinMeleeRange(tank, 2.0f) && bot->GetExactDist2d(boss) <= 35.0f &&
        !Sapphiron40::InGroundFlank(*boss, *bot))
    {
        if (bot->isMoving() && !bot->movespline->Finalized())
        {
            G3D::Vector3 const end = bot->movespline->FinalDestination();
            Position const heading(end.x, end.y, end.z);
            if (Sapphiron40::InGroundFlank(*boss, heading) && !Sapphiron40::NearBlizzard(heading, state))
                return false;
        }

        uint32 const slot = static_cast<uint32>(std::clamp(botAI->GetGroupSlotIndex(bot), 0, 39));
        if (Sapphiron40::FindRangedFlank(bot, *boss, state, slot, spot))
            return MoveToSpot(spot, MovementPriority::MOVEMENT_COMBAT);
    }

    if (helper.JustLanded())
        return MoveToLandingSpot();

    return false;
}

bool SapphironGroundPositionAction::MoveToLandingSpot()
{
    uint32 index = botAI->GetGroupSlotIndex(bot);
    float start_angle = 0.85 * M_PI;
    float offset_angle = M_PI * 0.02 * index;
    float angle = start_angle + offset_angle;
    float distance;
    if (PlayerbotAI::IsRanged(bot))
        distance = 35.0f;
    else if (PlayerbotAI::IsHeal(bot))
        distance = 30.0f;
    else
        distance = 5.0f;

    float posX = helper.center.first + cos(angle) * distance;
    float posY = helper.center.second + sin(angle) * distance;
    if (MoveTo(NAXX_MAP_ID, posX, posY, helper.GENERIC_HEIGHT, false, false, false, false,
               MovementPriority::MOVEMENT_COMBAT))
        return true;

    return MoveInside(NAXX_MAP_ID, posX, posY, helper.GENERIC_HEIGHT, 2.0f, MovementPriority::MOVEMENT_COMBAT);
}

bool SapphironFlightPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI() || helper.IsFrozen())
        return false;

    if (IsNaxx40(bot))
        return Naxx40Flight();

    Position hide;
    if (helper.FindHideSpot(hide))
    {
        // In cover: stay, and let the rest of the rotation cast.
        if (bot->GetExactDist2d(hide.GetPositionX(), hide.GetPositionY()) <= HIDE_SPOT_REACHED)
            return false;

        return MoveTo(NAXX_MAP_ID, hide.GetPositionX(), hide.GetPositionY(), hide.GetPositionZ(), false, false, false,
                      false, MovementPriority::MOVEMENT_COMBAT);
    }

    std::vector<float> dest;
    if (helper.FindPosToAvoidChill(dest))
        return MoveTo(NAXX_MAP_ID, dest[0], dest[1], dest[2], false, false, false, false,
                      MovementPriority::MOVEMENT_COMBAT);

    return false;
}

bool SapphironFlightPositionAction::Naxx40Flight()
{
    Creature* boss = helper.GetBoss() ? helper.GetBoss()->ToCreature() : nullptr;
    if (!boss)
        return false;

    Sapphiron40::Observation const& state = Sapphiron40::Observe(*boss);
    uint32 const slot = static_cast<uint32>(std::clamp(botAI->GetGroupSlotIndex(bot), 0, 39));
    Position spot;
    if (state.sheltering)
    {
        bool const covered = Sapphiron40::HasCover(bot, *boss, state);
        if (covered && !Sapphiron40::NearBlizzard(*bot, state))
            return StopCurrentMove();

        bool const found = Sapphiron40::FindShelter(bot, *boss, state, slot, spot);
        if (found && !Sapphiron40::NearBlizzard(spot, state) && MoveToSpot(spot, MovementPriority::MOVEMENT_FORCED))
            return true;
        // One Blizzard pulse is survivable; Frost Breath in the open is not.
        if (covered)
            return StopCurrentMove();
        if (found)
            return MoveToSpot(spot, MovementPriority::MOVEMENT_FORCED);
        return StopCurrentMove();
    }

    if (Sapphiron40::EscapeBlizzard(bot, *boss, state, spot))
        return MoveToSpot(spot, MovementPriority::MOVEMENT_FORCED);

    // Spread out before the volley: Icebolt splashes, and stacked bots draw the Blizzards together.
    spot = Sapphiron40::SpreadPosition(*boss, slot);
    return bot->GetExactDist2dSq(spot) > 4.0f && !Sapphiron40::NearBlizzard(spot, state) &&
           MoveToSpot(spot, MovementPriority::MOVEMENT_COMBAT);
}

bool SapphironFlightPositionAction::StopCurrentMove()
{
    if (!bot->isMoving())
        return false;

    bot->GetMotionMaster()->Clear();
    bot->StopMoving();
    AI_VALUE(LastMovement&, "last movement").clear();
    return true;
}

bool Sapphiron40LeaveBlizzardAction::isUseful()
{
    return helper.UpdateBossAI() && !helper.IsFrozen() && helper.GetBoss() && helper.GetBoss()->ToCreature();
}

bool Sapphiron40LeaveBlizzardAction::Execute(Event /*event*/)
{
    Creature* boss = helper.GetBoss() ? helper.GetBoss()->ToCreature() : nullptr;
    if (!boss)
        return false;

    Position spot;
    if (!Sapphiron40::EscapeBlizzard(bot, *boss, Sapphiron40::Observe(*boss), spot))
        return false;

    return MoveTo(NAXX_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false, false,
                  false, MovementPriority::MOVEMENT_FORCED, true);
}
