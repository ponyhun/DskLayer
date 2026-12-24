#include "wallpaper.hpp"
#include <cassert>
#include <iostream>
int main() {
  J a = {{"style", 4}, {"screens", {{"old", "a.png"}}}}, b = a;
  b["screens"]["old"] = "b.png";
  J cfg = {{"original", "1"}, {"current", "1"}};
  cfg["items"]["1"]["betaWallpaper"] = a;
  cfg["items"]["2"]["betaWallpaper"] = b;
  cfg["items"]["3"] = J::object();
  for (int i = 0; i < 1000; ++i) {
    cfg = walls::departing(cfg, "2", false);
    cfg = J::parse(cfg.dump());
    J windows = {{"screens", {{"new", "b.png"}}}};
    cfg = walls::departing(cfg, "1", true);
    assert(cfg["betaLast"] == "2");
    assert(walls::mapped(walls::saved(cfg, "1"), windows)["screens"]["new"] ==
           "a.png");
    assert(walls::saved(cfg, "3") == a);
    cfg = walls::departing(cfg, "2", false);
    assert(walls::saved(cfg, "2") == b && walls::saved(cfg, "1") == a);
  }
  a["screens"]["right"] = "c.png";
  assert(walls::mapped(a, a) == a);
  std::cout << "PASS wallpaper isolation, 1000 restart cycles and changed "
               "display IDs\n";
}
