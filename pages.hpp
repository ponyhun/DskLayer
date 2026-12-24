#include <commdlg.h>
#include "windows.hpp"
namespace pages {
int page = 1;
vector<HWND> picks;
NOTIFYICONDATA tray = {sizeof(tray)};
HWND ctrl(int id) { return GetDlgItem(dlg, id); }
void add(int id, LPCWSTR type, LPCWSTR label, DWORD style) {
  auto h = CreateWindowEx(0, type, label, WS_CHILD | WS_TABSTOP | style, 0, 0,
                          1, 1, dlg, (HMENU)(INT_PTR)id,
                          GetModuleHandle(nullptr), nullptr);
  require(h != nullptr);
  SendMessage(h, WM_SETFONT, (WPARAM)ui::body, TRUE);
}
void setup() {
  add(200, L"LISTBOX", L"",
      WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT);
  add(430, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL);
  for (auto label : {L"仅切换桌面内容", L"按窗口分配", L"按应用规则分配"})
    SendMessage(ctrl(430), CB_ADDSTRING, 0, (LPARAM)label);
  add(431, L"BUTTON", L"应用模式", BS_PUSHBUTTON);
  add(432, L"STATIC", L"窗口模式", SS_CENTERIMAGE);
  for (int i = 0; i < 13; ++i)
    add(400 + i, L"BUTTON", L"", BS_PUSHBUTTON);
  for (int i = 9; i < 13; ++i)
    add(440 + i, L"STATIC", keyAction(i).c_str(), SS_CENTERIMAGE);
  add(420, L"BUTTON", L"恢复默认快捷键", BS_PUSHBUTTON);
  add(421, L"STATIC", L"常规设置", SS_CENTERIMAGE);
  add(422, L"STATIC", L"快捷键设置", SS_CENTERIMAGE);
  add(423, L"STATIC", L"按顺序切换桌面", SS_CENTERIMAGE);
  add(202, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL);
  add(203, L"STATIC", L"", SS_LEFT);
  for (int id = 300; id < 314; id++)
    add(id, L"BUTTON",
        id == 312     ? L"上一页"
        : id == 313   ? L"下一页"
        : id % 3 == 2 ? L"•••"
                      : L"",
        BS_OWNERDRAW);
  add(314, L"STATIC", L"", SS_CENTER | SS_CENTERIMAGE);
  int i = 210;
  for (auto s : {L"切换", L"新建桌面", L"保存名称", L"上移", L"下移",
                 L"设为默认", L"打开目录", L"选择壁纸", L"移除桌面",
                 L"刷新窗口", L"分配窗口", L"保存应用规则", L"清除应用规则",
                 L"记忆上次桌面", L"登录时启动 DskLayer", L"启用全局快捷键",
                 L"保存设置", L"恢复并退出", L"退出软件"}) {
    add(i, L"BUTTON", s,
        i >= 223 && i <= 225 ? BS_AUTOCHECKBOX : BS_PUSHBUTTON);
    ++i;
  }
}
void layout() {
  if (!ctrl(200))
    return;
  RECT r;
  GetClientRect(dlg, &r);
  int dpi = GetDpiForWindow(dlg), a = MulDiv(r.right, 96, dpi) - 214,
      h = MulDiv(r.bottom, 96, dpi);
  auto put = [&](int id, int x, int y, int w, int b = 36) {
    MoveWindow(ctrl(id), ui::px(dlg, 190 + x), ui::px(dlg, y), ui::px(dlg, w),
               ui::px(dlg, b), TRUE);
    ShowWindow(ctrl(id), SW_SHOWNA);
  };
  if (page == 4)
    return;
  if (page == 1) {
    int count = cfg.at("order").size();
    int width = (a - 16) / 2, height = (h - 102) / 2;
    for (int j = 0; j < 4; j++) {
      int id = 300 + j * 3, x = (j % 2) * (width + 16),
          y = 76 + (j / 2) * (height + 10);
      for (int k = 0; k < 3; k++)
        if (startCard + j > count || (startCard + j == count && k))
          ShowWindow(ctrl(id + k), SW_HIDE);
      if (startCard + j > count)
        continue;
      if (startCard + j == count)
        put(id, x, y, width, height - 10);
      else {
        put(id, x, y, width, height - 46);
        put(id + 1, x, y + height - 46, width - 58, 36);
        put(id + 2, x + width - 50, y + height - 46, 50, 36);
      }
    }
    if (count >= 4) {
      put(312, a - 232, 18, 80, 32);
      put(314, a - 150, 18, 68, 32);
      put(313, a - 80, 18, 80, 32);
    }
    return;
  }
  if (page == 2) {
    put(432, 0, 68, 84, 34);
    put(430, 90, 70, a - 224, 180);
    put(431, a - 124, 68, 124, 34);
    put(203, 0, 112, a, 46);
    put(200, 0, 164, a, h - 300);
    put(202, 0, h - 119, a / 2, 220);
    put(219, a / 2 + 12, h - 122, a / 2 - 12);
    for (int i = 0; i < 3; i++)
      put(220 + i, i * a / 3, h - 72, a / 3 - 8);
  } else {
    int gap = min(12, (h - 526) / 9);
    put(421, 0, 60, 140, 24);
    put(223, 0, 86, a / 2, 29);
    put(224, a / 2, 86, a / 2, 29);
    put(422, 0, 123 + gap, 114, 30);
    put(225, 120, 123 + gap, a - 310, 30);
    put(420, a - 180, 122 + gap, 180, 32);
    int actions[] = {10, 11, 9, 12};
    for (int i = 0; i < 4; ++i) {
      int y = 163 + gap + i * (34 + gap);
      put(440 + actions[i], 0, y, 138, 30);
      put(400 + actions[i], 144, y, a - 144, 30);
    }
    int pos = 300 + 5 * gap;
    put(423, 0, pos, a, 24);
    for (int i = 0; i < 9; ++i)
      put(400 + i, (i % 3) * a / 3, pos + 27 + (i / 3) * (33 + gap), a / 3 - 6,
          30);
    put(203, 0, pos + 129 + 2 * gap, a, 30);
    for (int i = 0; i < 3; i++)
      put(226 + i, i * a / 3, h - 55, a / 3 - 8);
  }
}
void modeHint() {
  int mode = SendMessage(ctrl(430), CB_GETCURSEL, 0, 0);
  SetWindowText(ctrl(203), mode == 0 ? L"切换桌面时保留已打开的窗口。选择其他模"
                                       L"式并点击「应用模式」即可启用窗口分配。"
                           : mode == 1
                               ? L"选择窗口和目标桌面，再点「分配窗口」。离开时"
                                 L"最小化，返回时恢复。分配仅在本次运行生效。"
                               : L"按程序路径保存规则，同一程序的窗口共用目标桌"
                                 L"面。未设置规则的窗口按单窗口分配。");
  int saved = cfg.value("betaMode", 0);
  EnableWindow(ctrl(431), mode != saved);
  for (int i = 220; i <= 222; i++)
    EnableWindow(ctrl(i), mode == saved && (i == 220 ? mode != 0 : mode == 2));
}
void notify() {
  tray.hWnd = dlg;
  tray.uID = 1;
  tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  tray.uCallbackMessage = WM_APP + 90;
  tray.hIcon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(101));
  lstrcpy(tray.szTip, L"DskLayer");
  if (!Shell_NotifyIcon(NIM_ADD, &tray))
    Shell_NotifyIcon(NIM_MODIFY, &tray);
}
int indexOf(string key) {
  int i = 0;
  for (auto &id : cfg.at("order")) {
    if (id == key)
      return i;
    i++;
  }
  return 0;
}
string keyAt(int idx) { return cfg.at("order").at(idx); }
int sel() { return SendDlgItemMessage(dlg, 200, LB_GETCURSEL, 0, 0); }
void show(int p, int selected = -1) {
  page = p;
  for (int nav = 151; nav <= 154; ++nav)
    RedrawWindow(ctrl(nav), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
  for (HWND w = GetWindow(dlg, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) {
    int id = GetDlgCtrlID(w);
    if (id >= 150 && id <= 157)
      continue;
    ShowWindow(w, p == 4 && id < 200 ? SW_SHOWNA : SW_HIDE);
  }
  SetWindowText(ctrl(155), p == 1   ? L"桌面管理"
                           : p == 2 ? L"窗口管理"
                           : p == 3 ? L"软件设置"
                                    : L"图标管理");
  SetWindowText(ctrl(157), wide(desk().at("name")).c_str());
  SendMessage(ctrl(200), LB_RESETCONTENT, 0, 0);
  SendMessage(ctrl(202), CB_RESETCONTENT, 0, 0);
  auto combo = [](W text) {
    SendMessage(ctrl(202), CB_ADDSTRING, 0, (LPARAM)text.c_str());
  };
  auto line = [](W text) {
    SendMessage(ctrl(200), LB_ADDSTRING, 0, (LPARAM)text.c_str());
  };
  if (p == 1) {
    prepareCards((selected < 0 ? indexOf(active) : selected) / 4 * 4);
  } else if (p == 2) {
    SendMessage(ctrl(430), CB_SETCURSEL, cfg.value("betaMode", 0), 0);
    modeHint();
    windows::scan();
    picks = windows::shown;
    for (auto h : picks) {
      auto id = windows::tracked[h].desk;
      if (cfg.contains("betaRules") && cfg.value("betaMode", 0) == 2)
        id = cfg["betaRules"].value(utf(windows::path(h)), id);
      line(L"  [" +
           (cfg["items"].contains(id) ? wide(cfg["items"][id]["name"])
                                      : L"全部") +
           L"]   " + windows::caption(h));
    }
    for (auto &k : cfg.at("order"))
      combo(wide(cfg.at("items").at(k.get<string>()).at("name")));
    SendMessage(ctrl(202), CB_SETCURSEL, indexOf(active), 0);
  } else if (p == 3) {
    SetWindowText(ctrl(203), L"点击快捷键即可修改或禁用，保存后生效。");
    CheckDlgButton(dlg, 223, cfg.value("betaRemember", true));
    wchar_t startup[4096] = {};
    DWORD bytes = sizeof(startup);
    W expected = L"\"" + exe.wstring() + L"\"";
    CheckDlgButton(dlg, 224,
                   !RegGetValue(HKEY_CURRENT_USER, runKey.c_str(), L"DskLayer",
                                RRF_RT_REG_SZ, nullptr, startup, &bytes) &&
                       !_wcsicmp(startup, expected.c_str()));
    CheckDlgButton(dlg, 225, cfg.value("betaKeys", true));
    draft = shortcuts::load(cfg);
    displayKeys();
  }
  layout();
  SetFocus(ctrl(p == 4 ? 140 : p == 3 ? 223 : p == 1 ? 300 : 200));
  InvalidateRect(dlg, nullptr, TRUE);
  if (p == 4 && (displayed != active || !unsavedChecks()))
    populate();
}
void raise(int p) {
  show(p);
  ShowWindow(dlg, IsIconic(dlg) ? SW_RESTORE : SW_SHOW);
  SetForegroundWindow(dlg);
}
void switchTo(string id) {
  if (id == active)
    return;
  KillTimer(dlg, 39);
  if (pending) {
    warning(L"正在恢复图标布局，请稍后再切换。");
    return;
  }
  if (displayed == active && unsavedChecks() &&
      MessageBox(dlg, L"切换会放弃未应用的图标勾选，继续？", L"桌面切换",
                 MB_YESNO | MB_DEFBUTTON2) != IDYES)
    return;
  windows::scan();
  engine::change(id);
  windows::apply();
  show(page);
}
void quit(bool reset) {
  if (reset) {
    auto n = cfg;
    n["betaLast"] = n["betaDefault"] = cfg.at("original");
    engine::commit(n);
  }
  windows::apply(true);
  engine::change(cfg.at("original"), true);
  Shell_NotifyIcon(NIM_DELETE, &tray);
  PostQuitMessage(0);
}
void command(int id) {
  if (id >= 151 && id <= 154) {
    show(id - 150);
    return;
  }
  int i = sel();
  if (id >= 300 && id <= 313) {
    if (page != 1)
      return;
    if (id >= 312) {
      int next = startCard + (id == 312 ? -4 : 4);
      if (next >= 0 && next <= int(cfg.at("order").size()))
        show(1, next);
      return;
    }
    i = startCard + (id - 300) / 3;
    int count = cfg.at("order").size();
    if (i == count)
      id = 211;
    else if (i > count)
      return;
    else if (id % 3 != 2)
      id = 210;
    else {
      HMENU menu = CreatePopupMenu();
      auto item = [&](int cmd, LPCWSTR title, bool on = true) {
        AppendMenu(menu, MF_STRING | (on ? 0 : MF_GRAYED), cmd, title);
      };
      item(212, L"重命名");
      item(216, L"打开目录");
      item(217, L"选择壁纸…");
      item(215, L"设为默认");
      AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
      item(213, L"上移", i > 0);
      item(214, L"下移", i + 1 < count);
      AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
      item(218, L"移除桌面", removal::allowed(cfg, keyAt(i)));
      item(240, L"迁移文件…", migration::canMove(cfg, keyAt(i)));
      RECT r;
      GetWindowRect(ctrl(id), &r);
      id =
          TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_RIGHTBUTTON,
                         r.right, r.bottom, 0, dlg, nullptr);
      DestroyMenu(menu);
      if (!id)
        return;
    }
  }
  if (id == 240 && page == 1 && i >= 0) {
    if (migration::run(keyAt(i)))
      show(1, i);
    return;
  }
  auto n = cfg;
  if (id == 211) {
    W text = L"";
    if (!editName(text))
      return;
    engine::create(text);
    show(1, cfg["order"].size() - 1);
    return;
  }
  if (id >= 210 && id <= 218) {
    if (i < 0) {
      warning(L"请先在列表中选择桌面。");
      return;
    }
    string k = keyAt(i);
    auto &d = n["items"][k];
    if (id == 210) {
      switchTo(k);
      return;
    }
    if (id == 212) {
      W t = wide(d.at("name"));
      if (!editName(t))
        return;
      d["name"] = utf(t);
    }
    if (id == 213 || id == 214) {
      int j = i + (id == 213 ? -1 : 1);
      if (j < 0 || j >= int(n["order"].size()))
        return;
      swap(n["order"][i], n["order"][j]);
      i = j;
    }
    if (id == 215)
      n["betaDefault"] = k;
    if (id == 216) {
      ShellExecute(dlg, L"open", wide(d.at("path")).c_str(), nullptr, nullptr,
                   SW_SHOW);
      return;
    }
    if (id == 217) {
      wchar_t file[4096] = {};
      OPENFILENAME of = {sizeof(of)};
      of.hwndOwner = dlg;
      of.lpstrFile = file;
      of.nMaxFile = 4096;
      of.lpstrFilter = L"图片\0*.png;*.jpg;*.jpeg;*.bmp\0";
      of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
      if (!GetOpenFileName(&of))
        return;
      J wall = StaticWall().capture();
      for (auto &v : wall["screens"])
        v = utf(file);
      d["betaWallpaper"] = wall;
    }
    if (id == 218) {
      if (k == removal::target(cfg)) {
        warning(L"请先将其他桌面设为默认。");
        return;
      }
      if (k == cfg.at("original")) {
        warning(L"原始桌面用于退出时恢复，不能移除。");
        return;
      }
      if (k == active) {
        warning(
            L"该桌面正在使用。请先切换到其他桌面，再选中此桌面并点击移除。");
        return;
      }
      restoreAttributes(cfg, true, k);
      if (db.contains(k) && db.at(k).contains("marked") &&
          !db.at(k).at("marked").empty()) {
        warning(L"此桌面仍有未恢复的隐藏属性。请检查文件是否已移动，恢复属性后"
                L"再移除。");
        return;
      }
      W prompt = L"确认从列表移除「" + wide(d.at("name")) +
                 L"」？桌面文件与存放区会保留。\n\n" + wide(d.at("path"));
      if (MessageBox(dlg, prompt.c_str(), L"DskLayer · 移除桌面",
                     MB_YESNO | MB_DEFBUTTON2) != IDYES)
        return;
      try {
        if (!stable() || fs::exists(engine::journal) ||
            readConfig(settings) != cfg) {
          warning(L"桌面路径或配置已变化。请等待切换完成，退出并重新启动 "
                  L"DskLayer 后再试。");
          return;
        }
        // Keep the profile and public copy records for later restoration.
        auto next = removeDesk(cfg, k);
        fs::copy_file(settings, root / "before-remove.json",
                      fs::copy_options::overwrite_existing);
        engine::commit(next);
      } catch (...) {
        warning(L"无法备份或更新桌面配置，请检查数据目录的写入权限和可用空间。"
                L"未删除桌面文件。");
        return;
      }
      show(1);
      return;
    }
    engine::commit(n);
    if (id == 217) {
      if (profile(k).erase("nextWall"))
        writeDB();
      if (k == active)
        engine::wallpaper(k);
    }
    show(1, i);
    return;
  }
  if (id == 219) {
    show(2);
    return;
  }
  if (id >= 220 && id <= 222) {
    if (i < 0) {
      warning(L"请先选择窗口。");
      return;
    }
    HWND h = picks.at(i);
    DWORD pid;
    require(GetWindowThreadProcessId(h, &pid) &&
            pid == windows::tracked.at(h).pid);
    auto target = keyAt(SendMessage(ctrl(202), CB_GETCURSEL, 0, 0));
    if (id == 220)
      windows::tracked[h].desk = target;
    else {
      auto key = utf(windows::path(h));
      require(!key.empty());
      if (id == 221)
        n["betaRules"][key] = target;
      else if (n.contains("betaRules"))
        n["betaRules"].erase(key);
      engine::commit(n);
    }
    windows::apply();
    show(2);
    return;
  }
  if (id == 431 && page == 2) {
    int mode = SendMessage(ctrl(430), CB_GETCURSEL, 0, 0);
    require(mode >= 0 && mode <= 2);
    n["betaMode"] = mode;
    engine::commit(n);
    windows::apply();
    show(2);
    return;
  }
  if (id == 225) {
    displayKeys();
    return;
  }
  if (id == 420) {
    draft = shortcuts::load(J::object());
    displayKeys();
    SetWindowText(ctrl(203), L"已填入默认快捷键，点击保存设置后生效。");
    return;
  }
  if (id >= 400 && id <= 412 && page == 3) {
    captureKey(id - 400);
    return;
  }
  if (id == 226) {
    n["shortcuts"] = draft;
    n["betaRemember"] = bool(IsDlgButtonChecked(dlg, 223));
    n["betaStartup"] = bool(IsDlgButtonChecked(dlg, 224));
    n["betaKeys"] = bool(IsDlgButtonChecked(dlg, 225));
    if (n.at("betaKeys") == true) {
      for (int k = 0; k < 13; ++k) {
        int other = shortcuts::duplicate(draft, k);
        if (other >= 0) {
          warning(keyAction(k) + L" 与 " + keyAction(other) +
                  L" 的按键重复，请修改后再保存。");
          return;
        }
      }
    }
    auto unavailable = installKeys(n);
    if (!unavailable.empty()) {
      installKeys(cfg);
      warning(L"以下组合键被占用或不可用，未保存更改。" + unavailable);
      return;
    }
    try {
      W entry = L"\"" + exe.wstring() + L"\"";
      if (n["betaStartup"] == true)
        require(!RegSetKeyValue(HKEY_CURRENT_USER, runKey.c_str(), L"DskLayer",
                                REG_SZ, entry.c_str(), (entry.size() + 1) * 2));
      else {
        auto status =
            RegDeleteKeyValue(HKEY_CURRENT_USER, runKey.c_str(), L"DskLayer");
        require(status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND ||
                status == ERROR_PATH_NOT_FOUND);
      }
      engine::commit(n);
    } catch (...) {
      installKeys(cfg);
      throw;
    }
    SetWindowText(ctrl(203), L"已保存设置。");
    return;
  }
  if (id == 227 || id == 228) {
    quit(id == 227);
    return;
  }
  action(id);
}
void hot(int id) {
  if (id == 1) {
    raise(4);
    return;
  }
  if (id == 29) {
    raise(1);
    command(211);
    return;
  }
  int n = cfg.at("order").size(), idx = id - 20;
  if (idx >= 10)
    idx = cycle(indexOf(active), id == 30 ? -1 : 1, n);
  if (idx >= 0 && idx < n)
    switchTo(keyAt(idx));
}
void menu() {
  HMENU m = CreatePopupMenu();
  AppendMenu(m, MF_STRING, 1, L"打开管理器");
  AppendMenu(m, MF_STRING, 2, L"图标管理");
  AppendMenu(m, MF_SEPARATOR, 0, nullptr);
  int i = 10;
  for (auto &k : cfg.at("order"))
    AppendMenu(m, MF_STRING | (k == active ? MF_CHECKED : 0), i++,
               wide(cfg.at("items").at(k.get<string>()).at("name")).c_str());
  AppendMenu(m, MF_SEPARATOR, 0, nullptr);
  AppendMenu(m, MF_STRING, 3, L"退出软件");
  POINT pt;
  GetCursorPos(&pt);
  SetForegroundWindow(dlg);
  int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0,
                           dlg, nullptr);
  DestroyMenu(m);
  if (cmd == 1)
    raise(1);
  if (cmd == 2)
    raise(4);
  if (cmd == 3)
    quit(false);
  if (cmd >= 10)
    switchTo(keyAt(cmd - 10));
}
} // namespace pages
