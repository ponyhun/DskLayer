#pragma once
enum class IconMove { None, Park, Restore, Conflict, Missing, Replaced };
inline IconMove planIcon(bool show, bool onDesktop, bool inStorage,
                         bool identityOK) {
  if (onDesktop && inStorage)
    return IconMove::Conflict;
  if (!onDesktop && !inStorage)
    return IconMove::Missing;
  if (!identityOK)
    return IconMove::Replaced;
  if (show && inStorage)
    return IconMove::Restore;
  if (!show && onDesktop)
    return IconMove::Park;
  return IconMove::None;
}
