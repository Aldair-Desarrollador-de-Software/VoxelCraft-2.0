#include "gfx.h"
#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <cstddef>

namespace vc {

// ---- Funciones de OpenGL posteriores a la 1.1 (se piden al driver) ----
#define VC_TEXTURE0 0x84C0
#define VC_TEXTURE1 0x84C1
#define VC_FRAGMENT_SHADER 0x8B30
#define VC_VERTEX_SHADER 0x8B31
#define VC_COMPILE_STATUS 0x8B81
#define VC_LINK_STATUS 0x8B82
#define VC_FRAMEBUFFER 0x8D40
#define VC_COLOR0 0x8CE0
#define VC_DEPTH_ATTACHMENT 0x8D00
#define VC_COMPLETE 0x8CD5
#define VC_DEPTH_COMPONENT24 0x81A6
#define VC_CLAMP_TO_EDGE 0x812F

#define VC_FUNCS(X) \
    X(GLuint, CreateShader, (GLenum)) \
    X(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*)) \
    X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint*)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*)) \
    X(GLuint, CreateProgram, (void)) \
    X(void, AttachShader, (GLuint, GLuint)) \
    X(void, LinkProgram, (GLuint)) \
    X(void, GetProgramiv, (GLuint, GLenum, GLint*)) \
    X(void, UseProgram, (GLuint)) \
    X(void, DeleteShader, (GLuint)) \
    X(void, DeleteProgram, (GLuint)) \
    X(GLint, GetUniformLocation, (GLuint, const char*)) \
    X(void, Uniform1i, (GLint, GLint)) \
    X(void, Uniform1f, (GLint, GLfloat)) \
    X(void, Uniform2f, (GLint, GLfloat, GLfloat)) \
    X(void, Uniform3f, (GLint, GLfloat, GLfloat, GLfloat)) \
    X(void, UniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat*)) \
    X(void, ActiveTexture, (GLenum)) \
    X(void, GenFramebuffers, (GLsizei, GLuint*)) \
    X(void, BindFramebuffer, (GLenum, GLuint)) \
    X(void, FramebufferTexture2D, (GLenum, GLenum, GLenum, GLuint, GLint)) \
    X(GLenum, CheckFramebufferStatus, (GLenum)) \
    X(void, DeleteFramebuffers, (GLsizei, const GLuint*))

#define VC_DECL(ret, name, args) typedef ret (APIENTRY *PFN##name) args; static PFN##name p##name = nullptr;
VC_FUNCS(VC_DECL)

static const int SHADOW_SIZE = 2048;

Lighting computeLighting(float t) {
    Lighting l;
    const float a = t * 2.0f * (float)M_PI;
    const float h = std::sin(a);
    l.sunDir = normalize(Vec3(std::cos(a), h, 0.35f));
    const float day = clampf(h * 2.2f + 0.25f, 0.0f, 1.0f);
    const float golden = clampf(1.0f - std::fabs(h - 0.12f) * 2.2f, 0.0f, 1.0f);
    l.night = 1.0f - clampf(h * 3.0f + 0.6f, 0.0f, 1.0f);
    auto mix = [](const Vec3& a_, const Vec3& b_, float k) { return a_ + (b_ - a_) * k; };
    l.zenith = mix(Vec3(0.015f, 0.022f, 0.07f), mix(Vec3(0.22f, 0.42f, 0.86f), Vec3(0.23f, 0.27f, 0.60f), golden), day);
    l.horizon = mix(Vec3(0.05f, 0.07f, 0.16f), mix(Vec3(0.66f, 0.80f, 0.98f), Vec3(1.0f, 0.66f, 0.46f), golden), day);
    l.fogColor = l.horizon;
    Vec3 sunlight = mix(Vec3(1.20f, 1.12f, 0.98f), Vec3(1.68f, 1.06f, 0.52f), golden) * clampf(h * 5.0f + 0.25f, 0.0f, 1.0f);
    const bool moon = h < -0.04f;
    l.lightDir = moon ? l.sunDir * -1.0f : l.sunDir;
    l.sunColor = moon ? Vec3(0.12f, 0.17f, 0.32f) : sunlight;
    l.ambient = mix(Vec3(0.13f, 0.16f, 0.28f), mix(Vec3(0.66f, 0.73f, 0.88f), Vec3(0.74f, 0.64f, 0.66f), golden), day);
    // sombras sin estirarse demasiado al amanecer
    if (l.lightDir.y < 0.36f) l.lightDir = normalize(Vec3(l.lightDir.x, 0.36f, l.lightDir.z));
    return l;
}

