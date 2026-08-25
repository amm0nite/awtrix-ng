#pragma once

#include <string>
#include <vector>

#include "core/apps/AppRegistry.h"
#include "core/weather/WeatherState.h"

namespace awtrix::weather {

enum class Page { Now, Today, TodayRain, Tomorrow, TomorrowRain, Rain, Wind, Feels, Humidity, Uv, Pressure, Alerts };

class App : public IApp {
 public:
  App(const char* id, Page page, const State& state) : id_(id), page_(page), state_(state) {}
  const std::string& id() const override { return id_; }
  void render(Canvas& canvas, const RenderCtx& ctx) override;

 private:
  std::string id_;
  Page page_;
  const State& state_;
};

class Apps {
 public:
  explicit Apps(const State& state);
  void addTo(AppRegistry& registry);
  std::vector<std::string> ids() const;
  bool wantsShow(const std::string& id, int64_t nowMs) const;

 private:
  const State& state_;
  App now_, today_, todayRain_, tomorrow_, tomorrowRain_, rain_, wind_, feels_, humidity_, uv_,
      pressure_, alerts_;
};

}
