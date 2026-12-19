#include "model.hpp"
#include <cassert>
int main() {
  auto c = J::parse(
      R"({"original":"a","current":"b","order":["a","b","c"],"items":{"a":{"name":"原","path":"A"},"b":{"name":"工作","path":"B"},"c":{"name":"娱乐","path":"C"}},"betaDefault":"c","unknown":1})");
  c["betaRules"] = {{"editor", "c"}, {"browser", "b"}};
  c["betaLast"] = c["last"] = c["default"] = "c";
  assert(!removal::allowed(c, "c"));
  try {
    removeDesk(c, "c");
    assert(false);
  } catch (const std::invalid_argument &) {
  }
  c["betaDefault"] = "a";
  assert(removal::allowed(c, "c") && removal::target(c) == "a");
  assert(removal::inside("/desk/files", "/desk/files/sub"));
  assert(!removal::inside("/desk/files", "/desk/files2"));
  assert(!removal::inside("/desk/files", "/desk/files/../other"));
  assert(removal::obsolete(true, true, false, false));
  assert(removal::obsolete(false, true, true, false));
  assert(!removal::obsolete(false, true, false, false));
  assert(!removal::obsolete(true, false, false, false));
  assert(!removal::obsolete(false, true, true, true));
  auto out = removeDesk(c, "c");
  assert(out["betaDefault"] == "a" && out["unknown"] == 1 &&
         out["order"].size() == 2 && c["items"].size() == 3);
  assert(out.at("betaRules").size() == 1 && out["betaRules"]["browser"] == "b");
  for (auto key : {"betaLast", "last", "default"})
    assert(out.at(key) == "a");
  for (int i = 0; i < 1000; ++i) {
    auto fresh = out;
    fresh["items"]["new"] = {{"name", "桌面"}, {"path", "D"}};
    fresh["order"].push_back("new");
    if (i % 2) {
      fresh["current"] = "new";
      validateModel(fresh);
      fresh["current"] = "b";
    }
    assert(removeDesk(fresh, "new") == out);
  }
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
