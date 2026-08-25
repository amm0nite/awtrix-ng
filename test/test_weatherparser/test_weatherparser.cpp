#include <unity.h>

#include "core/weather/WeatherApps.h"
#include "core/weather/WeatherParser.h"
#include "core/weather/WeatherService.h"

using namespace awtrix::weather;

void setUp() {}
void tearDown() {}

namespace {

constexpr const char* kPayload = R"({
  "lat":43.6,
  "current":{"temp":27.6,"feels_like":28.4,"pressure":1012,"humidity":44,
    "uvi":4.9,"wind_speed":4.15,"wind_deg":315,"weather":[{"id":801,"main":"Clouds"}]},
  "minutely":[
    {"dt":1,"precipitation":0},{"dt":2,"precipitation":0.1},
    {"dt":3,"precipitation":0.4},{"dt":4,"precipitation":0.2},
    {"dt":5,"precipitation":1.2}
  ],
  "daily":[
    {"temp":{"day":25,"min":17.2,"max":29.7},"weather":[{"id":500}],"pop":0.36},
    {"temp":{"day":22,"min":15.1,"max":24.4},"weather":[{"id":800}],"pop":0.05}
  ],
  "alerts":[{"sender_name":"x","event":"Heat"},{"sender_name":"y","event":"Wind"}]
})";

class FakeHttp : public awtrix::script::IScriptHttp {
 public:
  bool request(const awtrix::script::HttpRequest& value) override {
    requestValue = value;
    ++requests;
    return accepts;
  }

  awtrix::script::HttpRequest requestValue;
  int requests = 0;
  bool accepts = true;
};

#define G {0, 3, 3, 4, 0, 0}
const awtrix::FontGlyph kGlyphs[] = {G, G, G, G, G, G, G, G, G, G,
                                      G, G, G, G, G, G, G, G, G, G};
#undef G
const uint8_t kBitmaps[] = {0xFF, 0x80};
const awtrix::GfxFont kFont = {kBitmaps, kGlyphs, '.', 'A', 8};

awtrix::Canvas render(Page page, State& state) {
  awtrix::Settings settings;
  awtrix::RuntimeState runtime;
  awtrix::RenderCtx ctx;
  ctx.settings = &settings;
  ctx.runtime = &runtime;
  ctx.font = &kFont;
  awtrix::Canvas canvas(32, 8);
  App app("test", page, state);
  app.render(canvas, ctx);
  return canvas;
}

void test_parses_the_fields_used_by_every_native_page() {
  State s;
  TEST_ASSERT_TRUE(parseOneCall(kPayload, s));
  TEST_ASSERT_TRUE(s.valid);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 27.6f, s.temperatureC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 28.4f, s.feelsLikeC);
  TEST_ASSERT_EQUAL_INT(44, s.humidity);
  TEST_ASSERT_EQUAL_INT(1012, s.pressure);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4.9f, s.uv);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4.15f, s.windSpeed);
  TEST_ASSERT_EQUAL_INT(315, s.windDegrees);
  TEST_ASSERT_EQUAL_INT(801, s.condition);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 17.2f, s.today.lowC);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 29.7f, s.today.highC);
  TEST_ASSERT_EQUAL_UINT8(36, s.today.rainChance);
  TEST_ASSERT_EQUAL_INT(500, s.today.condition);
  TEST_ASSERT_EQUAL_UINT8(5, s.tomorrow.rainChance);
  TEST_ASSERT_EQUAL_INT(800, s.tomorrow.condition);
  TEST_ASSERT_EQUAL_UINT8(2, s.rainBins);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.4f, s.rain[0]);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.2f, s.rain[1]);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.2f, s.rainPeak);
  TEST_ASSERT_EQUAL_UINT8(2, s.alerts);
}

void test_optional_minutely_and_alerts_may_be_absent() {
  constexpr const char* minimal = R"({"current":{"temp":1,"feels_like":2,"pressure":3,
    "humidity":4,"uvi":5,"wind_speed":6,"wind_deg":7,"weather":[{"id":800}]},
    "daily":[{"temp":{"min":8,"max":9},"weather":[{"id":801}],"pop":0},
             {"temp":{"min":10,"max":11},"weather":[{"id":802}],"pop":1}]})";
  State s;
  TEST_ASSERT_TRUE(parseOneCall(minimal, s));
  TEST_ASSERT_EQUAL_UINT8(0, s.rainBins);
  TEST_ASSERT_EQUAL_UINT8(0, s.alerts);
}

void test_incomplete_or_truncated_payload_is_rejected_without_overwriting_state() {
  State s;
  s.valid = true;
  s.temperatureC = 99;
  TEST_ASSERT_FALSE(parseOneCall("{\"current\":{}}", s));
  TEST_ASSERT_TRUE(s.valid);
  TEST_ASSERT_EQUAL_FLOAT(99, s.temperatureC);
  TEST_ASSERT_FALSE(parseOneCall("{\"current\":", s));
}

