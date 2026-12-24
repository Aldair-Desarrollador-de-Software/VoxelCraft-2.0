#include "renderer.h"
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>

namespace vc {

bool Renderer::init(std::string& log) {
    if (!m_gfx.init(log)) log += "Graficos clasicos (sin shaders)\n";
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 60.0f);
    glFogf(GL_FOG_END, 190.0f);
    glHint(GL_FOG_HINT, GL_NICEST);

    // Fuente para el HUD dibujada con OpenGL (el texto GDI no sobrevive al doble buffer)
    HDC hdc = wglGetCurrentDC();
    HFONT font = CreateFontA(-17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET,
                             OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
                             FIXED_PITCH | FF_MODERN, "Consolas");
    HGDIOBJ old = SelectObject(hdc, font);
    TEXTMETRICA tm;
    if (GetTextMetricsA(hdc, &tm)) m_charWidth = tm.tmAveCharWidth;
    m_font = glGenLists(96);
    wglUseFontBitmapsA(hdc, 32, 96, m_font);
    SelectObject(hdc, old);
    DeleteObject(font);
    return true;
}

void Renderer::shutdown() {
    m_gfx.shutdown();
    if (m_font) glDeleteLists(m_font, 96);
    m_font = 0;
}

void Renderer::resize(int w, int h) {
    m_width = w;
    m_height = h > 0 ? h : 1;
    glViewport(0, 0, m_width, m_height);
}

// Ruta clasica: el terreno se oscurece con el color de la niebla y la hora
static void nightShade(const Lighting& l) {
    const float day = 1.0f - l.night;
    if (day >= 0.999f) return;
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1, 0, 1, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    glDepthFunc(GL_GREATER);
    glDepthMask(GL_FALSE);
    glColor3f(0.30f + 0.70f * day, 0.34f + 0.66f * day, 0.48f + 0.52f * day);
    glBegin(GL_QUADS);
    glVertex3f(0, 0, -0.999999f); glVertex3f(1, 0, -0.999999f);
    glVertex3f(1, 1, -0.999999f); glVertex3f(0, 1, -0.999999f);
    glEnd();
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    glEnable(GL_FOG);
    glEnable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

void Renderer::renderScene(const World& world, const Mobs& mobs, const Vec3& eye, const Vec3& forward,
                           const BlockHit& hit, const TextureAtlas& atlas, float dayTime01, double now, int quality) {
    const bool fancy = quality > 0 && m_gfx.available();
    const bool underwater = world.getBlock((int)std::floor(eye.x), (int)std::floor(eye.y), (int)std::floor(eye.z)) == BLOCK_WATER;
    const Lighting light = computeLighting(dayTime01);
    const float view = (float)(world.viewRadius() * CHUNK_SIZE);
    const float aspect = (float)m_width / (float)m_height;
    const float tanHalf = std::tan(degToRad(FOV_DEG) * 0.5f);
    const float time = (float)std::fmod(now, 3600.0);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);

    bool shadows = false;
    const float range = 80.0f;
    atlas.bind();
    if (fancy && quality >= 2 && m_gfx.beginShadow(eye, light.lightDir, range)) {
        world.renderShadowCasters(eye, range);
        mobs.draw(eye, true);
        m_gfx.endShadow(m_width, m_height);
        shadows = true;
    }

    m_gfx.beginScene(m_width, m_height, fancy && quality >= 2);
    Vec3 clear = underwater ? Vec3(0.03f, 0.17f, 0.32f) : light.horizon;
    glClearColor(clear.x, clear.y, clear.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(FOV_DEG, aspect, NEAR_PLANE, FAR_PLANE);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    const Vec3 c = eye + forward;
    gluLookAt(eye.x, eye.y, eye.z, c.x, c.y, c.z, 0, 1, 0);

    if (fancy) {
        m_gfx.drawSky(light, forward, tanHalf, aspect, time, underwater);
        m_gfx.bindTerrain(light, eye, time, view - 2.0f, shadows, underwater);
    } else {
        GLfloat fog[4] = {clear.x, clear.y, clear.z, 1.0f};
        glEnable(GL_FOG);
        glFogfv(GL_FOG_COLOR, fog);
        glFogf(GL_FOG_START, underwater ? 2.0f : view * 0.55f);
        glFogf(GL_FOG_END, underwater ? 28.0f : view - 4.0f);
    }

    glColor3f(1, 1, 1);
    atlas.bind();
    glEnable(GL_ALPHA_TEST);            // huecos de hojas, plantas y vidrio
    glAlphaFunc(GL_GREATER, 0.35f);
    world.renderOpaque(eye, forward);
    glDisable(GL_ALPHA_TEST);

    if (fancy) m_gfx.setUseTexture(false); else glDisable(GL_TEXTURE_2D);
    mobs.draw(eye, false);
    if (fancy) m_gfx.setUseTexture(true); else glEnable(GL_TEXTURE_2D);

    glNormal3f(0, 1, 0);
    drawParticles(forward, atlas);
    glDisable(GL_CULL_FACE);            // el agua se ve tambien desde abajo
    world.renderWater(eye, forward);
    glEnable(GL_CULL_FACE);
    m_gfx.unbind();
    atlas.unbind();

    drawBlockHighlight(hit);
    if (fancy) {
        m_gfx.endScene(light, forward, tanHalf, aspect, time, underwater);
    } else {
        nightShade(light);
        glDisable(GL_FOG);
    }
}

void Renderer::spawnDebris(int x, int y, int z, BlockId id) {
    std::uniform_real_distribution<float> d(0.0f, 1.0f);
    int tile = tilesForBlock(id).side;
    for (int i = 0; i < 28; ++i) {
        Particle p;
        p.pos = Vec3(x + d(m_rng), y + d(m_rng), z + d(m_rng));
        p.vel = Vec3((d(m_rng) - 0.5f) * 3.5f, d(m_rng) * 4.0f, (d(m_rng) - 0.5f) * 3.5f);
        p.life = 0.35f + d(m_rng) * 0.5f;
        p.tile = tile;
        p.u = d(m_rng) * 0.75f;
        p.v = d(m_rng) * 0.75f;
        m_particles.push_back(p);
    }
}

void Renderer::update(float dt, float walked) {
    m_swing = std::max(0.0f, m_swing - dt * 5.0f);
    m_bob += walked * 2.6f;
    for (auto& p : m_particles) {
        p.vel.y -= 14.0f * dt;
        p.pos += p.vel * dt;
        p.life -= dt;
    }
    m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(),
                      [](const Particle& p) { return p.life <= 0.0f; }), m_particles.end());
}

