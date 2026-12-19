#include "model.hpp"
#include <cassert>
int main() {
  auto c = J::parse(
      R"({"original":"a","current":"b","order":["a","b","c"],"items":{"a":{"name":"原","path":"A"},"b":{"name":"工作","path":"B"},"c":{"name":"娱乐","path":"C"}},"betaDefault":"c","unknown":1})");
  auto out = removeDesk(c, "c");
  assert(out["betaDefault"] == "a" && out["unknown"] == 1 &&
         out["order"].size() == 2 && c["items"].size() == 3);
  for (auto k : {"a", "b", "d"}) {
    try {
      removeDesk(c, k);
      assert(false);
    } catch (const std::exception &) {
    }
  }
  c["order"][2] = "b";
  try {
    validateModel(c);
    assert(false);
  } catch (const std::exception &) {
  }
  assert(cycle(0, -1, 3) == 2 && cycle(2, 1, 3) == 0);
}
