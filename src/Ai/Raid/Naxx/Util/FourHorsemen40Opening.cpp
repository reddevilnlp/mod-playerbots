/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FourHorsemen40Opening.h"

#include "EncounterHelpers.h"
#include "FourHorsemen40Helper.h"
#include "Group.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MoveSpline.h"
#include "NaxxBossHelper.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "Timer.h"

namespace FourHorsemen40Opening
{
namespace
{
constexpr uint32 DATA_HORSEMEN_ENCOUNTER = 12;
constexpr float STAGING_START_RANGE = 12.0f;
constexpr float STAGING_RANGE = 110.0f;
constexpr float PULL_ARRIVAL = 0.20f;
constexpr float OPENING_REST_PERCENT = 99.0f;
constexpr uint32 STALE_OPENING_INTERVAL = 10 * IN_MILLISECONDS;
constexpr uint32 ROOM_READY_PERCENT = 90;
constexpr float ROOM_MIN_X = 2450.0f;
constexpr float ROOM_MAX_X = 2630.0f;
constexpr float ROOM_MIN_Y = -3014.0f;
constexpr float ROOM_MAX_Y = -2880.0f;
constexpr float ROOM_MIN_Z = 239.0f;
constexpr float ROOM_MAX_Z = 248.0f;
Position const ROOM_ENTRANCE(2555.9f, -2996.4f, 241.4f);
Position const PULL_POSITION(2516.0f, -2983.0f, 241.276f);
std::string const RESTORATION_KEY = "playerbots.naxx40.horsemen.restore-scheduled";

struct ScheduledRestoration : DataMap::Base
{
};

bool IsAutonomous(Player* player) { return player && !IsRealPlayer(player) && !IsSelfBot(player); }

PlayerbotAI* GetOpeningMemberAI(Player* player, Player* member)
{
    if (!member || member->GetGroup() != player->GetGroup() || !IsAutonomous(member) || !member->IsInWorld() ||
        !member->IsAlive() || !member->IsInMap(player) || !member->InSamePhase(player))
        return nullptr;
    return GET_PLAYERBOT_AI(member);
}

bool CanRestForOpening(Player* player)
{
    if (!IsOpeningArea(player) || !IsAutonomous(player) || !IsInsideGate(*player))
        return false;
    OpeningControl const* control = GetOpeningControl(player);
    return control && control->phase == OpeningPhase::Muster && control->restingSince && !control->rebuffStarted &&
           getMSTimeDiff(control->restingSince, getMSTime()) < OPENING_REST_LIMIT;
}
}  // namespace

bool IsHorsemenActive(Player* player)
{
    return IsNaxx40(player) && EncounterHelpers::IsBossInProgress(player, NAXX_MAP_ID, DATA_HORSEMEN_ENCOUNTER);
}

bool IsOpeningArea(Player* player)
{
    if (!IsNaxx40(player) || !player->GetGroup() || !player->IsAlive() || player->IsInCombat() ||
        player->GetExactDist(ROOM_ENTRANCE) > STAGING_RANGE)
        return false;

    InstanceScript const* instance = player->GetInstanceScript();
    return instance && instance->GetBossState(DATA_HORSEMEN_ENCOUNTER) == NOT_STARTED &&
           !instance->IsEncounterInProgress();
}

OpeningControl* GetRaidOpening(Player* player)
{
    OpeningControl* control = player->GetMap()->CustomData.Get<OpeningControl>(OPENING_KEY);
    return control && control->group == player->GetGroup()->GetGUID() ? control : nullptr;
}

OpeningControl* GetOpeningControl(Player* player)
{
    OpeningControl* control = GetRaidOpening(player);
    if (!control || !control->coordinator)
        return nullptr;

    uint32 const now = getMSTime();
    bool const resting = control->phase == OpeningPhase::Muster && control->restingSince &&
                         getMSTimeDiff(control->restingSince, now) < OPENING_REST_LIMIT;
    return resting || getMSTimeDiff(control->lastDrive, now) < STALE_OPENING_INTERVAL ? control : nullptr;
}

bool CanDriveOpening(Player* player)
{
    if (!IsOpeningArea(player) || !IsAutonomous(player))
        return false;

    OpeningControl const* control = GetOpeningControl(player);
    if (control)
        return control->coordinator == player->GetGUID();
    OpeningControl const* previous = GetRaidOpening(player);
    return (previous && previous->coordinator == player->GetGUID()) ||
           player->GetExactDist(ROOM_ENTRANCE) <= STAGING_START_RANGE;
}
bool HasActiveMusterDriver(PlayerbotAI& ai)
{
    auto* const driver = ai.GetAiObjectContext()->GetValue<Player*>("dungeon clear party tank");
    return driver && driver->Get();
}

bool IsInsideGate(Player const& player)
{
    float const x = player.GetPositionX();
    float const y = player.GetPositionY();
    float const z = player.GetPositionZ();
    return x >= ROOM_MIN_X && x <= ROOM_MAX_X && y >= ROOM_MIN_Y && y <= ROOM_MAX_Y && z >= ROOM_MIN_Z &&
           z <= ROOM_MAX_Z;
}
bool NeedsOpeningFood(Player* player)
{
    return CanRestForOpening(player) && player->GetHealthPct() < OPENING_REST_PERCENT;
}

bool NeedsOpeningDrink(Player* player)
{
    return CanRestForOpening(player) && player->GetMaxPower(POWER_MANA) &&
           player->GetPowerPct(POWER_MANA) < OPENING_REST_PERCENT;
}

MusterStatus ReadMuster(Player* player)
{
    MusterStatus muster;
    uint32 living = 0;
    uint32 inside = 0;
    bool supportInside = true;
    for (auto const& ref : player->GetMap()->GetPlayers())
    {
        Player* member = ref.GetSource();
        PlayerbotAI* const ai = GetOpeningMemberAI(player, member);
        if (!ai)
            continue;

        ++living;
        if (IsInsideGate(*member))
            ++inside;
        else if (PlayerbotAI::IsTank(member) || PlayerbotAI::IsHeal(member))
            supportInside = false;

        muster.rebuffing |= ai->forceRebuff.IsPending();
        muster.rested &= member->GetHealthPct() >= OPENING_REST_PERCENT &&
                         (!member->GetMaxPower(POWER_MANA) || member->GetPowerPct(POWER_MANA) >= OPENING_REST_PERCENT);
    }
    muster.roomReady = supportInside && living && inside * 100 >= living * ROOM_READY_PERCENT;
    return muster;
}

void BeginOpeningRebuff(Player* player)
{
    for (auto const& ref : player->GetMap()->GetPlayers())
        if (PlayerbotAI* ai = GetOpeningMemberAI(player, ref.GetSource());
            ai && ai->HasStrategy("force rebuff", BOT_STATE_NON_COMBAT))
            ai->forceRebuff.Begin(false);
}

bool IsOpeningReadyForPull(Player* player)
{
    if (!IsOpeningArea(player))
        return false;

    OpeningControl const* control = GetOpeningControl(player);
    if (!control || control->phase != OpeningPhase::Ready || control->coordinator != player->GetGUID())
        return false;

    Player* holder = ObjectAccessor::GetPlayer(*player, control->holder);
    return IsAutonomous(holder) && holder->IsAlive() && holder->GetExactDist(PULL_POSITION) <= PULL_ARRIVAL &&
           holder->movespline->Finalized();
}

bool ShouldStagePullHolder(Player* player)
{
    if (!IsOpeningArea(player) || !IsAutonomous(player))
        return false;

    OpeningControl const* control = GetOpeningControl(player);
    return control && control->phase == OpeningPhase::Ready && control->holder == player->GetGUID() &&
           player->GetExactDist(PULL_POSITION) > PULL_ARRIVAL;
}

bool HasStanceToRestore(Player* player)
{
    return IsNaxx40(player) && player->IsAlive() && !player->IsInCombat() &&
           FourHorsemen40::HasTemporaryStance(*player);
}

bool HasTankWorldBuffs(Player* player)
{
    if (!FourHorsemen40::ProtectsTankSupplies(player) || player->IsInCombat())
        return false;
    return GET_PLAYERBOT_AI(player)->HasStrategy("worldbuff", BOT_STATE_NON_COMBAT);
}
void ScheduleRestore(Player* player)
{
    PlayerbotAI* ai = GET_PLAYERBOT_AI(player);
    if (!ai || IsNaxx40(player) || player->CustomData.Get<ScheduledRestoration>(RESTORATION_KEY) ||
        !FourHorsemen40::HasTemporaryStance(*player))
        return;

    player->CustomData.GetDefault<ScheduledRestoration>(RESTORATION_KEY);
    player->m_Events.AddEventAtOffset(
        [guid = player->GetGUID()]
        {
            // The player's own queue runs on its current map while the player is in world.
            Player* const player = ObjectAccessor::FindPlayer(guid);
            if (!player)
                return;

            player->CustomData.Erase(RESTORATION_KEY);
            PlayerbotAI* ai = GET_PLAYERBOT_AI(player);
            if (!ai || !player->IsAlive() || IsNaxx40(player))
                return;
            FourHorsemen40::RestoreWarriorStance(*ai);
            ScheduleRestore(player);
        },
        Seconds(1));
}
}  // namespace FourHorsemen40Opening
