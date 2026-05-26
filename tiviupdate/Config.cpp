#include "Config.h"

Config::Config()
    : SLOT_NEAT_LO(550),
    SLOT_NEAT_HI(650),
    SLOT_SMALL_LO(450),
    SLOT_SMALL_HI(750),
    SLOT_BIG_LO(200),
    SLOT_BIG_HI(1000),
    FPS_BW(25)
{
}

Config::Config(
    int slotNeatLo,
    int slotNeatHi,
    int slotSmallLo,
    int slotSmallHi,
    int slotBigLo,
    int slotBigHi,
    int fpsBw
)
    : SLOT_NEAT_LO(slotNeatLo),
    SLOT_NEAT_HI(slotNeatHi),
    SLOT_SMALL_LO(slotSmallLo),
    SLOT_SMALL_HI(slotSmallHi),
    SLOT_BIG_LO(slotBigLo),
    SLOT_BIG_HI(slotBigHi),
    FPS_BW(fpsBw)
{
}