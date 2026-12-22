#!/bin/sh
cd "$(dirname "$0")" || exit 1
sh unpack.sh || exit 1
# Build the game with SFML 2.x (default).  Linux: sudo apt install libsfml-dev
# The Galaxy Map generates its own sounds and needs libsfml-audio; if that is missing the game still builds, just silent.
#   raylib build instead (classic maps, no Galaxy Map):  g++ -std=c++17 -O2 -DUSE_RAYLIB main.cpp -o vaultheist -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
g++ -std=c++17 -O2 main.cpp -o vaultheist -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio || {
    echo "sfml-audio not found - building without sound"
    g++ -std=c++17 -O2 -DVH_NO_AUDIO main.cpp -o vaultheist -lsfml-graphics -lsfml-window -lsfml-system
}
