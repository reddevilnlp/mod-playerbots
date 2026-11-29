/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FourHorsemen40Helper.h"
#include "FourHorsemen40Opening.h"
#include "Player.h"
#include "PlayerScript.h"

namespace
{
class HorsemenCleanupScript final : public PlayerScript
{
public:
    HorsemenCleanupScript()
        : PlayerScript("HorsemenCleanupScript", {PLAYERHOOK_ON_MAP_CHANGED, PLAYERHOOK_ON_PLAYER_RESURRECT})
    {
    }

    void OnPlayerMapChanged(Player* player) override { FourHorsemen40Opening::ScheduleRestore(player); }

    void OnPlayerResurrect(Player* player, float /*restorePercent*/, bool& /*applySickness*/) override
    {
        FourHorsemen40Opening::ScheduleRestore(player);
    }
};
}  // namespace

void AddSC_NaxxBotScripts()
{
    new HorsemenCleanupScript();
    FourHorsemen40::AddRearHealingScript();
}
