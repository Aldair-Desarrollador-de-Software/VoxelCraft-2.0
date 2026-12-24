#pragma once
#include "common.h"
#include "math3d.h"
#include "world.h"

namespace vc {

// Animales propios de VoxelCraft, hechos con cajas de colores
enum MobKind { MOB_RABBIT, MOB_DEER, MOB_DUCK, MOB_FOX, MOB_KINDS };
const char* mobName(int kind);

struct Mob {
    int kind = MOB_RABBIT;
    Vec3 pos, vel;
    float yaw = 0, targetYaw = 0;
    float timer = 0, phase = 0, flee = 0, call = 5;
    bool moving = false, onGround = false, white = false;
};

class Mobs {
public:
    void clear() { m_mobs.clear(); m_spawnTimer = 0; }
    // Devuelve el tipo de animal que hizo ruido cerca, o -1
    int update(float dt, const World& world, const Vec3& player, bool night);
    void draw(const Vec3& eye, bool shadowPass) const;
    int pick(const Vec3& origin, const Vec3& dir, float maxDist, float& dist) const;
    void scare(int index, const Vec3& from);
    int kindOf(int index) const { return m_mobs[index].kind; }
    int count() const { return (int)m_mobs.size(); }

private:
    void trySpawn(const World& world, const Vec3& player);
    std::vector<Mob> m_mobs;
    std::mt19937 m_rng{7};
    float m_spawnTimer = 0;
    float rnd() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(m_rng); }
};

} // namespace vc
