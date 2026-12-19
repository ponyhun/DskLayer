namespace windows {
struct Entry {
  DWORD pid;
  string desk;
  bool minimized;
};
map<HWND, Entry> tracked;
vector<HWND> shown;
W caption(HWND h) {
  wchar_t t[512] = {};
  GetWindowText(h, t, 512);
  return t;
}
W path(HWND h) {
  DWORD pid;
  GetWindowThreadProcessId(h, &pid);
  auto p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!p)
    return {};
  wchar_t name[4096];
  DWORD size = 4096;
  bool ok = QueryFullProcessImageName(p, 0, name, &size);
  CloseHandle(p);
  return ok ? name : L"";
}
BOOL CALLBACK collect(HWND h, LPARAM) {
  DWORD pid;
  GetWindowThreadProcessId(h, &pid);
  if (pid == GetCurrentProcessId() || !IsWindowVisible(h) ||
      GetWindow(h, GW_OWNER) || h == GetShellWindow() ||
      (GetWindowLong(h, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) ||
      !(GetWindowLong(h, GWL_STYLE) & WS_MINIMIZEBOX))
    return TRUE;
  try {
    if (caption(h).empty())
      return TRUE;
    shown.push_back(h);
    if (!tracked.count(h) || tracked[h].pid != pid)
      tracked[h] = {pid, active, false};
  } catch (...) {
    return FALSE;
  }
  return TRUE;
}
void scan() {
  shown.clear();
  EnumWindows(collect, 0);
}
void apply(bool exit = false) {
  scan();
  int mode = exit ? 0 : cfg.value("betaMode", 0);
  for (auto h : shown) {
    auto &e = tracked.at(h);
    string target = e.desk;
    if (mode == 2) {
      auto key = utf(path(h));
      if (cfg.contains("betaRules"))
        target = cfg.at("betaRules").value(key, target);
    }
    if (!mode || target.empty() || target == active ||
        !cfg.at("items").contains(target)) {
      if (e.minimized && IsIconic(h))
        ShowWindowAsync(h, SW_RESTORE);
      e.minimized = false;
    } else if (!IsIconic(h)) {
      ShowWindowAsync(h, SW_MINIMIZE);
      e.minimized = true;
    }
  }
}
} // namespace windows
