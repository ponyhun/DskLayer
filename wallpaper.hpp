#pragma once
#include "layout.hpp"
namespace walls {
inline J saved(const J &config, const std::string &id) {
  const auto &items = config.at("items");
  auto &desk = items.at(id);
  if (desk.contains("betaWallpaper"))
    return desk.at("betaWallpaper");
  return items.at(config.at("original").get<std::string>())
      .value("betaWallpaper", J(nullptr));
}
// Windows may assign a different device path after a reboot or dock change.
inline J mapped(const J &stored, const J &current) {
  auto &old = stored.at("screens");
  if (old.empty() || current.at("screens").empty())
    throw std::invalid_argument("no display");
  J result = stored;
  result["screens"] = current.at("screens");
  for (auto &[key, value] : result.at("screens").items())
    value = old.contains(key) ? old.at(key) : *old.begin();
  return result;
}
inline J departing(J config, const std::string &id, bool exiting) {
  // Never capture Windows' transient global image into the departing profile.
  config["current"] = id;
  if (!exiting)
    config["betaLast"] = id;
  return config;
}
} // namespace walls
