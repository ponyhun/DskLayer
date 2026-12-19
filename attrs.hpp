#include "removal_rules.hpp"
// Only alter the hidden bit on a user-approved private desktop child.
// An open handle binds the update to a particular file; never follow reparse
// points.
struct FileRef {
  DWORD openError = 0;
  HANDLE handle = INVALID_HANDLE_VALUE;
  BY_HANDLE_FILE_INFORMATION info{};
  FileRef(W path, bool rename = false) {
    handle = CreateFile(
        path.c_str(),
        FILE_READ_ATTRIBUTES | (rename ? DELETE : FILE_WRITE_ATTRIBUTES),
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
      openError = GetLastError();
    if (handle != INVALID_HANDLE_VALUE &&
        !GetFileInformationByHandle(handle, &info)) {
      CloseHandle(handle);
      handle = INVALID_HANDLE_VALUE;
    }
  }
  ~FileRef() {
    if (handle != INVALID_HANDLE_VALUE)
      CloseHandle(handle);
  }
  bool valid() const {
    return handle != INVALID_HANDLE_VALUE && info.nNumberOfLinks == 1 &&
           !(info.dwFileAttributes &
             (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM |
              FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_DIRECTORY));
  }
  J identity() const {
    return J::array({info.dwVolumeSerialNumber, info.nFileIndexHigh,
                     info.nFileIndexLow, info.ftCreationTime.dwHighDateTime,
                     info.ftCreationTime.dwLowDateTime});
  }
  bool setHidden(bool hide) {
    FILE_BASIC_INFO b{};
    if (!GetFileInformationByHandleEx(handle, FileBasicInfo, &b, sizeof(b)))
      return false;
    auto mask =
        b.FileAttributes & ~(FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_NORMAL);
    FILE_BASIC_INFO change = {};
    change.FileAttributes = mask | (hide ? FILE_ATTRIBUTE_HIDDEN : 0);
    if (!change.FileAttributes)
      change.FileAttributes = FILE_ATTRIBUTE_NORMAL;
    return SetFileInformationByHandle(handle, FileBasicInfo, &change,
                                      sizeof(change));
  }
};
bool directChild(const string &key, const J &d) {
  fs::path path = wide(key);
  if (!path.is_absolute() || path.filename().wstring().find(L':') != W::npos)
    return false;
  return !_wcsicmp(path.parent_path().c_str(), wide(d.at("path")).c_str());
}
bool restoreAttributes(const J &config, bool all, const string &only = {}) {
  bool changed = false, ok = true;
  for (auto &[id, p] : db.items()) {
    if (!only.empty() && only != id)
      continue;
    if (!p.contains("marked") || p["marked"].empty())
      continue;
    J marked = p.at("marked");
    for (auto &[key, identity] : marked.items()) {
      if (!all && id == active && !visible(p, key) &&
          p.value("compat", false) && !managedLink(p, key))
        continue;
      if (!config.at("items").contains(id) ||
          !directChild(key, config.at("items").at(id))) {
        ok = false;
        continue;
      }
      W path = wide(key);
      FileRef f(path);
      bool missing = f.openError == ERROR_FILE_NOT_FOUND;
      DWORD parent =
          missing ? GetFileAttributes(fs::path(path).parent_path().c_str())
                  : INVALID_FILE_ATTRIBUTES;
      if (removal::obsolete(missing,
                            parent != INVALID_FILE_ATTRIBUTES &&
                                (parent & FILE_ATTRIBUTE_DIRECTORY),
                            f.valid(), f.identity() == identity)) {
        p["detachedMarks"][key] = identity;
        p["marked"].erase(key);
        changed = true;
        continue;
      }
      if (!f.valid() || f.identity() != identity) {
        ok = false;
        continue;
      }
      if ((f.info.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) &&
          !f.setHidden(false)) {
        ok = false;
        continue;
      }
      p["marked"].erase(key);
      changed = true;
      SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATHW, path.c_str(), nullptr);
    }
  }
  if (changed)
    writeDB();
  return ok;
}
void fallback(View &view, J &p) {
  if (!p.value("compat", false) || !stable())
    return;
  W dir = wide(desk().at("path"));
  if (GetDriveType(fs::path(dir).root_path().c_str()) != DRIVE_FIXED ||
      GetFileAttributes(dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
    return;
  for (auto &[key, item] : view.icons) {
    if (managedLink(p, key) || visible(p, key) || !directChild(key, desk()) ||
        !p.contains("approved") || !p["approved"].contains(key))
      continue;
    W path = wide(key);
    FileRef f(path);
    if (!f.valid() || (f.info.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) ||
        f.identity() != p["approved"][key])
      continue;
    p["marked"][key] = f.identity();
    writeDB();
    if (!f.setHidden(true)) {
      p["marked"].erase(key);
      writeDB();
      continue;
    }
    SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATHW, path.c_str(), nullptr);
  }
}
