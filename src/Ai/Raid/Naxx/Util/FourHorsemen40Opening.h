/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_FOURHORSEMEN40OPENING_H
#define PLAYERBOTS_FOURHORSEMEN40OPENING_H

#include <string>

#include "Common.h"
#include "DataMap.h"
#include "ObjectGuid.h"

class Player;
class PlayerbotAI;

// Naxxramas 40 Four Horsemen opening: raid muster inside the gate, rest, rebuff, staging and pull.
namespace FourHorsemen40Opening
{
constexpr uint32 MUSTER_POLL_INTERVAL = 400;
constexpr uint32 OPENING_REST_LIMIT = 35 * IN_MILLISECONDS;
inline std::string const OPENING_KEY = "playerbots.naxx40.horsemen.opening-control";

enum class OpeningPhase
{
    Muster,
    Staging,
    Ready
};

struct OpeningControl : DataMap::Base
{
    ObjectGuid group;
    ObjectGuid coordinator;
    ObjectGuid holder;
    OpeningPhase phase = OpeningPhase::Muster;
    uint32 lastDrive = 0;
    uint32 lastMusterPoll = 0;
    uint32 restingSince = 0;
    bool rebuffStarted = false;
    // Latched once the raid first stands inside the gate; DungeonClear stops escorting it there.
    bool roomReached = false;
};

struct MusterStatus
{
    bool roomReady = false;
    bool rebuffing = false;
    bool rested = true;
};

bool IsHorsemenActive(Player* player);
bool IsOpeningArea(Player* player);
OpeningControl* GetRaidOpening(Player* player);
OpeningControl* GetOpeningControl(Player* player);
bool CanDriveOpening(Player* player);
bool HasActiveMusterDriver(PlayerbotAI& ai);
bool IsInsideGate(Player const& player);
bool NeedsOpeningFood(Player* player);
bool NeedsOpeningDrink(Player* player);
MusterStatus ReadMuster(Player* player);
void BeginOpeningRebuff(Player* player);
bool IsOpeningReadyForPull(Player* player);
bool ShouldStagePullHolder(Player* player);
bool HasStanceToRestore(Player* player);
bool HasTankWorldBuffs(Player* player);
// Restores a warrior stance changed for the fight once the bot has left Naxxramas 40 or resurrected.
void ScheduleRestore(Player* player);
}  // namespace FourHorsemen40Opening

#endif
