#pragma once

#include <stdint.h>

#include "StorageLimits.h"

struct Artist {
  char id[kIdLen];
  char name[kNameLen];
  uint16_t albumCount;
};
