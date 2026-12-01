/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NAXXMULTIPLIERS_H
#define PLAYERBOTS_NAXXMULTIPLIERS_H

#include "Multiplier.h"
#include "NaxxBossHelper.h"

class Patchwerk40Multiplier : public Multiplier
{
public:
    Patchwerk40Multiplier(PlayerbotAI* botAI) : Multiplier(botAI, "patchwerk 40") {}
    float GetValue(Action* action) override;

private:
    Patchwerk40::ThreatGate _gate;
};

class GrobbulusMultiplier : public Multiplier
{
public:
    GrobbulusMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "grobbulus") {}

public:
    float GetValue(Action* action) override;
};

// Naxx 40: no move other than the escape while in a Poison Cloud, and no gather or melee approach through one.
class Grobbulus40CloudMultiplier : public Multiplier
{
public:
    Grobbulus40CloudMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "grobbulus 40 clouds") {}
    float GetValue(Action* action) override;
};

class HeiganDanceMultiplier : public Multiplier
{
public:
    explicit HeiganDanceMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "heigan dance"), helper(botAI) {}

public:
    float GetValue(Action* action) override;

private:
    HeiganBossHelper helper;
};

class Heigan40TunnelMultiplier : public Multiplier
{
public:
    explicit Heigan40TunnelMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "heigan 40 tunnel") {}
    float GetValue(Action* action) override;
};

class LoathebGenericMultiplier : public Multiplier
{
public:
    LoathebGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "loatheb generic") {}

public:
    float GetValue(Action* action) override;

private:
    float GetValue40(Action* action);
};

class ThaddiusGenericMultiplier : public Multiplier
{
public:
    ThaddiusGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "thaddius generic"), helper(botAI) {}

public:
    float GetValue(Action* action) override;

private:
    float GetValue40(Action* action);

    ThaddiusBossHelper helper;
};

class SapphironGenericMultiplier : public Multiplier
{
public:
    SapphironGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "sapphiron generic"), helper(botAI) {}

    float GetValue(Action* action) override;

private:
    SapphironBossHelper helper;
};

class InstructorRazuviousGenericMultiplier : public Multiplier
{
public:
    InstructorRazuviousGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "instructor razuvious generic"), helper(botAI) {}
    float GetValue(Action* action) override;

private:
    RazuviousBossHelper helper;
};

class Razuvious40Multiplier : public Multiplier
{
public:
    Razuvious40Multiplier(PlayerbotAI* botAI) : Multiplier(botAI, "razuvious 40") {}
    float GetValue(Action* action) override;

private:
    Razuvious40::MindControlRoster _roster;
};

class KelthuzadGenericMultiplier : public Multiplier
{
public:
    KelthuzadGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "kelthuzad generic"), helper(botAI) {}
    float GetValue(Action* action) override;

private:
    KelthuzadBossHelper helper;
};

class AnubrekhanGenericMultiplier : public Multiplier
{
public:
    AnubrekhanGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "anubrekhan generic") {}

public:
    float GetValue(Action* action) override;
};

class Naxx40SpiderTrashMultiplier : public Multiplier
{
public:
    Naxx40SpiderTrashMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "naxx 40 spider trash") {}
    float GetValue(Action* action) override;
};

class Naxx40MilitaryTrashMultiplier : public Multiplier
{
public:
    Naxx40MilitaryTrashMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "naxx 40 military trash") {}
    float GetValue(Action* action) override;
};

class Faerlina40Multiplier : public Multiplier
{
public:
    Faerlina40Multiplier(PlayerbotAI* botAI) : Multiplier(botAI, "faerlina 40") {}
    float GetValue(Action* action) override;
};

class FourHorsemenGenericMultiplier : public Multiplier
{
public:
    FourHorsemenGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "four horsemen generic") {}

public:
    float GetValue(Action* action) override;
};

// class GothikGenericMultiplier : public Multiplier
// {
// public:
//     GothikGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "gothik generic") {}

// public:
//     float GetValue(Action* action) override;
// };

class GluthGenericMultiplier : public Multiplier
{
public:
    GluthGenericMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "gluth generic"), helper(botAI) {}
    float GetValue(Action* action) override;

private:
    GluthBossHelper helper;
};

class Noth40Multiplier : public Multiplier
{
public:
    Noth40Multiplier(PlayerbotAI* botAI) : Multiplier(botAI, "noth 40") {}
    float GetValue(Action* action) override;

private:
    Noth40::ThreatResetWindow _threatReset;
};

class FourHorsemen40Multiplier : public Multiplier
{
public:
    FourHorsemen40Multiplier(PlayerbotAI* botAI) : Multiplier(botAI, "four horsemen 40 control") {}
    float GetValue(Action* action) override;
};

class FourHorsemen40OpeningMultiplier : public Multiplier
{
public:
    FourHorsemen40OpeningMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "naxx40 horsemen opening control") {}
    float GetValue(Action* action) override;
};

#endif
