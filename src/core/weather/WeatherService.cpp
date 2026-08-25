#include "core/weather/WeatherService.h"

#include <algorithm>
#include <utility>

#include "core/weather/WeatherParser.h"

namespace awtrix::weather {

void Service::configure(bool enabled, std::string endpoint, std::string token,
                        int refreshMinutes) {
  const bool changed = enabled_ != enabled || endpoint_ != endpoint || token_ != token;
  enabled_ = enabled;
  endpoint_ = std::move(endpoint);
  token_ = std::move(token);
  refreshMs_ = static_cast<int64_t>(std::clamp(refreshMinutes, 5, 60)) * 60 * 1000;
  if (changed) {
    inFlight_ = false;
    nextRequestMs_ = 0;
  }
  if (!enabled_) state_.valid = false;
}

void Service::request(int64_t nowMs) {
  script::HttpRequest req;
  req.id = kRequestId;
  req.method = "GET";
  req.url = endpoint_;
  req.maxBytes = script::kMaxHttpBody;
  req.headers.push_back({"Authorization", "Bearer " + token_});
  req.headers.push_back({"Accept", "application/json"});
  if (http_.request(req)) {
    inFlight_ = true;
    nextRequestMs_ = nowMs + refreshMs_;
  } else {
    nextRequestMs_ = nowMs + 30 * 1000;
  }
}

void Service::tick(int64_t nowMs) {
  script::HttpResult result;
  while (results_.pop(result)) {
    inFlight_ = false;
    State parsed;
    if (result.ok && result.status >= 200 && result.status < 300 &&
        parseOneCall(result.body, parsed)) {
      parsed.updatedMs = nowMs;
      state_ = parsed;
      nextRequestMs_ = nowMs + refreshMs_;
    } else {
      nextRequestMs_ = nowMs + 30 * 1000;
    }
  }
  if (enabled_ && !token_.empty() && !endpoint_.empty() && !inFlight_ && nowMs >= nextRequestMs_)
    request(nowMs);
}

}
