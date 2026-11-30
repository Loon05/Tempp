#pragma once
#include <cstdint>
#include "ast/AsterixConsts.h"

namespace ast {

// Encode latitude in degrees to 24-bit two's complement
int32_t EncodeLat(double latDeg);

// Encode longitude in degrees to 24-bit two's complement
int32_t EncodeLon(double lonDeg);

// Decode 24-bit latitude to degrees
double DecodeLat(int32_t code24);

// Decode 24-bit longitude to degrees
double DecodeLon(int32_t code24);

// Encode geometric altitude in meters (LSB = 2 m)
int16_t EncodeAltitude(double altM);

// Decode altitude to meters
double DecodeAltitude(int16_t code);

// Encode speed in m/s (LSB = 0.1 m/s)
uint16_t EncodeSpeed(double speedMs);

// Decode speed to m/s
double DecodeSpeed(uint16_t code);

// Encode heading in degrees (0..360, clockwise from True North, LSB = 360/2^16)
uint16_t EncodeHeading(double headingDeg);

// Decode heading to degrees [0, 360)
double DecodeHeading(uint16_t code);

// Flat earth projection for local area (R = 6378137 m):
// Converts local cartesian (x = East, y = North) relative to (lat0, lon0) into WGS-84 (lat, lon)
void CartesianToWgs84(double lat0Deg, double lon0Deg, double xM, double yM, double& outLatDeg, double& outLonDeg);

// Converts WGS-84 (lat, lon) into local cartesian (x, y) relative to (lat0, lon0)
void Wgs84ToCartesian(double lat0Deg, double lon0Deg, double latDeg, double lonDeg, double& outXM, double& outYM);

// Converts velocity (vx = East, vy = North) to Polar (speed, heading)
void VelocityCartesianToPolar(double vxMs, double vyMs, double& outSpeedMs, double& outHeadingDeg);

// Converts Polar (speed, heading) to Cartesian velocity (vx, vy)
void VelocityPolarToCartesian(double speedMs, double headingDeg, double& outVxMs, double& outVyMs);

// Calculate Track Quality formula according to Spec [7]:
// TQ = round((1.8 * Sn + Sn1 + 0.5 * Sn2) * K), clamped to [0, 10]
uint8_t ComputeTrackQuality(double sn, double sn1, double sn2, double k = 1.0);

} // namespace ast
