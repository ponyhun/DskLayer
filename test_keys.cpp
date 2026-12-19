#include "shortcuts.hpp"
#include <cassert>
int main() {
  auto k = shortcuts::load(J::object());
  for (int i = 0; i < 13; i++) {
    assert(shortcuts::valid(k[i]));
    assert(shortcuts::duplicate(k, i) < 0);
  }
  assert(k[10] == 0x625 && k[11] == 0x627 && k[12] == 0x649);
  auto old = shortcuts::load(J{{"betaMap", "Z-3456789X"}});
  assert(old[0] == 0x65a && !old[1] && old[9] == 0x658);
  old[12] = old[0];
  assert(shortcuts::duplicate(old, 0) == 12);
  old[12] = 0;
  assert(shortcuts::duplicate(old, 1) == -1);
  assert(shortcuts::load(J{{"shortcuts", old}}) == old);
  assert(!shortcuts::valid(65) && !shortcuts::valid(0x67b) &&
         shortcuts::valid(0x241));
}