void Renderer::drawParticles(const Vec3& forward, const TextureAtlas& atlas) {
    if (m_particles.empty()) return;
    const Vec3 side = normalize(cross(forward, Vec3(0, 1, 0)));
    Vec3 r = side * 0.07f;
    Vec3 u = cross(side, forward) * 0.07f;
    atlas.bind();
    glBegin(GL_QUADS);
    for (const auto& p : m_particles) {
        float u0, v0, u1, v1;
        atlas.uvRect(p.tile, u0, v0, u1, v1);
        float s = lerp(u0, u1, p.u), t = lerp(v0, v1, p.v);
        float w = (u1 - u0) * 0.25f;
        Vec3 a = p.pos - r - u, b = p.pos + r - u, c = p.pos + r + u, d = p.pos - r + u;
        glTexCoord2f(s, t + w);     glVertex3f(a.x, a.y, a.z);
        glTexCoord2f(s + w, t + w); glVertex3f(b.x, b.y, b.z);
        glTexCoord2f(s + w, t);     glVertex3f(c.x, c.y, c.z);
        glTexCoord2f(s, t);         glVertex3f(d.x, d.y, d.z);
    }
    glEnd();
}

void Renderer::drawBlockHighlight(const BlockHit& hit) {
    if (!hit.hit) return;
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glLineWidth(2.0f);
    glColor4f(0.0f, 0.0f, 0.0f, 0.7f);
    const float e = 0.004f;
    glBegin(GL_LINES);
    for (int axis = 0; axis < 3; ++axis) {
        for (int i = 0; i < 4; ++i) {
            float p[3];
            p[(axis + 1) % 3] = (i & 1) ? 1 + e : -e;
            p[(axis + 2) % 3] = (i & 2) ? 1 + e : -e;
            p[axis] = -e;
            glVertex3f(hit.x + p[0], hit.y + p[1], hit.z + p[2]);
            p[axis] = 1 + e;
            glVertex3f(hit.x + p[0], hit.y + p[1], hit.z + p[2]);
        }
    }
    glEnd();
    glLineWidth(1.0f);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
}

void Renderer::drawRect2D(int x, int y, int w, int h, float r, float g, float b, float a) {
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2i(x, y);
    glVertex2i(x + w, y);
    glVertex2i(x + w, y + h);
    glVertex2i(x, y + h);
    glEnd();
}

