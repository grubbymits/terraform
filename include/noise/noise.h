
using TileableNoiseFunc = double(double, double, uint32_t);

double noise16x16_none(double fx, double fy, uint32_t period);
double noise16x16_hermite(double fx, double fy, uint32_t period);
double noise16x16_quintic(double fx, double fy, uint32_t period);
double noise32x32_none(double fx, double fy, uint32_t period);
double noise32x32_hermite(double fx, double fy, uint32_t period);
double noise32x32_quintic(double fx, double fy, uint32_t period);
double noise64x64_none(double fx, double fy, uint32_t period);
double noise64x64_hermite(double fx, double fy, uint32_t period);
double noise64x64_quintic(double fx, double fy, uint32_t period);
