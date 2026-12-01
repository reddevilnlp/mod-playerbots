/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NaxxStrategy.h"
#include "NaxxMultipliers.h"

void RaidNaxxStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Grobbulus
    triggers.push_back(new TriggerNode("mutating injection melee",
        { NextAction("grobbulus move away", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("mutating injection ranged",
        { NextAction("grobbulus go behind the boss", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("mutating injection removed",
        { NextAction("grobbulus move center", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("grobbulus cloud",
        { NextAction("rotate grobbulus", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("grobbulus 40 slime spray melee",
        { NextAction("grobbulus 40 flank", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("grobbulus 40 slime spray ranged",
        { NextAction("grobbulus go behind the boss", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("grobbulus 40 cloud danger",
        { NextAction("grobbulus 40 leave cloud", ACTION_EMERGENCY + 1) }
    ));

    // Heigan the Unclean
    triggers.push_back(new TriggerNode("heigan melee",
        { NextAction("heigan dance melee", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("heigan ranged",
        { NextAction("heigan dance ranged", ACTION_RAID + 1) }
    ));

    triggers.push_back(
        new TriggerNode("heigan 40 tunnel",
        {
            NextAction("heigan 40 tunnel hold", ACTION_RAID + 2),
            NextAction("heigan 40 tunnel attack", ACTION_RAID + 1)
        })
    );

    // Kel'Thuzad
    triggers.push_back(
        new TriggerNode("kel'thuzad",
        {
            NextAction("kel'thuzad position", ACTION_RAID + 2),
            NextAction("kel'thuzad choose target", ACTION_RAID + 1)
        })
    );

    triggers.push_back(new TriggerNode("kel'thuzad detonate mana",
        { NextAction("kel'thuzad detonate mana", ACTION_EMERGENCY + 2) }
    ));

    triggers.push_back(new TriggerNode("kel'thuzad 40 shackle",
        { NextAction("kel'thuzad 40 shackle", ACTION_RAID + 3) }
    ));

    // Arachnid Quarter trash (Naxx 40)
    triggers.push_back(new TriggerNode("naxx 40 spider acolyte casting",
        { NextAction("naxx 40 interrupt spider acolyte", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("naxx 40 spider trash",
        { NextAction("naxx 40 spider trash choose target", ACTION_RAID + 1) }
    ));

    // Military Quarter trash (Naxx 40)
    triggers.push_back(new TriggerNode("naxx 40 military whirlwind",
        { NextAction("naxx 40 military stay clear", ACTION_EMERGENCY + 3) }
    ));

    // Anub'Rekhan
    triggers.push_back(new TriggerNode("anub'rekhan",
        {
            NextAction("anub'rekhan position", ACTION_RAID + 1),
            NextAction("anub'rekhan choose target", ACTION_RAID + 1)
        })
    );

     // Grand Widow Faerlina
     triggers.push_back(new TriggerNode("faerlina",
        { NextAction("avoid aoe", ACTION_RAID + 1) }
    ));

    // Below "avoid aoe", so a Worshipper tank steps out of Rain of Fire first.
    triggers.push_back(
        new TriggerNode("faerlina 40",
        {
            NextAction("faerlina 40 choose target", ACTION_RAID + 1),
            NextAction("faerlina 40 hold worshipper", ACTION_RAID)
        })
    );

    // Maexxna
    triggers.push_back(new TriggerNode("maexxna",
        { NextAction("avoid aoe", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("maexxna melee",
        { NextAction("rear flank", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("maexxna 40 web wrap",
        { NextAction("maexxna 40 attack web wrap", ACTION_RAID + 2) }
    ));

    // Above medium heals and below critical heals, so a dying player is still healed first.
    triggers.push_back(new TriggerNode("maexxna 40 web spray soon",
        { NextAction("maexxna 40 web spray hot", ACTION_MEDIUM_HEAL + 1) }
    ));

    // Noth the Plaguebringer
    triggers.push_back(new TriggerNode("noth 40",
        { NextAction("noth 40 choose target", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("noth 40 curse",
        { NextAction("noth 40 remove curse", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("noth 40 main tank lost noth",
        { NextAction("taunt spell", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("noth 40 threat reset",
        { NextAction("noth 40 hold attack", ACTION_RAID + 3) }
    ));

    // Patchwerk
    triggers.push_back(new TriggerNode("patchwerk 40 soaker",
        { NextAction("patchwerk 40 soak", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("patchwerk 40 melee threat",
        { NextAction("patchwerk 40 step out", ACTION_RAID + 2) }
    ));

    // Thaddius
    triggers.push_back(new TriggerNode("thaddius phase pet",
        { NextAction("thaddius attack nearest pet", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("thaddius phase pet lose aggro",
        { NextAction("taunt spell", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("thaddius phase transition",
        { NextAction("thaddius move to platform", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("thaddius phase thaddius",
        { NextAction("thaddius move polarity", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("thaddius 40 hold damage",
        { NextAction("thaddius 40 stop damage", ACTION_RAID + 3) }
    ));

    // Instructor Razuvious
    triggers.push_back(new TriggerNode("razuvious tank",
        { NextAction("razuvious use obedience crystal", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("razuvious nontank",
        { NextAction("razuvious target", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("razuvious 40 mind control",
        { NextAction("razuvious 40 mind control", ACTION_RAID + 3) }
    ));

    triggers.push_back(new TriggerNode("razuvious 40",
        { NextAction("razuvious 40 choose target", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("razuvious 40 unheld",
        { NextAction("razuvious 40 hold attack", ACTION_RAID + 3) }
    ));

    triggers.push_back(new TriggerNode("razuvious 40 main tank backstop",
        { NextAction("taunt spell", ACTION_RAID + 2) }
    ));

    // Above medium heals and below critical heals, so a dying player is still healed first.
    triggers.push_back(new TriggerNode("razuvious 40 mana burn",
        { NextAction("razuvious 40 avoid mana burn", ACTION_MEDIUM_HEAL + 1) }
    ));

    // four horsemen
    triggers.push_back(new TriggerNode("four horsemen attractors",
        { NextAction("four horsemen attract alternatively", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("four horsemen except attractors",
        { NextAction("four horsemen attack in order", ACTION_RAID + 1) }
    ));

    // four horsemen 40: the opening, then one planner and its jobs, in safety-then-control order
    triggers.push_back(new TriggerNode("naxx40 horsemen prepare opening",
        { NextAction("naxx40 horsemen prepare opening", ACTION_RAID + 3) }
    ));

    triggers.push_back(new TriggerNode("naxx40 horsemen stage pull holder",
        { NextAction("naxx40 horsemen stage pull holder", ACTION_RAID + 4) }
    ));

    triggers.push_back(new TriggerNode("naxx40 horsemen coordinated pull",
        { NextAction("naxx40 horsemen coordinated pull", ACTION_RAID + 5) }
    ));

    triggers.push_back(new TriggerNode("naxx40 horsemen restore stance",
        { NextAction("naxx40 horsemen restore stance", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("naxx40 horsemen tank world buffs",
        { NextAction("naxx40 horsemen tank world buffs", ACTION_DEFAULT) }
    ));

    triggers.push_back(new TriggerNode("naxx40 horsemen opening eat",
        { NextAction("naxx40 horsemen opening eat", ACTION_NORMAL) }
    ));

    triggers.push_back(new TriggerNode("naxx40 horsemen opening drink",
        { NextAction("naxx40 horsemen opening drink", ACTION_NORMAL + 1) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 assign",
        { NextAction("four horsemen 40 assign", ACTION_RAID + 4.875f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 avoid void zone",
        { NextAction("four horsemen 40 avoid void zone", ACTION_RAID + 4.75f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 soak meteor",
        { NextAction("four horsemen 40 soak meteor", ACTION_RAID + 4.625f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 clear marks",
        { NextAction("four horsemen 40 clear marks", ACTION_RAID + 4.5f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 cover rear tank",
        { NextAction("four horsemen 40 cover rear tank", ACTION_RAID + 4.375f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 control tank",
        { NextAction("four horsemen 40 control tank", ACTION_RAID + 4.25f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 position",
        { NextAction("four horsemen 40 position", ACTION_RAID + 4.125f) }
    ));

    triggers.push_back(new TriggerNode("four horsemen 40 attack",
        { NextAction("four horsemen 40 attack", ACTION_RAID + 4) }
    ));

    // sapphiron
    triggers.push_back(new TriggerNode("sapphiron ground",
        { NextAction("sapphiron ground position", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("sapphiron flight",
        { NextAction("sapphiron flight position", ACTION_RAID + 1) }
    ));

    triggers.push_back(new TriggerNode("sapphiron 40 blizzard",
        { NextAction("sapphiron 40 leave blizzard", ACTION_EMERGENCY + 2) }
    ));

    triggers.push_back(new TriggerNode("sapphiron frost resistance trigger",
        { NextAction("sapphiron frost resistance action", ACTION_RAID) }
    ));

    triggers.push_back(new TriggerNode("sapphiron frost resistance totem trigger",
        { NextAction("sapphiron frost resistance totem action", ACTION_RAID) }
    ));

    // Gluth
    triggers.push_back(
        new TriggerNode("gluth",
        {
            NextAction("gluth choose target", ACTION_RAID + 1),
            NextAction("gluth position", ACTION_RAID + 1),
            NextAction("gluth slowdown", ACTION_RAID)
        })
    );

    triggers.push_back(new TriggerNode("gluth main tank mortal wound",
        { NextAction("taunt spell", ACTION_RAID + 1) }
    ));

    // Above "gluth position", which holds the ranged and healers out of reach of him.
    triggers.push_back(new TriggerNode("gluth 40 frenzy",
        { NextAction("gluth 40 tranquilizing shot", ACTION_RAID + 2) }
    ));

    triggers.push_back(new TriggerNode("gluth 40 fear ward",
        { NextAction("gluth 40 fear ward", ACTION_RAID + 2) }
    ));

    // Loatheb
    triggers.push_back(
        new TriggerNode("loatheb",
        {
            NextAction("loatheb position", ACTION_RAID + 1),
            NextAction("loatheb choose target", ACTION_RAID + 1)
        })
    );

    triggers.push_back(new TriggerNode("loatheb shadow resistance trigger",
        { NextAction("loatheb shadow resistance action", ACTION_RAID) }
    ));

    // Below the heal strategies' medium and critical heals, so a heal that is still allowed goes first.
    triggers.push_back(new TriggerNode("loatheb 40 healer idle",
        { NextAction("loatheb 40 healer attack", ACTION_NORMAL) }
    ));

    triggers.push_back(new TriggerNode("loatheb 40 low health",
        {
            NextAction("healthstone", ACTION_EMERGENCY + 2),
            NextAction("healing potion", ACTION_EMERGENCY + 1)
        })
    );

    triggers.push_back(new TriggerNode("loatheb 40 inevitable doom",
        { NextAction("loatheb 40 shadow protection potion", ACTION_EMERGENCY + 3) }
    ));

}

void RaidNaxxStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new Patchwerk40Multiplier(botAI));
    multipliers.push_back(new GrobbulusMultiplier(botAI));
    multipliers.push_back(new Grobbulus40CloudMultiplier(botAI));
    multipliers.push_back(new HeiganDanceMultiplier(botAI));
    multipliers.push_back(new Heigan40TunnelMultiplier(botAI));
    multipliers.push_back(new LoathebGenericMultiplier(botAI));
    multipliers.push_back(new ThaddiusGenericMultiplier(botAI));
    multipliers.push_back(new SapphironGenericMultiplier(botAI));
    multipliers.push_back(new InstructorRazuviousGenericMultiplier(botAI));
    multipliers.push_back(new Razuvious40Multiplier(botAI));
    multipliers.push_back(new KelthuzadGenericMultiplier(botAI));
    multipliers.push_back(new AnubrekhanGenericMultiplier(botAI));
    multipliers.push_back(new Faerlina40Multiplier(botAI));
    multipliers.push_back(new Naxx40SpiderTrashMultiplier(botAI));
    multipliers.push_back(new Naxx40MilitaryTrashMultiplier(botAI));
    multipliers.push_back(new Noth40Multiplier(botAI));
    multipliers.push_back(new FourHorsemenGenericMultiplier(botAI));
    multipliers.push_back(new FourHorsemen40OpeningMultiplier(botAI));
    multipliers.push_back(new FourHorsemen40Multiplier(botAI));
    // multipliers.push_back(new GothikGenericMultiplier(botAI));
    multipliers.push_back(new GluthGenericMultiplier(botAI));
}