// ---------------- Shaders ----------------
static const char* TERRAIN_VS = R"GLSL(
#version 120
uniform float time;
uniform mat4 shadowMat;
varying vec3 vWorld;
varying vec3 vNormal;
varying vec3 vShadow;
varying vec4 vColor;
varying vec2 vUv;
varying float vMat;
void main() {
    vec4 p = gl_Vertex;
    vMat = gl_MultiTexCoord0.z;
    float sway = 0.0;
    if (vMat > 0.5 && vMat < 1.5) sway = 0.035;
    if (vMat > 1.5 && vMat < 2.5) sway = 0.09;
    p.x += sin(time * 1.6 + p.x * 0.7 + p.y * 1.3 + p.z * 0.4) * sway;
    p.z += cos(time * 1.3 + p.z * 0.8 + p.x * 0.3) * sway;
    vWorld = p.xyz;
    vNormal = gl_Normal;
    vColor = gl_Color;
    vUv = gl_MultiTexCoord0.xy;
    vShadow = (shadowMat * vec4(gl_Vertex.xyz + gl_Normal * 0.06, 1.0)).xyz;
    gl_Position = gl_ModelViewProjectionMatrix * p;
}
)GLSL";

static const char* TERRAIN_FS = R"GLSL(
#version 120
uniform sampler2D tex;
uniform sampler2D shadowTex;
uniform vec3 lightDir, sunColor, ambient, fogColor, horizon, zenith, camPos;
uniform float time, fogEnd;
uniform int useTex, shadows, underwater;
varying vec3 vWorld;
varying vec3 vNormal;
varying vec3 vShadow;
varying vec4 vColor;
varying vec2 vUv;
varying float vMat;

float faceShade(vec3 n) {
    if (n.y > 0.5) return 1.0;
    if (n.y < -0.5) return 0.55;
    if (abs(n.x) > 0.5) return 0.78;
    return n.z > 0.0 ? 0.86 : 0.68;
}
float litAt(vec2 uv, float depth) {
    return texture2D(shadowTex, uv).r < depth - 0.0012 ? 0.0 : 1.0;
}
void main() {
    vec4 albedo = vColor;
    float ao = 1.0;
    if (useTex == 1) {
        albedo = texture2D(tex, vUv);
        if (albedo.a < 0.3) discard;
        ao = clamp(vColor.r / faceShade(vNormal), 0.0, 1.0);
        ao = 0.12 + 0.88 * ao;
    }
    vec3 n = normalize(vNormal);
    float diff = max(dot(n, lightDir), 0.0);
    bool foliage = vMat > 0.5 && vMat < 2.5;
    
    if (foliage) diff = diff * 0.5 + 0.55;          // la luz atraviesa las hojas
    float lit = 1.0;
    if (shadows == 1 && vShadow.x > 0.0 && vShadow.x < 1.0 && vShadow.y > 0.0 && vShadow.y < 1.0 && vShadow.z < 1.0) {
        float t = 1.0 / 2048.0;
        lit = (litAt(vShadow.xy + vec2(-t, -t), vShadow.z) + litAt(vShadow.xy + vec2(t, -t), vShadow.z)
             + litAt(vShadow.xy + vec2(-t, t), vShadow.z) + litAt(vShadow.xy + vec2(t, t), vShadow.z)
             + litAt(vShadow.xy, vShadow.z)) / 5.0;
    }
    if (foliage) lit = 0.3 + 0.7 * lit;           // sombra suave en las copas
    float sky = smoothstep(0.2, 0.75, ao);          // en cuevas no entra el sol
    vec3 amb = ambient * (0.75 + 0.25 * n.y);
    vec3 color = albedo.rgb * (amb * ao + sunColor * diff * lit * sky * 0.95);
    float alpha = albedo.a;
    vec3 view = vWorld - camPos;
    float dist = length(view);
    vec3 dir = view / max(dist, 0.001);

    if (vMat > 2.5 && vMat < 3.5) color = albedo.rgb * 1.35;     // lampara
    if (vMat > 3.5) {                                           // agua
        float wx = cos(vWorld.x * 1.7 + time * 1.8) * 0.05 + cos((vWorld.x + vWorld.z) * 0.63 - time) * 0.07;
        float wz = cos(vWorld.z * 1.4 - time * 1.5) * 0.05 + cos((vWorld.x - vWorld.z) * 0.81 + time * 1.2) * 0.07;
        vec3 wn = normalize(vec3(wx, 1.0, wz));
        vec3 r = reflect(dir, wn);
        vec3 refl = mix(horizon, zenith, clamp(r.y * 1.6, 0.0, 1.0));
        float fres = 0.08 + 0.92 * pow(1.0 - clamp(dot(-dir, wn), 0.0, 1.0), 3.0);
        color = mix(color * vec3(0.55, 0.8, 0.95), refl, fres);
        color += sunColor * pow(max(dot(r, lightDir), 0.0), 180.0) * 2.0 * lit;
        alpha = mix(0.68, 0.95, fres);
    }

    float fog;
    vec3 fc = fogColor;
    if (underwater == 1) {
        fog = clamp(dist / 26.0, 0.0, 1.0);
        fc = vec3(0.03, 0.17, 0.32) * (ambient + 0.4);
    } else {
        float toSun = pow(max(dot(dir, lightDir), 0.0), 6.0);
        fc = mix(fogColor, fogColor + sunColor * 0.14, toSun);
        fog = 1.0 - exp(-pow(dist / fogEnd, 2.0) * 1.25 - dist / fogEnd * toSun * 0.2);
        fog = max(fog, smoothstep(fogEnd * 0.78, fogEnd, dist));
    }
    color = mix(color, fc, clamp(fog, 0.0, 1.0));
    gl_FragColor = vec4(color, alpha);
}
)GLSL";

