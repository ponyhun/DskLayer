# DskLayer 2.0.0 Beta 1

**禁止商用 · Non-Commercial Use Only**

A single resident Win32 application for Windows 10 22H2 and Windows 11 x64. It changes the current user's Desktop known folder. Use a disposable local account first. Avoid OneDrive or policy-managed desktops. This unsigned build has not been tested on Windows.

Startup is tracked separately. Enable it again in DskLayer if desired.

Exit the previous release, disable its startup entry and back up your Desktop, public shortcuts, off-volume shelves and %LOCALAPPDATA%\DesktopManager. Install separately or run DskLayer.exe from the portable archive. Both versions share data. The migration prompt backs up top-level JSON only. Set wallpaper, window rules and hotkeys again if necessary.

Create a desktop, select it and switch. Check Explorer before writing files. Ctrl+Alt+I opens the icon filter. Ctrl+Alt+1 through 9 switch desktops. Mode A leaves windows alone, B minimizes windows assigned elsewhere, C prioritizes saved application paths. This is not a security boundary. Use the tray menu to exit. Restore converted public shortcuts before uninstalling.

After a crash, stop all instances. DskLayer.exe /recover attempts to restore the original directory, managed attributes and public shortcuts. Do not delete any directories. See BUILD.md and TESTS.md. The project license is undecided. Review rights before distribution.
