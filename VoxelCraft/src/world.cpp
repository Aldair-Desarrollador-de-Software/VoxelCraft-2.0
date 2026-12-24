#include "world.h"
#include <windows.h>
#include <GL/gl.h>

namespace vc {

static float terrainHeight(float x, float z, unsigned seed) {
    // base rolling hills + detail
    float nx = (x + (float)seed * 0.13f) * 0.015f;
    float nz = (z + (float)seed * 0.27f) * 0.015f;
    float h = fbm2D(nx, nz, 5, 2.1f, 0.52f); // 0..1
    float mountains = fbm2D(nx * 0.7f + 100.0f, nz * 0.7f + 100.0f, 4, 2.0f, 0.5f);
    float val = h * 0.75f + mountains * 0.25f;
    // shape
    val = std::pow(val, 1.25f);
    float height = 8.0f + val * 38.0f;
    return height;
}

static int heightAt(int x, int z, unsigned seed) {
    return clampi((int)std::floor(terrainHeight((float)x, (float)z, seed)), 3, WORLD_HEIGHT - 12);
}

float World::faceLight(int nx, int ny, int nz) const {
    // Simple fake directional lighting by face normal (Minecraft-like)
    if (ny > 0) return 1.00f;      // top
    if (ny < 0) return 0.55f;      // bottom
    if (nx != 0) return 0.78f;     // east/west
    if (nz > 0) return 0.86f;      // south
    if (nz < 0) return 0.68f;      // north
    return 0.8f;
}

void World::reset(unsigned seed) {
    clear();
    m_edits.clear();
    m_seed = seed;
}

void World::freeMesh(Chunk& c) {
    if (c.opaque) glDeleteLists(c.opaque, 1);
    if (c.water) glDeleteLists(c.water, 1);
    c.opaque = c.water = 0;
}

void World::clear() {
    for (auto& it : m_chunks) freeMesh(*it.second);
    m_chunks.clear();
}

World::Chunk* World::find(int cx, int cz) const {
    auto it = m_chunks.find(key(cx, cz));
    return it == m_chunks.end() ? nullptr : it->second.get();
}

World::Chunk& World::ensure(int cx, int cz) {
    std::unique_ptr<Chunk>& slot = m_chunks[key(cx, cz)];
    if (!slot) {
        slot.reset(new Chunk());
        slot->cx = cx;
        slot->cz = cz;
        generateChunk(*slot);
    }
    return *slot;
}

enum Biome { BIOME_MEADOW, BIOME_FOREST, BIOME_PINES, BIOME_DESERT, BIOME_SNOW };

int World::biomeAt(int x, int z, unsigned seed) {
    const float o = (float)(seed % 9973);
    const float temp = fbm2D((x + o) * 0.0045f, (z - o) * 0.0045f, 3);
    const float wet = fbm2D((x - o) * 0.006f + 57.0f, (z + o) * 0.006f + 91.0f, 3);
    if (temp < 0.37f) return BIOME_SNOW;
    if (temp > 0.61f && wet < 0.52f) return BIOME_DESERT;
    if (wet > 0.50f) return temp < 0.47f ? BIOME_PINES : BIOME_FOREST;
    return BIOME_MEADOW;
}

static float noise3(float x, float y, float z) {
    const int iy = (int)std::floor(y);
    const float t = smoothstep(y - (float)iy);
    const float a = valueNoise2D(x + iy * 17.13f, z - iy * 9.71f);
    const float b = valueNoise2D(x + (iy + 1) * 17.13f, z - (iy + 1) * 9.71f);
    return lerp(a, b, t);
}

void World::generateChunk(Chunk& c) const {
    c.blocks.assign(CHUNK_SIZE * CHUNK_SIZE * WORLD_HEIGHT, (u8)BLOCK_AIR);
    const int x0 = c.cx * CHUNK_SIZE, z0 = c.cz * CHUNK_SIZE;
    const unsigned seed = m_seed;
    const int s = (int)(seed % 9973);

    auto put = [&](int x, int y, int z, BlockId b, bool onlyAir) {
        int lx = x - x0, lz = z - z0;
        if (lx < 0 || lx >= CHUNK_SIZE || lz < 0 || lz >= CHUNK_SIZE || !inBounds(y)) return;
        u8& cell = c.blocks[index(lx, y, lz)];
        if (onlyAir && cell != BLOCK_AIR) return;
        cell = (u8)b;
        if (b != BLOCK_AIR && y > c.top) c.top = y;
    };

    for (int z = z0; z < z0 + CHUNK_SIZE; ++z) {
        for (int x = x0; x < x0 + CHUNK_SIZE; ++x) {
            const int h = heightAt(x, z, seed);
            const int biome = biomeAt(x, z, seed);
            const bool beach = h <= SEA_LEVEL + 1;
            for (int y = 0; y <= std::max(h, (int)SEA_LEVEL); ++y) {
                BlockId b;
                if (y == 0) b = BLOCK_BEDROCK;
                else if (y < h - 4) {
                    float n = valueNoise2D((x + s) * 0.17f, (y * 0.35f + z) * 0.17f);
                    b = n < 0.20f ? BLOCK_COBBLE : BLOCK_STONE;
                    if (n > 0.88f && y > 8) b = BLOCK_DIRT;
                } else if (y < h) b = (beach || biome == BIOME_DESERT) ? BLOCK_SAND : BLOCK_DIRT;
                else if (y == h) b = (beach || biome == BIOME_DESERT) ? BLOCK_SAND : (biome == BIOME_SNOW ? BLOCK_SNOW : BLOCK_GRASS);
                else b = BLOCK_WATER;
                // Cuevas: tuneles donde dos ruidos pasan por la mitad a la vez
                if (y > 2 && y < h - 1 && h > SEA_LEVEL + 2) {
                    if (std::fabs(noise3((x + s) * 0.06f, y * 0.11f, z * 0.06f) - 0.5f) < 0.055f &&
                        std::fabs(noise3((x - s) * 0.06f + 40.0f, y * 0.11f, z * 0.06f + 40.0f) - 0.5f) < 0.055f)
                        b = BLOCK_AIR;
                }
                put(x, y, z, b, false);
            }
            // Flores y hierba
            if (h > SEA_LEVEL + 1 && (biome == BIOME_MEADOW || biome == BIOME_FOREST || biome == BIOME_PINES) &&
                c.blocks[index(x - x0, h, z - z0)] == BLOCK_GRASS) {
                const float r = hash2f((float)(x * 5 + s), (float)(z * 11 - s));
                if (r < 0.012f) put(x, h + 1, z, BLOCK_ROSE, true);
                else if (r < 0.028f) put(x, h + 1, z, BLOCK_DAISY, true);
                else if (r < (biome == BIOME_MEADOW ? 0.19f : 0.11f)) put(x, h + 1, z, BLOCK_TALLGRASS, true);
            }
        }
    }

    // Arboles: tambien los que nacen en chunks vecinos y asoman en este
    for (int z = z0 - 2; z < z0 + CHUNK_SIZE + 2; ++z) {
        for (int x = x0 - 2; x < x0 + CHUNK_SIZE + 2; ++x) {
            const float r = hash2f((float)(x + s), (float)(z - s));
            if (r <= 0.955f) continue;
            const int h = heightAt(x, z, seed);
            if (h <= SEA_LEVEL + 1) continue;
            const int biome = biomeAt(x, z, seed);
            const float need[5] = {0.994f, 0.962f, 0.958f, 0.992f, 0.990f};
            if (r <= need[biome]) continue;
            const float r2 = hash2f((float)(x * 3), (float)(z * 7));
            if (biome == BIOME_DESERT) {
                for (int ty = 1; ty <= 2 + (int)(r2 * 2.0f); ++ty) put(x, h + ty, z, BLOCK_CACTUS, false);
            } else if (biome == BIOME_PINES || biome == BIOME_SNOW) {
                const int trunk = 6 + (int)(r2 * 3.0f);
                for (int ty = 1; ty <= trunk; ++ty) put(x, h + ty, z, BLOCK_WOOD, false);
                for (int ly = 2; ly <= trunk + 2; ++ly) {
                    int radius = ly > trunk ? (ly == trunk + 1 ? 1 : 0) : ((trunk - ly) % 2 == 0 ? 2 : 1);
                    for (int lz = -radius; lz <= radius; ++lz)
                        for (int lx = -radius; lx <= radius; ++lx) {
                            if (radius == 2 && std::abs(lx) == 2 && std::abs(lz) == 2) continue;
                            put(x + lx, h + ly, z + lz, BLOCK_PINE, true);
                        }
                }
            } else {
                const bool birch = hash2f((float)(x * 13), (float)(z * 17)) > 0.78f;
                const int trunk = 4 + (int)(r2 * 3.0f);
                for (int ty = 1; ty <= trunk; ++ty) put(x, h + ty, z, birch ? BLOCK_BIRCH : BLOCK_WOOD, false);
                for (int ly = -2; ly <= 2; ++ly)
                    for (int lz = -2; lz <= 2; ++lz)
                        for (int lx = -2; lx <= 2; ++lx) {
                            if (std::abs(lx) + std::abs(ly) + std::abs(lz) > 4) continue;
                            if (lx == 0 && lz == 0 && ly < 1) continue;
                            put(x + lx, h + trunk + ly, z + lz, BLOCK_LEAVES, true);
                        }
            }
        }
    }

    // Cambios hechos por el jugador
    auto edits = m_edits.find(key(c.cx, c.cz));
    if (edits != m_edits.end()) {
        for (const auto& e : edits->second) {
            c.blocks[e.first] = e.second;
            const int y = e.first / (CHUNK_SIZE * CHUNK_SIZE);
            if (e.second != BLOCK_AIR && y > c.top) c.top = y;
        }
    }
}

// Busca tierra firme y despejada cerca del origen
Vec3 World::findSpawn() {
    for (int r = 0; r < 4000; r += 6) {
        const int steps = r == 0 ? 1 : 12;
        for (int i = 0; i < steps; ++i) {
            const float a = i * 6.2831853f / steps;
            const int x = (int)(std::cos(a) * r), z = (int)(std::sin(a) * r);
            const int h = heightAt(x, z, m_seed);
            const int biome = biomeAt(x, z, m_seed);
            if (h <= SEA_LEVEL + 2 || (r < 2000 && biome != BIOME_FOREST && biome != BIOME_MEADOW)) continue;
            ensure(chunkOf(x), chunkOf(z));
            if (getBlock(x, h, z) != BLOCK_GRASS && getBlock(x, h, z) != BLOCK_SNOW) continue;
            if (isSolid(getBlock(x, h + 1, z)) || isSolid(getBlock(x, h + 2, z))) continue;
            return Vec3(x + 0.5f, h + 1.01f, z + 0.5f);
        }
    }
    return Vec3(0.5f, (float)groundHeight(0, 0) + 1.01f, 0.5f);
}

BlockId World::getBlock(int x,int y,int z) const {
    if (!inBounds(y)) return BLOCK_AIR;
    const int cx = chunkOf(x), cz = chunkOf(z);
    const Chunk* c = find(cx, cz);
    if (!c) return BLOCK_AIR;
    return (BlockId)c->blocks[index(x - cx * CHUNK_SIZE, y, z - cz * CHUNK_SIZE)];
}

void World::setBlock(int x,int y,int z, BlockId id) {
    if (!inBounds(y)) return;
    const int cx = chunkOf(x), cz = chunkOf(z);
    Chunk& c = ensure(cx, cz);
    const int i = index(x - cx * CHUNK_SIZE, y, z - cz * CHUNK_SIZE);
    c.blocks[i] = (u8)id;
    m_edits[key(cx, cz)][i] = (u8)id;
    if (id != BLOCK_AIR && y > c.top) c.top = y;
    // Se rehace este chunk y los vecinos que tocan el bloque (tambien en diagonal)
    for (int dz = -1; dz <= 1; ++dz)
        for (int dx = -1; dx <= 1; ++dx)
            if (Chunk* n = find(chunkOf(x + dx), chunkOf(z + dz))) n->dirty = true;
}

int World::groundHeight(int x, int z) {
    ensure(chunkOf(x), chunkOf(z));
    for (int y = WORLD_HEIGHT - 1; y >= 0; --y)
        if (isSolid(getBlock(x, y, z))) return y;
    return 1;
}

void World::appendFace(std::vector<Vertex>& buf, const Vec3* p, float u0,float v0,float u1,float v1, const float light[4],
                       const Vec3& n, const float mat[4]) const {
    const float u[4] = {u0, u1, u1, u0}, v[4] = {v1, v1, v0, v0};
    static const int a[6] = {0,1,2, 0,2,3};
    static const int b[6] = {1,2,3, 1,3,0};
    const int* order = (light[0] + light[2] >= light[1] + light[3]) ? a : b;
    for (int i = 0; i < 6; ++i) {
        const int k = order[i];
        buf.push_back({p[k].x, p[k].y, p[k].z, u[k], v[k], mat[k], light[k], light[k], light[k], n.x, n.y, n.z});
    }
}

unsigned int World::compile(const std::vector<Vertex>& verts) {
    if (verts.empty()) return 0;
    unsigned int list = glGenLists(1);
    const unsigned char* base = reinterpret_cast<const unsigned char*>(verts.data());
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertex), base);
    glTexCoordPointer(3, GL_FLOAT, sizeof(Vertex), base + sizeof(float)*3);
    glColorPointer(3, GL_FLOAT, sizeof(Vertex), base + sizeof(float)*6);
    glNormalPointer(GL_FLOAT, sizeof(Vertex), base + sizeof(float)*9);
    glNewList(list, GL_COMPILE);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
    glEndList();
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    return list;
}

