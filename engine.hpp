#include "model.hpp"
namespace engine {
fs::path journal;
void save(const fs::path &dest, const J &data) {
  auto tmp = dest;
  tmp += ".beta-tmp";
  ofstream out(tmp, ios::binary | ios::trunc);
  out << data.dump(2);
  out.close();
  require(bool(out));
  require(MoveFileEx(tmp.c_str(), dest.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH));
}
void commit(J next) {
  validateModel(next);
  require(readConfig(settings) == cfg);
  save(settings, next);
  cfg = move(next);
}
void checkPathFor(const string &id) {
  GUID guid;
  require(id.size() == 38);
  hr(CLSIDFromString(wide(id).c_str(), &guid));
  fs::path dir = wide(cfg.at("items").at(id).at("path"));
  require(dir.is_absolute() && fs::is_directory(dir) &&
          !fs::equivalent(dir, common::publicDir()));
  if (id == cfg.at("original")) {
    auto first = readConfig(root / "original.json");
    require(first.at("original") == id &&
            first.at("items").at(id).at("path") ==
                cfg.at("items").at(id).at("path"));
  } else {
    require(!_wcsicmp(dir.c_str(), (root / "Desktops" / id / "Files").c_str()));
    common::directory(root / "Desktops");
    common::directory(dir.parent_path());
    common::directory(dir);
  }
}
bool live(string id) {
  return !_wcsicmp(folder(FOLDERID_Desktop).c_str(),
                   wide(cfg.at("items").at(id).at("path")).c_str());
}
void redirect(string id) {
  checkPathFor(id);
  if (!live(id)) {
    W dest = wide(cfg.at("items").at(id).at("path"));
    hr(SHSetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, dest.c_str()));
    require(live(id));
  }
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
  DWORD_PTR unused;
  SendMessageTimeout(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                     (LPARAM)L"User Shell Folders", SMTO_ABORTIFHUNG, 300,
                     &unused);
  try {
    View().shell->Refresh();
  } catch (...) {
  }
}
void wallpaper(string id, bool quiet = false) {
  try {
    if (id != active || !stable())
      return;
    auto saved = walls::saved(cfg, id);
    if (!saved.is_null())
      StaticWall().apply(saved);
  } catch (...) {
    if (!quiet)
      warning(L"未能恢复当前桌面的壁纸。请检查原图路径和显示器连接，已保留原有"
              L"设置。");
  }
}
bool init(bool recover) {
  journal = root / "beta-switch.json";
  require(!fs::exists(root / "pending.json") &&
          !fs::exists(root / "session.json"));
  if (!fs::exists(settings)) {
    if (recover)
      return false;
    require(!fs::exists(root / "original.json") && !fs::exists(profiles) &&
            common::jobs.empty());
    string id = utf(common::uniqueName());
    J d = {{"path", utf(folder(FOLDERID_Desktop))}, {"name", "我的桌面"}};
    View().capture(d["layout"]);
    try {
      d["betaWallpaper"] = StaticWall().capture();
    } catch (...) {
    }
    cfg = {{"original", id},
           {"current", id},
           {"order", J::array({id})},
           {"items", {{id, d}}},
           {"betaVersion", 2}};
    save(root / "original.json", cfg);
    save(settings, cfg);
  } else {
    cfg = readConfig(settings);
    validateModel(cfg);
    if (!cfg.contains("betaVersion")) {
      if (recover)
        return false;
      if (MessageBox(nullptr,
                     L"Beta 将使用现有桌面和图标数据，并备份 "
                     L"JSON。请先另行备份桌面文件。继续？",
                     L"DskLayer", MB_YESNO | MB_DEFBUTTON2) != IDYES)
        return false;
      auto backup = root / ("BeforeBeta-" + utf(common::uniqueName()));
      fs::create_directory(backup);
      for (auto &f : fs::directory_iterator(root))
        if (f.path().extension() == ".json")
          fs::copy_file(f.path(), backup / f.path().filename());
      checkPathFor(cfg.at("original"));
      require(live(cfg.at("original")));
      auto next = cfg;
      next["betaVersion"] = 2;
      commit(next);
    }
  }
  string orig = cfg.at("original");
  checkPathFor(orig);
  bool interrupted = fs::exists(journal);
  if (interrupted || cfg.at("current") != orig) {
    string other = interrupted ? readConfig(journal).at("target").get<string>()
                               : cfg.at("current").get<string>();
    require(live(orig) || live(cfg.at("current")) || live(other));
    redirect(orig);
    auto next = cfg;
    next["current"] = orig;
    commit(next);
    fs::remove(journal);
    active = orig;
    if (recover)
      wallpaper(orig);
    active.clear();
  }
  require(live(orig));
  return true;
}
void change(string id, bool exiting = false) {
  if (id == active)
    return;
  require(stable() && !fs::exists(journal));
  checkPathFor(id);
  checkPathFor(active);
  auto next = cfg;
  auto &old = next["items"][active];
  if (!pending) {
    View().capture(old["layout"]);
    leaving(profile(active), old);
    writeDB();
  }
  require(restoreAttributes(cfg, true));
  next = walls::departing(move(next), id, exiting);
  save(journal, {{"target", id}, {"source", active}});
  try {
    redirect(id);
    commit(next);
  } catch (...) {
    if (live(id) || live(active)) {
      redirect(active);
      fs::remove(journal);
      schedule();
    }
    throw;
  }
  active = id;
  fs::remove(journal);
  wallpaper(id);
  if (!exiting)
    SetTimer(dlg, 40, 2100, nullptr);
  syncShelf();
  schedule();
}
void create(W name) {
  require(stable() && !name.empty());
  auto id = utf(common::uniqueName());
  auto dir = root / "Desktops" / id / "Files";
  fs::create_directories(root / "Desktops");
  common::directory(root / "Desktops");
  require(fs::create_directory(dir.parent_path()) && fs::create_directory(dir));
  auto next = cfg;
  next["items"][id] = {{"name", utf(name)}, {"path", utf(dir.wstring())}};
  auto initial = walls::saved(cfg, active);
  if (!initial.is_null())
    next["items"][id]["betaWallpaper"] = initial;
  next["order"].push_back(id);
  require(readConfig(settings) == cfg);
  validateModel(next);
  save(settings, next);
  reload();
}
} // namespace engine
