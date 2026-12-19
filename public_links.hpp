#include "public_rules.hpp"
#include <bcrypt.h>
namespace common {
J jobs = J::object();
struct Problem {
  W text;
};
void checkPath(bool ok, W action, const fs::path &path) {
  if (!ok)
    throw Problem{action + L"\n" + path.wstring()};
}
void winCheck(BOOL result, const wchar_t *action, const fs::path &path) {
  if (result)
    return;
  DWORD code = GetLastError();
  wchar_t buf[1024] = {};
  FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr, code, 0, buf, 1024, nullptr);
  W hint;
  if (code == ERROR_SHARING_VIOLATION || code == ERROR_LOCK_VIOLATION)
    hint = L"请关闭占用此文件的窗口后重试。";
  if (code == ERROR_ACCESS_DENIED)
    hint = L"请检查该位置的读写权限或安全软件拦截记录。";
  throw Problem{W(action) + L"（Windows " + to_wstring(code) + L"）\n" +
                path.wstring() + L"\n" + buf + hint};
}
W describeFailure() {
  try {
    throw;
  } catch (const Problem &x) {
    return x.text;
  } catch (const fs::filesystem_error &e) {
    return L"文件系统错误 " + to_wstring(e.code().value()) + L"\n" +
           e.path1().wstring() + L"\n" + e.path2().wstring();
  } catch (...) {
    return L"验证未通过，请检查桌面配置和备份目录。";
  }
}
fs::path publicDir() { return folder(FOLDERID_PublicDesktop); }
fs::path vault() {
  return fs::path(folder(FOLDERID_ProgramFiles)) /
         L"DesktopManager Public Originals";
}
fs::path backup(W name) { return vault() / (name + L".dmbackup"); }
void directory(const fs::path &dir) {
  auto attr = GetFileAttributes(dir.c_str());
  winCheck(attr != INVALID_FILE_ATTRIBUTES, L"无法读取目录", dir);
  checkPath(attr & FILE_ATTRIBUTE_DIRECTORY, L"路径不是文件夹", dir);
  checkPath(!(attr & FILE_ATTRIBUTE_REPARSE_POINT),
            L"目录为重解析点，已停止操作以保护原件", dir);
}
struct Link {
  HANDLE h = INVALID_HANDLE_VALUE;
  HANDLE &handle = h;
  BY_HANDLE_FILE_INFORMATION info{};
  Link(const fs::path &path, bool rename = false) {
    h = CreateFile(path.c_str(), GENERIC_READ | (rename ? DELETE : 0),
                   FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                   FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    winCheck(h != INVALID_HANDLE_VALUE,
             rename ? L"无法打开文件进行移动" : L"无法读取文件", path);
    if (!GetFileInformationByHandle(h, &info) || info.nNumberOfLinks != 1 ||
        info.nFileSizeHigh || info.nFileSizeLow > 8 * 1024 * 1024 ||
        !info.nFileSizeLow ||
        (info.dwFileAttributes &
         (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
          FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_OFFLINE))) {
      CloseHandle(h);
      throw Problem{L"快捷方式不符合安全条件，请检查离线状态、硬链接、重解析点"
                    L"或大小（1 字节至 8 MB）\n" +
                    path.wstring()};
    }
  }
  ~Link() { CloseHandle(h); }
  J identity() const {
    return J::array({info.dwVolumeSerialNumber, info.nFileIndexHigh,
                     info.nFileIndexLow, info.ftCreationTime.dwHighDateTime,
                     info.ftCreationTime.dwLowDateTime});
  }
  string digest() {
    vector<BYTE> bytes(info.nFileSizeLow);
    DWORD n = 0;
    require(ReadFile(h, bytes.data(), DWORD(bytes.size()), &n, nullptr) &&
            n == bytes.size());
    BCRYPT_ALG_HANDLE algo{};
    require(BCryptOpenAlgorithmProvider(&algo, BCRYPT_SHA256_ALGORITHM, nullptr,
                                        0) == 0);
    BYTE hash[32];
    auto r = BCryptHash(algo, nullptr, 0, bytes.data(), n, hash, 32);
    BCryptCloseAlgorithmProvider(algo, 0);
    require(r == 0);
    string result;
    for (auto c : hash) {
      result += "0123456789abcdef"[c >> 4];
      result += "0123456789abcdef"[c & 15];
    }
    return result;
  }
};
// Only accepts a leaf name and the expected digest. No user configuration or
// arbitrary paths are read by the elevated operation.
int elevated() {
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLine(), &argc);
  if (!argv || argc < 4 || argc % 2)
    return 1;
  bool restore = W(argv[1]) == L"/public-restore";
  if (!restore && W(argv[1]) != L"/public-store")
    return 1;
  W prompt = restore ? L"确认恢复以下公共快捷方式？"
                     : L"确认收起以下公共快捷方式？这台电脑的其他用户将无法从桌"
                       L"面看到它们。";
  try {
    for (int i = 2; i < argc; i += 2) {
      require(safePublicName(argv[i]) && wcslen(argv[i + 1]) == 64);
      prompt += L"\n" + W(argv[i]);
    }
    if (MessageBox(nullptr, prompt.c_str(), L"DskLayer · 公共桌面",
                   MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
      return 2;
    auto dir = publicDir();
    directory(dir);
    directory(vault().parent_path());
    require(!_wcsicmp(dir.root_path().c_str(), vault().root_path().c_str()));
    require(GetDriveType(dir.root_path().c_str()) == DRIVE_FIXED);
    if (!restore && !CreateDirectory(vault().c_str(), nullptr))
      require(GetLastError() == ERROR_ALREADY_EXISTS);
    directory(vault());
    for (int i = 2; i < argc; i += 2) {
      W name = argv[i];
      auto src = dir / name, dst = backup(name);
      if (restore)
        swap(src, dst);
      Link file(src, true);
      require(file.digest() == utf(argv[i + 1]));
      require(moveLink(file, dst));
      SHChangeNotify(restore ? SHCNE_CREATE : SHCNE_DELETE, SHCNF_PATHW,
                     (dir / name).c_str(), nullptr);
    }
    return 0;
  } catch (...) {
    return 3;
  }
}
void persist() {
  auto tmp = root / "public-links.json.tmp";
  ofstream out(tmp, ios::binary | ios::trunc);
  out << jobs.dump(2);
  out.close();
  checkPath(bool(out), L"无法写入公共图标操作记录", tmp);
  winCheck(MoveFileEx(tmp.c_str(), (root / "public-links.json").c_str(),
                      MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
           L"无法保存公共图标操作记录", root / "public-links.json");
}
void load() {
  if (fs::exists(root / "public-links.json"))
    jobs = readConfig(root / "public-links.json");
  require(jobs.is_object());
  for (auto &[name, j] : jobs.items())
    require(safePublicName(wide(name)));
}
CommonState state(W name) {
  return commonState(fs::exists(publicDir() / name), fs::exists(backup(name)));
}
fs::path desktop(string id) {
  const auto &d = cfg.at("items").at(id);
  fs::path path = wide(d.at("path"));
  directory(path);
  GUID g{};
  hr(CLSIDFromString(wide(id).c_str(), &g));
  if (id == cfg.at("original")) {
    auto first = readConfig(root / "original.json");
    checkPath(fs::equivalent(
                  path, fs::path(wide(first.at("items").at(id).at("path")))),
              L"个人桌面与首次记录不一致", path);
  } else {
    checkPath(
        !_wcsicmp(path.c_str(), (root / "Desktops" / id / "Files").c_str()),
        L"独立桌面路径与配置不一致", path);
    directory(root / "Desktops");
    directory(path.parent_path());
  }
  checkPath(!fs::equivalent(path, publicDir()), L"个人桌面路径与公共桌面相同",
            path);
  return path;
}
fs::path store(string id, W name) {
  if (cfg.at("items").contains(id))
    return dmvol::paths(root, wide(cfg.at("items").at(id).at("path")), id)
               .hidden /
           name;
  return root / "Desktops" / id / "HiddenIcons" / name;
}
W uniqueName() {
  GUID id;
  hr(CoCreateGuid(&id));
  wchar_t text[48];
  StringFromGUID2(id, text, 48);
  return text;
}
W copyLeaf(W name, const J &job) {
  auto leaf = job.contains("localName") ? wide(job.at("localName")) : name;
  require(safePublicName(leaf) &&
          iconCase(fs::path(leaf).extension().wstring()) ==
              iconCase(fs::path(name).extension().wstring()));
  return leaf;
}
struct Plan {
  W leaf, conflicts, volumes;
};
Plan inspect(W name) {
  auto source = publicDir() / name;
  checkPath(safePublicName(name) && !jobs.contains(utf(name)),
            L"已有转换记录，请先恢复", source);
  checkPath(
      !_wcsicmp(publicDir().root_path().c_str(), vault().root_path().c_str()),
      L"公共桌面与系统备份目录必须位于同一分区", source);
  checkPath(!fs::exists(backup(name)),
            L"已有公共原件备份，请先核对并恢复，勿直接删除", backup(name));
  directory(publicDir());
  Link(source).digest();
  Plan plan;
  vector<pair<string, fs::path>> targets;
  for (auto &[id, d] : cfg.at("items").items()) {
    auto dest = desktop(id);
    auto dirs = dmvol::paths(root, dest, id);
    checkPath(GetDriveType(dmvol::volume(dest).c_str()) == DRIVE_FIXED,
              L"桌面必须使用本地固定磁盘", dest);
    if (dirs.split) {
      plan.volumes += L"\n跨盘桌面将使用本地存放区：" + dirs.hidden.wstring();
      directory(dirs.base.parent_path());
      for (const auto &d : {dirs.base, dirs.stage, dirs.hidden, dirs.retired})
        if (fs::exists(d))
          directory(d);
    }
    targets.emplace_back(id, dest);
  }
  plan.leaf = choosePublicCopy(name, [&](const W &test) {
    bool taken = false;
    for (auto &[id, dir] : targets) {
      for (auto &path : vector<fs::path>{dir / test, store(id, test)})
        if (fs::exists(path)) {
          taken = true;
          if (test == name)
            plan.conflicts += L"\n「" +
                              wide(cfg.at("items").at(id).at("name")) + L"」" +
                              path.wstring();
        }
    }
    if (test != name &&
        (fs::exists(publicDir() / test) || jobs.contains(utf(test))))
      taken = true;
    return taken;
  });
  checkPath(!plan.leaf.empty(), L"无法找到未占用的独立副本名称", source);
  return plan;
}
void distribute(W name, string id) {
  auto &job = jobs.at(utf(name));
  auto localName = copyLeaf(name, job);
  auto target = desktop(id) / localName;
  checkPath(!fs::exists(target), L"目标已存在，未覆盖", target);
  checkPath(!fs::exists(store(id, localName)), L"存放区已存在同名项目",
            store(id, localName));
  auto dirs = dmvol::paths(root, target.parent_path(), id);
  checkPath(GetDriveType(dmvol::volume(target.parent_path()).c_str()) ==
                DRIVE_FIXED,
            L"桌面必须使用本地固定磁盘", target.parent_path());
  if (dirs.split) {
    dmvol::ensure(dirs, dirs.stage);
    dmvol::ensure(dirs, dirs.hidden);
    dmvol::ensure(dirs, dirs.retired);
  }
  auto token = wide(job.at("token"));
  GUID tokenId{};
  hr(CLSIDFromString(token.c_str(), &tokenId));
  auto src = root / "PublicBackups" / token / name;
  directory(src.parent_path());
  auto tmp =
      (dirs.split ? dirs.stage : src.parent_path()) / (uniqueName() + L".tmp");
  winCheck(CopyFile(src.c_str(), tmp.c_str(), TRUE), L"无法生成临时副本", tmp);
  winCheck(SetFileAttributes(tmp.c_str(), FILE_ATTRIBUTE_NORMAL),
           L"无法设置副本属性", tmp);
  Link file(tmp, true);
  checkPath(file.digest() == job.at("hash"), L"副本校验失败", tmp);
  auto key = utf(target.wstring());
  auto &p = profile(id);
  auto sharedKey = utf((publicDir() / name).wstring());
  J previous = J::object();
  for (auto field :
       {"hidden", "fromPublic", "linkIds", "inherited", "approved", "points"}) {
    if (p.contains(field) && p.at(field).contains(key))
      previous[field] = p.at(field).at(key);
  }
  job["copies"][id] = {
      {"key", key}, {"identity", file.identity()}, {"previous", previous}};
  if (!visible(p, sharedKey))
    job["copies"][id]["sharedHidden"] = p.at("hidden").at(sharedKey);
  persist();
  winCheck(moveLink(file, target), L"无法将副本放入目标桌面", target);
  if (p.contains("points") && p["points"].contains(sharedKey))
    p["points"][key] = p["points"][sharedKey];
  p["linkIds"][key] = file.identity();
  p["fromPublic"][key] = utf(name);
  if (p.contains("hidden")) {
    p["hidden"].erase(key);
    p["hidden"].erase(utf((publicDir() / name).wstring()));
  }
  writeDB();
}
void prepare(HWND owner, W name) {
  auto plan = inspect(name);
  if (!plan.conflicts.empty()) {
    auto msg = L"以下位置已有同名项目：" + plan.conflicts +
               L"\n\n保留已有文件，并在各桌面使用「" + plan.leaf +
               L"」作为独立副本名称？";
    if (MessageBox(owner, msg.c_str(), L"保留同名快捷方式",
                   MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
      throw Problem{L"已跳过，同名文件未修改。"};
  }
  require(stable() && readConfig(settings) == cfg);
  auto source = publicDir() / name;
  auto digest = Link(source).digest();
  auto token = uniqueName();
  auto dir = root / "PublicBackups" / token;
  fs::create_directories(root / "PublicBackups");
  directory(root / "PublicBackups");
  winCheck(CreateDirectory(dir.c_str(), nullptr), L"无法创建备份目录", dir);
  winCheck(CopyFile(source.c_str(), (dir / name).c_str(), TRUE),
           L"无法备份公共快捷方式", dir / name);
  checkPath(Link(dir / name).digest() == digest,
            L"备份内容与原件不一致，请稍后重试", dir / name);
  jobs[utf(name)] = {{"hash", digest},
                     {"token", utf(token)},
                     {"localName", utf(plan.leaf)},
                     {"copies", J::object()}};
  persist();
  for (auto &[id, d] : cfg.at("items").items())
    distribute(name, id);
}
bool cleanup(W name) {
  bool kept = false;
  auto &job = jobs.at(utf(name));
  require(state(name) == CommonState::Public &&
          Link(publicDir() / name).digest() == job.at("hash"));
  auto token = wide(job.at("token"));
  GUID tokenId{};
  hr(CLSIDFromString(token.c_str(), &tokenId));
  auto dir = root / "PublicBackups" / token;
  directory(root / "PublicBackups");
  directory(dir);
  W localName = copyLeaf(name, job);
  J copies = job.at("copies");
  for (auto &[id, c] : copies.items()) {
    auto key = c.at("key").get<string>();
    fs::path path = wide(key);
    GUID g{};
    hr(CLSIDFromString(wide(id).c_str(), &g));
    if (cfg.at("items").contains(id))
      require(path == desktop(id) / localName);
    else
      require(path == root / "Desktops" / id / "Files" / localName);
    if (cfg.at("items").contains(id)) {
      auto dirs = dmvol::paths(root, path.parent_path(), id);
      if (dirs.split) {
        if (fs::exists(dirs.base))
          directory(dirs.base);
        if (fs::exists(dirs.hidden))
          directory(dirs.hidden);
      }
    }
    auto &p = profile(id);
    for (auto &candidate : vector<fs::path>{path, store(id, localName)}) {
      if (!fs::exists(candidate))
        continue;
      Link local(candidate, true);
      auto action =
          cleanupAction(state(name), true, local.identity() == c.at("identity"),
                        local.digest() == job.at("hash"));
      require(action != CleanupAction::Stop);
      if (action == CleanupAction::Keep) {
        kept = true;
        continue;
      }
      auto dirs = dmvol::paths(root, path.parent_path(), id);
      if (dirs.split)
        dmvol::ensure(dirs, dirs.retired);
      auto archive =
          (dirs.split ? dirs.retired : dir) / (uniqueName() + L".retired");
      winCheck(moveLink(local, archive), L"无法归档独立副本", archive);
    }
    for (auto field :
         {"hidden", "fromPublic", "linkIds", "inherited", "approved", "points"})
      if (p.contains(field))
        p[field].erase(key);
    if (p.contains("hidden"))
      p["hidden"].erase(utf((publicDir() / name).wstring()));
    if (c.contains("previous"))
      for (auto &[field, entry] : c.at("previous").items())
        p[field][key] = entry;
    if (c.contains("sharedHidden"))
      p["hidden"][utf((publicDir() / name).wstring())] = c.at("sharedHidden");
    writeDB();
    job["copies"].erase(id);
    persist();
  }
  jobs.erase(utf(name));
  persist();
  return kept;
}
void resume() {
  vector<W> retry;
  for (auto &[name, job] : jobs.items())
    if (state(wide(name)) == CommonState::Public)
      retry.push_back(wide(name));
  for (auto &name : retry)
    try {
      if (cleanup(name))
        warning(L"公共图标已恢复，改过的副本已保留：" + name);
    } catch (...) {
      warning(L"请在公共图标管理中检查未完成的操作：" + name);
    }
}
bool request(HWND owner, const vector<W> &names, bool restore) {
  W args = restore ? L"/public-restore" : L"/public-store";
  int count = 0;
  for (auto &name : names) {
    if (restore && state(name) == CommonState::Public)
      continue;
    require(safePublicName(name));
    string hash = jobs.at(utf(name)).at("hash");
    require(hash.size() == 64 &&
            hash.find_first_not_of("0123456789abcdef") == string::npos);
    args += L" \"" + name + L"\" " + wide(hash);
    ++count;
  }
  if (!count)
    return true;
  require(args.size() < 30000);
  SHELLEXECUTEINFO s = {sizeof(s)};
  s.hwnd = owner;
  s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
  s.lpVerb = L"runas";
  s.lpFile = exe.c_str();
  s.lpParameters = args.c_str();
  s.nShow = SW_NORMAL;
  if (!ShellExecuteEx(&s) || !s.hProcess)
    return false;
  WaitForSingleObject(s.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(s.hProcess, &code);
  CloseHandle(s.hProcess);
  return code == 0;
}
void transfer(HWND owner, const vector<W> &names, bool restore) {
  W prompt = restore ? L"恢复以下公共图标，并归档未修改的独立副本？"
                     : L"以下快捷方式将备份并分发给当前账户的所有桌面（含原始桌"
                       L"面）。其他用户将失去这些公共桌面图标。若原桌面已同步，"
                       L"副本也可能同步。继续？";
  for (auto &name : names)
    prompt += L"\n• " + name;
  if (MessageBox(owner, prompt.c_str(), L"公共图标管理",
                 MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES)
    return;
  W failed;
  vector<W> ready;
  for (auto &name : names) {
    try {
      if (!restore)
        prepare(owner, name);
      ready.push_back(name);
    } catch (...) {
      failed += L"\n" + name + L"：" + describeFailure();
      if (!restore && jobs.contains(utf(name)))
        try {
          cleanup(name);
        } catch (...) {
          failed += L"请在待恢复列表中重试。";
        }
    }
  }
  bool ok = false;
  try {
    if (owner)
      require(stable() && readConfig(settings) == cfg);
    ok = request(owner, ready, restore);
  } catch (...) {
  }
  for (auto &name : ready) {
    try {
      if (state(name) == CommonState::Public) {
        if (cleanup(name))
          failed += L"\n" + name +
                    L"：公共图标已在原位，已修改或替换的个人副本保留在原目录。";
        if (!restore)
          failed += L"\n" + name + L"：未转换，已回退。";
      } else if (restore || state(name) != CommonState::Stored)
        failed += L"\n" + name + L"：未恢复，请检查同名冲突或权限。";
    } catch (...) {
      failed += L"\n" + name + L"：副本已修改或被占用，保留记录及备份。";
    }
  }
  if (!ok)
    failed += L"\n未完成全部公共目录操作，可能已取消授权或存在冲突。";
  MessageBox(
      owner,
      failed.empty() ? (restore ? L"已恢复公共图标。"
                                : L"已转为独立管理，返回图标管理即可分别勾选。")
                     : failed.c_str(),
      L"公共图标管理", failed.empty() ? MB_ICONINFORMATION : MB_ICONWARNING);
}
struct Panel {
  vector<W> names;
  void refresh(HWND h) {
    names.clear();
    auto list = GetDlgItem(h, 131);
    ListView_DeleteAllItems(list);
    auto add = [&](W name, W type) {
      LVITEM item{};
      item.mask = LVIF_TEXT;
      item.pszText = name.data();
      item.iItem = int(names.size());
      int i = ListView_InsertItem(list, &item);
      require(i == item.iItem);
      ListView_SetItemText(list, i, 1, type.data());
      names.push_back(name);
    };
    for (auto &[name, job] : jobs.items())
      add(wide(name), state(wide(name)) == CommonState::Stored
                          ? L"独立管理"
                          : L"待恢复或清理");
    for (auto &entry : fs::directory_iterator(publicDir())) {
      W name = entry.path().filename().wstring();
      auto attr = GetFileAttributes(entry.path().c_str());
      if (safePublicName(name) && !jobs.contains(utf(name)) &&
          !(attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_SYSTEM |
                    FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_REPARSE_POINT |
                    FILE_ATTRIBUTE_OFFLINE)))
        add(name, L"公共桌面");
    }
  }
  static INT_PTR CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto self = (Panel *)GetWindowLongPtr(h, DWLP_USER);
    try {
      if (msg == WM_INITDIALOG) {
        self = (Panel *)lp;
        SetWindowLongPtr(h, DWLP_USER, lp);
        auto list = GetDlgItem(h, 131);
        ListView_SetExtendedListViewStyle(list, LVS_EX_CHECKBOXES |
                                                    LVS_EX_FULLROWSELECT |
                                                    LVS_EX_DOUBLEBUFFER);
        RECT rect;
        GetClientRect(list, &rect);
        for (int i = 0; i < 2; i++) {
          LVCOLUMN c = {};
          c.mask = LVCF_WIDTH | LVCF_TEXT;
          c.cx = (rect.right - 28) * (i ? 35 : 65) / 100;
          c.pszText = const_cast<wchar_t *>(i ? L"状态" : L"快捷方式");
          ListView_InsertColumn(list, i, &c);
        }
        self->refresh(h);
        return TRUE;
      }
      if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
        EndDialog(h, IDOK);
        return TRUE;
      }
      if (msg != WM_COMMAND || !self)
        return FALSE;
      int cmd = LOWORD(wp);
      if (cmd >= 135 && cmd <= 138) {
        HWND list = GetDlgItem(h, 131);
        for (int i = 0; i < int(self->names.size()); ++i) {
          bool checked = cmd == 135;
          if (cmd == 137 || cmd == 138)
            checked = jobs.contains(utf(self->names[i])) == (cmd == 138);
          ListView_SetCheckState(list, i, checked);
        }
        return TRUE;
      }
      if (cmd != 132 && cmd != 133 && cmd != 134)
        return FALSE;
      bool restore = cmd == 133;
      vector<W> selected;
      for (int i = 0; i < int(self->names.size()); i++)
        if (ListView_GetCheckState(GetDlgItem(h, 131), i)) {
          W name = self->names[i];
          if (jobs.contains(utf(name)) != restore) {
            MessageBox(h, L"请只勾选与操作状态相符的项目。", L"公共图标管理",
                       MB_ICONINFORMATION);
            return TRUE;
          }
          selected.push_back(name);
        }
      if (selected.empty()) {
        MessageBox(h, L"请先勾选要处理的快捷方式。", L"公共图标管理",
                   MB_ICONINFORMATION);
        return TRUE;
      }
      require(stable() && readConfig(settings) == cfg);
      if (cmd == 134) {
        W details;
        for (auto &n : selected) {
          details += L"\n" + n + L"：";
          try {
            auto plan = inspect(n);
            details += plan.conflicts.empty() ? L"读取和路径检查通过。"
                                              : L"已有同名项" + plan.conflicts +
                                                    L"\n可使用 " + plan.leaf;
            details += plan.volumes;
          } catch (...) {
            details += describeFailure();
          }
        }
        MessageBox(h,
                   (details + L"\n\n仅检查读取与路径，不写入文件，不申请授权。")
                       .c_str(),
                   L"转换前检查", MB_OK);
        return TRUE;
      }
      transfer(h, selected, restore);
      self->refresh(h);
      return TRUE;
    } catch (...) {
      MessageBox(
          h, L"无法继续。请检查权限和文件占用，桌面发生变化时请重开此窗口。",
          L"公共图标管理", MB_ICONWARNING);
      EndDialog(h, IDCANCEL);
    }
    return FALSE;
  }
};
void additional(const string &id) {
  for (auto &[name, job] : jobs.items()) {
    W leaf = wide(name);
    if (state(leaf) == CommonState::Stored && !job["copies"].contains(id))
      distribute(leaf, id);
  }
}
bool convertedName(const W &name) {
  for (auto &[key, j] : jobs.items())
    if (!_wcsicmp(copyLeaf(wide(key), j).c_str(), name.c_str()))
      return true;
  return false;
}
} // namespace common
