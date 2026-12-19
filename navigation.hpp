namespace ui {
HFONT body, title;
HBRUSH paper;
const COLORREF bg = RGB(244, 246, 249), ink = RGB(30, 38, 49);
int px(HWND h, int v) { return MulDiv(v, GetDpiForWindow(h), 96); }
HFONT font(HWND h, int size, int weight) {
  return CreateFontW(-px(h, size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0,
                     0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
}
void fonts() {
  HFONT old = body, oldTitle = title;
  body = font(dlg, 15, 400);
  title = font(dlg, 25, 600);
  for (HWND w = GetWindow(dlg, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT))
    SendMessage(w, WM_SETFONT, (WPARAM)(GetDlgCtrlID(w) == 155 ? title : body),
                TRUE);
  DeleteObject(old);
  DeleteObject(oldTitle);
}
void layout() {
  RECT r;
  GetClientRect(dlg, &r);
  int dpi = GetDpiForWindow(dlg), w = MulDiv(r.right, 96, dpi),
      h = MulDiv(r.bottom, 96, dpi);
  auto place = [](int id, int x, int y, int a, int b) {
    MoveWindow(GetDlgItem(dlg, id), px(dlg, x), px(dlg, y), px(dlg, a),
               px(dlg, b), TRUE);
  };
  place(150, 18, 31, 157, 30);
  for (int i = 0; i < 4; i++)
    place(151 + i, 14, 85 + i * 52, 145, 42);
  place(156, 20, h - 94, 140, 25);
  place(157, 20, h - 62, 145, 40);
  int x = 190, e = w - 24, a = e - x;
  place(155, x, 16, 170, 40);
  place(119, e - 290, 16, 135, 36);
  place(117, e - 145, 16, 145, 36);
  place(103, x, 60, a, 24);
  place(140, x, 88, a - 196, 34);
  place(142, e - 192, 88, 110, 34);
  place(141, e - 80, 88, 80, 34);
  place(105, x, 132, a, h - 310);
  GetClientRect(listbox, &r);
  int space = r.right - px(dlg, 20);
  ListView_SetColumnWidth(listbox, 0, space * 42 / 100);
  ListView_SetColumnWidth(listbox, 1, space - space * 42 / 100);
  auto row = [&](int y, initializer_list<pair<int, int>> items) {
    int pos = x;
    for (auto item : items) {
      int end = x + a * item.second / 100;
      place(item.first, pos, y, end - pos - (end == e ? 0 : 8), 34);
      pos = end;
    }
  };
  row(h - 168, {{106, 15}, {107, 31}, {108, 51}, {116, 74}, {109, 100}});
  row(h - 126, {{110, 33}, {111, 59}, {112, 80}, {115, 100}});
  place(114, x, h - 84, a - 150, 32);
  place(118, e - 140, h - 84, 140, 32);
  place(113, x, h - 44, a - 90, 42);
  place(IDCANCEL, e - 80, h - 43, 80, 32);
}
SIZE minimum(HWND h) {
  RECT r = {0, 0, px(h, 840), px(h, 526)};
  AdjustWindowRectExForDpi(&r, GetWindowLong(h, GWL_STYLE), FALSE,
                           GetWindowLong(h, GWL_EXSTYLE), GetDpiForWindow(h));
  return {r.right - r.left, r.bottom - r.top};
}
void sizeInitial() {
  paper = CreateSolidBrush(bg);
  fonts();
  RECT r;
  SystemParametersInfo(SPI_GETWORKAREA, 0, &r, 0);
  auto s = minimum(dlg);
  int w = max(s.cx, min<LONG>(r.right - r.left, px(dlg, 1030))),
      h = max(s.cy, min<LONG>(r.bottom - r.top, px(dlg, 708)));
  SetWindowPos(dlg, 0, (r.right + r.left - w) / 2,
               max(r.top, (r.bottom + r.top - h) / 2), w, h,
               SWP_NOZORDER | SWP_NOACTIVATE);
  layout();
}
void draw(HDC dc, RECT r, HWND button, bool selected, bool focus) {
  int saved = SaveDC(dc);
  FillRect(dc, &r, paper);
  SelectObject(dc, GetStockObject(NULL_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCBrushColor(dc, selected ? RGB(0, 108, 195) : RGB(255, 255, 255));
  int rad = px(button, 12);
  RoundRect(dc, 0, 0, r.right, r.bottom, rad, rad);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, selected ? RGB(255, 255, 255) : ink);
  auto f = font(button, 15, 400);
  SelectObject(dc, f);
  wchar_t name[64] = {};
  GetWindowText(button, name, 64);
  DrawText(dc, name, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
  if (focus) {
    InflateRect(&r, -4, -4);
    DrawFocusRect(dc, &r);
  }
  RestoreDC(dc, saved);
  DeleteObject(f);
}
}