static const char* SHADOW_VS = R"GLSL(
#version 120
varying vec2 vUv;
void main() {
    vUv = gl_MultiTexCoord0.xy;
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}
)GLSL";

static const char* SHADOW_FS = R"GLSL(
#version 120
uniform sampler2D tex;
uniform int useTex;
varying vec2 vUv;
void main() {
    if (useTex == 1 && texture2D(tex, vUv).a < 0.3) discard;
    gl_FragColor = vec4(1.0);
}
)GLSL";

static const char* QUAD_VS = R"GLSL(
#version 120
varying vec2 vPos;
void main() { vPos = gl_Vertex.xy; gl_Position = vec4(gl_Vertex.xy, 0.0, 1.0); }
)GLSL";

static const char* SKY_FS = R"GLSL(
#version 120
uniform vec3 fwd, rightV, upV, sunDir, horizon, zenith, sunColor;
uniform float time, night;
uniform int underwater;
varying vec2 vPos;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 5; ++i) { v += a * noise(p); p = p * 2.13 + 3.7; a *= 0.5; }
    return v;
}
void main() {
    if (underwater == 1) { gl_FragColor = vec4(0.03, 0.17, 0.32, 1.0); return; }
    vec3 d = normalize(fwd + rightV * vPos.x + upV * vPos.y);
    float up = clamp(d.y, 0.0, 1.0);
    vec3 col = mix(horizon, zenith, pow(up, 0.55));
    float s = max(dot(d, sunDir), 0.0);
    col += sunColor * (pow(s, 8.0) * 0.14 + pow(s, 90.0) * 0.40);
    col += vec3(1.0, 0.95, 0.82) * smoothstep(0.9985, 0.9992, s) * 1.6 * (1.0 - night);
    float m = max(dot(d, -sunDir), 0.0);
    col = mix(col, vec3(0.86, 0.89, 0.98), smoothstep(0.9991, 0.9994, m) * night);
    if (night > 0.0 && d.y > 0.0) {
        vec2 g = floor(d.xz / (d.y + 0.35) * 190.0);
        col += vec3(step(0.996, hash(g))) * night * up;
    }
    if (d.y > 0.02) {
        vec2 p = d.xz / (d.y + 0.12) * 1.7 + vec2(time * 0.008, 0.0);
        float n = fbm(p);
        float c = smoothstep(0.50, 0.76, n) * smoothstep(0.02, 0.16, d.y);
        float thick = smoothstep(0.55, 0.90, fbm(p + sunDir.xz * 0.12));
        vec3 bright = mix(vec3(1.0), sunColor + 0.25, 0.5) * (1.0 - night * 0.85);
        vec3 dark = mix(horizon, zenith, 0.55) * 1.05;
        vec3 cloud = mix(bright, dark, thick * 0.75) + sunColor * pow(s, 5.0) * 0.35;
        col = mix(col, cloud, c * 0.93);
    }
    gl_FragColor = vec4(col, 1.0);
}
)GLSL";