void World::buildMesh(Chunk& c, const TextureAtlas& atlas) {
    static const int dirs[6][3] = { {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1} };
    static const int corners[6][4][3] = {
        { {1,0,1}, {1,0,0}, {1,1,0}, {1,1,1} }, // +X
        { {0,0,0}, {0,0,1}, {0,1,1}, {0,1,0} }, // -X
        { {0,1,1}, {1,1,1}, {1,1,0}, {0,1,0} }, // +Y
        { {0,0,0}, {1,0,0}, {1,0,1}, {0,0,1} }, // -Y
        { {0,0,1}, {1,0,1}, {1,1,1}, {0,1,1} }, // +Z
        { {1,0,0}, {0,0,0}, {0,1,0}, {1,1,0} }, // -Z
    };

    // Se recuerdan los 9 chunks para no buscarlos en cada bloque
    const Chunk* around[3][3];
    for (int dz = 0; dz < 3; ++dz)
        for (int dx = 0; dx < 3; ++dx) around[dz][dx] = find(c.cx + dx - 1, c.cz + dz - 1);
    const int x0 = c.cx * CHUNK_SIZE, z0 = c.cz * CHUNK_SIZE;
    auto block = [&](int lx, int y, int lz) -> BlockId {
        if (!inBounds(y)) return BLOCK_AIR;
        const int ix = (lx + CHUNK_SIZE) / CHUNK_SIZE, iz = (lz + CHUNK_SIZE) / CHUNK_SIZE;
        const Chunk* n = around[iz][ix];
        if (!n) return BLOCK_AIR;
        return (BlockId)n->blocks[index((lx + CHUNK_SIZE) % CHUNK_SIZE, y, (lz + CHUNK_SIZE) % CHUNK_SIZE)];
    };
    auto opaqueAt = [&](const int* p) {
        BlockId b = block(p[0], p[1], p[2]);
        return (b != BLOCK_AIR && !isTransparent(b)) ? 1 : 0;
    };

    std::vector<Vertex> solid, water;
    solid.reserve(8192);
    // altura del techo de cada columna (para oscurecer cuevas)
    int roof[CHUNK_SIZE + 2][CHUNK_SIZE + 2];
    for (int lz = -1; lz <= CHUNK_SIZE; ++lz)
        for (int lx = -1; lx <= CHUNK_SIZE; ++lx) {
            int y = WORLD_HEIGHT - 1;
            while (y > 0) {
                const BlockId b = block(lx, y, lz);
                if (b != BLOCK_AIR && !isTransparent(b)) break;
                --y;
            }
            roof[lz + 1][lx + 1] = y;
        }
    for (int lz = 0; lz < CHUNK_SIZE; ++lz) {
        for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
            for (int y = 0; y <= c.top; ++y) {
                const BlockId id = block(lx, y, lz);
                if (id == BLOCK_AIR) continue;
                const BlockFaceTiles tiles = tilesForBlock(id);
                const bool isWater = id == BLOCK_WATER;
                const bool lowered = isWater && block(lx, y + 1, lz) != BLOCK_WATER;
                const float m = isWater ? 4.0f : (id == BLOCK_LAMP ? 3.0f : ((id == BLOCK_LEAVES || id == BLOCK_PINE) ? 1.0f : 0.0f));

                if (isPlant(id)) {   // dos planos cruzados, visibles por ambos lados
                    float u0,v0,u1,v1;
                    atlas.uvRect(tiles.side, u0,v0,u1,v1);
                    const float x = (float)(x0 + lx), z = (float)(z0 + lz), e = 0.15f;
                    const float light[4] = {0.85f, 0.85f, 1.0f, 1.0f}, sway[4] = {0, 0, 2, 2};
                    for (int q = 0; q < 2; ++q) {
                        Vec3 a(x + e, (float)y, z + (q ? 1 - e : e)), b(x + 1 - e, (float)y, z + (q ? e : 1 - e));
                        Vec3 front[4] = {a, b, b + Vec3(0, 0.9f, 0), a + Vec3(0, 0.9f, 0)};
                        Vec3 back[4] = {b, a, a + Vec3(0, 0.9f, 0), b + Vec3(0, 0.9f, 0)};
                        appendFace(solid, front, u0,v0,u1,v1, light, Vec3(0,1,0), sway);
                        appendFace(solid, back, u0,v0,u1,v1, light, Vec3(0,1,0), sway);
                    }
                    continue;
                }

                for (int f = 0; f < 6; ++f) {
                    const int* n = dirs[f];
                    const int adj[3] = { lx + n[0], y + n[1], lz + n[2] };
                    if (adj[1] < 0) continue;
                    const BlockId nb = block(adj[0], adj[1], adj[2]);
                    const bool draw = isWater ? (nb == BLOCK_AIR || nb == BLOCK_LEAVES)
                                              : (nb == BLOCK_AIR || (isTransparent(nb) && !(id == BLOCK_GLASS && nb == BLOCK_GLASS)));
                    if (!draw) continue;

                    Vec3 p[4];
                    float light[4];
                    for (int k = 0; k < 4; ++k) {
                        const int* co = corners[f][k];
                        float py = (float)(y + co[1]);
                        if (lowered && co[1] == 1) py -= 0.12f;
                        p[k] = Vec3((float)(x0 + lx + co[0]), py, (float)(z0 + lz + co[2]));

                        // Oclusion ambiental: dos vecinos laterales y la esquina
                        const int axisA = n[0] ? 1 : 0, axisB = n[2] ? 1 : 2;
                        const int offA = co[axisA] ? 1 : -1, offB = co[axisB] ? 1 : -1;
                        int s1[3] = {adj[0],adj[1],adj[2]}, s2[3] = {adj[0],adj[1],adj[2]}, d[3] = {adj[0],adj[1],adj[2]};
                        s1[axisA] += offA;
                        s2[axisB] += offB;
                        d[axisA] += offA;
                        d[axisB] += offB;
                        const int a = opaqueAt(s1), b = opaqueAt(s2);
                        const int ao = (a && b) ? 3 : a + b + opaqueAt(d);
                        const int depth = roof[adj[2] + 1][adj[0] + 1] - adj[1];
                        const float sky = id == BLOCK_LAMP ? 1.0f : clampf(1.0f - depth * 0.10f, 0.22f, 1.0f);
                        light[k] = faceLight(n[0],n[1],n[2]) * (isWater ? 1.0f : (1.0f - 0.17f * ao) * sky);
                    }

                    const int tile = f == 2 ? tiles.top : (f == 3 ? tiles.bottom : tiles.side);
                    float u0,v0,u1,v1;
                    atlas.uvRect(tile, u0,v0,u1,v1);
                    const float mats[4] = {m, m, m, m};
                    appendFace(isWater ? water : solid, p, u0,v0,u1,v1, light, Vec3((float)n[0],(float)n[1],(float)n[2]), mats);
                }
            }
        }
    }

    freeMesh(c);
    c.opaque = compile(solid);
    c.water = compile(water);
    c.built = true;
    c.dirty = false;
}

