#include "search.hpp"
#include "public_rules.hpp"
#include "storage.hpp"
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "seed.hpp"
#include "layout.hpp"
#include <cassert>
#include <iostream>
void testStorage() {
  namespace fs = std::filesystem;
  char path[] = "/tmp/dm-storage-XXXXXX";
  assert(mkdtemp(path));
  fs::path base = path;
  auto file = base / "Files" / "设计.lnk",
       store = base / "HiddenIcons" / "设计.lnk",
       other = base / "other" / "设计.lnk";
  for (auto name : {file, store, other})
    fs::create_directories(name.parent_path());
  std::ofstream(file) << "managed";
  std::ofstream(other) << "untouched";
  struct stat before{};
  assert(!stat(file.c_str(), &before));
  auto apply = [&](bool show) {
    bool here = fs::exists(file), away = fs::exists(store);
    struct stat now{};
    bool match = !stat((here ? file : store).c_str(), &now) &&
                 before.st_ino == now.st_ino;
    auto op = planIcon(show, here, away, match);
    if (op == IconMove::Park || op == IconMove::Restore)
      assert(!renameat2(AT_FDCWD, (here ? file : store).c_str(), AT_FDCWD,
                        (here ? store : file).c_str(), RENAME_NOREPLACE));
    return op;
  };
  for (int i = 0; i < 1000; i++) {
    assert(apply(false) == IconMove::Park);
    assert(!fs::exists(file) && fs::exists(store));
    assert(apply(false) == IconMove::None);
    assert(apply(true) == IconMove::Restore);
    assert(apply(true) == IconMove::None);
  }
  assert(apply(false) == IconMove::Park);
  std::ofstream(file) << "replacement";
  assert(apply(true) == IconMove::Conflict);
  assert(apply(false) == IconMove::Conflict);
  std::string a, b, c;
  std::ifstream(file) >> a;
  std::ifstream(store) >> b;
  std::ifstream(other) >> c;
  assert(a == "replacement" && b == "managed" && c == "untouched");
  fs::rename(store, base / "preserved.lnk");
  assert(apply(false) == IconMove::Replaced);
  assert(planIcon(false, false, false, false) == IconMove::Missing);
  fs::remove_all(base);
  std::cout << "PASS: 1000 storage cycles, repeated operations, identity, "
               "conflict, isolation\n";
}
void testPublic() {
  using namespace std;
  namespace fs = std::filesystem;
  for (auto name : {L"音乐播放器.LNK", L"Site.url", L"Tool 3.1.lnk"})
    assert(safePublicName(name));
  for (auto name : {L"../x.lnk", L"C:\\X.lnk", L"bad:stream.url", L"app.exe",
                    L"CON.lnk", L"com1.url", L"*.lnk", L"bad\n.lnk"})
    assert(!safePublicName(name));
  set<wstring> occupied;
  auto pick = [&] {
    return choosePublicCopy(L"暴雪战网.lnk", [&](const wstring &n) {
      return occupied.count(iconCase(n));
    });
  };
  assert(pick() == L"暴雪战网.lnk");
  occupied.insert(pick());
  assert(pick() == L"暴雪战网 (独立).lnk");
  occupied.insert(pick());
  assert(pick() == L"暴雪战网 (独立 2).lnk");
  assert(choosePublicCopy(L"Game.URL", [](auto n) {
           return n == L"Game.URL";
         }) == L"Game (独立).URL");
  assert(choosePublicCopy(L"../game.lnk", [](auto) { return false; }).empty());
  assert(choosePublicCopy(L"game.lnk", [](auto) { return true; }).empty());
  cout << "PASS: Chinese names, existing desktop and stored copies, URL "
          "extension, invalid and exhausted candidates\n";
  char tmp[] = "/tmp/dm-public-XXXXXX";
  assert(mkdtemp(tmp));
  fs::path base = tmp;
  auto shared = base / "A.lnk", vault = base / "A.lnk.dmbackup",
       copy = base / "copy.lnk", local = base / "backup";
  auto state = [&] {
    return commonState(fs::exists(shared), fs::exists(vault));
  };
  assert(state() == CommonState::Missing);
  ofstream(shared) << "original";
  fs::copy_file(shared, local);
  fs::copy_file(shared, copy);
  assert(state() == CommonState::Public);
  assert(cleanupAction(state(), true, true, true) ==
         CleanupAction::Archive); // cancel
  fs::rename(shared, vault);
  assert(cleanupAction(state(), true, true, true) == CleanupAction::Stop);
  ofstream(shared) << "replacement";
  assert(state() == CommonState::Conflict);
  assert(cleanupAction(state(), true, true, true) == CleanupAction::Stop);
  assert(renameat2(AT_FDCWD, vault.c_str(), AT_FDCWD, shared.c_str(),
                   RENAME_NOREPLACE) != 0);
  fs::rename(shared, base / "collision");
  fs::rename(vault, shared);
  assert(cleanupAction(state(), true, true, false) == CleanupAction::Keep);
  assert(cleanupAction(state(), true, false, true) == CleanupAction::Keep);
  assert(cleanupAction(state(), false, true, true) == CleanupAction::Stop);
  assert(cleanupAction(state(), true, true, true) == CleanupAction::Archive);
  string a, b;
  ifstream(shared) >> a;
  ifstream(local) >> b;
  assert(a == b && a == "original");
  fs::remove_all(base);
  cout << "PASS: public link eligibility, cancel/rollback decisions, "
          "no-replace conflict, modified copy and restore\n";
}
void testSearch() {
  iconsearch::Index icons;
  icons.add("a",L"暴雪战网",L"Battle.net.lnk",L"",false);
  icons.add("b",L"Adobe Photoshop",L"PS.lnk",L"",true);
  icons.add("c",L"Adobe Premiere",L"Pr.lnk",L"",false);
  icons.add("d",L"项目资料",L"项目资料",L"",false);
  assert(icons.filter(L"战网").at(0)=="a");
  assert(icons.filter(L"adOBE").size()==2);
  assert(icons.filter(L"资料").at(0)=="d");
  using namespace std;
  iconsearch::Index index;
  index.add("a", L"歌曲", LR"(E:\Desktop\歌曲.MP3)", L"", false);
  index.add("b", L"音乐.mp3", LR"(C:\Files\音乐.mp3.lnk)",
            LR"(E:\Desktop\音乐.mp3)", false);
  index.add("c", L"保留.mp3.bak", L"保留.mp3.bak", L"", false);
  index.add("d", L"视频", LR"(E:\MP3\video.mp4)", L"", true);
  index.add("e", L"Photoshop", L"Photoshop.lnk", L"", true);
  index.add("f", L"音轨", L"音轨.mp3.lnk", L"", true);
  index.add("g", L"原曲快捷方式", L"原曲快捷方式.lnk", L"原曲.mp3", false);
  vector<string> mp3 = {"a", "b", "f", "g"};
  assert(index.filter(L".mp3") == mp3);
  assert(index.filter(L" *.Mp3  ") == mp3);
  assert(index.filter(L"音乐") == vector<string>{"b"});
  assert(index.filter(L"photo") == vector<string>{"e"});
  assert(index.filter(L"Desktop").empty());
  index.select(index.filter(L".mp3"), true);
  for (auto &key : mp3)
    assert(index.entries.at(key).checked);
  assert(!index.entries.at("c").checked && index.entries.at("d").checked);
  index.select(index.filter(L"photo"), false);
  index.select(index.filter(L"搜索不到"), true);
  assert(index.filter(L" ").size() == 7);
  assert(!index.entries.at("e").checked && index.entries.at("b").checked);
  index.select(index.filter(L".mp3"), false);
  assert(index.entries.at("d").checked);
  for (auto &key : mp3)
    assert(!index.entries.at(key).checked);
  cout << "PASS: search by extension, Chinese title, case, hidden links, no "
          "results, filter changes and selection isolation\n";
}
int main() {
  testSearch();
  testPublic();
  testStorage();

  using namespace std;
  assert(newDesktop(false, false, false, false));
  assert(!newDesktop(true, false, false, false));
  assert(!newDesktop(false, true, false, false));
  assert(!newDesktop(false, false, true, false));
  assert(!newDesktop(false, false, false, true));
  assert(isShortcut(L"app.LNK", false) && isShortcut(L"site.Url", false));
  assert(!isShortcut(L"archive.lnk", true));
  set<wstring> reserved = {L"work.lnk", L"work (1).lnk"};
  assert(projectionName(L"Work", true, reserved) == L"Work (2).lnk");
  assert(projectionName(L"work.lnk", false, reserved) == L"work.lnk");
  assert(projectionName(L"设计.pdf", false, {}) == L"设计.pdf.lnk");
  set<wstring> existing = {L"keep.lnk"};
  for (int pass = 0; pass < 2; ++pass) {
    int count = 0;
    for (auto name : {L"keep.lnk", L"Work", L"work.lnk", L"work (1).lnk",
                      L"设计.pdf", L"site.URL"})
      count += existing
                   .insert(iconCase(projectionName(
                       name, wstring(name) == L"Work", reserved)))
                   .second;
    assert(count == (pass ? 0 : 5));
  }
  cout << "PASS: new desktop detection, mixed case links, directories, "
          "Unicode, collisions and repeated import\n";
  J p = J::object(), q = J::object();
  J data = {{"layout", {{"points", {{"A", {-152, 21}}, {"B", {1911, 1032}}}}}}};
  leaving(p, data);
  p["hidden"]["A"] = "item";
  assert(!visible(p, "A") && visible(q, "A"));
  auto first = p;
  p["locked"] = true;
  data["layout"]["points"] = {{"B", {1800, 980}}};
  for (int i = 0; i < 1000; i++) {
    leaving(p, data);
    leaving(q, data);
  }
  assert(p["points"] == first["points"] && q["points"]["B"][0] == 1800);
  p["locked"] = false;
  leaving(p, data);
  assert(p["points"]["A"][0] == -152 && p["points"]["B"][0] == 1800);
  assert(J::parse(p.dump()) == p);
  std::cout << "PASS: 1000 locked/unlocked round trips, visibility isolation, "
               "missing icons, negative coordinates, JSON\n";

  J source = {{"points",
               {{"one/game.lnk", {-120, 93}},
                {"shared", {5, 6}},
                {"unmatched", {10, 11}}}},
              {"hidden", {{"one/game.lnk", "Game"}}},
              {"locked", true},
              {"compat", true},
              {"approved", {{"one/game.lnk", "source"}}}};
  J dest = {{"points", {{"two/game.lnk", {31, 41}}, {"only", {7, 8}}}},
            {"hidden", {{"shared", "Shared"}, {"only", "Only"}}},
            {"locked", false},
            {"compat", false},
            {"marked", {{"only", 1}}}};
  KeyMap match = {{"one/game.lnk", "two/game.lnk"}, {"shared", "shared"}};
  J wall = {{"style", 4}, {"screens", {{"monitor", "wall.jpg"}}}};
  for (int mask = 1; mask < 8; ++mask) {
    CopyOptions options{bool(mask & 1), bool(mask & 2), bool(mask & 4)};
    auto result = copySettings(source, dest, match, options, wall, 5);
    assert(result["points"]["only"] == dest["points"]["only"]);
    assert(!result["points"].contains("unmatched"));
    assert(!result["points"].contains("one/game.lnk"));
    assert(result["compat"] == false && !result.contains("approved") &&
           result["marked"] == dest["marked"]);
    assert(result.contains("nextWall") == options.wallpaper);
    if (options.wallpaper)
      assert(result["nextWall"] == wall);
    assert(result.contains("nextFlags") == options.layout);
    assert(result["locked"] == options.layout);
    assert(result["points"]["two/game.lnk"][0] == (options.layout ? -120 : 31));
    assert(visible(result, "shared") == options.visibility);
    assert(visible(result, "two/game.lnk") != options.visibility);
    assert(!visible(result, "only"));
    assert(undoCopy(J::parse(result.dump())) == dest);
  }
  auto initial =
      copySettings(source, J::object(), {}, {true, true, true}, wall, 4);
  assert(undoCopy(initial) == J::object());
  auto repeat =
      copySettings(source, initial, match, {true, true, true}, wall, 5);
  auto previous = undoCopy(repeat);
  initial.erase("copyBackup");
  assert(previous == initial);
  std::cout << "PASS: 7 copy combinations, key remap, isolation, backup and "
               "undo, empty and repeat targets\n";
}
