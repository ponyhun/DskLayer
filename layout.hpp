#pragma once
#include <nlohmann/json.hpp>
using J = nlohmann::json;
// Only overwrite coordinates of icons Explorer actually reports.
inline void mergePoints(J &target, const J &captured) {
  if (!captured.is_object())
    return;
  if (!target.is_object())
    target = J::object();
  for (auto &[key, v] : captured.items())
    if (v.is_array() && v.size() == 2 && v[0].is_number_integer() &&
        v[1].is_number_integer())
      target[key] = v;
}
inline void leaving(J &profile, const J &desk) {
  if (profile.contains("nextFlags") || profile.value("locked", false) ||
      !desk.contains("layout"))
    return;
  auto &layout = desk.at("layout");
  if (layout.is_object() && layout.contains("points"))
    mergePoints(profile["points"], layout.at("points"));
}
inline bool visible(const J &profile, const std::string &key) {
  return !profile.contains("hidden") || !profile.at("hidden").contains(key);
}

struct CopyOptions {
  bool wallpaper, layout, visibility;
};
using KeyMap = std::map<std::string, std::string>;
// Snapshot only settings selected for this operation. Never clone file
// identities.
inline J copySettings(const J &source, J target, const KeyMap &matches,
                      CopyOptions options, const J &wall, int flags) {
  J backup = J::object();
  auto remember = [&](const char *field) {
    backup[field] = target.contains(field) ? target.at(field) : J(nullptr);
  };
  if (options.wallpaper) {
    remember("nextWall");
    target["nextWall"] = wall;
  }
  if (options.layout) {
    for (auto field : {"points", "locked", "nextFlags"})
      remember(field);
    target["locked"] = source.value("locked", false);
    target["nextFlags"] = flags;
  }
  if (options.visibility)
    remember("hidden");
  for (auto &[from, to] : matches) {
    if (options.layout && source.contains("points") &&
        source.at("points").contains(from))
      target["points"][to] = source.at("points").at(from);
    if (options.visibility) {
      if (!visible(source, from))
        target["hidden"][to] = source.at("hidden").at(from);
      else if (target.contains("hidden"))
        target["hidden"].erase(to);
    }
  }
  target["copyBackup"] = backup;
  return target;
}
inline J undoCopy(J target) {
  J backup = target.at("copyBackup");
  for (auto &[key, value] : backup.items()) {
    if (value.is_null())
      target.erase(key);
    else
      target[key] = value;
  }
  target.erase("copyBackup");
  return target;
}
