#pragma once

#include <cstdint>
#include <string>

#include "core/script/AsyncQueue.h"
#include "core/script/ScriptServices.h"
#include "core/weather/WeatherState.h"

namespace awtrix::weather {

class Service {
 public:
  static constexpr uint32_t kRequestId = 0xFFFFFFFEu;

  explicit Service(script::IScriptHttp& http) : http_(http) {}
  void configure(bool enabled, std::string endpoint, std::string token, int refreshMinutes);
  void pushHttpResult(script::HttpResult result) { results_.push(std::move(result)); }
  void tick(int64_t nowMs);
  const State& state() const { return state_; }

 private:
  void request(int64_t nowMs);

  script::IScriptHttp& http_;
  script::AsyncQueue<script::HttpResult, 2> results_;
  State state_;
  std::string endpoint_;
  std::string token_;
  int64_t refreshMs_ = 10 * 60 * 1000;
  int64_t nextRequestMs_ = 0;
  bool enabled_ = false;
  bool inFlight_ = false;
};

}