void World::update(float px, float pz, const TextureAtlas& atlas, double budgetSeconds) {
    const double start = nowSeconds();
    const int pcx = chunkOf((int)std::floor(px)), pcz = chunkOf((int)std::floor(pz));

    // Lo que rodea al jugador debe existir ya (colisiones)
    for (int dz = -1; dz <= 1; ++dz)
        for (int dx = -1; dx <= 1; ++dx) ensure(pcx + dx, pcz + dz);

    // Cambios del jugador: se redibujan de inmediato
    for (auto& it : m_chunks)
        if (it.second->built && it.second->dirty) buildMesh(*it.second, atlas);

    // Chunks nuevos, del mas cercano al mas lejano
    std::vector<std::pair<int, int>> order;
    for (int dz = -m_radius; dz <= m_radius; ++dz)
        for (int dx = -m_radius; dx <= m_radius; ++dx)
            if (dx*dx + dz*dz <= m_radius * m_radius) order.push_back(std::make_pair(dx, dz));
    std::sort(order.begin(), order.end(), [](const std::pair<int,int>& a, const std::pair<int,int>& b) {
        return a.first*a.first + a.second*a.second < b.first*b.first + b.second*b.second;
    });
    for (const auto& o : order) {
        const int cx = pcx + o.first, cz = pcz + o.second;
        Chunk* c = find(cx, cz);
        if (c && c->built) continue;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) ensure(cx + dx, cz + dz);
        buildMesh(*find(cx, cz), atlas);
        if (nowSeconds() - start > budgetSeconds) break;
    }

    // Se descarta lo lejano para no llenar la memoria
    const int limit = m_radius + 3;
    for (auto it = m_chunks.begin(); it != m_chunks.end();) {
        if (std::abs(it->second->cx - pcx) > limit || std::abs(it->second->cz - pcz) > limit) {
            freeMesh(*it->second);
            it = m_chunks.erase(it);
        } else ++it;
    }
}

