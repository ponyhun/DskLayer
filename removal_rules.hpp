#pragma once
#include "layout.hpp"
#include <filesystem>
namespace removal {
inline std::string target(const J &c) {
  auto orig = c.at("original").get<std::string>();
  auto dest = c.value("betaDefault", c.value("default", orig));
  return !c.at("items").contains(dest) ? orig : dest;
}
inline bool allowed(const J &c, const std::string &id) {
  return c.at("items").contains(id) && id != target(c) &&
         id != c.at("original") && id != c.at("current");
}
inline bool inside(std::filesystem::path parent, std::filesystem::path child) {
  parent = parent.lexically_normal();
  child = child.lexically_normal();
  auto it = child.begin();
  for (auto &p : parent) {
    if (it == child.end())
      return false;
#ifdef _WIN32
    if (_wcsicmp(p.c_str(), it->c_str()))
      return false;
#else
    if (p != *it)
      return false;
#endif
    ++it;
  }
  return true;
}
inline bool obsolete(bool missing, bool parentOK, bool valid, bool same) {
  return (missing && parentOK) || (valid && !same);
}
} // namespace removal
