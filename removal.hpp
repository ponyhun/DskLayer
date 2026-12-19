#include "migration_rules.hpp"
namespace migration {
struct Entry {
  fs::path path;
  W name;
  J stamp;
  bool folder;
  bool stored;
  bool selected = true;
};
struct Plan {
  W description;
  vector<Entry> files;
};
J stamp(const fs::path &path) {
  HANDLE h = CreateFile(
      path.c_str(), FILE_READ_ATTRIBUTES,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
      OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS,
      nullptr);
  require(h != INVALID_HANDLE_VALUE);
  BY_HANDLE_FILE_INFORMATION info{};
  auto ok = GetFileInformationByHandle(h, &info);
  CloseHandle(h);
  require(ok && !(info.dwFileAttributes &
                  (FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT |
                   FILE_ATTRIBUTE_OFFLINE)));
  return J::array({info.dwVolumeSerialNumber, info.nFileIndexHigh,
                   info.nFileIndexLow, info.ftCreationTime.dwHighDateTime,
                   info.ftCreationTime.dwLowDateTime, info.nFileSizeHigh,
                   info.nFileSizeLow, info.ftLastWriteTime.dwHighDateTime,
                   info.ftLastWriteTime.dwLowDateTime});
}
fs::path dirFor(const string &id) {
  return wide(cfg.at("items").at(id).at("path"));
}
fs::path shelfFor(const string &id) {
  return dmvol::paths(root, dirFor(id), id).hidden;
}
void reserve(Names &names, const fs::path &dir) {
  common::directory(dir);
  for (auto &f : fs::directory_iterator(dir))
    names.add(f.path().filename().wstring());
}
Plan scan(const string &id) {
  require(canMove(cfg, id) && stable() && !fs::exists(engine::journal) &&
          readConfig(settings) == cfg);
  string to = removal::target(cfg), orig = cfg.at("original");
  Names names;
  engine::checkPathFor(id);
  for (auto &ref : set<string>{to, orig}) {
    engine::checkPathFor(ref);
    reserve(names, dirFor(ref));
    auto parked = shelfFor(ref);
    if (fs::exists(parked))
      reserve(names, parked);
  }
  if (db.contains(id))
    names.excludeManaged(db.at(id));
  auto src = dirFor(id), dest = dirFor(to), hidden = shelfFor(id);
  Plan result;
  for (auto &dir : {src, hidden}) {
    if (dir == hidden && !fs::exists(dir))
      continue;
    common::directory(dir);
    require(!removal::inside(dir, dest) && !removal::inside(dest, dir));
    for (auto &f : fs::directory_iterator(dir)) {
      auto path = f.path();
      auto leaf = path.filename().wstring();
      if (!names.eligible(leaf) || common::convertedName(leaf))
        continue;
      DWORD attr = GetFileAttributes(path.c_str());
      if (attr == INVALID_FILE_ATTRIBUTES ||
          attr & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM |
                  FILE_ATTRIBUTE_OFFLINE))
        continue;
      names.add(leaf);
      result.files.push_back({path, leaf, stamp(path),
                              bool(attr & FILE_ATTRIBUTE_DIRECTORY),
                              dir == hidden});
    }
  }
  result.description =
      L"从「" + wide(cfg.at("items").at(id).at("name")) + L"」迁往默认桌面「" +
      wide(cfg.at("items").at(to).at("name")) + L"」\r\n" + dest.wstring() +
      L"\r\n仅列出新增或改名项。移动后保留预设，文件夹包含全部内容。";
  return result;
}
INT_PTR CALLBACK preview(HWND h, UINT m, WPARAM w, LPARAM l) {
  HWND list = GetDlgItem(h, 172);
  if (m == WM_INITDIALOG) {
    SetWindowLongPtr(h, DWLP_USER, l);
    auto &p = *(Plan *)l;
    SetDlgItemText(h, 171, p.description.c_str());
    ListView_SetExtendedListViewStyle(
        list, LVS_EX_CHECKBOXES | LVS_EX_DOUBLEBUFFER | LVS_EX_FULLROWSELECT);
    RECT r;
    GetClientRect(list, &r);
    for (int i = 0; i < 2; ++i) {
      LVCOLUMN col = {};
      col.mask = LVCF_WIDTH | LVCF_TEXT;
      col.cx = (r.right - 24) * (i ? 27 : 73) / 100;
      col.pszText = const_cast<LPWSTR>(i ? L"类型 / 位置" : L"文件名称");
      ListView_InsertColumn(list, i, &col);
    }
    int i = 0;
    for (auto &f : p.files) {
      LVITEM item = {};
      item.mask = LVIF_TEXT;
      item.iItem = i;
      item.pszText = f.name.data();
      if (ListView_InsertItem(list, &item) != i) {
        EndDialog(h, IDCANCEL);
        return TRUE;
      }
      W type = f.stored ? L"存放区" : f.folder ? L"文件夹" : L"桌面文件";
      ListView_SetItemText(list, i, 1, type.data());
      ListView_SetCheckState(list, i, TRUE);
      i++;
    }
    SetFocus(list);
    return FALSE;
  }
  if (m == WM_CLOSE) {
    EndDialog(h, IDCANCEL);
    return TRUE;
  }
  if (m != WM_COMMAND)
    return FALSE;
  int cmd = LOWORD(w);
  if (cmd == 174 || cmd == 175) {
    for (int i = 0; i < ListView_GetItemCount(list); i++)
      ListView_SetCheckState(list, i, cmd == 174);
    return TRUE;
  }
  if (cmd == 173) {
    auto &p = *(Plan *)GetWindowLongPtr(h, DWLP_USER);
    int count = 0;
    for (auto &f : p.files) {
      f.selected = ListView_GetCheckState(list, int(&f - p.files.data())) != 0;
      if (f.selected)
        ++count;
    }
    if (!count) {
      MessageBox(h, L"请先勾选需要迁移的文件。", L"DskLayer", MB_OK);
      return TRUE;
    }
  }
  if (cmd != 173 && cmd != IDCANCEL)
    return FALSE;
  EndDialog(h, cmd);
  return TRUE;
}
void moveOne(const Entry &f, const fs::path &dest) {
  auto out = dest / f.name;
  require(!fs::exists(out) && stamp(f.path) == f.stamp);
  if (f.folder &&
      _wcsicmp(dmvol::volume(f.path).c_str(), dmvol::volume(dest).c_str())) {
    ComPtr<IFileOperation> op;
    hr(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER,
                        IID_PPV_ARGS(&op)));
    hr(op->SetOwnerWindow(dlg));
    hr(op->SetOperationFlags(FOF_RENAMEONCOLLISION | FOF_NOCONFIRMMKDIR));
    ComPtr<IShellItem> source, target;
    hr(SHCreateItemFromParsingName(f.path.c_str(), nullptr,
                                   IID_PPV_ARGS(&source)));
    hr(SHCreateItemFromParsingName(dest.c_str(), nullptr,
                                   IID_PPV_ARGS(&target)));
    hr(op->MoveItem(source.Get(), target.Get(), nullptr, nullptr));
    hr(op->PerformOperations());
    BOOL stopped = TRUE;
    hr(op->GetAnyOperationsAborted(&stopped));
    require(!stopped);
  } else
    require(MoveFileEx(f.path.c_str(), out.c_str(),
                       MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH));
  require(!fs::exists(f.path) && fs::exists(out));
}
bool run(string id) {
  int done = 0;
  W current = L"检查桌面目录";
  try {
    auto plan = scan(id);
    if (plan.files.empty()) {
      MessageBox(dlg,
                 L"没有需要迁移的新增或改名文件。原有图标和同名项目已跳过。",
                 L"DskLayer · 迁移文件", MB_OK);
      return false;
    }
    if (DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(170), dlg,
                       preview, (LPARAM)&plan) != 173)
      return false;
    auto fresh = scan(id);
    map<fs::path, J> available;
    for (auto &f : fresh.files)
      available[f.path] = f.stamp;
    auto dest = dirFor(removal::target(cfg));
    J log = J::array();
    for (auto &f : plan.files)
      if (f.selected) {
        current = f.name;
        require(available.at(f.path) == f.stamp);
        log.push_back(utf(f.path.wstring()));
      }
    auto backup = root / ("BeforeMigration-" + utf(common::uniqueName()));
    require(fs::create_directory(backup));
    engine::save(backup / "plan.json",
                 {{"destination", utf(dest.wstring())}, {"items", log}});
    engine::save(backup / "icon-profiles.json", db);
    auto &p = profile(id);
    for (auto &f : plan.files)
      if (f.selected) {
        current = f.name;
        auto key = utf((dirFor(id) / f.name).wstring());
        if (p.contains("marked") && p.at("marked").contains(key)) {
          FileRef ref(f.path.wstring());
          if (ref.valid() && ref.identity() == p.at("marked").at(key) &&
              (ref.info.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN))
            require(ref.setHidden(false));
        }
        moveOne(f, dest);
        ++done;
        for (auto field : {"marked", "detachedMarks", "approved", "linkIds",
                           "hidden", "points"})
          if (p.contains(field))
            p[field].erase(key);
        writeDB();
        SHChangeNotify(SHCNE_RENAMEITEM, SHCNF_PATHW, f.path.c_str(),
                       (dest / f.name).c_str());
      }
    MessageBox(dlg,
               (L"已移动 " + to_wstring(done) + L" 项，桌面预设已保留。\n" +
                dest.wstring())
                   .c_str(),
               L"DskLayer · 迁移文件", MB_OK);
  } catch (...) {
    warning(L"迁移已停止，桌面预设已保留。已完成 " + to_wstring(done) +
            L" 项，不会自动回滚。请检查同名、文件占用或目录变化。\n" + current);
  }
  return done > 0;
}
} // namespace migration
