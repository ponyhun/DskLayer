#pragma once
#include <string>
#include <algorithm>
#include <set>
#include <cwctype>
inline std::wstring iconCase(std::wstring s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](wchar_t c) { return std::towlower(c); });
  return s;
}
inline bool isShortcut(const std::wstring &name, bool directory) {
  if (directory)
    return false;
  auto i = name.rfind(L'.');
  if (i == std::wstring::npos)
    return false;
  auto ext = iconCase(name.substr(i));
  return ext == L".lnk" || ext == L".url";
}
inline std::wstring projectionName(const std::wstring &name, bool directory,
                                   const std::set<std::wstring> &reserved) {
  if (isShortcut(name, directory))
    return name;
  auto out = name + L".lnk";
  for (int i = 1; reserved.count(iconCase(out)); ++i)
    out = name + L" (" + std::to_wstring(i) + L").lnk";
  return out;
}
inline bool newDesktop(bool initial, bool existing, bool original,
                       bool seeded) {
  return !initial && !existing && !original && !seeded;
}
