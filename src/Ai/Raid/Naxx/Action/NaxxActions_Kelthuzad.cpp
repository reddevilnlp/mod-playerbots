/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LastMovementValue.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "NaxxActions.h"
#include "NaxxSpellIds.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include <array>
#include <iterator>

namespace
{
    // Mana Detonation splashes the raid around the target; 15yd keeps everyone clear of it.
    constexpr float KELTHUZAD_DETONATE_ESCAPE_DISTANCE = 15.0f;
    // A bot outside the Naxx 40 hold walks back this close to the center, well inside the radius.
    constexpr float KELTHUZAD_40_REGROUP_DISTANCE = 16.0f;
    // Naxx 40: a Shadow Fissure erupts 5.5yd wide; 7yd from its center is clear.
    constexpr float KELTHUZAD_40_FISSURE_SAFE = 7.0f;
    constexpr float KELTHUZAD_40_FISSURE_PATH = 12.0f;
    // Mana Detonation reaches 12.5yd; stepping 0.75yd past it leaves room for the carrier's model.
    constexpr float KELTHUZAD_40_CARRIER_CLEARANCE = 13.25f;
    constexpr float KELTHUZAD_40_CARRIER_PATH = 14.0f;
    constexpr float KELTHUZAD_40_QUARTER_TURN = static_cast<float>(M_PI) / 4.0f;
    constexpr std::array<float, 5> KELTHUZAD_40_TURNS = {0.0f, KELTHUZAD_40_QUARTER_TURN, -KELTHUZAD_40_QUARTER_TURN,
                                                         2.0f * KELTHUZAD_40_QUARTER_TURN,
                                                         -2.0f * KELTHUZAD_40_QUARTER_TURN};

    Position ProjectOnFloor(Player* bot, Position const& origin, float angle, float distance)
    {
        float const x = origin.GetPositionX() + std::cos(angle) * distance;
        float const y = origin.GetPositionY() + std::sin(angle) * distance;
        return {x, y, bot->GetMapHeight(x, y, bot->GetPositionZ() + 2.0f)};
    }
}

bool KelthuzadChooseTargetAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    if (IsNaxx40(bot) && helper.IsPhaseTwo())
    {
        if (HealFrostBlast())
            return true;

        // A Soul Weaver's Wail of Souls cones whoever it reaches, so ranged kill the ones already in the raid.
        if (PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot))
        {
            if (Unit* weaver = Kelthuzad40::EngagedSoulWeaver(bot, helper.GetBoss()))
            {
                if (context->GetValue<Unit*>("current target")->Get() == weaver)
                    return false;

                if (!bot->IsWithinMeleeRange(weaver))
                    return Attack(weaver, false);

                // Too close to cast at it without swinging: select it and let the ranged rotation step back.
                bot->AttackStop();
                bot->SetSelection(weaver->GetGUID());
                context->GetValue<Unit*>("current target")->Set(weaver);
                return true;
            }
        }
    }

    GuidVector attackers = context->GetValue<GuidVector>("attackers")->Get();
    Unit* target = nullptr;
    Unit *target_soldier = nullptr, *target_weaver = nullptr, *target_abomination = nullptr, *target_kelthuzad = nullptr,
         *target_guardian = nullptr;
    bool const naxx40 = IsNaxx40(bot);
    float const holdRadius = naxx40 ? KelthuzadBossHelper::Naxx40HoldRadius : 30.0f;

    // Naxx 40: the first Guardians (GUID order) belong to the live shackle priests, one each, and any hit frees a
    // shackled one. Only the Guardians past the roster are the assist tanks'.
    std::vector<ObjectGuid> shackleOwned;
    if (naxx40)
    {
        for (ObjectGuid const guid : attackers)
        {
            if (Kelthuzad40::IsGuardian(botAI->GetUnit(guid)))
                shackleOwned.push_back(guid);
        }
        std::sort(shackleOwned.begin(), shackleOwned.end());
        shackleOwned.resize(std::min(shackleOwned.size(), _shackleRoster.Get(bot).size()));
    }

    for (auto i = attackers.begin(); i != attackers.end(); ++i)
    {
        Unit* unit = botAI->GetUnit(*i);
        if (!unit)
            continue;

        if (naxx40 && (Kelthuzad40::IsShackledGuardian(unit) ||
                       std::find(shackleOwned.begin(), shackleOwned.end(), *i) != shackleOwned.end()))
            continue;

        if (botAI->EqualLowercaseName(unit->GetName(), "guardian of icecrown"))
        {
            if (!target_guardian)
                target_guardian = unit;
            else if (unit->GetVictim() && target_guardian->GetVictim() && unit->GetVictim()->ToPlayer() &&
                     target_guardian->GetVictim()->ToPlayer() &&
                     !PlayerbotAI::IsAssistTank(unit->GetVictim()->ToPlayer()) &&
                     PlayerbotAI::IsAssistTank(target_guardian->GetVictim()->ToPlayer()))
            {
                target_guardian = unit;
            }
            else if (unit->GetVictim() && target_guardian->GetVictim() && unit->GetVictim()->ToPlayer() &&
                     target_guardian->GetVictim()->ToPlayer() &&
                     !PlayerbotAI::IsAssistTank(unit->GetVictim()->ToPlayer()) &&
                     !PlayerbotAI::IsAssistTank(target_guardian->GetVictim()->ToPlayer()) &&
                     target_guardian->GetDistance2d(helper.center.first, helper.center.second) >
                         bot->GetDistance2d(unit))
            {
                target_guardian = unit;
            }
        }

        if (unit->GetDistance2d(helper.center.first, helper.center.second) > holdRadius)
            continue;

        if (bot->GetDistance2d(unit) > sPlayerbotAIConfig.SpellDistance)
            continue;

        if (botAI->EqualLowercaseName(unit->GetName(), "unstoppable abomination"))
        {
            if (target_abomination == nullptr ||
                target_abomination->GetDistance2d(helper.center.first, helper.center.second) >
                    unit->GetDistance2d(helper.center.first, helper.center.second))
            {
                target_abomination = unit;
            }
        }
        if (botAI->EqualLowercaseName(unit->GetName(), "soldier of the frozen wastes"))
        {
            if (target_soldier == nullptr ||
                target_soldier->GetDistance2d(helper.center.first, helper.center.second) >
                    unit->GetDistance2d(helper.center.first, helper.center.second))
            {
                target_soldier = unit;
            }
        }
        if (botAI->EqualLowercaseName(unit->GetName(), "soul weaver"))
        {
            if (target_weaver == nullptr || target_weaver->GetDistance2d(helper.center.first, helper.center.second) >
                                                unit->GetDistance2d(helper.center.first, helper.center.second))
                target_weaver = unit;
        }

        if (botAI->EqualLowercaseName(unit->GetName(), "kel'thuzad"))
            target_kelthuzad = unit;
    }
    std::vector<Unit*> targets;
    if (PlayerbotAI::IsRanged(bot))
    {
        if (botAI->GetRangedDpsIndex(bot) <= 1)
            targets = {target_soldier, target_weaver, target_abomination, target_kelthuzad};
        else
            targets = {target_weaver, target_soldier, target_abomination, target_kelthuzad};
    }
    else if (PlayerbotAI::IsAssistTank(bot))
        targets = {target_abomination, target_guardian, target_kelthuzad};
    else
        targets = {target_abomination, target_kelthuzad};

    for (Unit* t : targets)
    {
        if (t)
        {
            target = t;
            break;
        }
    }
    Unit* const current = context->GetValue<Unit*>("current target")->Get();
    if (!target && naxx40 && Kelthuzad40::IsShackledGuardian(current))
    {
        context->GetValue<Unit*>("current target")->Set(nullptr);
        bot->SetTarget(ObjectGuid::Empty);
        bot->AttackStop();
        return true;
    }

    if (current == target)
        return false;

    if (target_kelthuzad && target == target_kelthuzad)
        return Attack(target, true);

    return Attack(target, false);
}

