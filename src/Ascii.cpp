#include "Ascii.h"

#include <Arduino.h>
#include <stdint.h>
#include <string.h>

namespace {

// U+00C0..U+00FF; "?" for the two non-letters (multiplication and division signs)
const char* const kLatin1[64] = {
  "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
  "D", "N", "O", "O", "O", "O", "O", "?", "O", "U", "U", "U", "U", "Y", "T", "ss",
  "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
  "d", "n", "o", "o", "o", "o", "o", "?", "o", "u", "u", "u", "u", "y", "t", "y",
};

// U+0100..U+017F (Latin Extended-A), one base letter per code point
const char kLatinExtA[] =
  "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOo"
  "RrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
static_assert(sizeof(kLatinExtA) - 1 == 128, "one char per code point");

// Decodes one UTF-8 code point and advances p; returns 0xFFFD for malformed input
uint32_t nextCodePoint(const uint8_t*& p) {
  const uint8_t c = *p++;
  if (c < 0x80) return c;
  int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1;
  if (extra < 0) return 0xFFFD;  // stray continuation byte
  uint32_t cp = c & (0x3F >> extra);
  while (extra--) {
    if ((*p & 0xC0) != 0x80) return 0xFFFD;  // truncated sequence; don't consume the next char
    cp = (cp << 6) | (*p++ & 0x3F);
  }
  return cp;
}

}  // namespace

void toAscii(const char* utf8, char* out, size_t outSize) {
  if (outSize == 0) return;
  const uint8_t* p = reinterpret_cast<const uint8_t*>(utf8);
  size_t len = 0;
  while (*p) {
    const uint32_t cp = nextCodePoint(p);
    char single[2] = {'?', '\0'};
    const char* repl = single;
    if (cp < 0x80) single[0] = (char)cp;
    else if (cp >= 0xC0 && cp <= 0xFF) repl = kLatin1[cp - 0xC0];
    else if (cp >= 0x100 && cp <= 0x17F) single[0] = kLatinExtA[cp - 0x100];
    for (; *repl; repl++) {
      if (len + 1 >= outSize) goto done;
      out[len++] = *repl;
    }
  }
done:
  out[len] = '\0';
}

bool toAsciiSelfCheck() {
  struct Sample {
    const char* in;
    const char* expected;
    size_t outSize;
  };
  const Sample samples[] = {
    {"Caf\xC3\xA9", "Cafe", 48},             // é
    {"Ni\xC3\xB1o", "Nino", 48},             // ñ
    {"Bj\xC3\xB6rk", "Bjork", 48},           // ö
    {"Stra\xC3\x9F" "e", "Strasse", 48},     // ß -> ss
    {"\xC5\x81\xC3\xB3\x64\xC5\xBA", "Lodz", 48},  // Łódź (Latin Extended-A)
    {"Hi \xF0\x9F\x98\x80", "Hi ?", 48},     // emoji
    {"Caf\xC3\xA9", "Caf", 4},               // cut to fit
    {"a\xC3", "a?", 48},                     // truncated sequence
  };
  char out[48];
  for (const Sample& s : samples) {
    toAscii(s.in, out, s.outSize);
    if (strcmp(out, s.expected) != 0) {
      log_e("toAscii FAIL: expected \"%s\", got \"%s\"", s.expected, out);
      return false;
    }
  }
  log_i("toAscii ok");
  return true;
}
