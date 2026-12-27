#include <math.h>
#include <stdint.h>

namespace {

struct Vec2D {
  float x;
  float y;
};

inline float fraction(float p) {
  return p - (int)p;
}

inline float dot(Vec2D v0, Vec2D v1) {
  float x = v0.x * v1.x;
  float y = v0.y * v1.y;
  return x + y;
}

inline Vec2D add_2d(Vec2D v0, Vec2D v1) {
  Vec2D res = { v0.x + v1.x, v0.y + v1.y };
  return res;
}

inline Vec2D sub_2d(Vec2D v0, Vec2D v1) {
  Vec2D res = { v0.x - v1.x, v0.y - v1.y };
  return res;
}

inline Vec2D sub_2d_scalar(Vec2D v, float f) {
  Vec2D res = { v.x - f, v.y - f };
  return res;
}

inline Vec2D mul_2d_scalar(Vec2D v, float f) {
  Vec2D res = { v.x * f, v.y * f };
  return res;
}

inline float mag(Vec2D v) {
  return sqrt(dot(v, v));
}

inline Vec2D normalise(Vec2D v) {
  float magDiv = 1.0f / mag(v);
  Vec2D res = { v.x * magDiv, v.y * magDiv };
  return res;
}

inline int32_t hash(int32_t h) {
  h = (h ^ (h >> 16)) * 0x21f0aaadU;
  h = (h ^ (h >> 15)) * 0x735a2d97U;
  return h ^ (h >> 15);
}
// https://blog.pkh.me/p/42-sharing-everything-i-could-understand-about-gradient-noise.html
// https://iquilezles.org/articles/fbm/

static int32_t hash_2d(int32_t x, int32_t y) {
  return hash(x ^ hash(y));
}

static Vec2D grad(int32_t x, int32_t y) {
  int32_t h1 = hash_2d(x, y);
  int32_t h2 = hash(h1);
  Vec2D v = { h1, h2 };
  Vec2D norm = normalise(v);
  return normalise(sub_2d_scalar(mul_2d_scalar(norm, 2.0f), 1.0f));;
}

static float lerp(float f0, float f1, float t) {
  return (1.0f - t) * f0 + t * f1;
}

// bilinear interpolation
static float bilerp(float f0, float f1, float f2, float f3, float x, float y) {
  return lerp(lerp(f0, f1, x), lerp(f2, f3, x), y);
}

typedef float (*FadeFunc)(float);

static float no_fade(float t) { return t; }

static float fade_hermite(float t) { return (3.0f-2.0f*t)*t*t; }

static float fade_quintic(float t) { return ((6.0f*t-15.0f)*t+10.0f)*t*t*t; }

static inline double noise_fade(double fx, double fy, FadeFunc fade) {
  int32_t ix = fx;
  int32_t iy = fy;
  Vec2D ga = grad(ix, iy);
  Vec2D gb = grad(ix + 1, iy);
  Vec2D gc = grad(ix, iy + 1);
  Vec2D gd = grad(ix + 1, iy + 1);

  Vec2D a0 = { 1.0f, 0.0f };
  Vec2D a1 = { 0.0f, 1.0f };
  Vec2D a2 = { 1.0f, 1.0f };

  Vec2D f = { fraction(fx), fraction(fy) };
  float va = dot(ga, f);
  float vb = dot(gb, sub_2d(f, a0));
  float vc = dot(gc, sub_2d(f, a1));
  float vd = dot(gd, sub_2d(f, a2));

  Vec2D u = { fade(f.x), fade(f.y) };
  float v = bilerp(va, vb, vc, vd, u.x, u.y);
  return v;
}

__attribute__((export_name("noise2d")))
double noise2d(double fx, double fy) {
  return noise_fade(fx, fy, &no_fade);
}

__attribute__((export_name("noise2d_hermite")))
double noise2d_hermite(double fx, double fy) {
  return noise_fade(fx, fy, &fade_hermite);
}

__attribute__((export_name("noise2d_quintic")))
double noise2d_quintic(double fx, double fy) {
  return noise_fade(fx, fy, &fade_quintic);
}

} // namespace
