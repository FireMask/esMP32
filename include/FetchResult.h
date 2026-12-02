#pragma once

#include <stdint.h>

enum class FetchResult : uint8_t { Ok, NoWifi, Network, Auth, BadResponse };

inline const char* fetchResultName(FetchResult r) {
  switch (r) {
    case FetchResult::Ok: return "Ok";
    case FetchResult::NoWifi: return "NoWifi";
    case FetchResult::Network: return "Network";
    case FetchResult::Auth: return "Auth";
    case FetchResult::BadResponse: return "BadResponse";
  }
  return "?";
}
