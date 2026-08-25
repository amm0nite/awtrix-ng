#pragma once

#include <cstdint>

namespace awtrix::weather {

struct Day {
  float lowC = 0;
  float highC = 0;
  uint8_t rainChance = 0;
  int condition = 800;
};

struct State {
  bool valid = false;
  int64_t updatedMs = 0;
  float temperatureC = 0;
  float feelsLikeC = 0;
  float uv = 0;
  float windSpeed = 0;
  int humidity = 0;
  int pressure = 0;
  int windDegrees = 0;
  int condition = 800;
  Day today;
  Day tomorrow;
  float rain[15] = {};
  float rainPeak = 0;
  uint8_t rainBins = 0;
  uint8_t alerts = 0;
};

inline bool fresh(const State& s, int64_t nowMs) {
  return s.valid && nowMs >= s.updatedMs && nowMs - s.updatedMs <= 30 * 60 * 1000;
}

}
