#pragma once
#include "layout.hpp"
#include <array>
namespace shortcuts {
// Low byte is a virtual key. Upper byte uses HOTKEYF_SHIFT/CONTROL/ALT.
using Keys = std::array<int, 13>;
inline Keys load(const J &data) {
  Keys keys{};
  auto legacy = data.value("betaMap", "123456789N");
  if (legacy.size() != 10)
    legacy = "123456789N";
  for (int i = 0; i < 10; i++)
    if (legacy[i] != '-')
      keys[i] = 0x600 | legacy[i];
  keys[10] = 0x625;
  keys[11] = 0x627;
  keys[12] = 0x649;
  if (data.contains("shortcuts") && data.at("shortcuts").is_array() &&
      data.at("shortcuts").size() == keys.size())
    keys = data.at("shortcuts").get<Keys>();
  return keys;
}
inline int duplicate(const Keys &keys, int slot) {
  if (keys[slot])
    for (int i = 0; i < 13; i++)
      if (i != slot && keys[i] == keys[slot])
        return i;
  return -1;
}
inline bool valid(int code) {
  int key = code & 255;
  return !code ||
         (code >= 256 && code < 2048 && key && key != 0x7b && key != 0x5b &&
          key != 0x5c && ((code & 0x600) || (key >= 0x70 && key < 0x7b)));
}
} // namespace shortcuts
