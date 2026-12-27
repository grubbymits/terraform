To make a noise function tile seamlessly with a **variable period** `P` (instead of being locked to a fixed table size like 256), wrap the **integer lattice corner coordinates** modulo `P` right before hashing—not the fractional coordinates inside each cell.

#### Core Mechanism (Periodic Lattice Wrapping)
1. **Split coordinates into cell + fraction:** `xi = floor(x)`, `xf = x - xi` (same for `y`, `z`).
2. **Wrap corner indices per axis:** For each corner `(xi + ox, yi + oy)`, compute `wx = mod(xi + ox, period_x)` and `wy = mod(yi + oy, period_y)` (using a true floor-modulo so negative coordinates stay in `[0, period - 1]`).
3. **Hash wrapped corners & interpolate:** Look up gradients from `hash(wx, wy, seed)`, dot with `(xf - ox, yf - oy)`, and blend with `fade(xf), fade(yf)`. Because `mod(0, P) == mod(P, P)`, opposite edges share the exact same corner gradients and smooth interpolation.

#### Example: 2D Periodic Perlin Noise (GLSL / Shader-style)
```glsl
float fade(float t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }

int modPos(int a, int m) {
    int r = a % m;
    return r < 0 ? r + m : r;
}

vec2 grad2(ivec2 cell, int seed) {
    uint h = uint(cell.x) * 374761393u + uint(cell.y) * 668265263u + uint(seed) * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    float angle = float(h & 1023u) * (6.2831853 / 1024.0);
    return vec2(cos(angle), sin(angle));
}

// p is in [0, period) for seamless tiling; period is integer cells per tile.
float periodicPerlin2D(vec2 p, ivec2 period, int seed) {
    ivec2 i0 = ivec2(floor(p));
    vec2 f = fract(p);
    vec2 u = vec2(fade(f.x), fade(f.y));

    ivec2 c00 = ivec2(modPos(i0.x, period.x),     modPos(i0.y, period.y));
    ivec2 c10 = ivec2(modPos(i0.x + 1, period.x), modPos(i0.y, period.y));
    ivec2 c01 = ivec2(modPos(i0.x, period.x),     modPos(i0.y + 1, period.y));
    ivec2 c11 = ivec2(modPos(i0.x + 1, period.x), modPos(i0.y + 1, period.y));

    float n00 = dot(grad2(c00, seed), f - vec2(0.0, 0.0));
    float n10 = dot(grad2(c10, seed), f - vec2(1.0, 0.0));
    float n01 = dot(grad2(c01, seed), f - vec2(0.0, 1.0));
    float n11 = dot(grad2(c11, seed), f - vec2(1.0, 1.0));

    float nx0 = mix(n00, n10, u.x);
    float nx1 = mix(n01, n11, u.x);
    return mix(nx0, nx1, u.y);
}
```

