#pragma once
#include "removal_rules.hpp"
#include "seed.hpp"
namespace migration {
inline bool canMove(const J &c, const std::string &id) {
  return c.at("items").contains(id) && id != c.at("original") &&
         id != removal::target(c);
}
struct Names {
  std::set<std::wstring> reserved;
  void add(const std::wstring &name) { reserved.insert(iconCase(name)); }
  bool eligible(const std::wstring &leaf) const {
    auto name = iconCase(leaf);
    return !name.empty() && name != L"desktop.ini" && name != L"thumbs.db" &&
           !reserved.count(name);
  }
  void excludeManaged(const J &p) {
    for (auto field : {"inherited", "fromPublic"}) {
      if (!p.contains(field))
        continue;
      for (auto &[key, value] : p.at(field).items())
        add(std::filesystem::u8path(key).filename().wstring());
    }
  }
};
} // namespace migration
