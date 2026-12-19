#include <wincodec.h>
namespace pages {
struct Card {
  W label;
  bool current = false, create = false;
  int width = 0, height = 0;
  vector<DWORD> pixels;
  void load(const W &path) {
    if (path.empty())
      return;
    ComPtr<IWICImagingFactory> factory;
    hr(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                        IID_PPV_ARGS(&factory)));
    ComPtr<IWICBitmapDecoder> decoder;
    hr(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                          WICDecodeMetadataCacheOnDemand,
                                          &decoder));
    ComPtr<IWICBitmapFrameDecode> frame;
    hr(decoder->GetFrame(0, &frame));
    UINT w, h;
    hr(frame->GetSize(&w, &h));
    require(w && h);
    double scale = min(1., 1024. / max(w, h));
    width = max(1, int(w * scale));
    height = max(1, int(h * scale));
    ComPtr<IWICBitmapScaler> scaler;
    hr(factory->CreateBitmapScaler(&scaler));
    hr(scaler->Initialize(frame.Get(), width, height,
                          WICBitmapInterpolationModeLinear));
    ComPtr<IWICFormatConverter> conv;
    hr(factory->CreateFormatConverter(&conv));
    hr(conv->Initialize(scaler.Get(), GUID_WICPixelFormat32bppBGR,
                        WICBitmapDitherTypeNone, nullptr, 0,
                        WICBitmapPaletteTypeCustom));
    vector<DWORD> data(width * height);
    hr(conv->CopyPixels(nullptr, width * 4, data.size() * 4,
                        (BYTE *)data.data()));
    pixels.swap(data);
  }
};
Card tiles[4];
int startCard = 0;
W screenFile(const J &wall) {
  if (wall.contains("screens"))
    for (auto &file : wall.at("screens"))
      if (file.is_string() && file != "")
        return wide(file);
  return {};
}
void prepareCards(int start) {
  startCard = start;
  auto &order = cfg.at("order");
  W fallback;
  try {
    fallback = screenFile(StaticWall().capture());
  } catch (...) {
  }
  for (int j = 0; j < 4; ++j) {
    int i = start + j;
    auto &c = tiles[j];
    c = Card{};
    if (i > int(order.size()))
      continue;
    int id = 300 + 3 * j;
    c.create = i == int(order.size());
    if (c.create)
      c.label = L"＋  新建桌面";
    else {
      string key = order.at(i);
      auto &d = cfg.at("items").at(key);
      c.current = key == active;
      c.label =
          (i < 10 ? L"0" : L"") + to_wstring(i) + L"   " + wide(d.at("name"));
      if (key ==
          cfg.value("betaDefault",
                    cfg.value("default", cfg.at("original").get<string>())))
        c.label += L"   · 默认";
      try {
        W path = d.contains("betaWallpaper") ? screenFile(d.at("betaWallpaper"))
                                             : L"";
        if (path.empty() || c.current && !fallback.empty())
          path = fallback;
        c.load(path);
      } catch (...) {
      }
      SetDlgItemText(dlg, id + 1, c.current ? L"正在使用" : L"切换");
    }
    SetDlgItemText(dlg, id, c.label.c_str());
  }
  int total = order.size() / 4 + 1;
  W caption = to_wstring(start / 4 + 1) + L" / " + to_wstring(total);
  SetDlgItemText(dlg, 314, caption.c_str());
  EnableWindow(GetDlgItem(dlg, 312), start > 0);
  EnableWindow(GetDlgItem(dlg, 313), start + 4 <= int(order.size()));
}
void drawCard(DRAWITEMSTRUCT &d) {
  int n = d.CtlID - 300;
  bool focus = d.itemState & ODS_FOCUS;
  if (n >= 12 || n % 3 || tiles[n / 3].create) {
    ui::draw(d.hDC, d.rcItem, d.hwndItem,
             (n < 12 && n % 3 == 1 && tiles[n / 3].current) ||
                 (d.itemState & ODS_SELECTED),
             focus);
    return;
  }
  auto &c = tiles[n / 3];
  auto dc = d.hDC;
  int saved = SaveDC(dc);
  RECT r = d.rcItem;
  int w = r.right, h = r.bottom - ui::px(dlg, 34), rad = ui::px(dlg, 12);
  FillRect(dc, &r, ui::paper);
  SelectObject(dc, GetStockObject(NULL_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCBrushColor(dc, c.current ? RGB(0, 108, 195) : RGB(255, 255, 255));
  RoundRect(dc, 0, 0, w, h, rad, rad);
  int pad = ui::px(dlg, 3), a = w - pad * 2, b = h - pad * 2;
  if (a > 0 && b > 0) {
    auto clip = CreateRoundRectRgn(pad, pad, w - pad, h - pad, rad, rad);
    ExtSelectClipRgn(dc, clip, RGN_AND);
    DeleteObject(clip);
    if (!c.pixels.empty()) {
      BITMAPINFO bi = {};
      auto &info = bi.bmiHeader;
      info.biSize = sizeof(info);
      info.biWidth = c.width;
      info.biHeight = -c.height;
      info.biPlanes = 1;
      info.biBitCount = 32;
      double ratio = max(double(a) / c.width, double(b) / c.height);
      int tw = int(c.width * ratio + .5), th = int(c.height * ratio + .5);
      SetStretchBltMode(dc, HALFTONE);
      SetBrushOrgEx(dc, 0, 0, nullptr);
      StretchDIBits(dc, (w - tw) / 2, (h - th) / 2, tw, th, 0, 0, c.width,
                    c.height, c.pixels.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
    } else {
      for (int y = 0; y < b; y++) {
        SetDCBrushColor(
            dc, RGB(35 + 55 * y / b, 96 + 68 * y / b, 153 + 50 * y / b));
        RECT strip = {pad, pad + y, w - pad, pad + y + 1};
        FillRect(dc, &strip, (HBRUSH)GetStockObject(DC_BRUSH));
      }
    }
  }
  RestoreDC(dc, saved);
  saved = SaveDC(dc);
  r.top = h;
  SelectObject(dc, ui::body);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, ui::ink);
  DrawText(dc, c.label.c_str(), -1, &r,
           DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
  if (focus)
    DrawFocusRect(dc, &r);
  RestoreDC(dc, saved);
}
INT_PTR CALLBACK nameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_INITDIALOG) {
    auto text = (W *)l;
    SetWindowLongPtr(h, DWLP_USER, l);
    SetWindowText(h, text->empty() ? L"新建桌面" : L"重命名桌面");
    SendDlgItemMessage(h, 161, EM_SETLIMITTEXT, 100, 0);
    SetDlgItemText(h, 161, text->c_str());
    SendDlgItemMessage(h, 161, EM_SETSEL, 0, -1);
    return TRUE;
  }
  if (m == WM_COMMAND && LOWORD(w) == IDOK) {
    wchar_t t[101] = {};
    GetDlgItemText(h, 161, t, 101);
    if (!*t || wcsspn(t, L" \t") == wcslen(t)) {
      SetFocus(GetDlgItem(h, 161));
      return TRUE;
    }
    *(W *)GetWindowLongPtr(h, DWLP_USER) = t;
    EndDialog(h, IDOK);
    return TRUE;
  }
  if (m == WM_CLOSE || (m == WM_COMMAND && LOWORD(w) == IDCANCEL)) {
    EndDialog(h, IDCANCEL);
    return TRUE;
  }
  return FALSE;
}
bool editName(W &text) {
  return DialogBoxParam(GetModuleHandle(nullptr), MAKEINTRESOURCE(160), dlg,
                        nameProc, (LPARAM)&text) == IDOK;
}
} // namespace pages
