/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidMaterialLoot.h"

#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "QuestDef.h"

namespace
{
constexpr uint32 ITEM_SPLINTER_OF_ATIESH = 22726;
constexpr uint32 ITEM_FRAME_OF_ATIESH = 22727;
constexpr uint32 ITEM_ATIESH_DRUID = 22589;
constexpr uint32 ITEM_ATIESH_MAGE = 22630;
constexpr uint32 ITEM_ATIESH_WARLOCK = 22631;
constexpr uint32 ITEM_ATIESH_PRIEST = 22632;
constexpr uint32 QUEST_FRAME_OF_ATIESH = 9250;
constexpr uint32 ATIESH_SPLINTERS_REQUIRED = 40;

constexpr uint32 ITEM_WARTORN_LEATHER_SCRAP = 22373;
constexpr uint32 ITEM_WARTORN_CHAIN_SCRAP = 22374;
constexpr uint32 ITEM_WARTORN_PLATE_SCRAP = 22375;
constexpr uint32 ITEM_WARTORN_CLOTH_SCRAP = 22376;

constexpr uint32 ClassBit(uint8 classId) { return 1u << (classId - 1); }

// The scraps carry no class restriction; the masks follow the Tier 3 exchanges that consume them.
constexpr std::array<RaidMaterialLoot::Rule, 5> RULES = {{
    {ITEM_SPLINTER_OF_ATIESH,
     ClassBit(CLASS_PRIEST) | ClassBit(CLASS_MAGE) | ClassBit(CLASS_WARLOCK) | ClassBit(CLASS_DRUID),
     ATIESH_SPLINTERS_REQUIRED,
     true,
     {ITEM_FRAME_OF_ATIESH, ITEM_ATIESH_DRUID, ITEM_ATIESH_MAGE, ITEM_ATIESH_WARLOCK, ITEM_ATIESH_PRIEST},
     QUEST_FRAME_OF_ATIESH},
    {ITEM_WARTORN_LEATHER_SCRAP, ClassBit(CLASS_ROGUE) | ClassBit(CLASS_DRUID), 0, false, {}, 0},
    {ITEM_WARTORN_CHAIN_SCRAP, ClassBit(CLASS_HUNTER) | ClassBit(CLASS_SHAMAN), 0, false, {}, 0},
    {ITEM_WARTORN_PLATE_SCRAP, ClassBit(CLASS_WARRIOR) | ClassBit(CLASS_PALADIN), 0, false, {}, 0},
    {ITEM_WARTORN_CLOTH_SCRAP, ClassBit(CLASS_PRIEST) | ClassBit(CLASS_MAGE) | ClassBit(CLASS_WARLOCK), 0, false,
     {}, 0},
}};

bool IsEligible(RaidMaterialLoot::Rule const& rule, Player* member, uint32 held, uint32 rollCount)
{
    if (!(member->getClassMask() & rule.classMask))
        return false;

    if (rule.cap && held >= rule.cap)
        return false;

    for (uint32 blocker : rule.ownedBlockers)
        if (blocker && member->HasItemCount(blocker, 1, true))
            return false;

    if (rule.blockerQuest && member->GetQuestStatus(rule.blockerQuest) != QUEST_STATUS_NONE)
        return false;

    ItemPosCountVec dest;
    return member->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, rule.itemId, rollCount) == EQUIP_ERR_OK;
}
}  // namespace

RaidMaterialLoot::Rule const* RaidMaterialLoot::FindRule(uint32 itemId)
{
    for (Rule const& rule : RULES)
        if (rule.itemId == itemId)
            return &rule;

    return nullptr;
}

ObjectGuid RaidMaterialLoot::SelectNeedWinner(Rule const& rule, std::vector<Candidate> const& eligible)
{
    Candidate const* winner = nullptr;
    for (Candidate const& candidate : eligible)
    {
        if (candidate.realPlayer)
        {
            if (rule.realPlayerFirst)
                return ObjectGuid::Empty;

            continue;
        }

        if (!winner || candidate.count > winner->count ||
            (candidate.count == winner->count && candidate.guid < winner->guid))
            winner = &candidate;
    }

    return winner ? winner->guid : ObjectGuid::Empty;
}

bool RaidMaterialLoot::ShouldNeed(Rule const& rule, Player* bot, Roll const& roll)
{
    std::vector<Candidate> eligible;
    for (auto const& [voterGuid, vote] : roll.playerVote)
    {
        // Members on another map are skipped by every bot alike, and their state belongs to another thread.
        Player* member = ObjectAccessor::GetPlayer(*bot, voterGuid);
        if (!member)
            continue;

        uint32 const held = member->GetItemCount(rule.itemId, true);
        if (IsEligible(rule, member, held, roll.itemCount))
            eligible.push_back({voterGuid, held, IsRealPlayer(member)});
    }

    return SelectNeedWinner(rule, eligible) == bot->GetGUID();
}
