#include "wp/game.h"

namespace wp::game {

namespace {

#ifndef WP_DISCORD_APP_ID
#define WP_DISCORD_APP_ID ""
#endif

// Rhythm Heaven Fever is a single main.dol without REL modules, so the module-based features of the
// engine (sideways grip per minigame, instruction screens, presence rules by module name) stay off.
constexpr Description kDescription = {
    "Rhythm Heaven Fever",
    "rhf",
    "games/rhf/extracted",
    "games/rhf/nand",
    "games/rhf/settings.ini",
    "games/rhf/textures",
    nullptr,
    nullptr,
    0,
    nullptr,
    nullptr,
    WP_DISCORD_APP_ID,
    {{"Playing Rhythm Heaven Fever", "Jugando a Rhythm Heaven Fever", "Xogando a Rhythm Heaven Fever", "Spielt Rhythm Heaven Fever", "Joue à Rhythm Heaven Fever", "Gioca a Rhythm Heaven Fever", "Speelt Rhythm Heaven Fever"}},
    nullptr,
    0,
};

}

const Description& description() {
    return kDescription;
}

}
