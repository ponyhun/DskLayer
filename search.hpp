#pragma once
#include <string>
#include <vector>
#include <map>
#include <cwctype>
namespace iconsearch {
using Text = std::wstring;
inline Text lower(Text s) {
  for (auto &c : s)
    c = std::towlower(c);
  return s;
}
inline Text leaf(Text s) {
  auto sep = s.find_last_of(L"/\\");
  if (sep != Text::npos)
    s.erase(0, sep + 1);
  return s;
}
inline Text normalize(Text s) {
  auto begin = s.find_first_not_of(L" \t\r\n");
  if (begin == Text::npos)
    return {};
  s = lower(s.substr(begin, s.find_last_not_of(L" \t\r\n") - begin + 1));
  if (s.rfind(L"*.", 0) == 0)
    s.erase(0, 1);
  return s;
}
struct Entry {
  Text label, path, source;
  bool checked;
  bool matches(const Text &q) const {
    if (q.empty())
      return true;
    if (q.front() == L'.' && q.size() > 1) {
      auto ends = [&](const Text &s) {
        return s.size() >= q.size() &&
               s.compare(s.size() - q.size(), q.size(), q) == 0;
      };
      Text effective = source.empty() ? path : source;
      if (endsWithLink(effective))
        effective.resize(effective.size() - 4);
      return ends(path) || ends(effective) || ends(label);
    }
    return label.find(q) != Text::npos || path.find(q) != Text::npos ||
           source.find(q) != Text::npos;
  }
  static bool endsWithLink(const Text &s) {
    if (s.size() < 4)
      return false;
    auto ext = s.substr(s.size() - 4);
    return ext == L".lnk" || ext == L".url";
  }
};
struct Index {
  std::map<std::string, Entry> entries;
  void add(const std::string &id, Text title, Text path, Text source,
           bool checked) {
    entries[id] = {lower(title), lower(leaf(path)), lower(leaf(source)),
                   checked};
  }
  std::vector<std::string> filter(Text text) const {
    auto q = normalize(text);
    std::vector<std::string> result;
    for (auto &[id, entry] : entries)
      if (entry.matches(q))
        result.push_back(id);
    return result;
  }
  void select(const std::vector<std::string> &ids, bool checked) {
    for (auto &id : ids)
      entries.at(id).checked = checked;
  }
};
} // namespace iconsearch
