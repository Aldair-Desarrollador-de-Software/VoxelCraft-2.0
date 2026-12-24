#include "texture.h"
#include "math3d.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>

namespace vc {

static inline unsigned char clampu8(int v){ return (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

static void putPixel(std::vector<unsigned char>& img, int w, int h, int x, int y,
                     unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    int i = (y * w + x) * 4;
    img[i+0] = r; img[i+1] = g; img[i+2] = b; img[i+3] = a;
}

static int hash32(int x) {
    unsigned int n = (unsigned int)x;
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n = n ^ (n >> 4);
    n *= 0x27d4eb2du;
    n = n ^ (n >> 15);
    return (int)n;
}

static int tileRand(int x, int y, int seed) {
    return hash32((int)((unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)seed * 1442695041u));
}

// ---- Texturas propias de VoxelCraft (generadas por codigo, 16x16) ----

struct Rgb { int r, g, b; };

struct Tile {
    std::vector<unsigned char>& img;
    int atlasW, ox, oy;
    void set(int x, int y, Rgb c, int d = 0, int a = 255) {
        putPixel(img, atlasW, atlasW, ox + (x & 15), oy + (y & 15),
                 clampu8(c.r + d), clampu8(c.g + d), clampu8(c.b + d), (unsigned char)a);
    }
};

static int rnd(int x, int y, int seed, int n) { return (int)((unsigned)tileRand(x, y, seed) % (unsigned)n); }

// Ruido en manchas suaves que se repite sin costuras
static float blotch(int x, int y, int seed, int cell) {
    int n = 16 / cell;
    int x0 = x / cell, y0 = y / cell;
    float tx = smoothstep((float)(x % cell) / cell), ty = smoothstep((float)(y % cell) / cell);
    auto v = [&](int i, int j) { return rnd(i % n, j % n, seed, 1000) / 999.0f; };
    return lerp(lerp(v(x0,y0), v(x0+1,y0), tx), lerp(v(x0,y0+1), v(x0+1,y0+1), tx), ty);
}

static Rgb tone(const Rgb* pal, int n, int x, int y, int seed) {
    float v = blotch(x, y, seed, 4) * 0.55f + rnd(x, y, seed + 1, 1000) / 999.0f * 0.45f;
    return pal[clampi((int)(v * n), 0, n - 1)];
}

static void ground(Tile t, const Rgb* pal, int n, int seed) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) t.set(x, y, tone(pal, n, x, y, seed));
}

static const Rgb GRASS[5] = {{62,128,48},{78,148,52},{94,164,56},{112,178,62},{136,194,72}};
static const Rgb SOIL[5]  = {{92,58,40},{110,70,46},{128,84,54},{143,96,62},{158,110,72}};
static const Rgb ROCK[4]  = {{104,108,118},{118,122,130},{130,134,141},{142,145,150}};

static void drawGrassTop(Tile t) {
    ground(t, GRASS, 5, 11);
    for (int i = 0; i < 9; ++i) {               // brotes: punto claro con sombra debajo
        int x = rnd(i, 1, 12, 16), y = rnd(i, 2, 13, 15);
        t.set(x, y, {164,212,86}); t.set(x, y + 1, {60,122,44});
    }
}
static void drawDirt(Tile t) {
    ground(t, SOIL, 5, 21);
    for (int i = 0; i < 6; ++i) {               // piedrecitas
        int x = rnd(i, 3, 22, 15), y = rnd(i, 4, 23, 15);
        t.set(x, y, {176,150,124}); t.set(x + 1, y, {156,130,108}); t.set(x, y + 1, {80,50,34});
    }
}
static void drawGrassSide(Tile t) {
    drawDirt(t);
    for (int x = 0; x < 16; ++x) {
        int h = 3 + rnd(x / 2, 0, 31, 3) + rnd(x, 1, 32, 2);
        for (int y = 0; y < h; ++y) t.set(x, y, tone(GRASS, 5, x, y, 11));
        t.set(x, h, {70,46,32});
    }
}
static void drawStone(Tile t) {
    ground(t, ROCK, 4, 41);
    for (int i = 0; i < 5; ++i) {               // vetas horizontales
        int x = rnd(i, 5, 42, 16), y = (i * 3 + rnd(i, 6, 43, 3)) % 16, len = 3 + rnd(i, 7, 44, 4);
        for (int k = 0; k < len; ++k) { t.set(x + k, y, {86,90,102}); t.set(x + k, y + 1, {158,162,166}); }
    }
}
static void drawSand(Tile t) {
    static const Rgb pal[4] = {{214,192,134},{224,204,148},{232,214,160},{240,224,174}};
    ground(t, pal, 4, 51);
    for (int y = 2; y < 16; y += 5)             // ondas
        for (int x = 0; x < 16; ++x) {
            int yy = y + ((x / 4) % 2);
            if (rnd(x, y, 52, 4) != 0) t.set(x, yy, {202,178,122});
        }
}
static void drawWater(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            float w = std::sin((x + 2.0f * std::sin(y * 0.785f)) * 0.785f + y * 0.393f);
            Rgb c = w > 0.75f ? Rgb{92,170,214} : (w > 0.1f ? Rgb{46,128,196} : Rgb{34,104,178});
            t.set(x, y, c, 0, 165);
        }
}
static void drawWoodSide(Tile t) {
    for (int x = 0; x < 16; ++x) {
        int shade = rnd(x, 0, 61, 3);
        for (int y = 0; y < 16; ++y) {
            Rgb c = shade == 0 ? Rgb{84,58,38} : (shade == 1 ? Rgb{104,74,48} : Rgb{122,89,58});
            if (rnd(x, y / 3, 62, 6) == 0) c = {66,44,30};
            t.set(x, y, c, rnd(x, y, 63, 9) - 4);
        }
    }
}
static void drawWoodTop(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            int d = std::max(std::abs(2 * x - 15), std::abs(2 * y - 15)) / 2;
            Rgb c = d >= 6 ? Rgb{96,68,44} : ((d % 2) ? Rgb{196,156,104} : Rgb{170,130,84});
            t.set(x, y, c, rnd(x, y, 71, 11) - 5);
        }
}
static void drawLeaves(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) t.set(x, y, {36,86,40}, rnd(x, y, 81, 11) - 5);
    for (int i = 0; i < 26; ++i) {              // hojas sueltas en diagonal
        int x = rnd(i, 8, 82, 16), y = rnd(i, 9, 83, 16);
        Rgb c = i % 3 == 0 ? Rgb{112,170,60} : Rgb{68,132,48};
        t.set(x, y, c); t.set(x + 1, y, c); t.set(x + 1, y + 1, c, -18);
    }
    for (int i = 0; i < 18; ++i)                // huecos
        t.set(rnd(i, 10, 84, 16), rnd(i, 11, 85, 16), {36,86,40}, 0, 0);
}
static void drawBrick(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            int row = y / 4, bx = (x + (row % 2) * 4) % 16;
            if (y % 4 == 3 || bx % 8 == 7) { t.set(x, y, {188,176,160}, rnd(x, y, 91, 13) - 6); continue; }
            int id = row * 4 + ((x + (row % 2) * 4) % 16) / 8;
            int v = rnd(id, 0, 92, 29) - 14;
            int edge = y % 4 == 0 ? 16 : (y % 4 == 2 ? -12 : 0);
            t.set(x, y, {166,82,60}, v + edge + rnd(x, y, 93, 9) - 4);
        }
}
static void drawPlank(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            int p = y / 4;
            int d = rnd(p, 0, 101, 21) - 10 + rnd(x / 3 + p * 7, y, 102, 17) - 8;
            t.set(x, y, {180,134,82}, d);
            if (y % 4 == 3) t.set(x, y, {112,78,48});
            if (x == (p * 5 + 3) % 16 && y % 4 != 3) t.set(x, y, {126,90,56});
        }
}
static void drawCobble(Tile t) {
    // celdas de Voronoi que se repiten: cada celda es una piedra
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            float d1 = 1e9f, d2 = 1e9f; int id = 0, sx = 0, sy = 0;
            for (int i = 0; i < 9; ++i) {
                int px = (i % 3) * 5 + rnd(i, 12, 111, 5), py = (i / 3) * 5 + rnd(i, 13, 112, 5);
                int dx = ((x - px + 24) % 16) - 8, dy = ((y - py + 24) % 16) - 8;
                float d = std::sqrt((float)(dx*dx + dy*dy));
                if (d < d1) { d2 = d1; d1 = d; id = i; sx = dx; sy = dy; }
                else if (d < d2) d2 = d;
            }
            if (d2 - d1 < 0.9f) t.set(x, y, {68,70,80});
            else t.set(x, y, {128,130,138}, rnd(id, 0, 113, 31) - 15 - (sx + sy) * 5);
        }
}
static void drawBedrock(Tile t) {
    static const Rgb pal[4] = {{34,32,42},{58,56,68},{82,80,92},{116,112,124}};
    ground(t, pal, 4, 121);
}

