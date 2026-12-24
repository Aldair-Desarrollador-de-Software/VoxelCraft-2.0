#pragma once
#include "common.h"
#include "math3d.h"

namespace vc {

// Parametros de iluminacion que comparten el terreno, el cielo y los animales
struct Lighting {
    Vec3 sunDir, lightDir, sunColor, ambient, fogColor, zenith, horizon;
    float night = 0.0f;
};
Lighting computeLighting(float dayTime01);

// Ruta de dibujo con shaders (OpenGL 2.0). Si la PC no la soporta, se usa la clasica.
class Gfx {
public:
    bool init(std::string& log);
    void shutdown();
    bool available() const { return m_ok; }

    bool beginShadow(const Vec3& center, const Vec3& lightDir, float range);
    void endShadow(int width, int height);

    void beginScene(int width, int height, bool usePost);
    void drawSky(const Lighting& l, const Vec3& forward, float tanHalfFov, float aspect, float time, bool underwater);
    void bindTerrain(const Lighting& l, const Vec3& eye, float time, float fogEnd, bool shadows, bool underwater);
    void setUseTexture(bool on);
    void unbind();
    void endScene(const Lighting& l, const Vec3& forward, float tanHalfFov, float aspect, float time, bool underwater);

private:
    bool makeTargets(int w, int h);
    void freeTargets();

    bool m_ok = false;
    bool m_postActive = false;
    unsigned m_terrain = 0, m_sky = 0, m_shadow = 0, m_post = 0;
    unsigned m_shadowFbo = 0, m_shadowTex = 0;
    unsigned m_sceneFbo = 0, m_sceneColor = 0, m_sceneDepth = 0;
    int m_w = 0, m_h = 0;
    float m_shadowMat[16];
};

} // namespace vc
