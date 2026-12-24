#pragma once
#include "common.h"
#include "math3d.h"
#include "texture.h"
#include <memory>
#include <unordered_map>

namespace vc {

struct BlockHit {
    bool hit = false;
    int x=0,y=0,z=0;      // block hit
    int nx=0,ny=0,nz=0;   // normal of face hit (placement side)
    float distance = 0.0f;
    BlockId block = BLOCK_AIR;
};

// Mundo sin limites horizontales: los chunks se generan alrededor del jugador
// y se descartan al alejarse. Solo se recuerdan los bloques que el jugador cambia.
class World {
public:
    void reset(unsigned seed);
    void clear();   // libera chunks y mallas (requiere contexto OpenGL)

    bool inBounds(int y) const { return y >= 0 && y < WORLD_HEIGHT; }
    BlockId getBlock(int x,int y,int z) const;
    void setBlock(int x,int y,int z, BlockId id);
    int groundHeight(int x, int z);

    // Genera y arma chunks cercanos sin pasarse del tiempo indicado
    void update(float px, float pz, const TextureAtlas& atlas, double budgetSeconds);
    void renderOpaque(const Vec3& eye, const Vec3& forward) const;
    void renderWater(const Vec3& eye, const Vec3& forward) const;

    BlockHit raycast(const Vec3& origin, const Vec3& dir, float maxDist) const;

    bool saveToFile(const std::string& path, const Vec3& playerPos) const;
    bool loadFromFile(const std::string& path, Vec3& playerPos);
    unsigned seed() const { return m_seed; }
    Vec3 findSpawn();
    bool isLoaded(int x, int z) const { return find(chunkOf(x), chunkOf(z)) != nullptr; }
    void renderShadowCasters(const Vec3& center, float range) const;

    int viewRadius() const { return m_radius; }
    void setViewRadius(int r) { m_radius = clampi(r, MIN_VIEW_CHUNKS, MAX_VIEW_CHUNKS); }
    int loadedChunks() const { return (int)m_chunks.size(); }

private:
    struct Vertex {
        float x,y,z;
        float u,v,mat;        // mat: 0 solido, 1 hojas, 2 planta, 3 luz, 4 agua
        float r,g,b;
        float nx,ny,nz;
    };

    struct Chunk {
        int cx = 0, cz = 0;
        int top = 0;                 // altura maxima con bloques
        std::vector<u8> blocks;
        unsigned int opaque = 0, water = 0;   // display lists
        bool built = false, dirty = true;
    };

    typedef long long Key;
    static Key key(int cx, int cz) { return ((Key)cx << 32) ^ (Key)(u32)cz; }
    static int chunkOf(int v) { return v >= 0 ? v / CHUNK_SIZE : -((-v - 1) / CHUNK_SIZE) - 1; }
    static int index(int lx,int y,int lz) { return (y * CHUNK_SIZE + lz) * CHUNK_SIZE + lx; }

    Chunk* find(int cx, int cz) const;
    Chunk& ensure(int cx, int cz);
    void generateChunk(Chunk& c) const;
    static int biomeAt(int x, int z, unsigned seed);
    void buildMesh(Chunk& c, const TextureAtlas& atlas);
    void freeMesh(Chunk& c);
    static unsigned int compile(const std::vector<Vertex>& verts);
    void render(const Vec3& eye, const Vec3& forward, bool water) const;
    void appendFace(std::vector<Vertex>& buf, const Vec3* p, float u0,float v0,float u1,float v1, const float light[4],
                    const Vec3& normal, const float mat[4]) const;
    float faceLight(int nx, int ny, int nz) const;

    std::unordered_map<Key, std::unique_ptr<Chunk>> m_chunks;
    // cambios del jugador: chunk -> (indice dentro del chunk -> bloque)
    std::unordered_map<Key, std::unordered_map<int, u8>> m_edits;
    unsigned m_seed = 1337;
    int m_radius = DEFAULT_VIEW_CHUNKS;
};

} // namespace vc
