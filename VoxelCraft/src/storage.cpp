#include "storage.h"
#include <windows.h>
#include <GL/gl.h>

namespace vc {

void Storage::init() {
    char buf[MAX_PATH] = {0};
    const DWORD n = GetEnvironmentVariableA("APPDATA", buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        m_dir = std::string(buf) + "\\VoxelCraft";
        CreateDirectoryA(m_dir.c_str(), NULL);
    }
}

std::string Storage::path(int slot, const char* ext) const {
    return m_dir + "\\mundo" + std::to_string(slot + 1) + ext;
}

static bool fileExists(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool Storage::exists(int slot) const { return fileExists(path(slot, ".vcx")) || fileExists(path(slot, ".vcx.bak")); }

void Storage::erase(int slot) {
    const char* ext[] = { ".vcx", ".vcx.bak", ".dat", ".dat.bak" };
    for (const char* e : ext) DeleteFileA(path(slot, e).c_str());
}

bool Storage::replaceFile(const std::string& tmp, const std::string& dest) {
    if (fileExists(dest)) CopyFileA(dest.c_str(), (dest + ".bak").c_str(), FALSE);
    return MoveFileExA(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

bool Storage::save(int slot, const World& world, const PlayerData& d) const {
    const std::string w = path(slot, ".vcx"), p = path(slot, ".dat");
    if (!world.saveToFile(w + ".tmp", d.player.position)) return false;
    {
        std::ofstream out(p + ".tmp");
        const Player& pl = d.player;
        out << "VCP1 " << pl.yaw << ' ' << pl.pitch << ' ' << (int)pl.creative << ' ' << (int)pl.flying << ' '
            << pl.health << ' ' << pl.selected << ' ' << d.dayTime << ' ' << d.spawn.x << ' ' << d.spawn.y << ' ' << d.spawn.z;
        for (int i = 0; i < HOTBAR; ++i) out << ' ' << (int)pl.hotbar[i];
        for (int i = 0; i < BLOCK_COUNT; ++i) out << ' ' << pl.stock[i];
        out << " FIN\n";
        out.flush();
        if (!out.good()) return false;
    }
    return replaceFile(w + ".tmp", w) && replaceFile(p + ".tmp", p);
}

static bool readData(const std::string& file, PlayerData& d) {
    std::ifstream in(file);
    std::string magic, end;
    int creative = 1, flying = 0;
    Player pl = d.player;
    pl.reset(true);
    PlayerData r = d;
    in >> magic >> pl.yaw >> pl.pitch >> creative >> flying >> pl.health >> pl.selected >> r.dayTime
       >> r.spawn.x >> r.spawn.y >> r.spawn.z;
    for (int i = 0; i < HOTBAR; ++i) { int b = 0; in >> b; pl.hotbar[i] = (BlockId)clampi(b, 0, BLOCK_COUNT - 1); }
    for (int i = 0; i < BLOCK_COUNT; ++i) in >> pl.stock[i];
    in >> end;
    if (!in || magic != "VCP1" || end != "FIN") return false;
    pl.creative = creative != 0;
    pl.flying = flying != 0 && pl.creative;
    pl.health = clampi(pl.health, 0, MAX_HEALTH);
    pl.selected = clampi(pl.selected, 0, HOTBAR - 1);
    pl.sensitivity = d.player.sensitivity;
    r.player = pl;
    d = r;
    return true;
}

LoadResult Storage::load(int slot, World& world, PlayerData& d) const {
    if (!exists(slot)) return LOAD_NONE;
    Vec3 pos;
    if (!world.loadFromFile(path(slot, ".vcx"), pos) && !world.loadFromFile(path(slot, ".vcx.bak"), pos)) return LOAD_BROKEN;
    if (!readData(path(slot, ".dat"), d) && !readData(path(slot, ".dat.bak"), d)) return LOAD_BROKEN;
    d.player.position = pos;
    return LOAD_OK;
}

Settings Storage::loadSettings() const {
    Settings s;
    std::ifstream in(m_dir + "\\ajustes.txt");
    int d, sens, q, so, mu, fu;
    if (in >> d >> sens >> q >> so >> mu >> fu) {
        s.distance = clampi(d, MIN_VIEW_CHUNKS, MAX_VIEW_CHUNKS);
        s.sensitivity = clampi(sens, 30, 250);
        s.quality = clampi(q, 0, 2);
        s.sound = so != 0; s.music = mu != 0; s.fullscreen = fu != 0;
    }
    return s;
}

void Storage::saveSettings(const Settings& s) const {
    std::ofstream out(m_dir + "\\ajustes.txt");
    out << s.distance << ' ' << s.sensitivity << ' ' << s.quality << ' ' << (int)s.sound << ' ' << (int)s.music << ' ' << (int)s.fullscreen << '\n';
}

void Storage::writeLog(const std::string& text) const {
    std::ofstream out(m_dir + "\\registro.txt");
    out << text;
}

const char* Storage::glRenderer() const {
    const char* r = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    return r ? r : "desconocida";
}

} // namespace vc
