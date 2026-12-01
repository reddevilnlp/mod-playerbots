/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxActions.h"
#include "Playerbots.h"

#include <cmath>

namespace
{
// The search for a clear spot: rings out to MaxStep yards, in Directions headings each, nearest ring first.
constexpr float StepSize = 3.0f;
constexpr float MaxStep = 15.0f;
constexpr uint8 Directions = 16;
// Land this far past the line, so the next whirl tick does not find the bot on its edge.
constexpr float Margin = 1.0f;
}  // namespace

bool Naxx40MilitaryStayClearAction::Execute(Event /*event*/)
{
    std::vector<MilitaryTrash40::WhirlwindSource> const sources = MilitaryTrash40::WhirlwindSources(botAI, bot);
    bool const ranged = MilitaryTrash40::NeedsRangedSpace(bot);
    float const keepAway = MilitaryTrash40::MinimumGap(ranged);
    if (sources.empty() || MilitaryTrash40::WhirlwindGap(sources, ranged, bot) >= keepAway)
        return false;

    // Straight away from the nearest whirl first, then fanning out to both sides.
    MilitaryTrash40::WhirlwindSource const* nearest = nullptr;
    for (MilitaryTrash40::WhirlwindSource const& source : sources)
    {
        if (!nearest || bot->GetExactDist2d(source.unit) - source.radius <
                            bot->GetExactDist2d(nearest->unit) - nearest->radius)
            nearest = &source;
    }
    float const away = nearest->unit->GetAngle(bot);

    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();
    float const z = bot->GetPositionZ();
    for (float step = StepSize; step <= MaxStep; step += StepSize)
    {
        for (uint8 i = 0; i < Directions; ++i)
        {
            float const side = (i % 2) ? 1.0f : -1.0f;
            float const angle = away + side * float((i + 1) / 2) * 2.0f * float(M_PI) / Directions;
            float dx = x + std::cos(angle) * step;
            float dy = y + std::sin(angle) * step;
            float dz = z;
            // A wall or a ledge cuts the step short; take only a spot reached in full.
            if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, x, y, z, dx, dy, dz) ||
                std::hypot(dx - x, dy - y) < step - 0.5f ||
                MilitaryTrash40::WhirlwindGap(sources, ranged, dx, dy, dz) < keepAway + Margin)
                continue;

            if (MoveTo(bot->GetMapId(), dx, dy, dz, false, false, false, true, MovementPriority::MOVEMENT_COMBAT))
                return true;
        }
    }
    return false;
}
