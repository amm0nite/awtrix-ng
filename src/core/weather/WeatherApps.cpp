#include "core/weather/WeatherApps.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/apps/builtin/BuiltinIcons.h"
#include "core/apps/builtin/ContentFrame.h"
#include "core/render/TextRenderer.h"

namespace awtrix::weather {
namespace {

uint32_t spriteColor(char pixel) {
  switch (pixel) {
    case 'A': return 0xFFB000;  // amber fill
    case 'B': return 0x3388FF;  // rain
    case 'C': return 0x99DDFF;  // wind / snow
    case 'D': return 0x526273;  // shaded edge
    case 'G': return 0x8293A6;  // cloud midtone
    case 'H': return 0xC7D2DC;  // cloud highlight
    case 'L': return 0xEEF5FA;  // brightest cloud edge
    case 'O': return 0xFF6600;  // warm sun ray
    case 'P': return 0xBB99FF;  // barometer rim
    case 'R': return 0xFF3B30;  // warning outline
    case 'W': return 0xFFFFFF;  // instrument highlight
    case 'Y': return 0xFFCC22;  // sun / lightning
    default: return 0;
  }
}

void sprite(Canvas& c, const char (&pixels)[8][9], int x = 0) {
  for (int y = 0; y < 8; ++y)
    for (int px = 0; px < 8; ++px) {
      const uint32_t color = spriteColor(pixels[y][px]);
      if (color) c.setPixel(x + px, y, color);
    }
}

constexpr char kClear[8][9] = {
    "...O....", ".O.Y.O..", "..YYY...", ".YYYYY..",
    "OYYYYYO.", ".YYYYY..", "..YYY...", ".O...O.."};
constexpr char kUvSun[8][9] = {
    "...OO...", ".O....O.", "..YYYY..", "OYYYYYYO",
    "OYYYYYYO", "..YYYY..", ".O....O.", "...OO..."};
constexpr char kPartlyCloudy[8][9] = {
    "..Y.....", ".YYY....", "..YLL...", "..LHHH..",
    ".LHHHHH.", ".GGGGGG.", "..DDDDD.", "........"};
constexpr char kCloud[8][9] = {
    "........", "...LL...", "..LHHH..", ".LHHHHH.",
    ".GGGGGG.", "..DDDDD.", "........", "........"};
constexpr char kRain[8][9] = {
    "...LL...", "..LHHH..", ".LHHHHH.", ".GGGGGG.",
    "..DDDDD.", ".B.B.B..", "B.B.B...", "........"};
constexpr char kSnow[8][9] = {
    "...LL...", "..LHHH..", ".LHHHHH.", ".GGGGGG.",
    "..DDDDD.", ".C.C.C..", "..C.C...", ".C.C.C.."};
constexpr char kThunder[8][9] = {
    "...LL...", "..LHHH..", ".LHHHHH.", ".GGGGGG.",
    "..DDYDD.", "...Y....", "..YY....", "..Y....."};
constexpr char kWind[8][9] = {
    ".....WW.", "CCCCCCW.", "........", ".CCCCCC.",
    "CC.....W", ".CCCCCC.", "........", "CCCCC..."};
constexpr char kPressure[8][9] = {
    "..PPP...", ".P...P..", "P....WP.", "P...W.P.",
    "P..W..P.", ".P...P..", "..PPP...", ".DDDDD.."};
constexpr char kWarning[8][9] = {
    "...R....", "..RAR...", "..RWR...", ".RAWAR..",
    ".RAWAR..", "RAAAAAR.", "RAAWAAR.", "RRRRRRR."};

void sky(Canvas& c, int condition, int x = 0) {
  if (condition == 800) return sprite(c, kClear, x);
  if (condition == 801) return sprite(c, kPartlyCloudy, x);
  if (condition >= 200 && condition < 300) return sprite(c, kThunder, x);
  if (condition >= 300 && condition < 600) return sprite(c, kRain, x);
  if (condition >= 600 && condition < 700) return sprite(c, kSnow, x);
  sprite(c, kCloud, x);
}

void windIcon(Canvas& c, int x = 0) {
  sprite(c, kWind, x);
}

void pressureIcon(Canvas& c, int x = 0) {
  sprite(c, kPressure, x);
}

void warningIcon(Canvas& c, int x = 0) {
  sprite(c, kWarning, x);
}

void uvIcon(Canvas& c, int x = 0) {
  sprite(c, kUvSun, x);
}

std::string temp(float c, bool celsius, bool degree = true) {
  const float value = celsius ? c : c * 9.0f / 5.0f + 32.0f;
  char b[16];
  std::snprintf(b, sizeof(b), degree ? "%.0f°" : "%.0f", value);
  return b;
}

void value(Canvas& c, const RenderCtx& ctx, const std::string& s, uint32_t color) {
  const ContentFrame f = contentFrame(c, builtinicon::kSize + text::measure(*ctx.font, s).inkWidth());
  text::drawCenteredIn(c, *ctx.font, s, 6, color, f.x + builtinicon::kSize,
                       f.width - builtinicon::kSize);
}

void marker(Canvas& c, bool tomorrow) {
  const uint32_t color = tomorrow ? 0x4488FF : 0x33DD66;
  c.setPixel(c.width() - 1, 0, color);
  if (tomorrow) c.setPixel(c.width() - 1, 2, color);
}

const char* compass(int degrees) {
  static const char* kDirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return kDirs[((degrees + 22) / 45) & 7];
}

}

Apps::Apps(const State& s)
    : state_(s), now_("GCNow", Page::Now, s), today_("GCToday", Page::Today, s),
      todayRain_("GCTodayRain", Page::TodayRain, s),
      tomorrow_("GCTomorrow", Page::Tomorrow, s),
      tomorrowRain_("GCTomorrowRain", Page::TomorrowRain, s), rain_("GCRain", Page::Rain, s),
      wind_("GCWind", Page::Wind, s), feels_("GCAir", Page::Feels, s),
      humidity_("GCHumidity", Page::Humidity, s), uv_("GCUV", Page::Uv, s),
      pressure_("GCPressure", Page::Pressure, s), alerts_("GCAlerts", Page::Alerts, s) {}

void Apps::addTo(AppRegistry& r) {
  for (IApp* a : {&now_, &today_, &todayRain_, &tomorrow_, &tomorrowRain_, &rain_, &wind_,
                  &feels_, &humidity_, &uv_, &pressure_, &alerts_})
    r.add(a);
}

std::vector<std::string> Apps::ids() const {
  return {"GCNow", "GCToday", "GCTodayRain", "GCTomorrow", "GCTomorrowRain", "GCRain",
          "GCWind", "GCAir", "GCHumidity", "GCUV", "GCPressure", "GCAlerts"};
}

bool Apps::wantsShow(const std::string& id, int64_t nowMs) const {
  if (!fresh(state_, nowMs)) return false;
  return id != "GCAlerts" || state_.alerts > 0;
}

void App::render(Canvas& c, const RenderCtx& ctx) {
  c.clear();
  char b[24];
  switch (page_) {
    case Page::Now: {
      sky(c, state_.condition);
      const uint32_t tint = state_.temperatureC <= 0 ? 0x00AAFF
                            : state_.temperatureC >= 28 ? 0xFF4000 : 0x00DD66;
      value(c, ctx, temp(state_.temperatureC, ctx.settings->useCelsius), tint);
      break;
    }
    case Page::Today:
    case Page::Tomorrow: {
      const bool tomorrow = page_ == Page::Tomorrow;
      const Day& d = tomorrow ? state_.tomorrow : state_.today;
      marker(c, tomorrow); sky(c, d.condition);
      std::snprintf(b, sizeof(b), "%s/%s", temp(d.lowC, ctx.settings->useCelsius, false).c_str(),
                    temp(d.highC, ctx.settings->useCelsius).c_str());
      value(c, ctx, b, 0xFFFFFF);
      break;
    }
    case Page::TodayRain:
    case Page::TomorrowRain: {
      const bool tomorrow = page_ == Page::TomorrowRain;
      marker(c, tomorrow); builtinicon::draw(c, builtinicon::kDrop, 0, 0);
      std::snprintf(b, sizeof(b), "%u%%", tomorrow ? state_.tomorrow.rainChance
                                                    : state_.today.rainChance);
      value(c, ctx, b, 0x66BBFF);
      break;
    }
    case Page::Rain:
      builtinicon::draw(c, builtinicon::kDrop, 0, 0);
      if (state_.rainPeak <= 0 || state_.rainBins == 0) {
        value(c, ctx, "DRY", 0x66CCFF);
      } else {
        c.drawLine(9, 7, c.width() - 1, 7, 0x102030);
        for (int i = 0; i < state_.rainBins; ++i) {
          const int bar = static_cast<int>(std::lround(state_.rain[i] * 7 / state_.rainPeak));
          const int x = state_.rainBins == 1 ? 9 : 9 + i * (c.width() - 10) / (state_.rainBins - 1);
          if (bar > 0) c.fillRect(x, 8 - bar, 1, bar, 0x3388FF);
        }
      }
      break;
    case Page::Wind:
      windIcon(c); std::snprintf(b, sizeof(b), "%s %.1f", compass(state_.windDegrees), state_.windSpeed);
      value(c, ctx, b, 0x99DDFF); break;
    case Page::Feels:
      builtinicon::draw(c, builtinicon::kThermometer, 0, 0);
      value(c, ctx, temp(state_.feelsLikeC, ctx.settings->useCelsius), 0x66FFCC); break;
    case Page::Humidity:
      builtinicon::draw(c, builtinicon::kDrop, 0, 0);
      std::snprintf(b, sizeof(b), "%d%%", state_.humidity); value(c, ctx, b, 0x44CCFF); break;
    case Page::Uv:
      uvIcon(c); std::snprintf(b, sizeof(b), "%.1f", state_.uv);
      value(c, ctx, b, state_.uv >= 6 ? 0xFF8833 : 0xFFDD33); break;
    case Page::Pressure:
      pressureIcon(c); std::snprintf(b, sizeof(b), "%d", state_.pressure);
      value(c, ctx, b, 0xBB99FF); break;
    case Page::Alerts:
      warningIcon(c);
      std::snprintf(b, sizeof(b), state_.alerts > 9 ? "+WARN" : state_.alerts > 1 ? "%uWARN" : "WARN",
                    state_.alerts);
      value(c, ctx, b, 0xFF5533); break;
  }
}

}
