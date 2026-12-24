#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <exdisp.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <codecvt>
#include <map>
#include "layout.hpp"
#include "search.hpp"
__CRT_UUID_DECL(IShellFolderView, 0x37A378C0, 0xF82D, 0x11CE, 0xAE, 0x65, 0x08,
                0x00, 0x2B, 0x2E, 0x12, 0x62)
using namespace std;
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
using W = wstring;
using CT = wstring_convert<codecvt_utf8_utf16<wchar_t>>;
W wide(string s) { return CT().from_bytes(s); }
string utf(W s) { return CT().to_bytes(s); }
void require(bool ok) {
  if (!ok)
    throw runtime_error("operation failed");
}
void hr(HRESULT r) { require(SUCCEEDED(r)); }
W folder(const GUID &id) {
  PWSTR name = nullptr;
  hr(SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &name));
  W s = name;
  CoTaskMemFree(name);
  return s;
}
fs::path root, exe, profiles, settings;
J readConfig(fs::path file) {
  ifstream f(file);
  return J::parse(f);
}
J db = J::object(), cfg;
string active, displayed;
HWND dlg, listbox;
UINT restart, openMsg;
vector<string> rows;
iconsearch::Index catalog;
map<string, W> names;
void rememberChecks() {
  for (int i = 0; i < int(rows.size()); ++i)
    catalog.entries.at(rows[i]).checked =
        ListView_GetCheckState(listbox, i) != 0;
}
bool pending = false, busy = false, ending = false;
int attempts = 0;
void status(W s) { SetDlgItemText(dlg, 113, s.c_str()); }
void warning(W s) {
  MessageBox(dlg, s.c_str(), L"DskLayer · 图标管理", MB_ICONWARNING);
}
void writeDB() {
  auto tmp = profiles;
  tmp += ".tmp";
  ofstream f(tmp, ios::binary | ios::trunc);
  f << db.dump(2);
  f.close();
  require(bool(f));
  require(MoveFileEx(tmp.c_str(), profiles.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH));
}
J &profile(string id) {
  require(!id.empty());
  if (!db.contains(id))
    db[id] = J::object();
  return db.at(id);
}
J &desk() { return cfg.at("items").at(active); }
bool stable() {
  if (active.empty() || fs::exists(root / "pending.json"))
    return false;
  auto live = readConfig(settings);
  if (live.at("current") != active)
    return false;
  return !_wcsicmp(folder(FOLDERID_Desktop).c_str(),
                   wide(desk().at("path")).c_str());
}
bool managedLink(const J &, const string &);
struct Icon {
  shared_ptr<ITEMIDLIST> pid;
  W title;
  POINT pt;
  bool position;
};
struct View {
  ComPtr<IShellView> shell;
  ComPtr<IFolderView2> view;
  HWND window{};
  DWORD flags{};
  map<string, Icon> icons;
  View() {
    ComPtr<IShellWindows> all;
    hr(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL,
                        IID_PPV_ARGS(&all)));
    VARIANT loc = {}, empty = {};
    loc.vt = VT_I4;
    loc.lVal = CSIDL_DESKTOP;
    long dummy = 0;
    ComPtr<IDispatch> disp;
    hr(all->FindWindowSW(&loc, &empty, SWC_DESKTOP, &dummy, SWFO_NEEDDISPATCH,
                         &disp));
    require(disp.Get() != nullptr);
    ComPtr<IServiceProvider> sp;
    hr(disp.As(&sp));
    ComPtr<IShellBrowser> b;
    hr(sp->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&b)));
    hr(b->QueryActiveShellView(&shell));
    hr(shell.As(&view));
    hr(shell->GetWindow(&window));
    hr(view->GetCurrentFolderFlags(&flags));
    ComPtr<IShellFolder> dir;
    hr(view->GetFolder(IID_PPV_ARGS(&dir)));
    int count = 0;
    hr(view->ItemCount(SVGIO_ALLVIEW, &count));
    for (int i = 0; i < count; i++) {
      PITEMID_CHILD pid = nullptr;
      if (FAILED(view->Item(i, &pid)) || !pid)
        continue;
      Icon icon{};
      icon.pid.reset(pid, CoTaskMemFree);
      auto name = [&](SHGDNF mode) -> W {
        STRRET s;
        wchar_t buf[4096];
        if (SUCCEEDED(dir->GetDisplayNameOf(pid, mode, &s)) &&
            SUCCEEDED(StrRetToBuf(&s, pid, buf, 4096)))
          return buf;
        return L"";
      };
      W key = name(SHGDN_FORPARSING);
      if (key.empty())
        continue;
      icon.title = name(SHGDN_NORMAL);
      if (icon.title.empty())
        icon.title = key;
      icon.position = SUCCEEDED(view->GetItemPosition(pid, &icon.pt));
      icons.emplace(utf(key), icon);
    }
  }
  void capture(J &p) {
    J points = J::object();
    for (auto &[key, item] : icons)
      if (item.position && visible(p, key))
        points[key] = {item.pt.x, item.pt.y};
    mergePoints(p["points"], points);
  }
  int filter(const J &p) {
    int failed = 0;
    ComPtr<IShellFolderView> legacy;
    for (auto it = icons.rbegin(); it != icons.rend(); ++it) {
      if (visible(p, it->first) || managedLink(p, it->first))
        continue;
      UINT unused = 0;
      if (!legacy)
        view.As(&legacy);
      if (!legacy ||
          legacy->RemoveObject(it->second.pid.get(), &unused) != S_OK)
        failed++;
    }
    return failed;
  }
  int position(const J &p) {
    if ((flags & FWF_AUTOARRANGE) || !p.contains("points"))
      return 0;
    auto &saved = p.at("points");
    vector<PCUITEMID_CHILD> ids;
    vector<POINT> targets;
    int mismatches = 0;
    for (auto &[key, item] : icons) {
      if (!visible(p, key) || !saved.contains(key) || !item.position)
        continue;
      auto &xy = saved.at(key);
      POINT pt{xy.at(0).get<LONG>(), xy.at(1).get<LONG>()};
      // Keep valid coordinates exactly, even next to the taskbar or on negative
      // monitors.
      POINT screen = pt;
      ClientToScreen(window, &screen);
      if (!MonitorFromPoint(screen, MONITOR_DEFAULTTONULL))
        continue;
      ids.push_back(item.pid.get());
      targets.push_back(pt);
      if (pt.x != item.pt.x || pt.y != item.pt.y)
        ++mismatches;
    }
    if (mismatches)
      hr(view->SelectAndPositionItems((UINT)ids.size(), ids.data(),
                                      targets.data(), SVSI_POSITIONITEM));
    return mismatches;
  }
};
#include "attrs.hpp"
#include "shelf.hpp"
bool unsavedChecks() {
  rememberChecks();
  for (auto &[key, item] : catalog.entries)
    if (item.checked != visible(profile(active), key))
      return true;
  return false;
}
#include "copy.hpp"
#include "public_links.hpp"
#include "inherit.hpp"
#include "navigation.hpp"
void renderMatches() {
  if (active.empty())
    return;
  wchar_t text[513] = {};
  GetDlgItemText(dlg, 140, text, 513);
  auto selected = catalog.filter(text);
  auto &p = profile(active);
  SendMessage(listbox, WM_SETREDRAW, FALSE, 0);
  struct Redraw {
    ~Redraw() {
      SendMessage(listbox, WM_SETREDRAW, TRUE, 0);
      InvalidateRect(listbox, nullptr, TRUE);
    }
  } redraw;
  ListView_DeleteAllItems(listbox);
  rows.clear();
  for (auto &key : selected) {
    auto &title = names.at(key);
    LVITEM it = {};
    it.mask = LVIF_TEXT;
    it.pszText = title.data();
    it.iItem = int(rows.size());
    int index = ListView_InsertItem(listbox, &it);
    require(index == it.iItem);
    W path = wide(key);
    if (managedLink(p, key) || privateLink(key))
      path = L"独立存放  ·  " + path;
    else if (!directChild(key, desk()))
      path = L"公共或系统  ·  " + path;
    ListView_SetItemText(listbox, index, 1, path.data());
    ListView_SetCheckState(listbox, index, catalog.entries.at(key).checked);
    rows.push_back(key);
  }

  W count = to_wstring(rows.size()) + L" / " + to_wstring(names.size());
  SetDlgItemText(dlg, 142, count.c_str());
  bool filtered = !iconsearch::normalize(text).empty();
  SetDlgItemText(dlg, 106, filtered ? L"全选结果" : L"全选");
  SetDlgItemText(dlg, 107, filtered ? L"取消全选" : L"全不选");
  EnableWindow(GetDlgItem(dlg, 106), !rows.empty());
  EnableWindow(GetDlgItem(dlg, 107), !rows.empty());
}
void populate() {
  require(stable());
  View v;
  auto &p = profile(active);
  names.clear();
  for (auto &[key, icon] : v.icons)
    names[key] = icon.title;
  if (p.contains("hidden"))
    for (auto &[key, title] : p["hidden"].items())
      names[key] = wide(title);
  if (p.contains("inherited"))
    for (auto &[key, origin] : p["inherited"].items()) {
      if (!names.count(key) && directChild(key, desk()) &&
          fs::exists(wide(key)))
        names[key] = fs::path(wide(key)).stem().wstring();
    }
  if (p.contains("linkIds"))
    for (auto &[key, id] : p["linkIds"].items())
      if (!names.count(key) && privateLink(key) &&
          fs::exists(parkedPath(wide(key))))
        names[key] = fs::path(wide(key)).stem().wstring();
  catalog.entries.clear();
  for (auto &[key, title] : names) {
    W source;
    if (p.contains("inherited") && p["inherited"].contains(key))
      source = wide(p["inherited"].at(key));
    catalog.add(key, title, wide(key), source, visible(p, key));
  }
  if (displayed != active)
    SetDlgItemText(dlg, 140, L"");
  renderMatches();
  displayed = active;
  W heading =
      L"当前桌面  ·  " + wide(desk().at("name")) +
      (p.value("locked", false) ? L"    已锁定布局" : L"    自动记忆布局");
  SetDlgItemText(dlg, 103, heading.c_str());
  SetDlgItemText(dlg, 157, wide(desk().at("name")).c_str());
  CheckDlgButton(dlg, 114,
                 p.value("compat", false) ? BST_CHECKED : BST_UNCHECKED);
  EnableWindow(GetDlgItem(dlg, 118),
               active != cfg.at("original") || p.contains("fromPublic"));
  EnableWindow(GetDlgItem(dlg, 117), active != cfg.at("original"));
  EnableWindow(GetDlgItem(dlg, 115), active == cfg.at("original"));
  EnableWindow(GetDlgItem(dlg, 112), p.value("locked", false));
  status(
      (v.flags & FWF_AUTOARRANGE)
          ? L"已开启自动排列。请在桌面右键 → "
            L"查看中取消自动排列，才能恢复自定义坐标。"
          : L"独立存放的快捷方式无需兼容隐藏。公共或系统图标由 Windows 管理。");
}
void schedule() {
  attempts = 0;
  pending = true;
  SetTimer(dlg, 1, 400, nullptr);
}
void runPass() {
  if (!stable())
    return;
  auto &p = profile(active);
  View v;
  try {
    applyQueued(v);
  } catch (...) {
    if (attempts == 3)
      warning(L"部分复制设置应用失败，请检查壁纸文件或显示器连接。下次切回将重"
              L"试。");
  }
  if (!stable())
    return;
  v.filter(p);
  if (attempts == 2 && p.value("compat", false)) {
    View fresh;
    fallback(fresh, p);
  }
  int moved = v.position(p);
  if (attempts == 3) {
    pending = false;
    View finalView;
    int shared = 0, personal = 0;
    W first;
    for (auto &[key, item] : finalView.icons) {
      if (visible(p, key))
        continue;
      if (managedLink(p, key)) {
        if (shelfError.empty())
          shelfError =
              L"已保存设置，但桌面仍有快捷方式显示。请按 F5 刷新或检查存放区。";
        continue;
      }
      if (first.empty())
        first = item.title;
      if (directChild(key, desk()))
        ++personal;
      else
        ++shared;
    }
    if (!shelfError.empty())
      status(shelfError);
    else if (shared || personal) {
      status(L"仍可见：" + first + L" 等 " + to_wstring(shared + personal) +
             L" 项。公共或系统 " + to_wstring(shared) + L" 项，个人 " +
             to_wstring(personal) + L" 项。" +
             (personal ? L"个人文件可尝试兼容隐藏。"
                       : L"公共和系统图标受 Windows 限制。"));
    } else if (v.flags & FWF_AUTOARRANGE)
      status(L"已处理显示设置。自动排列开启时，Windows 决定图标位置。");
    else
      status(moved ? L"已再次校正位置。若仍有偏移，请检查自动排列、网格对齐和屏"
                     L"幕缩放。"
                   : L"已完成显示和布局检查。");
  }
}
void action(int cmd) {
  if (cmd == 141) {
    rememberChecks();
    SetDlgItemText(dlg, 140, L"");
    renderMatches();
    SetFocus(GetDlgItem(dlg, 140));
    return;
  }
  if (cmd == IDCANCEL) {
    ShowWindow(dlg, SW_HIDE);
    return;
  }
  if (cmd == 114 || cmd == 105)
    return;
  if (cmd == 108) {
    populate();
    return;
  }
  require(stable() && displayed == active);
  if (cmd == 119) {
    if (unsavedChecks()) {
      warning(L"请先应用当前显示设置，或刷新列表后再管理公共图标。");
      return;
    }
    common::Panel panel;
    require(DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(130), dlg,
                           common::Panel::proc, (LPARAM)&panel) != -1);
    if (stable()) {
      hr(View().shell->Refresh());
      syncShelf();
      schedule();
      populate();
    }
    return;
  }
  if (cmd == 118) {
    auto path = safeShelf();
    if ((INT_PTR)ShellExecute(dlg, L"open", path.c_str(), nullptr, nullptr,
                              SW_SHOW) <= 32)
      warning(L"无法打开存放区，请检查路径：" + path.wstring());
    return;
  }
  if (cmd == 117) {
    offerOriginal();
    syncShelf();
    schedule();
    populate();
    return;
  }
  if (cmd == 116) {
    copyDialog();
    return;
  }
  if (cmd == 106 || cmd == 107) {
    catalog.select(rows, cmd == 106);
    for (int i = 0; i < (int)rows.size(); ++i)
      ListView_SetCheckState(listbox, i, cmd == 106);
    return;
  }
  View view;
  auto &p = profile(active);
  J old = p;
  if (cmd == 109) {
    if (!p.value("locked", false))
      view.capture(p);
    rememberChecks();
    J hide = p.value("hidden", J::object());
    for (auto &[key, item] : catalog.entries) {
      if (item.checked)
        hide.erase(key);
      else
        hide[key] = utf(names.at(key));
    }
    bool needsCompat = false;
    for (auto &[key, title] : hide.items()) {
      if (!privateLink(key)) {
        if (directChild(key, desk()))
          needsCompat = true;
        continue;
      }
      if (managedLink(p, key))
        continue;
      FileRef f(wide(key));
      if (f.valid())
        p["linkIds"][key] = f.identity();
      else
        needsCompat = true;
    }
    bool compat = IsDlgButtonChecked(dlg, 114) == BST_CHECKED;
    if (compat && needsCompat &&
        MessageBox(
            dlg,
            L"如果 Explorer "
            L"无法隐藏未勾选的项目，将对未勾选的个人桌面文件临时设置隐藏属性。"
            L"其他程序和同步服务也可能看到变化。公共项目、目录、链接到其他文件"
            L"的重解析点均跳过。重新勾选或退出时尝试还原。继续？",
            L"确认兼容隐藏",
            MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) != IDYES) {
      p = old;
      return;
    }
    if (!stable()) {
      p = old;
      throw runtime_error("desktop changed");
    }
    p["compat"] = compat;
    J approved = J::object();
    if (compat)
      for (auto &[key, title] : hide.items()) {
        if (managedLink(p, key) || !directChild(key, desk()))
          continue;
        FileRef file(wide(key));
        if (file.valid() &&
            (!(file.info.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) ||
             (p.contains("marked") && p["marked"].contains(key) &&
              p["marked"][key] == file.identity())))
          approved[key] = file.identity();
      }
    p["approved"] = approved;
    p["hidden"] = hide;
  } else if (cmd == 115) {
    require(cfg.at("original") == active);
    if (view.flags & FWF_AUTOARRANGE) {
      warning(L"请先关闭自动排列图标。");
      return;
    }
    auto first = readConfig(root / "original.json");
    const auto &points = first.at("items").at(active).at("layout").at("points");
    require(points.is_object() && !points.empty());
    if (MessageBox(
            dlg,
            L"按第一次运行 DskLayer "
            L"时记录的位置恢复同名图标并锁定？后来添加的图标会保留当前坐标。",
            L"恢复首次布局", MB_YESNO | MB_DEFBUTTON2) != IDYES)
      return;
    view.capture(p);
    mergePoints(p["points"], points);
    p["locked"] = true;
  } else if (cmd == 110) {
    if (view.flags & FWF_AUTOARRANGE) {
      warning(L"请先在桌面右键 → 查看中取消自动排列图标。");
      return;
    }
    view.capture(p);
    p["locked"] = true;
  } else if (cmd == 112) {
    p["locked"] = false;
    view.capture(p);
  } else if (cmd == 111) {
    if (!p.contains("points")) {
      warning(L"此桌面还没有保存过布局。");
      return;
    }
  } else
    return;
  try {
    writeDB();
  } catch (...) {
    p = old;
    throw;
  }
  if (cmd == 109) {
    if (!restoreAttributes(cfg, false))
      warning(L"部分文件已移动、更名或无法访问，请检查隐藏属性。");
    syncShelf();
    bool reshow = false;
    if (old.contains("hidden"))
      for (auto &[key, value] : old["hidden"].items())
        if (visible(p, key))
          reshow = true;
    if (reshow || (!p.value("compat", false) && old.value("compat", false)))
      hr(view.shell->Refresh());
  }
  if (cmd == 110 || cmd == 112)
    populate();
  else {
    if (cmd == 115)
      populate();
    schedule();
    status(L"正在等待资源管理器刷新并核对图标…");
  }
}
W runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
void reload() {
  if (!fs::exists(settings) || fs::exists(root / "pending.json"))
    return;
  J next = readConfig(settings);
  string id = next.at("current");
  if (!next.at("items").contains(id))
    return;
  if (_wcsicmp(folder(FOLDERID_Desktop).c_str(),
               wide(next.at("items").at(id).at("path")).c_str()))
    return;
  bool changed = active != id;
  if (changed) {
    if (!active.empty() && next["items"].contains(active)) {
      auto &old = profile(active);
      if (!pending || !old.contains("points"))
        leaving(old, next["items"][active]);
    }
    auto &target = profile(id);
    if (!target.contains("points"))
      leaving(target, next["items"][id]);
    if (active.empty() && id != next["original"]) {
      string orig = next["original"];
      leaving(profile(orig), next["items"][orig]);
    }
    writeDB();
  }
  vector<string> created;
  for (auto &[key, d] : next.at("items").items()) {
    if (newDesktop(cfg.empty(), !cfg.empty() && cfg.at("items").contains(key),
                   key == next.at("original"),
                   db.contains(key) && db.at(key).value("seeded", false)))
      created.push_back(key);
  }
  cfg = move(next);
  active = id;

  for (auto &key : created) {
    try {
      common::additional(key);
      auto result = importOriginal(key);
      if (result.failed)
        warning(L"部分原桌面图标不可用。请在目标桌面的图标管理中点击“补齐原桌面"
                L"图标”重试。");
    } catch (...) {
      warning(L"未能补齐全部图标。请检查桌面目录，然后在目标桌面的图标管理中点"
              L"击“补齐原桌面图标”。");
    }
  }
  if (changed) {
    restoreAttributes(cfg, false);
    syncShelf();
    schedule();
  }
}
#include "engine.hpp"
#include "cards.hpp"
#include "removal.hpp"
#include "shortcut_editor.hpp"
#include "pages.hpp"
UINT shellEvent = 0;
INT_PTR CALLBACK dialog(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_INITDIALOG) {
    dlg = h;
    listbox = GetDlgItem(dlg, 105);
    SendDlgItemMessage(h, 140, EM_SETLIMITTEXT, 512, 0);
    SendDlgItemMessage(h, 140, EM_SETCUEBANNER, TRUE,
                       (LPARAM)L"搜索图标名称、文件名或扩展名");
    SendMessage(
        h, WM_SETICON, ICON_BIG,
        (LPARAM)LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(101)));
    ListView_SetExtendedListViewStyle(listbox, LVS_EX_CHECKBOXES |
                                                   LVS_EX_FULLROWSELECT |
                                                   LVS_EX_DOUBLEBUFFER);
    RECT r;
    GetClientRect(listbox, &r);
    for (int i = 0; i < 2; ++i) {
      LVCOLUMN c = {};
      c.mask = LVCF_WIDTH | LVCF_TEXT;
      c.pszText = const_cast<wchar_t *>(i ? L"文件路径或系统标识"
                                          : L"显示  /  图标名称");
      c.cx =
          (r.right - GetSystemMetrics(SM_CXVSCROLL) - 6) * (i ? 56 : 44) / 100;
      ListView_InsertColumn(listbox, i, &c);
    }
    ui::sizeInitial();
    return TRUE;
  }
  if (msg == WM_GETMINMAXINFO) {
    auto s = ui::minimum(h);
    ((MINMAXINFO *)lp)->ptMinTrackSize = {s.cx, s.cy};
    return TRUE;
  }
  if (msg == WM_SIZE && ui::body && wp != SIZE_MINIMIZED) {
    ui::layout();
    pages::layout();
    return TRUE;
  }
  if (msg == WM_DPICHANGED && ui::body) {
    RECT r = *(RECT *)lp;
    ui::fonts();
    SetWindowPos(h, 0, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOACTIVATE | SWP_NOZORDER);
    ui::layout();
    pages::layout();
    return TRUE;
  }
  if (msg == WM_DRAWITEM && wp >= 300 && wp <= 313) {
    pages::drawCard(*(DRAWITEMSTRUCT *)lp);
    return TRUE;
  }
  if (msg == WM_DRAWITEM && wp >= 151 && wp <= 154) {
    auto d = (DRAWITEMSTRUCT *)lp;
    ui::draw(d->hDC, d->rcItem, d->hwndItem, wp == 150 + pages::page,
             d->itemState & ODS_FOCUS);
    return TRUE;
  }
  if ((msg == WM_CTLCOLORDLG || msg == WM_CTLCOLORSTATIC) && ui::paper) {
    SetBkColor((HDC)wp, ui::bg);
    SetTextColor((HDC)wp, ui::ink);
    return (INT_PTR)ui::paper;
  }
  if (msg == WM_SYSCOMMAND && (wp & 0xfff0) == SC_MINIMIZE) {
    ShowWindow(h, SW_HIDE);
    return TRUE;
  }
  if (msg == WM_CLOSE) {
    ShowWindow(h, SW_HIDE);
    return TRUE;
  }
  if (ending)
    return FALSE;
  if (msg == WM_APP + 11) {
    if (!busy && !pending && !active.empty() && db.contains(active) &&
        !db.at(active).value("hidden", J::object()).empty())
      SetTimer(dlg, 4, 450, nullptr);
    return TRUE;
  }
  if (busy) {
    if (msg == WM_TIMER)
      SetTimer(h, wp, 200, nullptr);
    return FALSE;
  }
  busy = true;
  try {
    if (msg == WM_COMMAND && LOWORD(wp) == 140 && HIWORD(wp) == EN_CHANGE) {
      if (!active.empty() && active == displayed) {
        rememberChecks();
        renderMatches();
      }
    } else if (msg == WM_COMMAND && HIWORD(wp) == BN_CLICKED) {
      int id = LOWORD(wp);
      pages::command(id);
    } else if (msg == WM_COMMAND && LOWORD(wp) == 430 &&
               HIWORD(wp) == CBN_SELCHANGE)
      pages::modeHint();
    else if (msg == WM_APP + 90) {
      if (lp == WM_LBUTTONUP)
        pages::raise(1);
      else if (lp == WM_RBUTTONUP)
        pages::menu();
    } else if (msg == openMsg)
      pages::raise(wp ? 1 : 4);
    else if (msg == WM_HOTKEY)
      pages::hot(wp);
    else if (msg == restart) {
      pages::notify();
      SetTimer(dlg, 40, 2100, nullptr);
      syncShelf();
      schedule();
    } else if (msg == WM_TIMER) {
      KillTimer(h, wp);
      if (wp == 39) {
        auto target =
            cfg.value("betaDefault",
                      cfg.value("default", cfg.at("original").get<string>()));
        if (cfg.value("betaRemember", true))
          target = cfg.value("betaLast", target);
        if (cfg.at("items").contains(target) && active == cfg.at("original"))
          pages::switchTo(target);
        SetTimer(dlg, 40, 2100, nullptr);
      } else if (wp == 40) {
        if (!profile(active).contains("nextWall"))
          engine::wallpaper(active);
      } else if (wp == 1) {
        ++attempts;
        if (attempts < 3)
          SetTimer(h, 1, attempts == 1 ? 450 : 800, nullptr);
        else
          pending = false;
        runPass();
      } else if (wp == 2)
        reload();
      else if (wp == 4 && !pending && stable()) {
        View view;
        view.filter(profile(active));
      }
    }
  } catch (...) {
    if (msg == WM_APP + 90 || msg == WM_HOTKEY)
      warning(L"操作未完成，请核对桌面路径和配置。");
    status(
        L"桌面正在刷新或 Explorer 无法访问。请等待切换完成，再点击刷新列表。");
    if (msg == WM_COMMAND)
      warning(
          L"无法完成操作。请检查 Explorer、配置权限和当前桌面，再刷新列表。");
  }
  busy = false;
  return FALSE;
}
void CALLBACK events(HWINEVENTHOOK, DWORD, HWND h, LONG object, LONG, DWORD,
                     DWORD) {
  if (h && object == OBJID_CLIENT) {
    wchar_t cls[80];
    if (GetClassName(h, cls, 80) && !wcscmp(cls, L"SysListView32")) {
      HWND parent = GetParent(h);
      if (parent && GetClassName(parent, cls, 80) &&
          !wcscmp(cls, L"SHELLDLL_DefView"))
        PostMessage(dlg, WM_APP + 11, 0, 0);
    }
  }
}
void onExit() {
  ending = true;
  if (cfg.empty() || !fs::exists(settings) || fs::exists(root / "pending.json"))
    return;
  auto last = readConfig(settings);
  if (!restoreAttributes(last, true))
    warning(L"部分文件已移动或无法访问，请检查其隐藏属性。");
  string orig = last.at("original");
  if (_wcsicmp(folder(FOLDERID_Desktop).c_str(),
               wide(last.at("items").at(orig).at("path")).c_str()))
    return;
  if (!pending && !profile(active).value("locked", false))
    try {
      View().capture(profile(active));
    } catch (...) {
    }
  writeDB();
  auto &p = profile(orig);
  if (!p.value("hidden", J::object()).empty())
    hr(View().shell->Refresh());
  if (p.contains("points")) {
    Sleep(320);
    View().position(p);
    Sleep(460);
    View().position(p);
  }
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
  try {
    hr(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    wchar_t path[4096];
    GetModuleFileName(nullptr, path, 4096);
    exe = path;
    if (W(args).rfind(L"/public-", 0) == 0)
      return common::elevated();
    bool uninstall = W(args) == L"/uninstall-check";
    bool recover = uninstall || W(args) == L"/recover",
         open = W(args) == L"/icons";
    openMsg = RegisterWindowMessage(L"DesktopManager.ShowIcons.v2");
    restart = RegisterWindowMessage(L"TaskbarCreated");
    // Share the legacy mutex and data paths to prevent concurrent desktop
    // changes.
    HANDLE lock = CreateMutex(nullptr, TRUE, L"Local\\DesktopManager.Icons.v2");
    require(lock);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
      if (recover)
        return 2;
      HWND h = FindWindow(L"#32770",
                          L"DskLayer  |  禁止商用 · Non-Commercial Use Only");
      if (h)
        PostMessage(h, openMsg, !open, 0);
      else
        warning(L"请先退出正在运行的旧版。");
      return 0;
    }

    root = fs::path(folder(FOLDERID_LocalAppData)) / "DesktopManager";
    fs::create_directories(root);
    settings = root / "settings.json";
    profiles = root / "icon-profiles.json";
    if (fs::exists(profiles)) {
      db = readConfig(profiles);
      require(db.is_object());
    }
    common::load();
    if (!engine::init(recover))
      return 0;
    if (recover) {
      if (uninstall)
        return restoreAttributes(cfg, true) ? 0 : 3;
      if (!common::jobs.empty()) {
        cfg = readConfig(settings);
        vector<W> names;
        for (auto &[name, j] : common::jobs.items())
          names.push_back(wide(name));
        common::transfer(nullptr, names, true);
        if (!common::jobs.empty())
          return 4;
      }
      return restoreAttributes(cfg, true) ? 0 : 3;
    }
    if (fs::exists(settings)) {
      cfg = readConfig(settings);
      restoreAttributes(cfg, true);
      if (!common::jobs.empty())
        common::resume();
    }
    INITCOMMONCONTROLSEX cc = {sizeof(cc),
                               ICC_LISTVIEW_CLASSES | ICC_HOTKEY_CLASS};
    InitCommonControlsEx(&cc);
    require(CreateDialog(instance, MAKEINTRESOURCE(102), nullptr, dialog) !=
            nullptr);
    busy = true;
    pages::setup();
    reload();
    require(!active.empty());
    engine::wallpaper(active, true);
    pages::notify();
    pages::registerKeys();
    SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_CREATE, nullptr, events,
                    0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    pages::raise(open ? 4 : 1);
    busy = false;
    SetTimer(dlg, 39, 2600, nullptr);
    MSG m;
    while (GetMessage(&m, nullptr, 0, 0) > 0) {
      if (pages::page == 4 && m.message == WM_KEYDOWN && IsWindowVisible(dlg) &&
          IsChild(dlg, m.hwnd)) {
        auto search = GetDlgItem(dlg, 140);
        if (m.wParam == 'F' && (GetKeyState(VK_CONTROL) & 0x8000)) {
          SetFocus(search);
          SendMessage(search, EM_SETSEL, 0, -1);
          continue;
        }
        if (m.wParam == VK_ESCAPE && GetWindowTextLength(search) > 0) {
          SetWindowText(search, L"");
          SetFocus(search);
          continue;
        }
        if (m.wParam == VK_RETURN && m.hwnd == search) {
          if (!rows.empty())
            SetFocus(listbox);
          continue;
        }
      }
      if (!IsDialogMessage(dlg, &m)) {
        TranslateMessage(&m);
        DispatchMessage(&m);
      }
    }
    onExit();
    return 0;
  } catch (...) {
    warning(L"启动或恢复失败。请先正常退出旧版，核对桌面路径与配置，并参考 "
            L"RECOVERY.md。");
    return 1;
  }
}
