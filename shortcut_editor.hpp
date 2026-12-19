#include "shortcuts.hpp"
namespace pages {
shortcuts::Keys draft{};
W keyAction(int i) {
  if (i < 9)
    return L"桌面 " + to_wstring(i + 1);
  return i == 9    ? L"新建桌面"
         : i == 10 ? L"上一个桌面"
         : i == 11 ? L"下一个桌面"
                   : L"图标管理";
}
W keyText(int code) {
  if (!code)
    return L"已禁用";
  W label;
  if (code & 512)
    label += L"Ctrl + ";
  if (code & 1024)
    label += L"Alt + ";
  if (code & 256)
    label += L"Shift + ";
  int key = code & 255;
  if (key == VK_LEFT)
    return label + L"←";
  if (key == VK_RIGHT)
    return label + L"→";
  wchar_t buf[80] = {};
  auto scan = MapVirtualKey(key, MAPVK_VK_TO_VSC_EX);
  GetKeyNameText(((scan & 255) << 16) | ((scan >> 8) ? 1 << 24 : 0), buf, 80);
  return label + (*buf ? W(buf) : L"VK " + to_wstring(key));
}
void releaseKeys() {
  for (int i = 0; i < 13; ++i)
    UnregisterHotKey(dlg, i == 12 ? 1 : 20 + i);
}
W installKeys(const J &data) {
  releaseKeys();
  if (!data.value("betaKeys", true))
    return {};
  auto keys = shortcuts::load(data);
  W failed;
  for (int i = 0; i < 13; ++i) {
    int c = keys[i];
    if (!c)
      continue;
    UINT mods = MOD_NOREPEAT;
    if (c & 256)
      mods |= MOD_SHIFT;
    if (c & 512)
      mods |= MOD_CONTROL;
    if (c & 1024)
      mods |= MOD_ALT;
    if (!shortcuts::valid(c) ||
        !RegisterHotKey(dlg, i == 12 ? 1 : 20 + i, mods, c & 255))
      failed += L"\n" + keyAction(i) + L"    " + keyText(c);
  }
  return failed;
}
void registerKeys() {
  auto failed = installKeys(cfg);
  if (!failed.empty())
    warning(L"以下快捷键不可用，请在软件设置中更换。" + failed);
}
void displayKeys() {
  bool enabled = IsDlgButtonChecked(dlg, 225) == BST_CHECKED;
  for (int i = 0; i < 13; ++i) {
    W s = keyText(draft[i]);
    if (i < 9)
      s = keyAction(i) + L"    " + s;
    SetDlgItemText(dlg, 400 + i, s.c_str());
    EnableWindow(GetDlgItem(dlg, 400 + i), enabled);
  }
  EnableWindow(GetDlgItem(dlg, 420), enabled);
}
INT_PTR CALLBACK editKey(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_INITDIALOG) {
    SetWindowLongPtr(h, DWLP_USER, l);
    SetWindowText(h, (L"修改快捷键 · " + keyAction(l)).c_str());
    int c = draft[l];
    if ((c & 255) >= VK_PRIOR && (c & 255) <= VK_DOWN)
      c |= HOTKEYF_EXT << 8;
    SendDlgItemMessage(h, 181, HKM_SETHOTKEY, c, 0);
    return TRUE;
  }
  if (m == WM_CLOSE) {
    EndDialog(h, -1);
    return TRUE;
  }
  if (m != WM_COMMAND)
    return FALSE;
  int cmd = LOWORD(w);
  if (cmd == IDCANCEL) {
    EndDialog(h, -1);
    return TRUE;
  }
  if (cmd == 182) {
    EndDialog(h, 0);
    return TRUE;
  }
  if (cmd != IDOK)
    return FALSE;
  int c = SendDlgItemMessage(h, 181, HKM_GETHOTKEY, 0, 0) & 0x7ff;
  if (!c || !shortcuts::valid(c)) {
    MessageBox(h, L"请使用 Ctrl 或 Alt 组合键。F12 为系统保留键。", L"DskLayer",
               MB_ICONWARNING);
    return TRUE;
  }
  EndDialog(h, c);
  return TRUE;
}
void captureKey(int slot) {
  releaseKeys();
  auto result = DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(180),
                               dlg, editKey, slot);
  installKeys(cfg);
  if (result < 0)
    return;
  draft[slot] = int(result);
  displayKeys();
  int other = shortcuts::duplicate(draft, slot);
  SetDlgItemText(
      dlg, 203,
      other < 0
          ? L"更改尚未保存。"
          : (L"与「" + keyAction(other) + L"」重复，请在保存前调整。").c_str());
}
} // namespace pages
