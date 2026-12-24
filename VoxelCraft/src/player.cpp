#include "player.h"
#include "platform.h"
#include <windows.h> // VK_ codes for convenience

namespace vc {

void Player::reset(bool creativeMode) {
    creative = creativeMode;
    static const BlockId start[HOTBAR] = { BLOCK_GRASS, BLOCK_DIRT, BLOCK_STONE, BLOCK_COBBLE, BLOCK_PLANK,
                                           BLOCK_WOOD, BLOCK_GLASS, BLOCK_BRICK, BLOCK_LAMP };
    for (int i = 0; i < HOTBAR; ++i) hotbar[i] = creative ? start[i] : BLOCK_AIR;
    std::memset(stock, 0, sizeof(stock));
    velocity = Vec3();
    yaw = -90.0f;
    pitch = -5.0f;
    selected = 0;
    flying = onGround = inWater = false;
    health = MAX_HEALTH;
    air = 10.0f;
    damageTaken = 0;
    m_fall = 0.0f;
}

bool Player::canPlace() const {
    const BlockId b = currentBlock();
    return b != BLOCK_AIR && (creative || stock[b] > 0);
}

void Player::collect(BlockId id) {
    if (creative || id == BLOCK_AIR || id == BLOCK_WATER) return;
    if (id == BLOCK_GRASS || id == BLOCK_SNOW) id = BLOCK_DIRT;
    if (stock[id] < 999) ++stock[id];
    for (int i = 0; i < HOTBAR; ++i) if (hotbar[i] == id) return;
    for (int i = 0; i < HOTBAR; ++i) if (hotbar[i] == BLOCK_AIR) { hotbar[i] = id; return; }
}

void Player::consume() {
    const BlockId b = currentBlock();
    if (!creative && stock[b] > 0 && --stock[b] == 0) hotbar[selected] = BLOCK_AIR;
}

Vec3 Player::forward() const {
    float cy = std::cos(degToRad(yaw));
    float sy = std::sin(degToRad(yaw));
    float cp = std::cos(degToRad(pitch));
    float sp = std::sin(degToRad(pitch));
    return normalize(Vec3{cy*cp, sp, sy*cp});
}

Vec3 Player::right() const {
    return normalize(cross(forward(), Vec3{0,1,0}));
}

Ray Player::viewRay() const {
    Ray r;
    r.origin = eyePosition();
    r.dir = forward();
    return r;
}

void Player::handleLook(const InputState& input) {
    if (!input.mouseCaptured) return;
    yaw += input.mouseDX * MOUSE_SENS * sensitivity;
    pitch -= input.mouseDY * MOUSE_SENS * sensitivity; // inverted Y for typical feel? minus matches moving mouse up looking up
    pitch = clampf(pitch, -89.0f, 89.0f);
    if (yaw > 360.0f) yaw -= 360.0f;
    if (yaw < -360.0f) yaw += 360.0f;
}

void Player::handleMovement(float dt, const InputState& input, const World& world) {
    (void)dt;
    Vec3 fwd = forward();
    Vec3 flatFwd = normalize(Vec3{fwd.x, 0.0f, fwd.z});
    Vec3 flatRight = normalize(Vec3{right().x, 0.0f, right().z});

    Vec3 wish{0,0,0};
    if (input.keyDown('W')) wish += flatFwd;
    if (input.keyDown('S')) wish -= flatFwd;
    if (input.keyDown('D')) wish += flatRight;
    if (input.keyDown('A')) wish -= flatRight;

    float speed = WALK_SPEED;
    if (input.keyDown(VK_CONTROL)) speed *= SPRINT_MULT;
    else if (input.keyDown(VK_SHIFT)) speed *= 0.45f;
    if (inWater && !flying) speed *= 0.6f;
    if (flying) speed = FLY_SPEED * (input.keyDown(VK_CONTROL) ? 1.8f : 1.0f);

    if (length(wish) > 0.0001f) {
        wish = normalize(wish);
        velocity.x = wish.x * speed;
        velocity.z = wish.z * speed;
    } else {
        // friction
        velocity.x = lerp(velocity.x, 0.0f, flying ? 0.20f : 0.35f);
        velocity.z = lerp(velocity.z, 0.0f, flying ? 0.20f : 0.35f);
        if (std::fabs(velocity.x) < 0.01f) velocity.x = 0;
        if (std::fabs(velocity.z) < 0.01f) velocity.z = 0;
    }

    if (flying) {
        float vy = 0.0f;
        if (input.keyDown(VK_SPACE)) vy += speed;
        if (input.keyDown(VK_SHIFT)) vy -= speed;
        velocity.y = lerp(velocity.y, vy, 0.25f);
    } else if (inWater) {
        if (input.keyDown(VK_SPACE)) {
            // cerca de la superficie se toma impulso para salir; contra la orilla, mas alto
            const bool nearTop = world.getBlock((int)std::floor(position.x), (int)std::floor(position.y + 1.2f),
                                                (int)std::floor(position.z)) != BLOCK_WATER;
            if (nearTop && m_blockedSide) velocity.y = 9.6f;
            else velocity.y = lerp(velocity.y, nearTop ? 5.0f : 4.2f, 0.2f);
        } else {
            velocity.y = lerp(velocity.y, input.keyDown(VK_SHIFT) ? -4.0f : -2.0f, 0.12f);
        }
    } else {
        if (input.keyDown(VK_SPACE) && onGround) {
            velocity.y = JUMP_SPEED;
            onGround = false;
        }
    }
}

AABB Player::playerAABB(const Vec3& pos) const {
    return { {pos.x - PLAYER_RADIUS, pos.y, pos.z - PLAYER_RADIUS},
             {pos.x + PLAYER_RADIUS, pos.y + PLAYER_HEIGHT, pos.z + PLAYER_RADIUS} };
}

bool Player::collidesAt(const Vec3& pos, const World& world) const {
    // Tocar una cara no cuenta como choque (margen e)
    const float e = 0.0005f;
    AABB p = playerAABB(pos);
    for (int y = (int)std::floor(p.min.y + e); y <= (int)std::floor(p.max.y - e); ++y)
        for (int z = (int)std::floor(p.min.z + e); z <= (int)std::floor(p.max.z - e); ++z)
            for (int x = (int)std::floor(p.min.x + e); x <= (int)std::floor(p.max.x - e); ++x)
                if (isSolid(world.getBlock(x,y,z))) return true;
    return false;
}

void Player::applyPhysics(float dt, const World& world) {
    inWater = world.getBlock((int)std::floor(position.x), (int)std::floor(position.y + 0.4f),
                             (int)std::floor(position.z)) == BLOCK_WATER;
    // al salir del agua con impulso (velocidad hacia arriba alta) actua la gravedad
    if (!flying && (!inWater || velocity.y > 6.0f)) {
        velocity.y -= GRAVITY * dt;
        if (velocity.y < -40.0f) velocity.y = -40.0f;
    }

    onGround = false;
    m_blockedSide = false;
    // Un eje a la vez; en pasos cortos para no atravesar bloques
    const float move[3] = { velocity.x * dt, velocity.y * dt, velocity.z * dt };
    const int order[3] = { 1, 0, 2 };
    for (int i = 0; i < 3; ++i) {
        const int axis = order[i];
        const int steps = 1 + (int)(std::fabs(move[axis]) / 0.2f);
        const float d = move[axis] / (float)steps;
        for (int s = 0; s < steps; ++s) {
            Vec3 next = position;
            float& c = axis == 0 ? next.x : (axis == 1 ? next.y : next.z);
            c += d;
            if (!collidesAt(next, world)) { position = next; continue; }
            // Pegarse a la cara contra la que se choco
            const float lo = axis == 1 ? 0.0f : PLAYER_RADIUS;
            const float hi = axis == 1 ? PLAYER_HEIGHT : PLAYER_RADIUS;
            Vec3 snap = position;
            float& sc = axis == 0 ? snap.x : (axis == 1 ? snap.y : snap.z);
            if (d > 0) sc = std::floor(c + hi) - hi - 0.0001f;
            else       sc = std::floor(c - lo) + 1.0f + lo + 0.0001f;
            if (!collidesAt(snap, world)) position = snap;
            if (axis == 1) { if (d < 0) onGround = true; velocity.y = 0; }
            else { m_blockedSide = true; if (axis == 0) velocity.x = 0; else velocity.z = 0; }
            break;
        }
    }

    if (position.y < -20.0f) { position.y = (float)WORLD_HEIGHT; velocity.y = 0; }
}

void Player::hurt(int amount) {
    if (creative || amount <= 0 || health <= 0) return;
    health = std::max(0, health - amount);
    damageTaken += amount;
    m_sinceHurt = 0.0f;
}

void Player::survival(float dt, const World& world) {
    if (creative) return;
    const Vec3 eye = eyePosition();
    const bool under = world.getBlock((int)std::floor(eye.x), (int)std::floor(eye.y), (int)std::floor(eye.z)) == BLOCK_WATER;
    if (under) {
        air = std::max(0.0f, air - dt * 0.75f);
        if (air <= 0.0f && (m_drown += dt) > 1.0f) { m_drown = 0; hurt(2); }
    } else air = std::min(10.0f, air + dt * 4.0f);

    // cactus
    m_prick += dt;
    bool cactus = false;
    AABB box = playerAABB(position);
    for (int y = (int)std::floor(box.min.y - 0.05f); y <= (int)std::floor(box.max.y); ++y)
        for (int z = (int)std::floor(box.min.z - 0.05f); z <= (int)std::floor(box.max.z + 0.05f); ++z)
            for (int x = (int)std::floor(box.min.x - 0.05f); x <= (int)std::floor(box.max.x + 0.05f); ++x)
                if (world.getBlock(x, y, z) == BLOCK_CACTUS) cactus = true;
    if (cactus && m_prick > 0.6f) { m_prick = 0; hurt(1); }

    m_sinceHurt += dt;
    if (m_sinceHurt > 6.0f && health < MAX_HEALTH && (m_regen += dt) > 2.0f) { m_regen = 0; ++health; }
}

void Player::update(float dt, const InputState& input, const World& world) {
    damageTaken = 0;
    handleLook(input);

    // Volar: tecla F o doble Espacio (solo en modo creativo)
    m_lastSpace += dt;
    bool toggle = input.keyPressed('F');
    if (input.keyPressed(VK_SPACE)) {
        if (m_lastSpace < 0.30f) { toggle = true; m_lastSpace = 10.0f; }
        else m_lastSpace = 0.0f;
    }
    if (toggle && creative) {
        flying = !flying;
        velocity.y = 0;
    }

    for (int k = 0; k < HOTBAR; ++k)
        if (input.keyPressed('1' + k)) selected = k;
    if (input.mouseWheel != 0) selected = ((selected - input.mouseWheel) % HOTBAR + HOTBAR) % HOTBAR;

    handleMovement(dt, input, world);
    const float before = position.y;
    applyPhysics(dt, world);

    // Dano por caida
    if (flying || inWater) m_fall = 0.0f;
    else if (position.y < before) m_fall += before - position.y;
    if (onGround) {
        if (m_fall > 4.0f) hurt((int)(m_fall - 3.0f));
        m_fall = 0.0f;
    }
    survival(dt, world);
}

} // namespace vc
