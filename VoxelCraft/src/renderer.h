#pragma once
#include "common.h"
#include "math3d.h"
#include "world.h"
#include "player.h"
#include "texture.h"
#include "gfx.h"
#include "mobs.h"

namespace vc {

struct HudInfo {
    float fps = 0;
    bool showHelp = false;
    bool showDebug = false;
    float hurtFlash = 0;
    int mobs = 0;
    std::string status;
    float statusTtl = 0;
};

struct Button {
    int id, x, y, w, h;
    std::string label;
    bool contains(int mx, int my) const { return mx >= x && mx < x + w && my >= y && my < y + h; }
};

class Renderer {
public:
    bool init(std::string& log);
    void shutdown();
    void resize(int w, int h);
    int width() const { return m_width; }
    int height() const { return m_height; }
    bool shadersAvailable() const { return m_gfx.available(); }

    // quality: 0 bajo (sin shaders), 1 medio, 2 alto (sombras y rayos de sol)
    void renderScene(const World& world, const Mobs& mobs, const Vec3& eye, const Vec3& forward,
                     const BlockHit& hit, const TextureAtlas& atlas, float dayTime01, double now, int quality);

    void begin2D();
    void end2D();
    void renderHUD(const Player& player, const World& world, const TextureAtlas& atlas, const HudInfo& info);
    void renderButtons(const std::vector<Button>& buttons, int mx, int my);
    void renderIcon(float cx, float cy, float s, BlockId id, const TextureAtlas& atlas) { drawCube2D(cx, cy, s, id, atlas); }
    void drawText2D(int x, int y, const std::string& text, bool centered = false);
    void drawRect2D(int x, int y, int w, int h, float r, float g, float b, float a);
    void drawTitle(int cx, int y, const std::string& text, int pixel);

    void spawnDebris(int x, int y, int z, BlockId id);
    void clearParticles() { m_particles.clear(); }
    void update(float dt, float walked);
    void swing() { m_swing = 1.0f; }

private:
    struct Particle { Vec3 pos, vel; float life; int tile; float u, v; };

    void drawParticles(const Vec3& forward, const TextureAtlas& atlas);
    void drawBlockHighlight(const BlockHit& hit);
    void drawCube2D(float cx, float cy, float s, BlockId id, const TextureAtlas& atlas);

    Gfx m_gfx;
    int m_width = WINDOW_WIDTH;
    int m_height = WINDOW_HEIGHT;
    unsigned int m_font = 0;
    int m_charWidth = 9;
    float m_swing = 0.0f;
    float m_bob = 0.0f;
    std::vector<Particle> m_particles;
    std::mt19937 m_rng{42};
};

} // namespace vc