static void drawSnowTop(Tile t) {
    static const Rgb pal[3] = {{226,234,246},{238,244,252},{250,252,255}};
    ground(t, pal, 3, 131);
}
static void drawSnowSide(Tile t) {
    drawDirt(t);
    for (int x = 0; x < 16; ++x) {
        int h = 4 + rnd(x / 2, 0, 132, 3);
        for (int y = 0; y < h; ++y) t.set(x, y, {240,245,253}, rnd(x, y, 133, 9) - 4);
        t.set(x, h, {190,200,222});
    }
}
static void drawGlass(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            bool frame = x == 0 || y == 0 || x == 15 || y == 15;
            bool shine = (x + y == 7 || x + y == 9) && x > 1 && y > 1;
            t.set(x, y, shine ? Rgb{255,255,255} : Rgb{196,224,236}, 0, (frame || shine) ? 255 : 0);
        }
}
static void drawBirchSide(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) t.set(x, y, {216,214,202}, rnd(x, y / 2, 141, 17) - 8);
    for (int i = 0; i < 11; ++i) {
        int x = rnd(i, 14, 142, 16), y = (i * 3 + rnd(i, 15, 143, 3)) % 16;
        for (int k = 0; k < 2 + rnd(i, 16, 144, 3); ++k) t.set(x + k, y, {66,62,58});
    }
}
static void drawPine(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) t.set(x, y, {26,66,52}, rnd(x, y, 151, 11) - 5);
    for (int i = 0; i < 30; ++i) {              // agujas
        int x = rnd(i, 17, 152, 16), y = rnd(i, 18, 153, 16);
        t.set(x, y, {62,120,80}); t.set(x + 1, y + 1, {50,102,72}); t.set(x - 1, y + 1, {50,102,72});
    }
    for (int i = 0; i < 16; ++i) t.set(rnd(i, 19, 154, 16), rnd(i, 20, 155, 16), {26,66,52}, 0, 0);
}
static void drawCactusSide(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            t.set(x, y, (x % 4 == 1) ? Rgb{96,160,70} : Rgb{60,122,52}, rnd(x, y, 161, 9) - 4);
            if (x % 4 == 3 && (y + x) % 5 == 0) t.set(x, y, {230,226,170});
        }
}
static void drawCactusTop(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            int d = std::max(std::abs(2 * x - 15), std::abs(2 * y - 15)) / 2;
            t.set(x, y, d >= 6 ? Rgb{56,112,48} : Rgb{112,170,82}, rnd(x, y, 162, 11) - 5);
        }
}
static void clearTile(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) t.set(x, y, {90,150,60}, 0, 0);
}
static void flower(Tile t, Rgb petal, Rgb heart) {
    clearTile(t);
    for (int y = 8; y < 16; ++y) t.set(7, y, {60,130,46});
    t.set(6, 12, {80,156,54}); t.set(5, 11, {80,156,54}); t.set(8, 13, {80,156,54}); t.set(9, 12, {80,156,54});
    for (int y = 3; y <= 8; ++y)
        for (int x = 4; x <= 10; ++x)
            if (std::abs(x - 7) + std::abs(y - 5) <= 3) t.set(x, y, petal, rnd(x, y, 171, 25) - 12);
    t.set(7, 5, heart); t.set(7, 6, heart); t.set(6, 5, heart);
}
static void drawRose(Tile t) { flower(t, {214,52,70}, {250,200,70}); }
static void drawDaisy(Tile t) { flower(t, {250,246,230}, {240,180,40}); }
static void drawTallGrass(Tile t) {
    clearTile(t);
    for (int i = 0; i < 9; ++i) {
        int x = 1 + i * 14 / 8, h = 6 + rnd(i, 21, 172, 8), lean = rnd(i, 22, 173, 3) - 1;
        for (int k = 0; k < h; ++k) t.set(clampi(x + lean * k / 5, 0, 15), 15 - k, k > h - 3 ? Rgb{150,200,76} : Rgb{86,148,52});
    }
}
static void drawLamp(Tile t) {
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            bool frame = x == 0 || y == 0 || x == 15 || y == 15 || x == 7 || y == 7;
            int d = std::abs(x % 8 - 3) + std::abs(y % 8 - 3);
            t.set(x, y, frame ? Rgb{96,70,40} : Rgb{255, 232 - d * 9, 150 - d * 14});
        }
}

