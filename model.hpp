#include "removal_rules.hpp"
#pragma once
#include "layout.hpp"
#include <set>
#include <algorithm>
inline void validateModel(const J &c) {
  std::set<std::string> ids;
  auto &items = c.at("items");
  if (!items.is_object() || !c.at("order").is_array())
    throw std::invalid_argument("desktop structure");
  for (auto &k : c.at("order")) {
    auto id = k.get<std::string>();
    auto &d = items.at(id);
    if (!ids.insert(id).second || d.at("name").get<std::string>().empty() ||
        d.at("path").get<std::string>().empty())
      throw std::invalid_argument("desktop record");
  }
  if (ids.size() != items.size() || !ids.count(c.at("original")) ||
      !ids.count(c.at("current")))
    throw std::invalid_argument("desktop references");
}
inline J removeDesk(J c, std::string id) {
  validateModel(c);
  if (!removal::allowed(c, id))
    throw std::invalid_argument("protected desktop");
  c["items"].erase(id);
  auto &order = c["order"];
  order.erase(std::find(order.begin(), order.end(), id));
  for (auto k : {"default", "last", "betaDefault", "betaLast"})
    if (c.contains(k) && c[k] == id)
      c[k] = c["original"];
  if (c.contains("betaRules") && c.at("betaRules").is_object()) {
    auto &rules = c["betaRules"];
    for (auto it = rules.begin(); it != rules.end();) {
      if (it.value() == id)
        it = rules.erase(it);
      else
        ++it;
    }
  }
  validateModel(c);
  return c;
}
inline int cycle(int index, int step, int count) {
  return (index + step + count) % count;
}
