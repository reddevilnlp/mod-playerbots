/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDMATERIALLOOT_H
#define PLAYERBOTS_RAIDMATERIALLOOT_H

#include <array>
#include <vector>

#include "Define.h"
#include "ObjectGuid.h"

class Player;
class Roll;

// Raid crafting materials that one group member should collect instead of being spread across the
// raid. Each row names who may collect the item and when a member no longer needs it; the roll goes to
// the eligible bot holding the most, so the stack grows on one character.
namespace RaidMaterialLoot
{
struct Rule
{
    uint32 itemId;
    uint32 classMask;
    uint32 cap;                           // eligible while holding fewer than this; 0 means no cap
    bool realPlayerFirst;                 // an eligible real player makes every bot pass
    std::array<uint32, 5> ownedBlockers;  // owning any of these means the material is done
    uint32 blockerQuest;                  // any status other than QUEST_STATUS_NONE means done
};

struct Candidate
{
    ObjectGuid guid;
    uint32 count;
    bool realPlayer;
};

Rule const* FindRule(uint32 itemId);

// The bot that should roll Need among the eligible candidates: the most items held, then the lowest
// GUID. Empty when nobody qualifies or the rule gives an eligible real player priority.
ObjectGuid SelectNeedWinner(Rule const& rule, std::vector<Candidate> const& eligible);

// Whether this bot is the one that rolls Need. Every bot reaches the same answer: the candidates are
// the roll's voters on the bot's map.
bool ShouldNeed(Rule const& rule, Player* bot, Roll const& roll);
}  // namespace RaidMaterialLoot

#endif