bool TextureAtlas::build() {
    m_atlasSize = m_tileSize * m_tilesPerRow;
    std::vector<unsigned char> img(m_atlasSize * m_atlasSize * 4, 255);

    // Tile indices (x + y*tilesPerRow)
    // 0 grass_top, 1 dirt, 2 grass_side, 3 stone, 4 sand, 5 water, 6 wood_side, 7 wood_top, 8 leaves, 9 brick, 10 plank, 11 cobble, 12 bedrock
    typedef void (*Draw)(Tile);
    const Draw draws[25] = { drawGrassTop, drawDirt, drawGrassSide, drawStone, drawSand, drawWater,
                             drawWoodSide, drawWoodTop, drawLeaves, drawBrick, drawPlank, drawCobble, drawBedrock,
                             drawSnowTop, drawSnowSide, drawGlass, drawBirchSide, drawWoodTop, drawPine,
                             drawCactusSide, drawCactusTop, drawRose, drawDaisy, drawTallGrass, drawLamp };
    for (int i = 0; i < 25; ++i)
        draws[i](Tile{img, m_atlasSize, (i % m_tilesPerRow) * m_tileSize, (i / m_tilesPerRow) * m_tileSize});

    glGenTextures(1, &m_texId);
    glBindTexture(GL_TEXTURE_2D, m_texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, 0x813D /* GL_TEXTURE_MAX_LEVEL */, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_atlasSize, m_atlasSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.data());

    // Mipmaps (evitan el parpadeo y las rayas a lo lejos). Cada tile mide 16 px,
    // asi que hasta el nivel 4 nunca se mezclan tiles vecinos.
    std::vector<unsigned char> prev = img;
    int size = m_atlasSize;
    for (int level = 1; level <= 4; ++level) {
        int half = size / 2;
        std::vector<unsigned char> next(half * half * 4);
        for (int y = 0; y < half; ++y)
            for (int x = 0; x < half; ++x) {
                int sum[3] = {0,0,0}, alpha = 0, weight = 0;
                for (int k = 0; k < 4; ++k) {
                    const unsigned char* p = &prev[((y*2 + k/2) * size + x*2 + k%2) * 4];
                    for (int c = 0; c < 3; ++c) sum[c] += p[c] * p[3];
                    weight += p[3];
                    alpha += p[3];
                }
                unsigned char* q = &next[(y * half + x) * 4];
                for (int c = 0; c < 3; ++c) q[c] = (unsigned char)(weight ? sum[c] / weight : 0);
                q[3] = (unsigned char)(alpha / 4);
            }
        glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA, half, half, 0, GL_RGBA, GL_UNSIGNED_BYTE, next.data());
        prev.swap(next);
        size = half;
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    return m_texId != 0;
}

