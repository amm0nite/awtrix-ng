#pragma once

#include <string_view>

#include "core/weather/WeatherState.h"

namespace awtrix::weather {

bool parseOneCall(std::string_view json, State& out);

}
