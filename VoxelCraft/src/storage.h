#pragma once
#include "common.h"
#include "math3d.h"
#include "world.h"
#include "player.h"

namespace vc {

struct Settings {
    int distance = DEFAULT_VIEW_CHUNKS;
    int sensitivity = 100;
    int quality = 2;
    bool sound = true, music = true, fullscreen = false;
};

struct PlayerData {
    Player player;
    Vec3 spawn;
    float dayTime = 0.4f;
};

enum LoadResult { LOAD_NONE, LOAD_OK, LOAD_BROKEN };

// Archivos en %APPDATA%\VoxelCraft. Se escribe en un temporal y luego se reemplaza,
// conservando la version anterior como .bak
class Storage {
public:
    void init();
    bool exists(int slot) const;
    void erase(int slot);
    bool save(int slot, const World& world, const PlayerData& data) const;
    LoadResult load(int slot, World& world, PlayerData& data) const;
    Settings loadSettings() const;
    void saveSettings(const Settings& s) const;
    void writeLog(const std::string& text) const;
    const char* glRenderer() const;

private:
    std::string path(int slot, const char* ext) const;
    static bool replaceFile(const std::string& tmp, const std::string& dest);
    std::string m_dir = ".";
};

} // namespace vc
