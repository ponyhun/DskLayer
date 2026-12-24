# DskLayer 2.0.0 Beta 7

**禁止商用 · Non-Commercial Use Only**

A single resident Win32 application for Windows 10 22H2 and Windows 11 x64. It changes the current user's Desktop known folder. Use a disposable local account first. Avoid OneDrive or policy-managed desktops. This unsigned build has not been tested on Windows.

Startup is tracked separately. Enable it again in DskLayer if desired.

Exit the previous release, disable its startup entry and back up your Desktop, public shortcuts, off-volume shelves and %LOCALAPPDATA%\DesktopManager. Install separately or run DskLayer.exe from the portable archive. Both versions share data. The migration prompt backs up top-level JSON only. Set wallpaper, window rules and hotkeys again if necessary.

Click the plus card to create a desktop. Click its preview to switch or use the three-dot menu to manage it. Use the top-right buttons to page through cards. Check Explorer before writing files. Ctrl+Alt+I opens the icon filter. Ctrl+Alt+1 through 9 switch desktops. Choose a mode on the Windows page and apply it. The three modes leave windows alone, minimize windows assigned elsewhere, or prioritize saved application paths. In Settings, click any shortcut to record or disable it. Save before leaving the page. This is not a security boundary. Use the tray menu to exit. Restore converted public shortcuts before uninstalling.

After a crash, stop all instances. DskLayer.exe /recover attempts to restore the original directory, managed attributes and public shortcuts. Do not delete any directories. See BUILD.md and TESTS.md. The project license is undecided. Review rights before distribution.

Use the three-dot menu on a secondary desktop to move selected new or renamed items to the default desktop. Inherited icons and names already on the original or destination desktop are skipped. Folders move as a unit. Migration keeps the preset and leaves the Recycle Bin untouched. Back up important files first. Partial moves do not roll back.

Use each card's wallpaper picker to save a local image. Switching no longer saves transient Windows personalization changes. Re-select any pictures whose paths were already overwritten by an earlier build. Keep the original image files available.
