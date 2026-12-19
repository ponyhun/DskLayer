#include "storage.hpp"
#include "volume.hpp"
#include "seed.hpp"
bool privateLink(const string &key) {
  if (active.empty() ||
      (active == cfg.at("original") &&
       (!profile(active).contains("fromPublic") ||
        !profile(active).at("fromPublic").contains(key))) ||
      !directChild(key, desk()))
    return false;
  auto name = fs::path(wide(key)).filename().wstring();
  return isShortcut(name, false);
}
bool managedLink(const J &p, const string &key) {
  return privateLink(key) &&
         ((p.contains("inherited") && p.at("inherited").contains(key)) ||
          (p.contains("linkIds") && p.at("linkIds").contains(key)));
}
fs::path parkedPath(const fs::path &file) {
  if (cfg.contains("original")) {
    string id = cfg.at("original");
    fs::path original = wide(cfg.at("items").at(id).at("path"));
    if (!_wcsicmp(file.parent_path().c_str(), original.c_str()))
      return dmvol::paths(root, original, id).hidden / file.filename();
  }
  return file.parent_path().parent_path() / L"HiddenIcons" / file.filename();
}
fs::path safeShelf() {
  fs::path current = wide(desk().at("path"));
  if (active == cfg.at("original")) {
    require(
        desk().at("path") ==
        readConfig(root / "original.json").at("items").at(active).at("path"));
  } else
    require(current == root / "Desktops" / active / "Files");
  dmvol::validate(root);
  dmvol::validate(current);
  auto paths = dmvol::paths(root, current, active);
  if (!paths.split)
    fs::create_directory(root / "Desktops");
  dmvol::ensure(paths, paths.hidden);
  return paths.hidden;
}
// Bind the rename to the verified file handle and never replace another entry.
template <class Handle> bool moveLink(Handle &file, const fs::path &dest) {
  const auto &name = dest.native();
  size_t n = name.size() * sizeof(wchar_t);
  vector<unsigned char> buf(sizeof(FILE_RENAME_INFO) + n, 0);
  auto *info = reinterpret_cast<FILE_RENAME_INFO *>(buf.data());
  info->ReplaceIfExists = FALSE;
  info->FileNameLength = static_cast<DWORD>(n);
  memcpy(info->FileName, name.c_str(), n);
  return SetFileInformationByHandle(file.handle, FileRenameInfo, info,
                                    static_cast<DWORD>(buf.size()));
}
W shelfError;
void reconcileShelf() {
  shelfError.clear();
  if (!stable())
    return;
  auto &p = profile(active);
  set<string> keys;
  for (const char *field : {"inherited", "linkIds"})
    if (p.contains(field))
      for (auto &[key, value] : p[field].items())
        if (privateLink(key))
          keys.insert(key);
  if (keys.empty())
    return;
  auto shelf = safeShelf();
  bool refresh = false;
  int problems = 0;
  auto failed = [&](const fs::path &path, W msg) {
    if (!problems++)
      shelfError = path.filename().wstring() + L"：" + msg;
  };
  for (const auto &key : keys) {
    fs::path file = wide(key), stored = shelf / file.filename();
    try {
      bool show = visible(p, key);
      bool here = fs::exists(file), away = fs::exists(stored);
      if (here && show && !away)
        continue;
      if (!here && !away && show)
        continue;
      if (here && away) {
        failed(file, L"同名冲突，两份文件均保留");
        continue;
      }
      if (!here && !away) {
        failed(file, L"找不到快捷方式，请补齐");
        continue;
      }
      auto source = here ? file : stored;
      FileRef f(source.wstring(), true);
      if (!f.valid()) {
        failed(file, L"文件被占用或不是普通快捷方式");
        continue;
      }
      // Older releases recorded the generated path but not its file ID.
      // Only enroll a legacy icon from Files, never from an unknown stored
      // file.
      if (!p.contains("linkIds") || !p["linkIds"].contains(key)) {
        if (!here) {
          failed(file, L"存放区文件身份未知");
          continue;
        }
        p["linkIds"][key] = f.identity();
        try {
          writeDB();
        } catch (...) {
          p["linkIds"].erase(key);
          throw;
        }
      }
      auto op =
          planIcon(show, here, away, p.at("linkIds").at(key) == f.identity());
      if (op == IconMove::Replaced) {
        failed(file, L"文件已被替换，已保留");
        continue;
      }
      if (op == IconMove::None)
        continue;
      require(op == IconMove::Park || op == IconMove::Restore);
      if (p.contains("marked") && p["marked"].contains(key)) {
        failed(file, L"兼容隐藏属性尚未恢复");
        continue;
      }
      auto to = op == IconMove::Park ? stored : file;
      if (!moveLink(f, to)) {
        failed(file, L"文件被占用或目标已有同名项目");
        continue;
      }
      refresh = true;
      SHChangeNotify(op == IconMove::Park ? SHCNE_DELETE : SHCNE_CREATE,
                     SHCNF_PATHW, file.c_str(), nullptr);
    } catch (...) {
      failed(file, L"无法安全处理，未覆盖文件");
    }
  }
  if (problems > 1)
    shelfError += L"（共 " + to_wstring(problems) + L" 项）";
  if (refresh && stable())
    hr(View().shell->Refresh());
}
void syncShelf() {
  try {
    reconcileShelf();
  } catch (...) {
    shelfError = L"图标目录暂不可用，请检查文件夹或稍后重新应用。";
  }
}