void World::render(const Vec3& eye, const Vec3& forward, bool water) const {
    const float reach = (float)((m_radius + 1) * CHUNK_SIZE);
    for (const auto& it : m_chunks) {
        const Chunk& c = *it.second;
        const unsigned int list = water ? c.water : c.opaque;
        if (!list) continue;
        const float dx = (c.cx + 0.5f) * CHUNK_SIZE - eye.x, dz = (c.cz + 0.5f) * CHUNK_SIZE - eye.z;
        if (dx*dx + dz*dz > reach * reach) continue;
        // chunks totalmente a la espalda (margen amplio; no aplica si se mira muy abajo o arriba)
        if (std::fabs(forward.y) < 0.6f && dx * forward.x + dz * forward.z < -40.0f) continue;
        glCallList(list);
    }
}

void World::renderShadowCasters(const Vec3& center, float range) const {
    for (const auto& it : m_chunks) {
        const Chunk& c = *it.second;
        if (!c.opaque) continue;
        const float dx = (c.cx + 0.5f) * CHUNK_SIZE - center.x, dz = (c.cz + 0.5f) * CHUNK_SIZE - center.z;
        if (std::fabs(dx) > range + CHUNK_SIZE || std::fabs(dz) > range + CHUNK_SIZE) continue;
        glCallList(c.opaque);
    }
}

