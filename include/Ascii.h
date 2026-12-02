#pragma once

#include <stddef.h>

// UTF-8 -> ASCII: accented Latin letters lose the accent, any other non-ASCII char becomes '?'.
// Output is always NUL-terminated and cut to fit outSize.
void toAscii(const char* utf8, char* out, size_t outSize);

// Runs fixed samples through toAscii; logs "toAscii ok" or the first failing input
bool toAsciiSelfCheck();
