#pragma once

#include <stdint.h>

#include "StorageLimits.h"

struct Album {
  char id[kIdLen];
  char title[kNameLen];
  uint16_t year;  // 0 = unknown, shown blank
};
