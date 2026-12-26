#pragma once

#include <stdint.h>

enum class StreamError : uint8_t { None, Connect, Http, Tls, Decode, File };

inline const char* streamErrorName(StreamError e) {
  switch (e) {
    case StreamError::None: return "none";
    case StreamError::Connect: return "connection";
    case StreamError::Http: return "HTTP";
    case StreamError::Tls: return "TLS";
    case StreamError::Decode: return "decode";
    case StreamError::File: return "SD read";
  }
  return "?";
}