static const char* POST_FS = R"GLSL(
#version 120
uniform sampler2D scene;
uniform sampler2D depthTex;
uniform vec2 sunPos;
uniform float rays, time;
uniform int underwater;
uniform vec3 sunColor;
varying vec2 vPos;
void main() {
    vec2 uv = vPos * 0.5 + 0.5;
    if (underwater == 1) uv += vec2(sin(uv.y * 24.0 + time * 2.4), cos(uv.x * 20.0 + time * 2.0)) * 0.003;
    vec3 col = texture2D(scene, uv).rgb;
    if (rays > 0.001) {          // rayos de sol: se acumula el cielo visible hacia el sol
        vec2 step_ = (sunPos - uv) / 32.0;
        vec2 p = uv;
        float sum = 0.0, w = 1.0;
        for (int i = 0; i < 32; ++i) {
            p += step_;
            if (p.x > 0.0 && p.x < 1.0 && p.y > 0.0 && p.y < 1.0 && texture2D(depthTex, p).r > 0.99999) {
                float close = max(0.0, 1.0 - length((p - sunPos) * vec2(1.7, 1.0)) * 2.2);
                sum += w * close;
            }
            w *= 0.955;
        }
        col += sunColor * sum * rays * 0.024;
    }
    float g = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(g), col, 1.16);                      // color mas vivo
    col = col / (1.0 + max(col - 0.8, 0.0) * 0.55);     // brillos suaves
    col *= 1.0 - dot(vPos, vPos) * 0.08;                // vineta
    gl_FragColor = vec4(col, 1.0);
}
)GLSL";

static unsigned compileProgram(const char* vs, const char* fs, std::string& log) {
    const char* src[2] = { vs, fs };
    const GLenum type[2] = { VC_VERTEX_SHADER, VC_FRAGMENT_SHADER };
    unsigned program = pCreateProgram();
    for (int i = 0; i < 2; ++i) {
        unsigned sh = pCreateShader(type[i]);
        const char* text = src[i];
        while (*text == '\n') ++text;       // #version debe ser la primera linea
        pShaderSource(sh, 1, &text, NULL);
        pCompileShader(sh);
        GLint ok = 0;
        pGetShaderiv(sh, VC_COMPILE_STATUS, &ok);
        if (!ok) {
            char buf[1024] = {0};
            pGetShaderInfoLog(sh, sizeof(buf) - 1, NULL, buf);
            log += buf;
        }
        pAttachShader(program, sh);
        pDeleteShader(sh);
    }
    pLinkProgram(program);
    GLint ok = 0;
    pGetProgramiv(program, VC_LINK_STATUS, &ok);
    if (!ok) { pDeleteProgram(program); return 0; }
    return program;
}

static void u1i(unsigned p, const char* n, int v) { pUniform1i(pGetUniformLocation(p, n), v); }
static void u1f(unsigned p, const char* n, float v) { pUniform1f(pGetUniformLocation(p, n), v); }
static void u3f(unsigned p, const char* n, const Vec3& v) { pUniform3f(pGetUniformLocation(p, n), v.x, v.y, v.z); }

static unsigned makeTexture(int w, int h, GLint internal, GLenum format, GLenum type, GLint filter) {
    unsigned t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, VC_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, VC_CLAMP_TO_EDGE);
    return t;
}