#### Gotchas with Variable Periods & fBm
* **Integer periods for grid noise:** Standard value/Perlin grids tile cleanly when `period` is an integer number of cells along each axis. If you want non-integer visual scales, scale `p` by `period / resolution` before calling the noise function.
* **Octaves (fBm) must scale period too:** For octave `k` with frequency `freq = pow(lacunarity, k)`, pass `period * int(freq)` (keeping `lacunarity` as an integer like `2` if you want exact octave alignment without seams).
* **Simplex / OpenSimplex caveat:** Skewed simplex grids are trickier to wrap for arbitrary periods than axis-aligned Perlin grids; if you need tiling simplex/flow noise with explicit periods, look at dedicated periodic formulations like `psrdnoise` in [Tiling Simplex Noise and Flow Noise in Two and Three Dimensions](https://jcgt.org), or use 4D/higher-dimensional sampling on a torus if you're doing animations.
* **Existing implementations:** For reference patterns and trade-offs, see [Tiling Noise | Ronja's tutorials](https://ronja-tutorials.com) and the [GameDev StackExchange periodic Perlin thread](https://stackexchange.com).

---

If you are building a lookup table of `(cos, sin)` UV values in C++, you are likely either precomputing **unit gradient vectors** for Perlin noise or mapping 2D coordinates onto a **4D torus** (`(cos(u), sin(u), cos(v), sin(v))`) to make non-periodic noise tile.

**Using a precomputed `(cos, sin)` gradient table with periodic integer lattice wrapping in C++ is faster and avoids the torus stretching artifacts of 4D projection.**

#### Approach 1: Periodic 2D Perlin with a `(cos, sin)` Gradient Table (Recommended)
Build a small table of unit vectors once using `std::cos` and `std::sin`, then wrap your grid corners modulo your variable `periodX` and `periodY`.

```cpp
#include <array>
#include <cmath>
#include <cstdint>

class PeriodicPerlin2D {
public:
    static constexpr size_t TABLE_SIZE = 256;
    static constexpr size_t TABLE_MASK = TABLE_SIZE - 1;

    struct Vec2 {
        float x, y;
    };

    PeriodicPerlin2D() {
        constexpr float TWO_PI = 6.28318530717958647692f;
        for (size_t i = 0; i < TABLE_SIZE; ++i) {
            float angle = (static_cast<float>(i) / TABLE_SIZE) * TWO_PI;
            gradTable[i] = { std::cos(angle), std::sin(angle) };
        }
    }

    // x in [0, periodX), y in [0, periodY) for one seamless tile.
    // periodX and periodY can vary per call (must be >= 1).
    float noise(float x, float y, int periodX, int periodY, uint32_t seed = 0) const {
        int x0 = fastFloor(x);
        int y0 = fastFloor(y);

        float xf = x - static_cast<float>(x0);
        float yf = y - static_cast<float>(y0);

        float u = fade(xf);
        float v = fade(yf);

        // Wrap lattice corners to [0, period - 1]
        int wx0 = modPos(x0,     periodX);
        int wx1 = modPos(x0 + 1, periodX);
        int wy0 = modPos(y0,     periodY);
        int wy1 = modPos(y0 + 1, periodY);

        const Vec2& g00 = gradTable[hash(wx0, wy0, seed) & TABLE_MASK];
        const Vec2& g10 = gradTable[hash(wx1, wy0, seed) & TABLE_MASK];
        const Vec2& g01 = gradTable[hash(wx0, wy1, seed) & TABLE_MASK];
        const Vec2& g11 = gradTable[hash(wx1, wy1, seed) & TABLE_MASK];

        float n00 = g00.x * xf          + g00.y * yf;
        float n10 = g10.x * (xf - 1.0f) + g10.y * yf;
        float n01 = g01.x * xf          + g01.y * (yf - 1.0f);
        float n11 = g11.x * (xf - 1.0f) + g11.y * (yf - 1.0f);

        float nx0 = lerp(n00, n10, u);
        float nx1 = lerp(n01, n11, u);
        return lerp(nx0, nx1, v);
    }

    // Multi-octave fBm that preserves seamless tiling
    float fbm(float u, float v, int basePeriodX, int basePeriodY, int octaves,
              float persistence = 0.5f, uint32_t seed = 0) const {
        float total = 0.0f;
        float amplitude = 1.0f;
        float maxAmplitude = 0.0f;
        int freq = 1;

        for (int i = 0; i < octaves; ++i) {
            int px = basePeriodX * freq;
            int py = basePeriodY * freq;
            total += noise(u * px, v * py, px, py, seed + static_cast<uint32_t>(i)) * amplitude;
            maxAmplitude += amplitude;
            amplitude *= persistence;
            freq *= 2; // Keep integer lacunarity so octave periods stay exact integers
        }
        return total / maxAmplitude;
    }

private:
    std::array<Vec2, TABLE_SIZE> gradTable{};

    static int fastFloor(float x) {
        int xi = static_cast<int>(x);
        return (x < static_cast<float>(xi)) ? (xi - 1) : xi;
    }

    static int modPos(int a, int m) {
        int r = a % m;
        return (r < 0) ? (r + m) : r;
    }

    static float fade(float t) {
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    }

    static float lerp(float a, float b, float t) {
        return a + t * (b - a);
    }

    static uint32_t hash(int x, int y, uint32_t seed) {
        uint32_t h = static_cast<uint32_t>(x) * 374761393u
                   + static_cast<uint32_t>(y) * 668265263u
                   + seed * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }
};
```

**`modPos` computes true Euclidean (floor) modulo so negative coordinates wrap cleanly into `[0, m - 1]` instead of staying negative.**

In C++, the built-in `%` operator is **truncated remainder**, not mathematical modulo—it preserves the sign of the dividend `a`:
*   `-1 % 4` evaluates to `-1` in C++ (which would cause an out-of-bounds read or break hashing).
*   `modPos(-1, 4)` evaluates to `3`, wrapping backward across the tile boundary cleanly.

#### Step-by-Step Breakdown
```cpp
static int modPos(int a, int m) {
    int r = a % m;             // 1. Remainder in range [-(m - 1), m - 1]
Use code with caution.
return (r < 0) ? (r + m) : r; // 2. Shift negative results up by m into [0, m - 1]
}
```

Example (m = 4)


Input a	C++ a % 4	modPos(a, 4)	Why it matters for tiling
-2	-2	2	Wraps seamlessly into negative coordinates
-1	-1	3	Left neighbor of cell 0 matches right edge (3)
0	0	0	Start of tile
3	3	3	Last cell before wrap
4	0	0	Right edge wraps back to 0 (wx1 = modPos(3 + 1, 4))


Performance Note

When sampling a texture strictly inside u, v ∈ [0, 1) where x >= 0 and y >= 0, a is never negative. You can simplify the right-edge wrap to (x0 + 1 == periodX) ? 0 : (x0 + 1) to avoid integer division (%) inside the inner pixel loop.

basePeriod sets the starting number of noise cells across a single tile at the first (lowest-frequency) octave of fbm.
In fbm (Fractal Brownian Motion), you layer multiple octaves of noise on top of each other—each one twice as detailed as the last. basePeriodX and basePeriodY act as the anchor frequency so every octave stays locked to the exact same tile boundaries.

How basePeriod Controls Each Octave

When u and v are normalized coordinates in [0, 1):
• Octave 0 (coarse shapes): Uses basePeriod * 1 cells across the tile (e.g., 4 × 4).
• Octave 1 (medium detail): Uses basePeriod * 2 cells across the tile (8 × 8).
• Octave 2 (fine detail): Uses basePeriod * 4 cells across the tile (16 × 16).
Because every octave's period is an exact integer multiple of basePeriod, all layers wrap at u = 1.0 and v = 1.0 simultaneously without creating visible seams.

Visual Effect of Changing basePeriod


basePeriod	Visual Result per Tile	Best Use Case
1 or 2	Large, sweeping gradients and broad shapes	Clouds, terrain heightmaps, large water waves
4 to 8	Balanced medium-scale clusters	Dirt, stone, plaster, foliage variation
16+	High-frequency, tight grain	Sand, brushed metal, fabric micro-detail


Why Separate basePeriodX and basePeriodY?

Having separate X and Y values prevents stretching on non-square textures:
• For a 512 × 512 square texture, use basePeriodX = 4, basePeriodY = 4.
• For a 1024 × 256 banner/trim texture, use basePeriodX = 16, basePeriodY = 4 so the noise cells stay square instead of stretching 4× horizontally.

To remove the % integer division, you replace it with a single branchless conditional subtraction (or precomputed row/column index arrays) because your texture coordinates u, v ∈ [0, 1) keep x0 strictly inside [0, periodX - 1].

1. Branchless Conditional Wrap (Best for General Point Sampling)

When x >= 0 and x < periodX, x0 is already wrapped, and x0 + 1 only ever overflows by 1 at the very right/bottom edge (x0 + 1 == periodX).
```cpp
// Replaces modPos when u, v are guaranteed in [0, 1)
float noiseFast(float x, float y, int periodX, int periodY, uint32_t seed = 0) const {
int x0 = static_cast(x); // Since x >= 0, static_cast(x) == floor(x)
int y0 = static_cast(y);
float xf = x - static_cast(x0);
float yf = y - static_cast(y0);
float u = fade(xf);
float v = fade(yf);
// No % division: just a single comparison (compiles to CMOV)
int wx0 = x0;
int wx1 = (x0 + 1 == periodX) ? 0 : (x0 + 1);
int wy0 = y0;
int wy1 = (y0 + 1 == periodY) ? 0 : (y0 + 1);
const Vec2& g00 = gradTable[hash(wx0, wy0, seed) & TABLE_MASK];
const Vec2& g10 = gradTable[hash(wx1, wy0, seed) & TABLE_MASK];
const Vec2& g01 = gradTable[hash(wx0, wy1, seed) & TABLE_MASK];
const Vec2& g11 = gradTable[hash(wx1, wy1, seed) & TABLE_MASK];
float n00 = g00.x * xf          + g00.y * yf;
float n10 = g10.x * (xf - 1.0f) + g10.y * yf;
float n01 = g01.x * xf          + g01.y * (yf - 1.0f);
float n11 = g11.x * (xf - 1.0f) + g11.y * (yf - 1.0f);
float nx0 = lerp(n00, n10, u);
float nx1 = lerp(n01, n11, u);
return lerp(nx0, nx1, v);
}
```

2. Precomputed X-Axis Lookup Table (Fastest for Full Texture Baking)

If you are generating an entire width × height texture, wx0, wx1, xf, and u depend only on the column x, not on y. You can compute them once per column before the y loop:
• Outer setup (O(width)): Store wx0[x], wx1[x], xf[x], and u[x] in small std::vector arrays.
• Row loop (y): Compute wy0, wy1, yf, and v once per scanline.
• Inner pixel loop (x): Zero floor, zero modulo, and zero fade calls—just array lookups, hashes, and lerp math.

What if u or v Can Go Outside [0, 1)?

If you pass arbitrary scrolling UVs (like u + time), wrap the float coordinate once before calling noiseFast:
cpp u -= std::floor(u); // Maps any float (negative or > 1) cleanly into [0, 1) v -= std::floor(v); 
That single std::floor on the input guarantees x stays in [0, periodX) so noiseFast never needs %.
