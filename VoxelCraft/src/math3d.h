#pragma once
#include "common.h"

namespace vc {

struct Vec2 { float x=0, y=0; Vec2()=default; Vec2(float x_,float y_):x(x_),y(y_){} };
struct Vec3 {
    float x=0, y=0, z=0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x+o.x,y+o.y,z+o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x-o.x,y-o.y,z-o.z}; }
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
    Vec3 operator/(float s) const { return {x/s,y/s,z/s}; }
    Vec3& operator+=(const Vec3& o){x+=o.x;y+=o.y;z+=o.z;return *this;}
    Vec3& operator-=(const Vec3& o){x-=o.x;y-=o.y;z-=o.z;return *this;}
};

inline float dot(const Vec3& a, const Vec3& b){ return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b){
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}
inline float length(const Vec3& v){ return std::sqrt(dot(v,v)); }
inline Vec3 normalize(const Vec3& v){
    float l = length(v);
    if (l <= 0.00001f) return {0,0,0};
    return v / l;
}

struct IVec3 { int x=0,y=0,z=0; IVec3()=default; IVec3(int x_,int y_,int z_):x(x_),y(y_),z(z_){} };

inline float degToRad(float d){ return d * (float)M_PI / 180.0f; }
inline float lerp(float a, float b, float t){ return a + (b-a)*t; }
inline float smoothstep(float t){ return t*t*(3.0f - 2.0f*t); }

inline float fractf(float x){ return x - std::floor(x); }

// Hash entero -> [0,1): sigue siendo preciso muy lejos del origen
inline float hash2f(float x, float y) {
    std::uint32_t n = (std::uint32_t)(int)x * 374761393u + (std::uint32_t)(int)y * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;
    return (float)(n & 0xFFFFFF) / 16777216.0f;
}

inline float valueNoise2D(float x, float y) {
    int x0 = (int)std::floor(x);
    int y0 = (int)std::floor(y);
    int x1 = x0 + 1;
    int y1 = y0 + 1;
    float tx = smoothstep(x - (float)x0);
    float ty = smoothstep(y - (float)y0);

    float a = hash2f((float)x0, (float)y0);
    float b = hash2f((float)x1, (float)y0);
    float c = hash2f((float)x0, (float)y1);
    float d = hash2f((float)x1, (float)y1);
    float ab = lerp(a,b,tx);
    float cd = lerp(c,d,tx);
    return lerp(ab,cd,ty); // 0..1
}

inline float fbm2D(float x, float y, int octaves=4, float lacunarity=2.0f, float gain=0.5f) {
    float amp = 1.0f;
    float freq = 1.0f;
    float sum = 0.0f;
    float norm = 0.0f;
    for (int i=0;i<octaves;i++) {
        sum += amp * valueNoise2D(x * freq, y * freq);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

struct Ray {
    Vec3 origin;
    Vec3 dir; // normalized
};

struct AABB {
    Vec3 min;
    Vec3 max;
};

inline bool aabbIntersects(const AABB& a, const AABB& b) {
    return (a.min.x <= b.max.x && a.max.x >= b.min.x) &&
           (a.min.y <= b.max.y && a.max.y >= b.min.y) &&
           (a.min.z <= b.max.z && a.max.z >= b.min.z);
}

} // namespace vc
