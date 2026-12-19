#pragma once
#include <filesystem>
namespace dmvol {
namespace fs = std::filesystem;
struct Paths {
  fs::path base, hidden, stage, retired;
  bool split;
};
inline Paths plan(const fs::path &data, const fs::path &desktop,
                  const std::string &id, bool split) {
  auto base = split ? desktop.parent_path() / ("DesktopManager-" + id)
                    : data / "Desktops" / id;
  return {base, base / "HiddenIcons", base / "Staging", base / "Retired",
          split};
}
#ifdef _WIN32
inline std::wstring volume(const fs::path &path) {
  wchar_t buf[32768];
  if (!GetVolumePathNameW(path.c_str(), buf, 32768))
    throw fs::filesystem_error(
        "GetVolumePathNameW", path,
        std::error_code(GetLastError(), std::system_category()));
  return buf;
}
inline Paths paths(const fs::path &data, const fs::path &desktop,
                   const std::string &id) {
  GUID guid{};
  if (id.size() != 38 ||
      FAILED(
          CLSIDFromString(std::wstring(id.begin(), id.end()).c_str(), &guid)))
    throw std::runtime_error("invalid desktop ID");
  auto mount = volume(desktop);
  bool split = _wcsicmp(volume(data).c_str(), mount.c_str()) != 0;
  if (split &&
      (desktop == desktop.root_path() ||
       _wcsicmp(volume(desktop.parent_path()).c_str(), mount.c_str()) != 0))
    throw fs::filesystem_error(
        "No same-volume sibling", desktop,
        std::make_error_code(std::errc::cross_device_link));
  return plan(data, desktop, id, split);
}
inline void validate(const fs::path &dir) {
  auto attr = GetFileAttributesW(dir.c_str());
  if (attr == INVALID_FILE_ATTRIBUTES)
    throw fs::filesystem_error(
        "GetFileAttributesW", dir,
        std::error_code(GetLastError(), std::system_category()));
  if (!(attr & FILE_ATTRIBUTE_DIRECTORY) ||
      (attr & FILE_ATTRIBUTE_REPARSE_POINT))
    throw fs::filesystem_error(
        "unsafe storage directory", dir,
        std::make_error_code(std::errc::not_a_directory));
}
inline void ensure(const Paths &paths, const fs::path &dir) {
  validate(paths.base.parent_path());
  fs::create_directory(paths.base);
  validate(paths.base);
  fs::create_directory(dir);
  validate(dir);
}
#endif
} // namespace dmvol
