#pragma once

class Config {
public:
    int SLOT_NEAT_LO;
    int SLOT_NEAT_HI;

    int SLOT_SMALL_LO;
    int SLOT_SMALL_HI;

    int SLOT_BIG_LO;
    int SLOT_BIG_HI;

    int FPS_BW;
    // constructor mặc định
    Config();

    // constructor custom
    Config(
        int slotNeatLo,
        int slotNeatHi,
        int slotSmallLo,
        int slotSmallHi,
        int slotBigLo,
        int slotBigHi,
        int fpsBw
    );
};