void World::renderOpaque(const Vec3& eye, const Vec3& forward) const { render(eye, forward, false); }

void World::renderWater(const Vec3& eye, const Vec3& forward) const {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    render(eye, forward, true);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

BlockHit World::raycast(const Vec3& origin, const Vec3& dir, float maxDist) const {
    // DDA voxel traversal (Amanatides & Woo)
    BlockHit hit;
    Vec3 p = origin;
    int x = (int)std::floor(p.x);
    int y = (int)std::floor(p.y);
    int z = (int)std::floor(p.z);

    int stepX = (dir.x > 0) ? 1 : (dir.x < 0 ? -1 : 0);
    int stepY = (dir.y > 0) ? 1 : (dir.y < 0 ? -1 : 0);
    int stepZ = (dir.z > 0) ? 1 : (dir.z < 0 ? -1 : 0);

    auto intBound = [](float s, float ds) -> float {
        // s is position component, ds is direction component
        if (ds > 0) return (std::floor(s + 1.0f) - s) / ds;
        if (ds < 0) return (s - std::floor(s)) / (-ds);
        return 1e30f;
    };

    float tMaxX = intBound(p.x, dir.x);
    float tMaxY = intBound(p.y, dir.y);
    float tMaxZ = intBound(p.z, dir.z);

    float tDeltaX = (stepX == 0) ? 1e30f : std::abs(1.0f / dir.x);
    float tDeltaY = (stepY == 0) ? 1e30f : std::abs(1.0f / dir.y);
    float tDeltaZ = (stepZ == 0) ? 1e30f : std::abs(1.0f / dir.z);

    int nx=0, ny=0, nz=0;
    float t = 0.0f;

    // allow starting inside a block
    for (int i = 0; i < 512; ++i) {
        if (inBounds(y)) {
            BlockId b = getBlock(x,y,z);
            if (b != BLOCK_AIR && b != BLOCK_WATER) {
                hit.hit = true;
                hit.x = x; hit.y = y; hit.z = z;
                hit.nx = nx; hit.ny = ny; hit.nz = nz;
                hit.distance = t;
                hit.block = b;
                return hit;
            }
        } else {
            // If we go far above/below world, keep traversing a bit but allow exit
            if (y < -10 || y > WORLD_HEIGHT + 10) break;
        }

        if (t > maxDist) break;

        if (tMaxX < tMaxY) {
            if (tMaxX < tMaxZ) {
                x += stepX; t = tMaxX; tMaxX += tDeltaX; nx = -stepX; ny = 0; nz = 0;
            } else {
                z += stepZ; t = tMaxZ; tMaxZ += tDeltaZ; nx = 0; ny = 0; nz = -stepZ;
            }
        } else {
            if (tMaxY < tMaxZ) {
                y += stepY; t = tMaxY; tMaxY += tDeltaY; nx = 0; ny = -stepY; nz = 0;
            } else {
                z += stepZ; t = tMaxZ; tMaxZ += tDeltaZ; nx = 0; ny = 0; nz = -stepZ;
            }
        }
    }
    return hit;
}

// Archivo: encabezado, semilla, posicion y la lista de bloques cambiados
bool World::saveToFile(const std::string& path, const Vec3& pos) const {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    auto w32 = [&](u32 v) { out.write((const char*)&v, sizeof(v)); };
    w32(SAVE_MAGIC);
    w32(SAVE_VERSION);
    w32(m_seed);
    out.write((const char*)&pos, sizeof(pos));
    w32((u32)m_edits.size());
    for (const auto& chunk : m_edits) {
        out.write((const char*)&chunk.first, sizeof(chunk.first));
        w32((u32)chunk.second.size());
        for (const auto& e : chunk.second) {
            w32((u32)e.first);
            out.put((char)e.second);
        }
    }
    return out.good();
}

bool World::loadFromFile(const std::string& path, Vec3& pos) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    auto r32 = [&]() { u32 v = 0; in.read((char*)&v, sizeof(v)); return v; };
    if (r32() != SAVE_MAGIC || r32() != SAVE_VERSION) return false;
    const u32 seed = r32();
    Vec3 p;
    in.read((char*)&p, sizeof(p));
    std::unordered_map<Key, std::unordered_map<int, u8>> edits;
    const u32 chunks = r32();
    for (u32 i = 0; i < chunks && in; ++i) {
        Key k = 0;
        in.read((char*)&k, sizeof(k));
        const u32 n = r32();
        for (u32 j = 0; j < n && in; ++j) {
            const u32 idx = r32();
            const int id = in.get();
            if (idx >= (u32)(CHUNK_SIZE * CHUNK_SIZE * WORLD_HEIGHT) || id < 0 || id >= BLOCK_COUNT) return false;
            edits[k][(int)idx] = (u8)id;
        }
    }
    if (!in) return false;
    clear();
    m_seed = seed;
    m_edits.swap(edits);
    pos = p;
    return true;
}

} // namespace vc
