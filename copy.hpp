// The core owns settings.json. Queue Shell changes for the next stable arrival.
#include "wallpaper.hpp"
namespace engine {
void commit(J next);
}
const DWORD layoutMask = FWF_AUTOARRANGE | FWF_SNAPTOGRID;
struct StaticWall {
  ComPtr<IDesktopWallpaper> api;
  StaticWall() {
    hr(CoCreateInstance(CLSID_DesktopWallpaper, nullptr, CLSCTX_ALL,
                        IID_PPV_ARGS(&api)));
  }
  J capture() {
    DESKTOP_WALLPAPER_POSITION style;
    hr(api->GetPosition(&style));
    UINT count = 0;
    hr(api->GetMonitorDevicePathCount(&count));
    J result = {{"style", int(style)}, {"screens", J::object()}};
    for (UINT i = 0; i < count; i++) {
      PWSTR key = nullptr, path = nullptr;
      hr(api->GetMonitorDevicePathAt(i, &key));
      W name = key;
      CoTaskMemFree(key);
      HRESULT res = api->GetWallpaper(name.c_str(), &path);
      if (SUCCEEDED(res) && path)
        result["screens"][utf(name)] = utf(path);
      CoTaskMemFree(path);
    }
    require(!result["screens"].empty());
    return result;
  }
  void apply(const J &saved) {
    auto current = capture();
    auto wall = walls::mapped(saved, current);
    if (wall == current)
      return;
    for (auto &[id, file] : wall.at("screens").items())
      if (file != "")
        require(fs::is_regular_file(wide(file)));
    for (auto &[id, file] : wall.at("screens").items()) {
      require(stable());
      hr(api->SetWallpaper(wide(id).c_str(), wide(file).c_str()));
    }
    hr(api->SetPosition(
        (DESKTOP_WALLPAPER_POSITION)wall.at("style").get<int>()));
  }
};
void saveProfile(const string &id, const J &value) {
  auto &dest = profile(id);
  J before = dest;
  dest = value;
  try {
    writeDB();
  } catch (...) {
    dest = before;
    throw;
  }
}
void applyQueued(View &v) {
  auto &p = profile(active);
  if (!p.contains("nextWall") && !p.contains("nextFlags"))
    return;
  J next = p;
  if (p.contains("nextFlags")) {
    DWORD desired = p.at("nextFlags").get<DWORD>() & layoutMask;
    if ((v.flags & layoutMask) != desired)
      hr(v.view->SetCurrentFolderFlags(layoutMask, desired));
    if (next.contains("copyBackup") &&
        next["copyBackup"].contains("nextFlags") &&
        next["copyBackup"]["nextFlags"].is_null())
      next["copyBackup"]["nextFlags"] = v.flags & layoutMask;
    next.erase("nextFlags");
    hr(v.view->GetCurrentFolderFlags(&v.flags));
  }
  if (p.contains("nextWall")) {
    StaticWall api;
    J before = api.capture();
    try {
      if (before != p.at("nextWall"))
        api.apply(p.at("nextWall"));
    } catch (...) {
      if (stable())
        try {
          api.apply(before);
        } catch (...) {
        }
      if (next != p)
        saveProfile(active, next);
      throw;
    }
    if (next.contains("copyBackup") &&
        next["copyBackup"].contains("nextWall") &&
        next["copyBackup"]["nextWall"].is_null())
      next["copyBackup"]["nextWall"] = before;
    auto updated = cfg;
    updated["items"][active]["betaWallpaper"] = p.at("nextWall");
    engine::commit(updated);
    next.erase("nextWall");
  }
  saveProfile(active, next);
}
struct CopyDialog {
  vector<string> ids;
  J snapshot;
  W title(string id) {
    auto order = snapshot.at("order").get<vector<string>>();
    int i = int(find(order.begin(), order.end(), id) - order.begin()) + 1;
    return to_wstring(i) + L"  ·  " +
           wide(snapshot.at("items").at(id).at("name"));
  }
  string selected(HWND h) {
    return ids.at(SendDlgItemMessage(h, 122, CB_GETCURSEL, 0, 0));
  }
  void update(HWND h) {
    auto id = selected(h);
    EnableWindow(GetDlgItem(h, 127),
                 db.contains(id) && db.at(id).contains("copyBackup"));
  }
  void init(HWND h) {
    snapshot = readConfig(settings);
    SetDlgItemText(h, 121, (L"来源    " + title(active)).c_str());
    for (string id : snapshot.at("order").get<vector<string>>())
      if (id != active) {
        ids.push_back(id);
        SendDlgItemMessage(h, 122, CB_ADDSTRING, 0, (LPARAM)title(id).c_str());
      }
    SendDlgItemMessage(h, 122, CB_SETCURSEL, 0, 0);
    for (int i = 123; i <= 125; i++)
      CheckDlgButton(h, i, BST_CHECKED);
    update(h);
  }
  KeyMap match(const View &v, const J &src, const string &dest) {
    const auto &items = snapshot.at("items");
    auto &from = items.at(active);
    fs::path target = wide(items.at(dest).at("path"));
    require(fs::is_directory(target));
    KeyMap keys;
    J shared = {{"path", utf(folder(FOLDERID_PublicDesktop))}};
    map<string, string> links;
    if (db.contains(dest) && db.at(dest).contains("inherited"))
      for (auto &[local, source] : db.at(dest).at("inherited").items())
        if (directChild(local, items.at(dest)))
          links[source.get<string>()] = local;
    auto add = [&](const string &key) {
      if (!directChild(key, from)) {
        if (!fs::path(wide(key)).is_absolute() || directChild(key, shared))
          keys[key] = key;
        return;
      }
      string original = key;
      if (src.contains("inherited") && src.at("inherited").contains(key))
        original = src.at("inherited").at(key).get<string>();
      if (links.count(original) &&
          (fs::exists(wide(links.at(original))) ||
           fs::exists(parkedPath(wide(links.at(original)))))) {
        keys[key] = links.at(original);
        return;
      }
      if (dest == snapshot.at("original") &&
          directChild(original, items.at(dest)) && fs::exists(wide(original))) {
        keys[key] = original;
        return;
      }
      fs::path origin = wide(key);
      auto path = target / origin.filename();
      if (isShortcut(path.filename().wstring(), false) &&
          dest != snapshot.at("original") && db.contains(dest) &&
          db.at(dest).contains("linkIds") &&
          db.at(dest)["linkIds"].contains(utf(path.wstring())) &&
          fs::exists(parkedPath(path))) {
        keys[key] = utf(path.wstring());
        return;
      }
      WIN32_FIND_DATA f{};
      HANDLE handle = FindFirstFile(path.c_str(), &f);
      if (handle == INVALID_HANDLE_VALUE)
        return;
      FindClose(handle);
      DWORD attributes = GetFileAttributes(origin.c_str());
      if (attributes == INVALID_FILE_ATTRIBUTES && managedLink(src, key))
        attributes = GetFileAttributes(parkedPath(origin).c_str());
      if (attributes == INVALID_FILE_ATTRIBUTES ||
          ((attributes ^ f.dwFileAttributes) & FILE_ATTRIBUTE_DIRECTORY))
        return;
      keys[key] = utf((target / f.cFileName).wstring());
    };
    for (auto &[key, item] : v.icons)
      add(key);
    if (src.contains("hidden"))
      for (auto &[key, item] : src.at("hidden").items())
        add(key);
    return keys;
  }
  void submit(HWND h, bool undo) {
    string id = selected(h);
    require(id != active && stable() && readConfig(settings) == snapshot);
    CopyOptions opt{IsDlgButtonChecked(h, 123) == BST_CHECKED,
                    IsDlgButtonChecked(h, 124) == BST_CHECKED,
                    IsDlgButtonChecked(h, 125) == BST_CHECKED};
    J target = profile(id), next;
    W text;
    if (undo) {
      next = undoCopy(target);
      text = L"恢复「" + title(id) +
             L"」上次复制前的对应设置？此后对这些设置的调整也会被覆盖。";
    } else {
      if (!opt.wallpaper && !opt.layout && !opt.visibility) {
        MessageBox(h, L"请至少选择一项。", L"复制桌面设置", MB_ICONINFORMATION);
        return;
      }
      View v;
      auto src = profile(active);
      if (!src.value("locked", false))
        v.capture(src);
      KeyMap matched;
      if (opt.layout || opt.visibility)
        matched = match(v, src, id);
      if (!target.contains("points"))
        leaving(target, snapshot.at("items").at(id));
      J wall = opt.wallpaper ? walls::saved(cfg, active) : J(nullptr);
      if (opt.wallpaper && wall.is_null())
        wall = StaticWall().capture();
      next = copySettings(src, target, matched, opt, wall,
                          int(v.flags & layoutMask));
      text = L"从「" + title(active) + L"」复制到「" + title(id) + L"」？";
      if (opt.layout || opt.visibility)
        text += L"\n匹配图标数：" + to_wstring(matched.size()) +
                L"。未匹配的个人图标不会复制。";
      text += L"\n只保留一次撤销记录。不会复制或覆盖文件。";
    }
    if (MessageBox(h, text.c_str(), L"确认桌面设置",
                   MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
      return;
    require(stable() && readConfig(settings) == snapshot);
    saveProfile(id, next);
    status((undo ? L"已撤销复制。" : L"已保存复制设置。") + W(L"下次切换到「") +
           title(id) + L"」时生效。");
    EndDialog(h, IDOK);
  }
  static INT_PTR CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto self = (CopyDialog *)GetWindowLongPtr(h, DWLP_USER);
    try {
      if (msg == WM_INITDIALOG) {
        self = (CopyDialog *)lp;
        SetWindowLongPtr(h, DWLP_USER, lp);
        self->init(h);
        return TRUE;
      }
      if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
        EndDialog(h, IDCANCEL);
        return TRUE;
      }
      if (msg != WM_COMMAND || !self)
        return FALSE;
      int cmd = LOWORD(wp);
      if (cmd == 122 && HIWORD(wp) == CBN_SELCHANGE)
        self->update(h);
      if (cmd == IDOK || cmd == 127)
        self->submit(h, cmd == 127);
    } catch (...) {
      MessageBox(
          h,
          L"未保存。请检查当前桌面、壁纸和目标目录，关闭后重新打开复制窗口。",
          L"复制桌面设置", MB_ICONWARNING);
      EndDialog(h, IDCANCEL);
    }
    return FALSE;
  }
};
void copyDialog() {
  if (pending) {
    warning(L"图标布局正在恢复，请稍后再复制。");
    return;
  }
  if (readConfig(settings).at("order").size() < 2) {
    warning(L"请先在桌面管理中新建目标桌面。");
    return;
  }
  if (unsavedChecks()) {
    warning(L"请先应用显示设置，或刷新列表以放弃未保存的勾选。");
    return;
  }
  CopyDialog dialog;
  require(DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(120), dlg,
                         CopyDialog::proc, (LPARAM)&dialog) != -1);
}
