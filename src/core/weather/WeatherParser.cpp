#include "core/weather/WeatherParser.h"

#include <algorithm>
#include <cmath>

#include "core/api/JsonReader.h"

namespace awtrix::weather {
namespace {

bool number(api::JsonReader obj, const char* key, double& out) {
  const api::JsonReader v = api::memberValue(obj, key);
  return v.isNumber() && v.asDouble(out);
}

bool integer(api::JsonReader obj, const char* key, int& out) {
  double v = 0;
  if (!number(obj, key, v)) return false;
  out = static_cast<int>(std::lround(v));
  return true;
}

bool condition(api::JsonReader obj, int& out) {
  api::JsonReader a = api::memberValue(obj, "weather");
  if (!a.enterArray() || !a.nextElement() || !a.isObject()) return false;
  return integer(a, "id", out);
}

bool day(api::JsonReader obj, Day& out) {
  api::JsonReader t = api::memberValue(obj, "temp");
  double low = 0, high = 0, pop = 0;
  int id = 800;
  if (!t.isObject() || !number(t, "min", low) || !number(t, "max", high) ||
      !number(obj, "pop", pop) || !condition(obj, id))
    return false;
  out.lowC = static_cast<float>(low);
  out.highC = static_cast<float>(high);
  out.rainChance = static_cast<uint8_t>(std::clamp(std::lround(pop * 100.0), 0l, 100l));
  out.condition = id;
  return true;
}

}

bool parseOneCall(std::string_view json, State& out) {
  if (!api::isWellFormed(json)) return false;
  api::JsonReader root(json);
  if (!root.isObject()) return false;

  State next;
  api::JsonReader current = api::memberValue(root, "current");
  double temp = 0, feels = 0, uv = 0, wind = 0;
  if (!current.isObject() || !number(current, "temp", temp) ||
      !number(current, "feels_like", feels) || !number(current, "uvi", uv) ||
      !number(current, "wind_speed", wind) || !integer(current, "humidity", next.humidity) ||
      !integer(current, "pressure", next.pressure) ||
      !integer(current, "wind_deg", next.windDegrees) || !condition(current, next.condition))
    return false;
  next.temperatureC = static_cast<float>(temp);
  next.feelsLikeC = static_cast<float>(feels);
  next.uv = static_cast<float>(uv);
  next.windSpeed = static_cast<float>(wind);

  api::JsonReader daily = api::memberValue(root, "daily");
  if (!daily.enterArray() || !daily.nextElement() || !daily.isObject() ||
      !day(daily, next.today) || !daily.skipValue() || !daily.nextElement() ||
      !daily.isObject() || !day(daily, next.tomorrow))
    return false;

  api::JsonReader minutely = api::memberValue(root, "minutely");
  int sample = 0;
  if (minutely.enterArray()) {
    while (sample < 60 && minutely.nextElement()) {
      double amount = 0;
      if (minutely.isObject() && number(minutely, "precipitation", amount)) {
        const int bin = sample / 4;
        next.rain[bin] = std::max(next.rain[bin], static_cast<float>(amount));
        next.rainPeak = std::max(next.rainPeak, static_cast<float>(amount));
        next.rainBins = static_cast<uint8_t>(bin + 1);
      }
      if (!minutely.skipValue()) break;
      ++sample;
    }
  }

  api::JsonReader alerts = api::memberValue(root, "alerts");
  if (alerts.enterArray()) {
    while (alerts.nextElement()) {
      if (next.alerts < 255) ++next.alerts;
      if (!alerts.skipValue()) break;
    }
  }
  next.valid = true;
  out = next;
  return true;
}

}
