#pragma once

#include <stdint.h>

enum class DownloadResult : uint8_t { Ok, Skipped, Cancelled, Network, SdWrite };

inline const char* downloadResultName(DownloadResult r) {
  switch (r) {
    case DownloadResult::Ok: return "Ok";
    case DownloadResult::Skipped: return "Skipped";
    case DownloadResult::Cancelled: return "Cancelled";
    case DownloadResult::Network: return "Network";
    case DownloadResult::SdWrite: return "SdWrite";
  }
  return "?";
}
