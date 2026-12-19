#include "seed.hpp"
struct ImportResult {
  int added = 0, existing = 0, failed = 0;
};
void createIcon(const fs::path &source, const fs::path &output, bool shortcut) {
  GUID id;
  hr(CoCreateGuid(&id));
  wchar_t tag[48];
  StringFromGUID2(id, tag, 48);
  fs::path staged = root / (W(tag) + output.extension().wstring());
  if (shortcut) {
    require(CopyFile(source.c_str(), staged.c_str(), TRUE));
  } else {
    ComPtr<IShellLinkW> link;
    hr(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                        IID_PPV_ARGS(&link)));
    hr(link->SetPath(source.c_str()));
    hr(link->SetWorkingDirectory(source.parent_path().c_str()));
    ComPtr<IPersistFile> persist;
    hr(link.As(&persist));
    hr(persist->Save(staged.c_str(), TRUE));
  }
  try {
    DWORD attrs = GetFileAttributes(staged.c_str());
    require(attrs != INVALID_FILE_ATTRIBUTES);
    if (attrs & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_READONLY))
      require(SetFileAttributes(staged.c_str(), FILE_ATTRIBUTE_NORMAL));
    // Atomic publish without replace, even if the filename was taken after
    // enumeration.
    require(MoveFileEx(staged.c_str(), output.c_str(), MOVEFILE_WRITE_THROUGH));
  } catch (...) {
    DeleteFile(staged.c_str());
    throw;
  }
  SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, output.c_str(), nullptr);
}
ImportResult importOriginal(const string &id) {
  require(id != cfg.at("original"));
  const auto original = cfg.at("original").get<string>();
  const auto &items = cfg.at("items");
  fs::path from = wide(items.at(original).at("path"));
  fs::path to = wide(items.at(id).at("path"));
  GUID guid;
  hr(CLSIDFromString(wide(id).c_str(), &guid));
  auto expected = root / "Desktops" / id / "Files";
  require(to == expected && fs::is_directory(to) && fs::is_directory(from) &&
          !fs::equivalent(from, to));
  for (auto path : {root / "Desktops", expected.parent_path(), expected})
    require(!(GetFileAttributes(path.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT));
  ImportResult result;
  J next = profile(id);
  const auto &base = profile(original);
  set<W> reserved;
  vector<pair<fs::path, bool>> candidates;
  for (const auto &entry : fs::directory_iterator(from)) {
    auto path = entry.path();
    auto name = path.filename().wstring();
    if (common::convertedName(name))
      continue;
    DWORD attr = GetFileAttributes(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) {
      result.failed++;
      continue;
    }
    if (attr & FILE_ATTRIBUTE_SYSTEM ||
        !_wcsicmp(name.c_str(), L"desktop.ini") ||
        !_wcsicmp(name.c_str(), L"Thumbs.db"))
      continue;
    auto key = utf(path.wstring());
    if (attr & FILE_ATTRIBUTE_HIDDEN) {
      if (!base.contains("marked") || !base["marked"].contains(key))
        continue;
      FileRef file(path.wstring());
      if (!file.valid() || file.identity() != base["marked"][key])
        continue;
    }
    bool dir = attr & FILE_ATTRIBUTE_DIRECTORY;
    if (isShortcut(name, dir)) {
      reserved.insert(iconCase(name));
      if (attr & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT)) {
        result.failed++;
        continue;
      }
    }
    candidates.emplace_back(path, dir);
  }
  for (auto &[path, dir] : candidates) {
    try {
      auto name = path.filename().wstring();
      bool link = isShortcut(name, dir);
      auto output = to / projectionName(name, dir, reserved);
      if (fs::exists(parkedPath(output)) || fs::exists(output) ||
          (!link && fs::exists(to / name))) {
        result.existing++;
        continue;
      }
      createIcon(path, output, link);
      auto key = utf(path.wstring()), dest = utf(output.wstring());
      next["inherited"][dest] = key;
      FileRef created(output.wstring());
      if (created.valid())
        next["linkIds"][dest] = created.identity();
      if (base.contains("points") && base["points"].contains(key) &&
          (!next.contains("points") || !next["points"].contains(dest)))
        next["points"][dest] = base["points"][key];
      result.added++;
    } catch (...) {
      result.failed++;
    }
  }
  next["seeded"] = true;
  saveProfile(id, next);
  return result;
}
void offerOriginal() {
  require(active != cfg.at("original"));
  int answer = MessageBox(
      dlg,
      L"将补齐原始桌面的个人图标。已有同名项目会保留，普通文件和文件夹只创建快"
      L"捷方式。\n\n是否同时清除本桌面的隐藏规则，重新全部显示？\n选择“否”只补"
      L"齐缺少的图标，保留已有勾选。",
      L"补齐原桌面图标", MB_YESNOCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION);
  if (answer != IDYES && answer != IDNO)
    return;
  require(stable() && active == displayed);
  auto result = importOriginal(active);
  require(stable());
  bool restored = true;
  if (answer == IDYES) {
    auto p = profile(active);
    p["hidden"] = J::object();
    p.erase("approved");
    saveProfile(active, p);
    restored = restoreAttributes(cfg, false);
  }
  hr(View().shell->Refresh());
  W message = L"已新增 " + to_wstring(result.added) + L" 个图标，保留 " +
              to_wstring(result.existing) + L" 个已有项目。";
  if (result.failed)
    message += L"\n有 " + to_wstring(result.failed) +
               L" 个项目不可用或无法创建。请检查权限及云端文件状态。";
  if (!restored)
    message += L"\n部分隐藏属性未恢复，请检查文件权限。";
  MessageBox(dlg, message.c_str(), L"补齐原桌面图标",
             MB_OK | MB_ICONINFORMATION);
}
