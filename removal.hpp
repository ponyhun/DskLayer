namespace removal {
using Item = ComPtr<IShellItem2>;
struct Plan {
  W text, list;
  vector<Item> bin;
  vector<fs::path> files;
};
W origin(IShellItem2 *item) {
  const PROPERTYKEY from = {PSGUID_DISPLACED, PID_DISPLACED_FROM};
  PWSTR s = nullptr;
  if (FAILED(item->GetString(from, &s)) || !s)
    return {};
  W path = s;
  CoTaskMemFree(s);
  return path;
}
bool belongs(const fs::path &src, const fs::path &hidden, const W &path) {
  return !path.empty() && (inside(src, path) || inside(hidden, path));
}
Plan scan(const fs::path &src, const fs::path &hidden) {
  Plan p;
  for (auto dir : {src, hidden}) {
    if (dir == hidden && !fs::exists(dir))
      continue;
    common::directory(dir);
    for (auto &f : fs::directory_iterator(dir)) {
      auto path = f.path();
      if (!_wcsicmp(path.filename().c_str(), L"desktop.ini") &&
          (GetFileAttributes(path.c_str()) & FILE_ATTRIBUTE_SYSTEM))
        continue;
      p.files.push_back(path);
      p.list += L"[迁移] " + path.wstring() + L"\r\n";
    }
  }
  ComPtr<IShellItem> bin;
  hr(SHGetKnownFolderItem(FOLDERID_RecycleBinFolder, KF_FLAG_DEFAULT, nullptr,
                          IID_PPV_ARGS(&bin)));
  ComPtr<IEnumShellItems> e;
  hr(bin->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&e)));
  for (;;) {
    ComPtr<IShellItem> base;
    ULONG got = 0;
    HRESULT status = e->Next(1, &base, &got);
    hr(status);
    if (!got)
      break;
    Item obj;
    hr(base.As(&obj));
    auto parent = origin(obj.Get());
    if (!belongs(src, hidden, parent))
      continue;
    PWSTR name = nullptr;
    hr(obj->GetDisplayName(SIGDN_NORMALDISPLAY, &name));
    p.list += L"[回收站] " + parent + L"\\" + name + L"\r\n";
    CoTaskMemFree(name);
    p.bin.push_back(obj);
  }
  return p;
}
INT_PTR CALLBACK preview(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_INITDIALOG) {
    auto &p = *(Plan *)l;
    SetDlgItemText(h, 171, p.text.c_str());
    SetDlgItemText(h, 172, p.list.c_str());
    if (p.bin.empty()) {
      ShowWindow(GetDlgItem(h, 174), SW_HIDE);
      SetDlgItemText(h, 173, L"迁移并移除预设");
    }
    SetFocus(GetDlgItem(h, IDCANCEL));
    return FALSE;
  }
  if (m == WM_CLOSE) {
    EndDialog(h, IDCANCEL);
    return TRUE;
  }
  if (m != WM_COMMAND)
    return FALSE;
  int cmd = LOWORD(w);
  if (cmd != 173 && cmd != 174 && cmd != IDCANCEL)
    return FALSE;
  if (cmd == 174 &&
      MessageBox(h,
                 L"永久删除清单中所有标为「回收站」的项目及其内容？此操作无法撤"
                 L"销。其他文件会迁往默认桌面。",
                 L"DskLayer · 再次确认",
                 MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
    return TRUE;
  EndDialog(h, cmd);
  return TRUE;
}
void transfer(const vector<Item> &entries, IShellItem *dest) {
  if (entries.empty())
    return;
  ComPtr<IFileOperation> op;
  hr(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER,
                      IID_PPV_ARGS(&op)));
  hr(op->SetOwnerWindow(dlg));
  hr(op->SetOperationFlags(FOF_RENAMEONCOLLISION | FOF_NOCONFIRMMKDIR));
  for (auto &entry : entries) {
    if (dest)
      hr(op->MoveItem(entry.Get(), dest, nullptr, nullptr));
    else
      hr(op->DeleteItem(entry.Get(), nullptr));
  }
  hr(op->PerformOperations());
  BOOL stopped = TRUE;
  hr(op->GetAnyOperationsAborted(&stopped));
  require(!stopped);
}
bool run(string id) {
  if (!allowed(cfg, id) || id == active)
    return false;
  W stage = L"检查目录与回收站", destination;
  try {
    string to = target(cfg);
    auto next = removeDesk(cfg, id);
    auto check = [&] {
      require(stable() && readConfig(settings) == cfg &&
              !fs::exists(engine::journal));
      engine::checkPathFor(id);
      engine::checkPathFor(to);
    };
    check();
    auto &d = cfg.at("items").at(id);
    auto &t = cfg.at("items").at(to);
    fs::path src = wide(d.at("path")), dest = wide(t.at("path"));
    auto hidden = dmvol::paths(root, src, id).hidden;
    common::directory(dest);
    destination = dest.wstring();
    require(!inside(src, dest) && !inside(hidden, dest) && !inside(dest, src) &&
            !inside(dest, hidden));
    auto p = scan(src, hidden);
    p.text = L"移除「" + wide(d.at("name")) + L"」，迁移 " +
             to_wstring(p.files.size()) + L" 项到默认桌面「" +
             wide(t.at("name")) + L"」。同名项自动改名。\r\n" + destination +
             L"\r\n";
    p.text += p.bin.empty()
                  ? L"未发现可确认归属的回收站项目。"
                  : L"警告：此预设有 " + to_wstring(p.bin.size()) +
                        L" 个回收站项目。请选择恢复到默认桌面或永久删除。";
    auto choice = DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(170),
                                 dlg, preview, (LPARAM)&p);
    if (choice != 173 && choice != 174)
      return false;
    stage = L"备份配置";
    check();
    auto backup = root / ("BeforeForce-" + utf(common::uniqueName()));
    require(fs::create_directory(backup));
    fs::copy_file(settings, backup / "settings.json");
    engine::save(backup / "icon-profiles.json", db);
    engine::save(backup / "plan.json",
                 {{"destination", utf(destination)}, {"items", utf(p.list)}});
    stage = L"恢复文件属性";
    require(restoreAttributes(cfg, true, id));
    vector<Item> regular;
    for (auto &path : p.files) {
      Item entry;
      hr(SHCreateItemFromParsingName(path.c_str(), nullptr,
                                     IID_PPV_ARGS(&entry)));
      regular.push_back(entry);
    }
    ComPtr<IShellItem> folder;
    hr(SHCreateItemFromParsingName(dest.c_str(), nullptr,
                                   IID_PPV_ARGS(&folder)));
    stage = L"迁移现有文件";
    transfer(regular, folder.Get());
    for (auto &path : p.files)
      require(!fs::exists(path));
    stage = L"处理回收站清单";
    check();
    for (auto &entry : p.bin)
      require(belongs(src, hidden, origin(entry.Get())));
    transfer(p.bin, choice == 173 ? folder.Get() : nullptr);
    stage = L"核对剩余项目";
    auto after = scan(src, hidden);
    require(after.files.empty() && after.bin.empty());
    stage = L"更新配置";
    check();
    engine::commit(next);
    MessageBox(dlg, (L"已移除预设。文件迁入位置：\n" + destination).c_str(),
               L"DskLayer", MB_OK);
    return true;
  } catch (...) {
    warning(stage +
            L"未完成，预设已保留。已完成的移动或删除不会回滚。请核对文件、回收"
            L"站及目标目录后再试。\n" +
            destination);
    return false;
  }
}
} // namespace removal
