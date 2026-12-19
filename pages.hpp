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
  add(201, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL);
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
                 L"记忆上次桌面", L"登录时启动 DskLayer", L"启用切换快捷键",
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
  put(203, 0, 67, a, 57);
  if (page == 2) {
    put(200, 0, 128, a, h - 280);
    put(202, 0, h - 140, a / 2, 240);
    {
      put(219, a / 2 + 12, h - 140, a / 2 - 12);
      for (int i = 0; i < 3; i++)
        put(220 + i, i * a / 3, h - 86, a / 3 - 8);
    }
  } else {
    put(202, 0, 130, a, 180);
    for (int i = 0; i < 3; i++)
      put(223 + i, 0, 185 + i * 44, a);
    put(201, 0, 325, a);
    for (int i = 0; i < 3; i++)
      put(226 + i, i * a / 3, h - 70, a / 3 - 8);
  }
}
void registerKeys() {
  for (int i = 0; i < 12; i++)
    UnregisterHotKey(dlg, 20 + i);
  if (!cfg.value("betaKeys", true))
    return;
  W keys = wide(cfg.value("betaMap", "123456789N"));
  int failures = 0;
  for (int i = 0; i < 12; i++) {
    UINT k = i == 10 ? VK_LEFT : i == 11 ? VK_RIGHT : keys.at(i);
    if (k != '-' &&
        !RegisterHotKey(dlg, 20 + i, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, k))
      failures++;
  }
  if (failures)
    warning(L"部分 Ctrl + Alt 快捷键已被占用。");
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
void nameBox() {
  if (page == 1 && sel() >= 0)
    SetWindowText(ctrl(201),
                  wide(cfg.at("items").at(keyAt(sel())).at("name")).c_str());
}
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
    SetWindowText(ctrl(203), L"选中窗口和目标桌面。模式 B 按窗口分配，模式 C "
                             L"优先应用程序路径规则。\n离开目标桌面时最小化窗口"
                             L"，返回时恢复。可在软件设置中切换模式。");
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
    SetWindowText(
        ctrl(203),
        L"快捷键为 Ctrl + Alt 加下方十个按键，前九个切换桌面，末位新建。用 - "
        L"禁用单键。\n左右方向键循环切换，Ctrl + Alt + I 打开图标管理。");
    combo(L"A   仅切换桌面内容");
    combo(L"B   按窗口分配");
    combo(L"C   按应用规则分配");
    SendMessage(ctrl(202), CB_SETCURSEL, cfg.value("betaMode", 0), 0);
    CheckDlgButton(dlg, 223, cfg.value("betaRemember", true));
    wchar_t startup[4096] = {};
    DWORD bytes = sizeof(startup);
    W expected = L"\"" + exe.wstring() + L"\"";
    CheckDlgButton(dlg, 224,
                   !RegGetValue(HKEY_CURRENT_USER, runKey.c_str(), L"DskLayer",
                                RRF_RT_REG_SZ, nullptr, startup, &bytes) &&
                       !_wcsicmp(startup, expected.c_str()));
    CheckDlgButton(dlg, 225, cfg.value("betaKeys", true));
    SetWindowText(ctrl(201), wide(cfg.value("betaMap", "123456789N")).c_str());
  }
  layout();
  SetFocus(ctrl(p == 4 ? 140 : p == 3 ? 202 : p == 1 ? 300 : 200));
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
      item(240, L"强制移除并迁移…", removal::allowed(cfg, keyAt(i)));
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
    if (removal::run(keyAt(i)))
      show(1);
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
    if (id == 217 && k == active)
      engine::wallpaper(k);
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
  if (id == 226) {
    W keys = windows::caption(ctrl(201));
    CharUpperBuff(keys.data(), keys.size());
    if (keys.size() != 10 ||
        keys.find_first_not_of(L"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-") !=
            W::npos) {
      warning(L"请输入十个字母、数字或 -。");
      return;
    }
    n["betaMap"] = utf(keys);
    n["betaMode"] = int(SendMessage(ctrl(202), CB_GETCURSEL, 0, 0));
    n["betaRemember"] = bool(IsDlgButtonChecked(dlg, 223));
    n["betaStartup"] = bool(IsDlgButtonChecked(dlg, 224));
    n["betaKeys"] = bool(IsDlgButtonChecked(dlg, 225));
    W entry = L"\"" + exe.wstring() + L"\"";
    if (n["betaStartup"] == true)
      require(!RegSetKeyValue(HKEY_CURRENT_USER, runKey.c_str(), L"DskLayer",
                              REG_SZ, entry.c_str(), (entry.size() + 1) * 2));
    else
      RegDeleteKeyValue(HKEY_CURRENT_USER, runKey.c_str(), L"DskLayer");
    engine::commit(n);
    registerKeys();
    windows::apply();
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
