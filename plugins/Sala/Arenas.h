#pragma once

#include "Arena.h"

// Os cenários, na ordem em que aparecem. A imagem de cada um está em assets/<key>.jpg (ver ArenaPhoto.h).
namespace sala
{
inline const std::vector<Arena>& allArenas()
{
    static const std::vector<Arena> list {
        { "cathedral", "Cathedral", "Every note hangs in the air", "Stone Cathedral", 0xffe0b050, "piano" },
        { "chapel", "Village Chapel", "Warm wood, holy light", "Village Chapel", 0xffffb870, "guitar" },
        { "concerthall", "Concert Hall", "The best seat is yours", "Concert Hall", 0xffe8a040, "piano" },
        { "studio", "Tracking Room", "The red light is on", "Tracking Room", 0xffff6048, "voice" },
        { "club", "Night Club", "Low ceiling, loud crowd", "Clean Guitar Club", 0xffff3fa0, "voice" },
        { "livingroom", "Living Room", "Close, soft and honest", "Living Room", 0xffffc070, "cello" },
        { "booth", "Vocal Booth", "Just you and the mic", "Dry Vocal Booth", 0xff9fb4ff, "voice" },
        { "bathroom", "Tiled Bathroom", "Everybody sings here", "Tiled Bathroom", 0xff7fe0e0, "voice" },
        { "tunnel", "Road Tunnel", "Echoes under the mountain", "Road Tunnel", 0xffffa030, "drums" },
        { "cave", "Dub Cave", "Deep, wet and endless", "Dub Cave", 0xff40e0b0, "drums" },
        { "pool", "Empty Pool", "No water, all splash", "Empty Swimming Pool", 0xff50c8ff, "drums" },
        { "ice", "Frozen Lake", "Call out, and the hills answer", "Frozen Lake", 0xffa8e8ff, "piano" },
        { "warehouse", "Warehouse", "Concrete and thunder", "Warehouse Kit", 0xffff8040, "amp" },
        { "greenhouse", "Greenhouse", "Glass, leaves and light", "Greenhouse", 0xffa0e060, "cello" },
    };
    return list;
}
} // namespace sala