bool KelthuzadChooseTargetAction::HealFrostBlast()
{
    if (!PlayerbotAI::IsHeal(bot) || bot->IsNonMeleeSpellCast(true))
        return false;

    Player* target = Kelthuzad40::UrgentFrostBlastTarget(bot, helper.GetBoss());
    if (!target)
        return false;

    // Frost Blast drains 26% of max health per second: only an instant or fast heal lands in time.
    std::array<char const*, 2> spells;
    switch (bot->getClass())
    {
        case CLASS_DRUID:
            spells = {"swiftmend", "regrowth"};
            break;
        case CLASS_PALADIN:
            spells = {"holy shock", "flash of light"};
            break;
        case CLASS_PRIEST:
            spells = {"power word: shield", "flash heal"};
            break;
        case CLASS_SHAMAN:
            spells = {"riptide", "lesser healing wave"};
            break;
        default:
            return false;
    }
    for (char const* spell : spells)
    {
        if (botAI->CanCastSpell(spell, target) && botAI->CastSpell(spell, target))
            return true;
    }
    return false;
}

bool KelthuzadPositionAction::Execute(Event /*event*/)
{
    if (!helper.UpdateBossAI())
        return false;

    if (IsNaxx40(bot) && helper.IsPhaseTwo())
    {
        if (Naxx40Escape())
            return true;
        // The Detonate Mana carrier isolates through "kel'thuzad detonate mana"; nothing here moves it back.
        if (bot->HasAura(NaxxSpellIds::DetonateMana))
            return false;
    }

    if (helper.IsPhaseOne())
    {
        // Back into the middle before an alcove pack sees the bot, whatever it is fighting.
        if (IsNaxx40(bot) && bot->IsInCombat() && !helper.IsInsideNaxx40Hold(bot))
            return MoveInside(NAXX_MAP_ID, helper.center.first, helper.center.second, bot->GetPositionZ(),
                              KELTHUZAD_40_REGROUP_DISTANCE, MovementPriority::MOVEMENT_COMBAT);

        if (AI_VALUE(Unit*, "current target") == nullptr)
            return MoveInside(NAXX_MAP_ID, helper.center.first, helper.center.second, bot->GetPositionZ(), 3.0f,
                              MovementPriority::MOVEMENT_COMBAT);
    }
    else if (helper.IsPhaseTwo())
    {
        // Naxx 40 reads its fissures in Naxx40Escape, before they erupt.
        Unit* shadow_fissure = IsNaxx40(bot) ? nullptr : helper.GetAnyShadowFissure();
        if (!shadow_fissure || !bot->IsWithinDistInMap(shadow_fissure, 10.0f))
        {
            float distance, angle;
            if (PlayerbotAI::IsMainTank(bot))
            {
                if (AI_VALUE2(bool, "has aggro", "current target"))
                    return MoveTo(NAXX_MAP_ID, helper.tank_pos.first, helper.tank_pos.second, bot->GetPositionZ(), false, false, false,
                                  false, MovementPriority::MOVEMENT_COMBAT);
                else
                    return false;
            }
            else if (PlayerbotAI::IsRanged(bot))
            {
                GetRangedSpot(botAI->GetRangedIndex(bot), distance, angle);
                float dx, dy;
                dx = helper.center.first + cos(angle) * distance;
                dy = helper.center.second + sin(angle) * distance;
                return MoveTo(NAXX_MAP_ID, dx, dy, bot->GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
            }
            else if (PlayerbotAI::IsTank(bot))
            {
                Unit* cur_tar = AI_VALUE(Unit*, "current target");
                if (cur_tar && cur_tar->GetVictim() && cur_tar->GetVictim()->ToPlayer() &&
                    botAI->EqualLowercaseName(cur_tar->GetName(), "guardian of icecrown") &&
                    PlayerbotAI::IsAssistTank(cur_tar->GetVictim()->ToPlayer()))
                {
                    return MoveTo(NAXX_MAP_ID, helper.assist_tank_pos.first, helper.assist_tank_pos.second, bot->GetPositionZ(),
                                  false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
                }
                else
                    return false;
            }
        }
        else
        {
            float dx, dy;
            float angle;
            if (!PlayerbotAI::IsRanged(bot))
                angle = shadow_fissure->GetAngle(helper.center.first, helper.center.second);
            else
                angle = bot->GetAngle(shadow_fissure) + M_PI;

            dx = shadow_fissure->GetPositionX() + cos(angle) * 10.0f;
            dy = shadow_fissure->GetPositionY() + sin(angle) * 10.0f;
            return MoveTo(NAXX_MAP_ID, dx, dy, bot->GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
        }
    }
    return false;
}

bool KelthuzadPositionAction::Naxx40Escape()
{
    Unit* boss = helper.GetBoss();
    Position const center(helper.center.first, helper.center.second, bot->GetPositionZ());
    if (Creature* fissure = Kelthuzad40::NearestFissure(bot, boss))
    {
        float const away = fissure->GetAngle(bot);
        for (float const turn : KELTHUZAD_40_TURNS)
        {
            Position const end = ProjectOnFloor(bot, *fissure, away + turn, KELTHUZAD_40_FISSURE_SAFE);
            if (end.GetPositionZ() > INVALID_HEIGHT &&
                LaunchEscape(Kelthuzad40::CheckedEscape(bot, end, center, KELTHUZAD_40_FISSURE_PATH, fissure)))
                return true;
        }
        return false;
    }
    if (bot->HasAura(NaxxSpellIds::DetonateMana))
        return false;

    // A frozen carrier cannot walk off, so the bots around it step just past the blast before it goes off.
    int32 remainingMs = 0;
    Player* carrier = Kelthuzad40::FrozenManaCarrier(bot, boss, remainingMs);
    if (!carrier)
        return false;

    float const maxWalk =
        std::min(KELTHUZAD_40_CARRIER_PATH, bot->GetSpeed(MOVE_RUN) * (remainingMs - 250) / 1000.0f);
    float const away = carrier->GetAngle(bot);
    for (float const turn : KELTHUZAD_40_TURNS)
    {
        Position const end = ProjectOnFloor(bot, *carrier, away + turn, KELTHUZAD_40_CARRIER_CLEARANCE);
        if (end.GetPositionZ() > INVALID_HEIGHT &&
            LaunchEscape(Kelthuzad40::CheckedEscape(bot, end, center, maxWalk, nullptr)))
            return true;
    }
    return false;
}

bool KelthuzadPositionAction::LaunchEscape(Movement::PointsArray points)
{
    if (points.empty() || !botAI->CanMove() || bot->GetVehicle())
        return false;

    G3D::Vector3 const end = points.back();
    LastMovement& last = AI_VALUE(LastMovement&, "last movement");
    // Already running this escape: let it finish instead of restarting the spline every tick.
    if (bot->isMoving() && !bot->movespline->Finalized() && last.priority == MovementPriority::MOVEMENT_FORCED &&
        (bot->movespline->FinalDestination() - end).squaredLength() < 1.0f)
        return true;

    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    bot->CastStop();
    if (points.size() == 2)
        points.insert(points.begin() + 1, (points.front() + points.back()) * 0.5f);

    uint32 const before = bot->movespline->GetId();
    bot->GetMotionMaster()->MoveSplinePath(&points, FORCED_MOVEMENT_RUN);
    if (bot->movespline->Finalized() || bot->movespline->GetId() == before)
        return false;

    last.Set(bot->GetMapId(), end.x, end.y, end.z, bot->GetOrientation(), bot->movespline->Duration(),
             MovementPriority::MOVEMENT_FORCED);
    return true;
}

void KelthuzadPositionAction::GetRangedSpot(int32 index, float& distance, float& angle) const
{
    if (index < 0)
        index = 0;

    if (!IsNaxx40(bot))
    {
        distance = index < 8 ? 20.0f : 32.0f;
        angle = (index % 8) * M_PI / 4;
        return;
    }

    // Frost Blast chains and Mana Detonation splash within ~10yd: rings with ~12.5yd between spots.
    struct Ring
    {
        float radius;
        int32 spots;
    };
    static constexpr Ring rings[] = {{18.0f, 9}, {28.0f, 14}, {38.0f, 19}};
    for (Ring const& ring : rings)
    {
        if (index < ring.spots)
        {
            distance = ring.radius;
            angle = index * 2.0f * M_PI / ring.spots;
            return;
        }
        index -= ring.spots;
    }

    Ring const& outer = rings[std::size(rings) - 1];
    distance = outer.radius;
    angle = (index % outer.spots + 0.5f) * 2.0f * M_PI / outer.spots;
}

bool KelthuzadDetonateManaAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Player* nearest = nullptr;
    float nearestDistance = KELTHUZAD_DETONATE_ESCAPE_DISTANCE;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() ||
            member->GetMapId() != bot->GetMapId())
            continue;

        float const distance = bot->GetExactDist2d(member);
        if (distance < nearestDistance)
        {
            nearest = member;
            nearestDistance = distance;
        }
    }
    if (!nearest)
        return false;

    float const step = KELTHUZAD_DETONATE_ESCAPE_DISTANCE - nearestDistance;
    // Out toward the wall first: the raid is inside the rings.
    Unit* kelthuzad = AI_VALUE2(Unit*, "find target", "kel'thuzad");
    if (kelthuzad && nearest->GetExactDist2d(kelthuzad) > bot->GetExactDist2d(kelthuzad))
        return MoveAway(kelthuzad, step);

    return MoveAway(nearest, step);
}

