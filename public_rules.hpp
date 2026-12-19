#pragma once
#include "seed.hpp"
inline bool safePublicName(const std::wstring &name) {
  if (name.empty() || name.size() > 220 || !isShortcut(name, false) ||
      name.find_first_of(L"\\/:*?\"<>|") != std::wstring::npos)
    return false;
  for (auto c : name)
    if (c < 32)
      return false;
  auto stem = iconCase(name.substr(0, name.find(L'.')));
  while (!stem.empty() && stem.back() == L' ')
    stem.pop_back();
  if (stem.empty() || stem == L"con" || stem == L"nul" || stem == L"aux" ||
      stem == L"prn" || stem == L"conin$" || stem == L"conout$")
    return false;
  if (stem.size() == 4 &&
      (stem.substr(0, 3) == L"com" || stem.substr(0, 3) == L"lpt"))
    return false;
  return true;
}
enum class CommonState { Public, Stored, Conflict, Missing };
inline CommonState commonState(bool here, bool stored) {
  return here ? (stored ? CommonState::Conflict : CommonState::Public)
              : (stored ? CommonState::Stored : CommonState::Missing);
}
enum class CleanupAction { Keep, Archive, Stop };
inline CleanupAction cleanupAction(CommonState state, bool originalVerified,
                                   bool sameId, bool sameHash) {
  if (state != CommonState::Public || !originalVerified)
    return CleanupAction::Stop;
  if (!sameId || !sameHash)
    return CleanupAction::Keep;
  return CleanupAction::Archive;
}
template <class Occupied>
std::wstring choosePublicCopy(const std::wstring &name, Occupied occupied) {
  if (!safePublicName(name))
    return {};
  if (!occupied(name))
    return name;
  auto split = name.rfind(L'.');
  for (int i = 1; i <= 999; ++i) {
    auto candidate = name.substr(0, split) + L" (独立" +
                     (i == 1 ? std::wstring() : L" " + std::to_wstring(i)) +
                     L")" + name.substr(split);
    if (!safePublicName(candidate))
      return {};
    if (!occupied(candidate))
      return candidate;
  }
  return {};
}
