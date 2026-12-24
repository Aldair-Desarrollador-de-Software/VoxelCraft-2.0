#pragma once
#include "common.h"
#include "math3d.h"
#include "world.h"
#include "platform.h"

namespace vc {

constexpr int HOTBAR = 9;
constexpr int MAX_HEALTH = 20;

class Player {
public:
    Vec3 position; // feet position
    float yaw = -90.0f;   // degrees
    float pitch = 0.0f;   // degrees
    Vec3 velocity;
    bool onGround = false;
    bool flying = false;
    bool inWater = false;
    bool creative = true;
    float sensitivity = 1.0f;

    int selected = 0;                 // 0..8
    BlockId hotbar[HOTBAR];
    int stock[BLOCK_COUNT];           // solo en supervivencia

    int health = MAX_HEALTH;
    float air = 10.0f;
    int damageTaken = 0;              // dano de este cuadro (sonido y destello)

    Player() { reset(true); }
    void reset(bool creativeMode);    // inventario y estado; no cambia la posicion
    void update(float dt, const InputState& input, const World& world);

    Vec3 eyePosition() const { return position + Vec3(0, PLAYER_EYE, 0); }
    Vec3 forward() const;
    Vec3 right() const;
    Ray viewRay() const;

    BlockId currentBlock() const { return hotbar[selected]; }
    bool canPlace() const;
    void collect(BlockId id);
    void consume();

private:
    void handleLook(const InputState& input);
    void handleMovement(float dt, const InputState& input, const World& world);
    void applyPhysics(float dt, const World& world);
    void survival(float dt, const World& world);
    void hurt(int amount);
    bool collidesAt(const Vec3& pos, const World& world) const;
    AABB playerAABB(const Vec3& pos) const;

    bool m_blockedSide = false;
    float m_lastSpace = 10.0f, m_fall = 0.0f, m_sinceHurt = 100.0f, m_regen = 0.0f, m_drown = 0.0f, m_prick = 0.0f;
};

} // namespace vc