void TextureAtlas::bind() const { glBindTexture(GL_TEXTURE_2D, m_texId); }
void TextureAtlas::unbind() const { glBindTexture(GL_TEXTURE_2D, 0); }

void TextureAtlas::uvRect(int tileIndex, float& u0, float& v0, float& u1, float& v1) const {
    if (tileIndex < 0) tileIndex = 0;
    int tx = tileIndex % m_tilesPerRow;
    int ty = tileIndex / m_tilesPerRow;
    float pad = 0.05f / (float)m_atlasSize; // margen minimo contra el sangrado
    float du = 1.0f / (float)m_tilesPerRow;
    u0 = tx * du + pad;
    v0 = ty * du + pad;
    u1 = (tx + 1) * du - pad;
    v1 = (ty + 1) * du - pad;
}

BlockFaceTiles tilesForBlock(BlockId id) {
    // tile indices: 0 grass_top,1 dirt,2 grass_side,3 stone,4 sand,5 water,6 wood_side,7 wood_top,8 leaves,9 brick,10 plank,11 cobble,12 bedrock
    switch (id) {
        case BLOCK_GRASS: return {0, 1, 2};
        case BLOCK_DIRT:  return {1, 1, 1};
        case BLOCK_STONE: return {3, 3, 3};
        case BLOCK_SAND:  return {4, 4, 4};
        case BLOCK_WATER: return {5, 5, 5};
        case BLOCK_WOOD:  return {7, 7, 6};
        case BLOCK_LEAVES:return {8, 8, 8};
        case BLOCK_BRICK: return {9, 9, 9};
        case BLOCK_PLANK: return {10,10,10};
        case BLOCK_COBBLE:return {11,11,11};
        case BLOCK_BEDROCK:return {12,12,12};
        case BLOCK_SNOW:  return {13, 1, 14};
        case BLOCK_GLASS: return {15,15,15};
        case BLOCK_BIRCH: return {17,17,16};
        case BLOCK_PINE:  return {18,18,18};
        case BLOCK_CACTUS:return {20,20,19};
        case BLOCK_ROSE:  return {21,21,21};
        case BLOCK_DAISY: return {22,22,22};
        case BLOCK_TALLGRASS: return {23,23,23};
        case BLOCK_LAMP:  return {24,24,24};
        default:          return {1,1,1};
    }
}

} // namespace vc



