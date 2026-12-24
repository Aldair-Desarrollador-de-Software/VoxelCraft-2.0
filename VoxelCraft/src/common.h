#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <random>
#include <chrono>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace vc {

// Window
constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 720;
constexpr const char* APP_TITLE = "VoxelCraft";

// World / chunks
constexpr int CHUNK_SIZE = 16;
constexpr int CHUNK_HEIGHT = 72;
constexpr int WORLD_HEIGHT = CHUNK_HEIGHT;
// Distancia de vision en chunks (teclas + y -)
constexpr int MIN_VIEW_CHUNKS = 4;
constexpr int MAX_VIEW_CHUNKS = 14;
constexpr int DEFAULT_VIEW_CHUNKS = 8;
constexpr int SEA_LEVEL = 24;

// Rendering
constexpr float FOV_DEG = 75.0f;
constexpr float NEAR_PLANE = 0.1f;
constexpr float FAR_PLANE = 420.0f;

// Player
constexpr float PLAYER_HEIGHT = 1.72f;
constexpr float PLAYER_EYE = 1.62f;
constexpr float PLAYER_RADIUS = 0.30f;
constexpr float GRAVITY = 24.0f;
constexpr float JUMP_SPEED = 8.5f;
constexpr float WALK_SPEED = 5.5f;
constexpr float SPRINT_MULT = 1.6f;
constexpr float FLY_SPEED = 12.0f;
constexpr float MOUSE_SENS = 0.11f;

// Save
constexpr const char* SAVE_FILE = "world.vcx";
constexpr uint32_t SAVE_MAGIC = 0x56435831; // "VCX1"
constexpr uint32_t SAVE_VERSION = 3;

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using i32 = std::int32_t;

enum BlockId : u8 {
    BLOCK_AIR = 0,
    BLOCK_GRASS,
    BLOCK_DIRT,
    BLOCK_STONE,
    BLOCK_SAND,
    BLOCK_WATER,
    BLOCK_WOOD,
    BLOCK_LEAVES,
    BLOCK_BRICK,
    BLOCK_PLANK,
    BLOCK_COBBLE,
    BLOCK_BEDROCK,
    BLOCK_SNOW,
    BLOCK_GLASS,
    BLOCK_BIRCH,
    BLOCK_PINE,
    BLOCK_CACTUS,
    BLOCK_ROSE,
    BLOCK_DAISY,
    BLOCK_TALLGRASS,
    BLOCK_LAMP,
    BLOCK_COUNT
};

struct BlockInfo {
    const char* name;
    bool solid;
    bool transparent;
};

inline const BlockInfo& blockInfo(BlockId id) {
    static const BlockInfo infos[BLOCK_COUNT] = {
        {"Aire",      false, true },
        {"Pasto",    true,  false},
        {"Tierra",     true,  false},
        {"Piedra",    true,  false},
        {"Arena",     true,  false},
        {"Agua",    false, true },
        {"Tronco",  true,  false},
        {"Hojas",   true,  true },
        {"Ladrillo",   true,  false},
        {"Tablones",   true,  false},
        {"Roca",   true,  false},
        {"Roca base",  true,  false},
        {"Nieve",      true,  false},
        {"Vidrio",     true,  true },
        {"Abedul",     true,  false},
        {"Pino",       true,  true },
        {"Cactus",     true,  false},
        {"Flor roja",  false, true },
        {"Margarita",  false, true },
        {"Hierba",     false, true },
        {"Lampara",    true,  false},
    };
    if (id >= BLOCK_COUNT) return infos[0];
    return infos[id];
}

inline bool isSolid(BlockId id) { return blockInfo(id).solid; }
inline bool isTransparent(BlockId id) { return blockInfo(id).transparent; }
inline bool isPlant(BlockId id) { return id == BLOCK_ROSE || id == BLOCK_DAISY || id == BLOCK_TALLGRASS; }

inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }

inline double nowSeconds() {
    using namespace std::chrono;
    static const auto start = high_resolution_clock::now();
    auto t = high_resolution_clock::now();
    return duration<double>(t - start).count();
}

} // namespace vc