bool Gfx::init(std::string& log) {
    bool all = true;
#define VC_LOAD(ret, name, args) p##name = reinterpret_cast<PFN##name>(reinterpret_cast<void*>(wglGetProcAddress("gl" #name))); if (!p##name) { all = false; log += "Falta gl" #name "\n"; }
    VC_FUNCS(VC_LOAD)
    if (!all) return false;

    m_terrain = compileProgram(TERRAIN_VS, TERRAIN_FS, log);
    m_sky = compileProgram(QUAD_VS, SKY_FS, log);
    m_shadow = compileProgram(SHADOW_VS, SHADOW_FS, log);
    m_post = compileProgram(QUAD_VS, POST_FS, log);
    if (!m_terrain || !m_sky || !m_shadow || !m_post) return false;

    m_shadowTex = makeTexture(SHADOW_SIZE, SHADOW_SIZE, VC_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    pGenFramebuffers(1, &m_shadowFbo);
    pBindFramebuffer(VC_FRAMEBUFFER, m_shadowFbo);
    pFramebufferTexture2D(VC_FRAMEBUFFER, VC_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (pCheckFramebufferStatus(VC_FRAMEBUFFER) != VC_COMPLETE) { log += "Sin sombras\n"; pDeleteFramebuffers(1, &m_shadowFbo); m_shadowFbo = 0; }
    pBindFramebuffer(VC_FRAMEBUFFER, 0);
    glDrawBuffer(GL_BACK);
    glReadBuffer(GL_BACK);
    glBindTexture(GL_TEXTURE_2D, 0);
    std::memset(m_shadowMat, 0, sizeof(m_shadowMat));
    m_ok = true;
    return true;
}

void Gfx::freeTargets() {
    if (m_sceneFbo) pDeleteFramebuffers(1, &m_sceneFbo);
    if (m_sceneColor) glDeleteTextures(1, &m_sceneColor);
    if (m_sceneDepth) glDeleteTextures(1, &m_sceneDepth);
    m_sceneFbo = m_sceneColor = m_sceneDepth = 0;
    m_w = m_h = 0;
}

bool Gfx::makeTargets(int w, int h) {
    if (w == m_w && h == m_h) return m_sceneFbo != 0;
    freeTargets();
    m_w = w; m_h = h;
    m_sceneColor = makeTexture(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    m_sceneDepth = makeTexture(w, h, VC_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    pGenFramebuffers(1, &m_sceneFbo);
    pBindFramebuffer(VC_FRAMEBUFFER, m_sceneFbo);
    pFramebufferTexture2D(VC_FRAMEBUFFER, VC_COLOR0, GL_TEXTURE_2D, m_sceneColor, 0);
    pFramebufferTexture2D(VC_FRAMEBUFFER, VC_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_sceneDepth, 0);
    const bool ok = pCheckFramebufferStatus(VC_FRAMEBUFFER) == VC_COMPLETE;
    pBindFramebuffer(VC_FRAMEBUFFER, 0);
    if (!ok) { pDeleteFramebuffers(1, &m_sceneFbo); m_sceneFbo = 0; }
    return ok;
}

void Gfx::shutdown() {
    if (!m_ok) return;
    freeTargets();
    if (m_shadowFbo) pDeleteFramebuffers(1, &m_shadowFbo);
    glDeleteTextures(1, &m_shadowTex);
    pDeleteProgram(m_terrain); pDeleteProgram(m_sky); pDeleteProgram(m_shadow); pDeleteProgram(m_post);
    m_ok = false;
}

bool Gfx::beginShadow(const Vec3& center, const Vec3& dir, float range) {
    if (!m_ok || !m_shadowFbo) return false;
    // Centro redondeado para que las sombras no tiemblen al caminar
    const Vec3 c(std::floor(center.x / 4) * 4, std::floor(center.y / 4) * 4, std::floor(center.z / 4) * 4);
    const Vec3 e = c + dir * 120.0f;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-range, range, -range, range, 1.0, 260.0);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(e.x, e.y, e.z, c.x, c.y, c.z, 0, 0, 1);
    float view[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, view);
    // matriz mundo -> textura de sombra (de [-1,1] a [0,1])
    glLoadIdentity();
    glTranslatef(0.5f, 0.5f, 0.5f);
    glScalef(0.5f, 0.5f, 0.5f);
    glOrtho(-range, range, -range, range, 1.0, 260.0);
    glMultMatrixf(view);
    glGetFloatv(GL_MODELVIEW_MATRIX, m_shadowMat);
    glLoadMatrixf(view);

    pBindFramebuffer(VC_FRAMEBUFFER, m_shadowFbo);
    glViewport(0, 0, SHADOW_SIZE, SHADOW_SIZE);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.0f);
    pUseProgram(m_shadow);
    u1i(m_shadow, "tex", 0);
    u1i(m_shadow, "useTex", 1);
    return true;
}

void Gfx::endShadow(int width, int height) {
    pUseProgram(0);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_CULL_FACE);
    pBindFramebuffer(VC_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
}

void Gfx::beginScene(int width, int height, bool usePost) {
    m_postActive = usePost && m_ok && makeTargets(width, height);
    if (m_postActive) pBindFramebuffer(VC_FRAMEBUFFER, m_sceneFbo);
    glViewport(0, 0, width, height);
}

static void fullQuad() {
    glBegin(GL_QUADS);
    glVertex2f(-1, -1); glVertex2f(1, -1); glVertex2f(1, 1); glVertex2f(-1, 1);
    glEnd();
}

void Gfx::drawSky(const Lighting& l, const Vec3& fwd, float tanHalf, float aspect, float time, bool underwater) {
    const Vec3 right = normalize(cross(fwd, Vec3(0, 1, 0)));
    const Vec3 up = cross(right, fwd);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    pUseProgram(m_sky);
    u3f(m_sky, "fwd", fwd);
    u3f(m_sky, "rightV", right * (tanHalf * aspect));
    u3f(m_sky, "upV", up * tanHalf);
    u3f(m_sky, "sunDir", l.sunDir);
    u3f(m_sky, "horizon", l.horizon);
    u3f(m_sky, "zenith", l.zenith);
    u3f(m_sky, "sunColor", l.sunColor * (1.0f - l.night));
    u1f(m_sky, "time", time);
    u1f(m_sky, "night", l.night);
    u1i(m_sky, "underwater", underwater ? 1 : 0);
    fullQuad();
    pUseProgram(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void Gfx::bindTerrain(const Lighting& l, const Vec3& eye, float time, float fogEnd, bool shadows, bool underwater) {
    pActiveTexture(VC_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_shadowTex);
    pActiveTexture(VC_TEXTURE0);
    pUseProgram(m_terrain);
    u1i(m_terrain, "tex", 0);
    u1i(m_terrain, "shadowTex", 1);
    u1i(m_terrain, "useTex", 1);
    u1i(m_terrain, "shadows", shadows && m_shadowFbo ? 1 : 0);
    u1i(m_terrain, "underwater", underwater ? 1 : 0);
    u3f(m_terrain, "lightDir", l.lightDir);
    u3f(m_terrain, "sunColor", l.sunColor);
    u3f(m_terrain, "ambient", l.ambient);
    u3f(m_terrain, "fogColor", l.fogColor);
    u3f(m_terrain, "horizon", l.horizon);
    u3f(m_terrain, "zenith", l.zenith);
    u3f(m_terrain, "camPos", eye);
    u1f(m_terrain, "time", time);
    u1f(m_terrain, "fogEnd", fogEnd);
    pUniformMatrix4fv(pGetUniformLocation(m_terrain, "shadowMat"), 1, GL_FALSE, m_shadowMat);
}

void Gfx::setUseTexture(bool on) {
    u1i(m_terrain, "useTex", on ? 1 : 0);
}

void Gfx::unbind() { if (m_ok) pUseProgram(0); }

void Gfx::endScene(const Lighting& l, const Vec3& fwd, float tanHalf, float aspect, float time, bool underwater) {
    if (!m_postActive) return;
    pBindFramebuffer(VC_FRAMEBUFFER, 0);
    // posicion del sol en pantalla
    const Vec3 right = normalize(cross(fwd, Vec3(0, 1, 0)));
    const Vec3 up = cross(right, fwd);
    const float z = dot(l.sunDir, fwd);
    float sx = 0, sy = 0, rays = 0;
    if (z > 0.1f && l.sunDir.y > -0.05f && !underwater) {
        sx = 0.5f + 0.5f * dot(l.sunDir, right) / z / (tanHalf * aspect);
        sy = 0.5f + 0.5f * dot(l.sunDir, up) / z / tanHalf;
        rays = clampf((z - 0.1f) * 1.6f, 0.0f, 1.0f) * (1.0f - l.night);
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    pActiveTexture(VC_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_sceneDepth);
    pActiveTexture(VC_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_sceneColor);
    pUseProgram(m_post);
    u1i(m_post, "scene", 0);
    u1i(m_post, "depthTex", 1);
    pUniform2f(pGetUniformLocation(m_post, "sunPos"), sx, sy);
    u1f(m_post, "rays", rays);
    u1f(m_post, "time", time);
    u1i(m_post, "underwater", underwater ? 1 : 0);
    u3f(m_post, "sunColor", l.sunColor);
    fullQuad();
    pUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST);
}

} // namespace vc
