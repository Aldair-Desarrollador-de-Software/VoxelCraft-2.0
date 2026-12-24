#include "mobs.h"
#include <windows.h>
#include <GL/gl.h>

namespace vc {

const char* mobName(int kind) {
    static const char* names[MOB_KINDS] = { "Conejo", "Venado", "Pato", "Zorro" };
    return names[clampi(kind, 0, MOB_KINDS - 1)];
}

namespace {

struct Part {
    float x, y, z;       // centro (z hacia adelante)
    float w, h, d;
    float r, g, b;
    int swing;           // 0 fijo, +1/-1 pata, 2 cabeza
};

struct Shape { const Part* parts; int count; float radius, height, speed; };

const Part RABBIT[] = {
    {0, .30f, -.04f, .34f,.30f,.46f, .66f,.52f,.38f, 0},
    {0, .52f, .24f, .28f,.26f,.26f, .70f,.56f,.41f, 2},
    {-.08f,.80f, .20f, .07f,.34f,.09f, .60f,.46f,.34f, 2}, {.08f,.80f,.20f, .07f,.34f,.09f, .60f,.46f,.34f, 2},
    {-.10f,.56f,.38f, .05f,.06f,.02f, .08f,.06f,.06f, 2}, {.10f,.56f,.38f, .05f,.06f,.02f, .08f,.06f,.06f, 2},
    {0, .36f, -.32f, .16f,.16f,.12f, .96f,.95f,.92f, 0},
    {-.11f,.08f,.16f, .10f,.18f,.14f, .58f,.45f,.33f, 1}, {.11f,.08f,.16f, .10f,.18f,.14f, .58f,.45f,.33f, -1},
    {-.13f,.08f,-.18f, .12f,.18f,.22f, .58f,.45f,.33f, -1}, {.13f,.08f,-.18f, .12f,.18f,.22f, .58f,.45f,.33f, 1},
};
const Part DEER[] = {
    {0, 1.02f, -.05f, .52f,.50f,1.02f, .62f,.38f,.20f, 0},
    {0, 1.38f, .46f, .24f,.52f,.26f, .64f,.40f,.22f, 2},
    {0, 1.70f, .62f, .32f,.30f,.44f, .68f,.43f,.24f, 2},
    {0, 1.63f, .87f, .16f,.14f,.10f, .20f,.13f,.10f, 2},
    {-.17f,1.77f,.70f, .03f,.07f,.07f, .07f,.05f,.05f, 2}, {.17f,1.77f,.70f, .03f,.07f,.07f, .07f,.05f,.05f, 2},
    {-.16f,2.00f,.52f, .06f,.34f,.06f, .85f,.76f,.58f, 2}, {.16f,2.00f,.52f, .06f,.34f,.06f, .85f,.76f,.58f, 2},
    {-.27f,2.10f,.52f, .20f,.05f,.05f, .85f,.76f,.58f, 2}, {.27f,2.10f,.52f, .20f,.05f,.05f, .85f,.76f,.58f, 2},
    {0, 1.10f, -.60f, .16f,.22f,.10f, .96f,.93f,.86f, 0},
    {-.17f,.39f,.34f, .13f,.78f,.13f, .46f,.28f,.16f, 1}, {.17f,.39f,.34f, .13f,.78f,.13f, .46f,.28f,.16f, -1},
    {-.17f,.39f,-.44f, .13f,.78f,.13f, .46f,.28f,.16f, -1}, {.17f,.39f,-.44f, .13f,.78f,.13f, .46f,.28f,.16f, 1},
};
const Part DUCK[] = {
    {0, .32f, 0, .36f,.28f,.50f, .93f,.90f,.80f, 0},
    {0, .42f,-.30f, .24f,.14f,.14f, .80f,.76f,.66f, 0},
    {0, .60f, .22f, .22f,.26f,.22f, .16f,.45f,.32f, 2},
    {0, .57f, .40f, .14f,.07f,.16f, .96f,.64f,.14f, 2},
    {-.115f,.66f,.28f, .02f,.05f,.05f, .05f,.05f,.05f, 2}, {.115f,.66f,.28f, .02f,.05f,.05f, .05f,.05f,.05f, 2},
    {-.20f,.34f,-.02f, .05f,.18f,.34f, .58f,.48f,.36f, 0}, {.20f,.34f,-.02f, .05f,.18f,.34f, .58f,.48f,.36f, 0},
    {-.09f,.09f,.02f, .07f,.18f,.12f, .95f,.55f,.12f, 1}, {.09f,.09f,.02f, .07f,.18f,.12f, .95f,.55f,.12f, -1},
};
const Part FOX[] = {
    {0, .50f, -.05f, .34f,.32f,.74f, .88f,.44f,.12f, 0},
    {0, .66f, .42f, .36f,.30f,.30f, .90f,.47f,.14f, 2},
    {0, .60f, .63f, .17f,.14f,.18f, .96f,.90f,.82f, 2},
    {0, .66f, .73f, .07f,.06f,.04f, .08f,.06f,.06f, 2},
    {-.12f,.87f,.40f, .10f,.16f,.06f, .28f,.14f,.08f, 2}, {.12f,.87f,.40f, .10f,.16f,.06f, .28f,.14f,.08f, 2},
    {-.10f,.71f,.575f, .05f,.05f,.02f, .08f,.06f,.06f, 2}, {.10f,.71f,.575f, .05f,.05f,.02f, .08f,.06f,.06f, 2},
    {0, .56f, -.60f, .22f,.22f,.42f, .86f,.42f,.11f, 0},
    {0, .56f, -.86f, .18f,.18f,.14f, .97f,.95f,.92f, 0},
    {-.11f,.18f,.22f, .10f,.36f,.10f, .26f,.13f,.08f, 1}, {.11f,.18f,.22f, .10f,.36f,.10f, .26f,.13f,.08f, -1},
    {-.11f,.18f,-.32f, .10f,.36f,.10f, .26f,.13f,.08f, -1}, {.11f,.18f,-.32f, .10f,.36f,.10f, .26f,.13f,.08f, 1},
};

#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))
const Shape SHAPES[MOB_KINDS] = {
    { RABBIT, COUNT(RABBIT), 0.24f, 0.8f, 1.9f },
    { DEER,   COUNT(DEER),   0.34f, 1.6f, 1.7f },
    { DUCK,   COUNT(DUCK),   0.24f, 0.7f, 1.1f },
    { FOX,    COUNT(FOX),    0.28f, 0.8f, 2.1f },
};

bool solidAt(const World& w, float x, float y, float z) {
    return isSolid(w.getBlock((int)std::floor(x), (int)std::floor(y), (int)std::floor(z)));
}

bool blocked(const World& w, const Vec3& p, const Shape& s) {
    const float r = s.radius;
    for (float h = 0.05f; h < s.height; h += 0.75f)
        for (int i = 0; i < 4; ++i)
            if (solidAt(w, p.x + (i & 1 ? r : -r), p.y + h, p.z + (i & 2 ? r : -r))) return true;
    return false;
}

} // namespace

void Mobs::trySpawn(const World& world, const Vec3& player) {
    const float angle = rnd() * 6.2831853f, dist = 14.0f + rnd() * 40.0f;
    const float x = std::floor(player.x + std::cos(angle) * dist) + 0.5f;
    const float z = std::floor(player.z + std::sin(angle) * dist) + 0.5f;
    if (!world.isLoaded((int)std::floor(x), (int)std::floor(z))) return;
    for (int y = WORLD_HEIGHT - 2; y > 1; --y) {
        const BlockId b = world.getBlock((int)std::floor(x), y, (int)std::floor(z));
        if (b == BLOCK_AIR || isPlant(b)) continue;
        Mob m;
        m.pos = Vec3(x, y + 1.02f, z);
        if (b == BLOCK_WATER) m.kind = MOB_DUCK;
        else if (b == BLOCK_GRASS) { const float r = rnd(); m.kind = r < 0.45f ? MOB_RABBIT : (r < 0.75f ? MOB_DEER : (r < 0.90f ? MOB_FOX : MOB_DUCK)); }
        else if (b == BLOCK_SNOW) { m.kind = rnd() < 0.7f ? MOB_RABBIT : MOB_FOX; m.white = true; }
        else return;   // sobre hojas, arena o construcciones no aparecen
        if (blocked(world, m.pos, SHAPES[m.kind])) return;
        m.yaw = m.targetYaw = rnd() * 6.2831853f;
        m.call = 3.0f + rnd() * 14.0f;
        m_mobs.push_back(m);
        return;
    }
}

int Mobs::update(float dt, const World& world, const Vec3& player, bool night) {
    m_spawnTimer -= dt;
    if (m_spawnTimer <= 0 && count() < (night ? 14 : 26)) {
        trySpawn(world, player);
        m_spawnTimer = count() < 14 ? 0.05f : 1.0f;
    }
    int sound = -1;
    for (auto& m : m_mobs) {
        const Shape& s = SHAPES[m.kind];
        if (!world.isLoaded((int)std::floor(m.pos.x), (int)std::floor(m.pos.z))) continue;
        m.timer -= dt;
        m.call -= dt;
        m.flee = std::max(0.0f, m.flee - dt);
        if (m.timer <= 0) {
            m.timer = 1.5f + rnd() * 4.0f;
            m.moving = rnd() < 0.6f;
            if (m.flee <= 0) m.targetYaw = rnd() * 6.2831853f;
        }
        float diff = std::fmod(m.targetYaw - m.yaw + 9.4247780f, 6.2831853f) - 3.1415927f;
        m.yaw += diff * std::min(1.0f, dt * 5.0f);

        const bool swimming = world.getBlock((int)std::floor(m.pos.x), (int)std::floor(m.pos.y + 0.15f), (int)std::floor(m.pos.z)) == BLOCK_WATER;
        const float speed = (m.moving || m.flee > 0) ? s.speed * (m.flee > 0 ? 2.3f : 1.0f) : 0.0f;
        m.vel.x = std::sin(m.yaw) * speed;
        m.vel.z = std::cos(m.yaw) * speed;
        if (swimming) m.vel.y = lerp(m.vel.y, 1.4f, std::min(1.0f, dt * 6.0f));
        else m.vel.y = std::max(-20.0f, m.vel.y - GRAVITY * dt);

        bool hitWall = false;
        for (int axis = 0; axis < 3; ++axis) {
            Vec3 next = m.pos;
            if (axis == 0) next.x += m.vel.x * dt;
            else if (axis == 1) next.z += m.vel.z * dt;
            else next.y += m.vel.y * dt;
            if (!blocked(world, next, s)) { m.pos = next; continue; }
            if (axis == 2) { m.onGround = m.vel.y < 0; m.vel.y = 0; }
            else hitWall = true;
        }
        if (hitWall) {
            if (m.onGround || swimming) { m.vel.y = 7.6f; m.onGround = false; }
            else if (m.vel.y <= 0) m.targetYaw = m.yaw + 2.0f + rnd();
        }
        if (speed > 0) m.phase += dt * speed * 5.0f;
        if (m.call <= 0) {
            m.call = 8.0f + rnd() * 18.0f;
            if (length(m.pos - player) < 18.0f) sound = m.kind;
        }
    }
    m_mobs.erase(std::remove_if(m_mobs.begin(), m_mobs.end(), [&](const Mob& m) {
        const float dx = m.pos.x - player.x, dz = m.pos.z - player.z;
        return dx*dx + dz*dz > 80.0f * 80.0f || m.pos.y < -5.0f;
    }), m_mobs.end());
    return sound;
}

void Mobs::draw(const Vec3& eye, bool shadowPass) const {
    static const int faces[6][4][3] = {
        { {1,0,1}, {1,0,0}, {1,1,0}, {1,1,1} }, { {0,0,0}, {0,0,1}, {0,1,1}, {0,1,0} },
        { {0,1,1}, {1,1,1}, {1,1,0}, {0,1,0} }, { {0,0,0}, {1,0,0}, {1,0,1}, {0,0,1} },
        { {0,0,1}, {1,0,1}, {1,1,1}, {0,1,1} }, { {1,0,0}, {0,0,0}, {0,1,0}, {1,1,0} },
    };
    static const float normals[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    static const float shade[6] = { 0.78f, 0.78f, 1.0f, 0.55f, 0.86f, 0.68f };
    glBegin(GL_QUADS);
    for (const auto& m : m_mobs) {
        const Vec3 rel = m.pos - eye;
        if (!shadowPass && length(rel) > 90.0f) continue;
        const Shape& s = SHAPES[m.kind];
        const float c = std::cos(m.yaw), sn = std::sin(m.yaw);
        const bool moving = m.moving || m.flee > 0;
        for (int i = 0; i < s.count; ++i) {
            const Part& p = s.parts[i];
            float ox = p.x, oy = p.y, oz = p.z;
            if (moving && (p.swing == 1 || p.swing == -1)) oz += std::sin(m.phase) * 0.14f * p.swing;
            if (moving && p.swing == 2) oy += std::sin(m.phase * 2.0f) * 0.02f;
            if (moving && m.kind == MOB_RABBIT) oy += std::fabs(std::sin(m.phase * 0.5f)) * 0.22f;
            float r = p.r, g = p.g, b = p.b;
            if (m.white && r > 0.2f) { r = lerp(r, 0.96f, 0.85f); g = lerp(g, 0.96f, 0.85f); b = lerp(b, 0.98f, 0.85f); }
            for (int f = 0; f < 6; ++f) {
                const float* n = normals[f];
                glNormal3f(n[0] * c + n[2] * sn, n[1], -n[0] * sn + n[2] * c);
                const float k = shadowPass ? 1.0f : shade[f];
                glColor3f(r * k, g * k, b * k);
                for (int v = 0; v < 4; ++v) {
                    const float lx = ox + (faces[f][v][0] - 0.5f) * p.w;
                    const float ly = oy + (faces[f][v][1] - 0.5f) * p.h;
                    const float lz = oz + (faces[f][v][2] - 0.5f) * p.d;
                    glTexCoord3f(0, 0, 0);
                    glVertex3f(m.pos.x + lx * c + lz * sn, m.pos.y + ly, m.pos.z - lx * sn + lz * c);
                }
            }
        }
    }
    glEnd();
    glColor3f(1, 1, 1);
}

int Mobs::pick(const Vec3& o, const Vec3& d, float maxDist, float& dist) const {
    int best = -1;
    dist = maxDist;
    for (int i = 0; i < count(); ++i) {
        const Shape& s = SHAPES[m_mobs[i].kind];
        const Vec3& p = m_mobs[i].pos;
        const float r = s.radius + 0.15f;
        const float lo[3] = {p.x - r, p.y, p.z - r}, hi[3] = {p.x + r, p.y + s.height + 0.2f, p.z + r};
        const float org[3] = {o.x, o.y, o.z}, dir[3] = {d.x, d.y, d.z};
        float t0 = 0.0f, t1 = dist;
        for (int a = 0; a < 3 && t0 <= t1; ++a) {
            const float inv = 1.0f / (std::fabs(dir[a]) < 1e-6f ? 1e-6f : dir[a]);
            float n = (lo[a] - org[a]) * inv, f = (hi[a] - org[a]) * inv;
            if (n > f) std::swap(n, f);
            t0 = std::max(t0, n);
            t1 = std::min(t1, f);
        }
        if (t0 <= t1) { best = i; dist = t0; }
    }
    return best;
}

void Mobs::scare(int i, const Vec3& from) {
    Mob& m = m_mobs[i];
    m.flee = 4.0f;
    m.targetYaw = std::atan2(m.pos.x - from.x, m.pos.z - from.z);
    if (m.onGround) m.vel.y = 6.0f;
    m.onGround = false;
}

} // namespace vc