// y = linea base del texto
void Renderer::drawText2D(int x, int y, const std::string& text, bool centered) {
    if (!m_font || text.empty()) return;
    if (centered) x -= (int)text.size() * m_charWidth / 2;
    glDisable(GL_TEXTURE_2D);
    glListBase(m_font - 32);
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 0) glColor3f(0.1f, 0.1f, 0.1f); else glColor3f(1.0f, 1.0f, 1.0f);
        glRasterPos2i(x + 2 - pass * 2, y + 2 - pass * 2);
        glCallLists((GLsizei)text.size(), GL_UNSIGNED_BYTE, text.c_str());
    }
}

// Cubo en vista isometrica para los iconos y el bloque en la mano
void Renderer::drawCube2D(float cx, float cy, float s, BlockId id, const TextureAtlas& atlas) {
    BlockFaceTiles t = tilesForBlock(id);
    const float h = s * 0.5f;
    const float pts[3][4][2] = {
        { {cx - s, cy - h}, {cx, cy},     {cx, cy + s},     {cx - s, cy + h} }, // izquierda
        { {cx, cy},         {cx + s, cy - h}, {cx + s, cy + h}, {cx, cy + s} }, // derecha
        { {cx - s, cy - h}, {cx, cy - s}, {cx + s, cy - h}, {cx, cy} },         // arriba
    };
    const int tile[3] = { t.side, t.side, t.top };
    const float shade[3] = { 0.80f, 0.62f, 1.0f };
    glEnable(GL_TEXTURE_2D);
    atlas.bind();
    glBegin(GL_QUADS);
    for (int f = 0; f < 3; ++f) {
        float u0, v0, u1, v1;
        atlas.uvRect(tile[f], u0, v0, u1, v1);
        const float uv[4][2] = { {u0,v0}, {u1,v0}, {u1,v1}, {u0,v1} };
        glColor3f(shade[f], shade[f], shade[f]);
        for (int i = 0; i < 4; ++i) { glTexCoord2f(uv[i][0], uv[i][1]); glVertex2f(pts[f][i][0], pts[f][i][1]); }
    }
    glEnd();
    atlas.unbind();
}

void Renderer::begin2D() {
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, m_width, m_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);   // en 2D (eje Y hacia abajo) el culling borraria todo
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.02f);
}

void Renderer::end2D() {
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
}

void Renderer::renderButtons(const std::vector<Button>& buttons, int mx, int my) {
    for (const auto& b : buttons) {
        const bool hover = b.contains(mx, my);
        drawRect2D(b.x, b.y, b.w, b.h, hover ? 0.95f : 0.10f, hover ? 0.62f : 0.11f, hover ? 0.24f : 0.16f, hover ? 0.92f : 0.72f);
        drawRect2D(b.x, b.y + b.h - 3, b.w, 3, 0, 0, 0, 0.45f);
        drawRect2D(b.x, b.y, b.w, 2, 1, 1, 1, 0.18f);
        drawText2D(b.x + b.w / 2, b.y + b.h / 2 + 6, b.label, true);
    }
}

// Titulo con letras de bloques (rejilla propia de 5x5)
void Renderer::drawTitle(int cx, int y, const std::string& text, int px) {
    static const char* const letters = "VOXELCRAFT";
    static const unsigned char glyph[10][5] = {
        {17,17,17,10,4}, {14,17,17,17,14}, {17,10,4,10,17}, {31,16,30,16,31}, {16,16,16,16,31},
        {15,16,16,16,15}, {30,17,30,20,18}, {14,17,31,17,17}, {31,16,30,16,16}, {31,4,4,4,4},
    };
    int x = cx - (int)text.size() * 6 * px / 2;
    for (char ch : text) {
        const char* p = std::strchr(letters, ch);
        if (p) {
            const unsigned char* g = glyph[p - letters];
            for (int pass = 0; pass < 2; ++pass)
                for (int row = 0; row < 5; ++row)
                    for (int col = 0; col < 5; ++col) {
                        if (!(g[row] & (16 >> col))) continue;
                        const int gx = x + col * px, gy = y + row * px, o = pass == 0 ? px / 2 : 0;
                        if (pass == 0) drawRect2D(gx + o, gy + o, px, px, 0.12f, 0.06f, 0.10f, 0.75f);
                        else drawRect2D(gx, gy, px - 1, px - 1, 1.0f, 0.86f - row * 0.10f, 0.50f - row * 0.08f, 1.0f);
                    }
        }
        x += 6 * px;
    }
}