void test_service_sends_bearer_request_and_publishes_only_a_valid_result() {
  FakeHttp http;
  Service service(http);
  service.configure(true, "https://weather.test/onecall", "secret", 10);
  service.tick(0);
  TEST_ASSERT_EQUAL_INT(1, http.requests);
  TEST_ASSERT_EQUAL_STRING("GET", http.requestValue.method.c_str());
  TEST_ASSERT_EQUAL_STRING("https://weather.test/onecall", http.requestValue.url.c_str());
  TEST_ASSERT_EQUAL_UINT32(Service::kRequestId, http.requestValue.id);
  TEST_ASSERT_EQUAL_UINT(awtrix::script::kMaxHttpBody, http.requestValue.maxBytes);
  TEST_ASSERT_EQUAL_UINT(2, http.requestValue.headers.size());
  TEST_ASSERT_EQUAL_STRING("Authorization", http.requestValue.headers[0].first.c_str());
  TEST_ASSERT_EQUAL_STRING("Bearer secret", http.requestValue.headers[0].second.c_str());

  awtrix::script::HttpResult result;
  result.id = Service::kRequestId;
  result.ok = true;
  result.status = 200;
  result.body = kPayload;
  service.pushHttpResult(std::move(result));
  service.tick(123);
  TEST_ASSERT_TRUE(service.state().valid);
  TEST_ASSERT_EQUAL_INT64(123, service.state().updatedMs);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 27.6f, service.state().temperatureC);

  service.configure(false, "https://weather.test/onecall", "secret", 10);
  TEST_ASSERT_FALSE(service.state().valid);
}

void test_weather_icons_have_distinct_highlighted_native_sprites() {
  State state;
  state.condition = 800;
  awtrix::Canvas clear = render(Page::Now, state);
  TEST_ASSERT_EQUAL_HEX32(0xFF6600, clear.getPixel(3, 0));
  TEST_ASSERT_EQUAL_HEX32(0xFFCC22, clear.getPixel(3, 3));

  state.condition = 801;
  awtrix::Canvas partly = render(Page::Now, state);
  TEST_ASSERT_EQUAL_HEX32(0xFFCC22, partly.getPixel(2, 0));
  TEST_ASSERT_EQUAL_HEX32(0xEEF5FA, partly.getPixel(3, 2));
  TEST_ASSERT_EQUAL_HEX32(0x526273, partly.getPixel(3, 6));

  state.condition = 500;
  awtrix::Canvas rain = render(Page::Now, state);
  TEST_ASSERT_EQUAL_HEX32(0x3388FF, rain.getPixel(1, 5));
  state.condition = 601;
  TEST_ASSERT_EQUAL_HEX32(0x99DDFF, render(Page::Now, state).getPixel(1, 5));
  state.condition = 211;
  TEST_ASSERT_EQUAL_HEX32(0xFFCC22, render(Page::Now, state).getPixel(4, 4));

  awtrix::Canvas wind = render(Page::Wind, state);
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, wind.getPixel(5, 0));
  TEST_ASSERT_EQUAL_HEX32(0x99DDFF, wind.getPixel(0, 1));
  awtrix::Canvas pressure = render(Page::Pressure, state);
  TEST_ASSERT_EQUAL_HEX32(0xBB99FF, pressure.getPixel(2, 0));
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, pressure.getPixel(5, 2));
  awtrix::Canvas uv = render(Page::Uv, state);
  TEST_ASSERT_EQUAL_HEX32(0xFF6600, uv.getPixel(3, 0));
  TEST_ASSERT_EQUAL_HEX32(0xFFCC22, uv.getPixel(2, 2));
  TEST_ASSERT_EQUAL_HEX32(0xFF6600, uv.getPixel(0, 3));
  awtrix::Canvas warning = render(Page::Alerts, state);
  TEST_ASSERT_EQUAL_HEX32(0xFF3B30, warning.getPixel(3, 0));
  TEST_ASSERT_EQUAL_HEX32(0xFFB000, warning.getPixel(3, 1));
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, warning.getPixel(3, 2));
}

}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_parses_the_fields_used_by_every_native_page);
  RUN_TEST(test_optional_minutely_and_alerts_may_be_absent);
  RUN_TEST(test_incomplete_or_truncated_payload_is_rejected_without_overwriting_state);
  RUN_TEST(test_service_sends_bearer_request_and_publishes_only_a_valid_result);
  RUN_TEST(test_weather_icons_have_distinct_highlighted_native_sprites);
  return UNITY_END();
}
