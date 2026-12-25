#pragma once

#include "../plugin/ParamSpec.h"

// O que a interface precisa saber de um pedal. "index" escolhe a cor em cada
// layout (skin::Palette::pedal) e segue a ordem de rig::Pedal.
struct PedalInfo
{
    const char* key;
    const char* name;
    const char* subtitle;
    const std::vector<ParamSpec>* specs;
    int index;
    bool isAmp;
};

template <typename Def>
PedalInfo makePedalInfo()
{
    return { Def::key, Def::displayName, Def::subtitle, &Def::specs(), Def::index, Def::isAmp };
}