void Renderer::renderHUD(const Player& player, const World& world, const TextureAtlas& atlas, const HudInfo& info) {
    const BlockId held = player.currentBlock();
    if (held != BLOCK_AIR) {   // bloque en la mano
        float swing = std::sin(m_swing * (float)M_PI);
        drawCube2D(m_width - 150.0f + std::sin(m_bob) * 9.0f - swing * 90.0f,
                   m_height - 80.0f + std::fabs(std::cos(m_bob)) * 8.0f - swing * 30.0f, 72.0f, held, atlas);
    }

    const int slot = 48, total = slot * HOTBAR;
    const int x0 = (m_width - total) / 2, y0 = m_height - slot - 10;
    drawRect2D(x0 - 4, y0 - 4, total + 8, slot + 8, 0.08f, 0.07f, 0.10f, 0.70f);
    for (int i = 0; i < HOTBAR; ++i) {
        int x = x0 + i * slot;
        drawRect2D(x + 2, y0 + 2, slot - 4, slot - 4, 0.55f, 0.55f, 0.62f, 0.35f);
        if (player.selected == i) {
            drawRect2D(x, y0, slot, 3, 1.0f, 0.82f, 0.25f, 1);
            drawRect2D(x, y0 + slot - 3, slot, 3, 1.0f, 0.82f, 0.25f, 1);
            drawRect2D(x, y0, 3, slot, 1.0f, 0.82f, 0.25f, 1);
            drawRect2D(x + slot - 3, y0, 3, slot, 1.0f, 0.82f, 0.25f, 1);
        }
        const BlockId b = player.hotbar[i];
        if (b != BLOCK_AIR) {
            drawCube2D(x + slot * 0.5f, y0 + slot * 0.5f, 15.0f, b, atlas);
            if (!player.creative) drawText2D(x + 18, y0 + slot - 7, std::to_string(player.stock[b]));
        }
        drawText2D(x + 6, y0 + 16, std::to_string(i + 1));
    }

    int above = y0 - 14;
    if (!player.creative) {   // vida y aire
        for (int i = 0; i < 10; ++i) {
            const int x = x0 + i * 18;
            const int v = player.health - i * 2;
            drawRect2D(x, y0 - 24, 15, 15, 0.15f, 0.05f, 0.07f, 0.8f);
            if (v > 0) drawRect2D(x + 2, y0 - 22, v >= 2 ? 11 : 5, 11, 0.92f, 0.20f, 0.24f, 1);
        }
        if (player.air < 9.99f)
            for (int i = 0; i < (int)std::ceil(player.air); ++i)
                drawRect2D(x0 + total - 15 - i * 18, y0 - 24, 13, 13, 0.55f, 0.82f, 1.0f, 0.9f);
        above = y0 - 36;
    }
    if (held != BLOCK_AIR) drawText2D(m_width / 2, above, blockInfo(held).name, true);

    // mira
    glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
    drawRect2D(m_width / 2 - 10, m_height / 2 - 1, 20, 2, 1, 1, 1, 1);
    drawRect2D(m_width / 2 - 1, m_height / 2 - 10, 2, 9, 1, 1, 1, 1);
    drawRect2D(m_width / 2 - 1, m_height / 2 + 1, 2, 9, 1, 1, 1, 1);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (info.hurtFlash > 0) drawRect2D(0, 0, m_width, m_height, 0.8f, 0.05f, 0.05f, info.hurtFlash * 0.45f);

    if (info.showDebug) {
        char line[128];
        std::snprintf(line, sizeof(line), "FPS %.0f  XYZ %.1f / %.1f / %.1f  chunks %d  animales %d%s", info.fps,
                      player.position.x, player.position.y, player.position.z, world.loadedChunks(), info.mobs,
                      player.flying ? "  [VUELO]" : "");
        drawText2D(12, 24, line);
    }
    if (info.statusTtl > 0.0f) drawText2D(m_width / 2, above - 26, info.status, true);

    if (info.showHelp) {
        const char* lines[] = {
            "CONTROLES",
            "WASD mover      Mouse mirar",
            "Espacio saltar  Ctrl correr",
            "Clic izq romper Clic der poner",
            "1-9 / rueda     elegir bloque",
            "E inventario    Shift bajar",
            "F o 2x Espacio  volar (creativo)",
            "F11 pantalla completa",
            "F3 datos        F1 ayuda",
            "Esc menu de pausa",
        };
        drawRect2D(10, 36, 34 * m_charWidth + 20, 10 * 20 + 14, 0, 0, 0, 0.55f);
        for (int i = 0; i < 10; ++i) drawText2D(20, 56 + i * 20, lines[i]);
    } else {
        drawText2D(12, m_height - 14, "F1 ayuda");
    }
}

} // namespace vc