bool Kelthuzad40ShackleAction::isUseful()
{
    Unit* guardian = FindGuardian();
    if (!guardian)
        return false;

    Aura const* shackle = Kelthuzad40::GetShackle(guardian, bot->GetGUID());
    if (shackle && shackle->GetDuration() > Kelthuzad40::ShackleRefreshMs)
        return false;

    // Already casting it; a second cast would only interrupt the first.
    Spell const* cast = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return !cast || std::find(Kelthuzad40::SpellShackle.begin(), Kelthuzad40::SpellShackle.end(),
                              cast->GetSpellInfo()->Id) == Kelthuzad40::SpellShackle.end();
}

bool Kelthuzad40ShackleAction::Execute(Event /*event*/)
{
    Unit* guardian = FindGuardian();
    if (!guardian)
        return false;

    if (bot->GetExactDist2d(guardian) > Kelthuzad40::ShackleRange || !bot->IsWithinLOSInMap(guardian))
        return MoveNear(guardian, Kelthuzad40::ShackleRange - 3.0f, MovementPriority::MOVEMENT_COMBAT);

    return botAI->CastSpell("shackle undead", guardian);
}

Unit* Kelthuzad40ShackleAction::FindGuardian()
{
    int32 const slot = _roster.Slot(bot);
    if (slot < 0)
        return nullptr;

    std::vector<Unit*> guardians;
    for (ObjectGuid const guid : AI_VALUE(GuidVector, "attackers"))
    {
        Unit* unit = botAI->GetUnit(guid);
        if (Kelthuzad40::IsGuardian(unit))
            guardians.push_back(unit);
    }
    // They arrive one by one and GUIDs grow, so a priest keeps its Guardian as the others come in.
    std::sort(guardians.begin(), guardians.end(), [](Unit* a, Unit* b) { return a->GetGUID() < b->GetGUID(); });
    return static_cast<size_t>(slot) < guardians.size() ? guardians[slot] : nullptr;
}
