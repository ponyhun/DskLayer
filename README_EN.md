# DskLayer 2.0.0 Beta 4

**禁止商用 · Non-Commercial Use Only**

A single resident Win32 application for Windows 10 22H2 and Windows 11 x64. It changes the current user's Desktop known folder. Use a disposable local account first. Avoid OneDrive or policy-managed desktops. This unsigned build has not been tested on Windows.

Startup is tracked separately. Enable it again in DskLayer if desired.

Exit the previous release, disable its startup entry and back up your Desktop, public shortcuts, off-volume shelves and %LOCALAPPDATA%\DesktopManager. Install separately or run DskLayer.exe from the portable archive. Both versions share data. The migration prompt backs up top-level JSON only. Set wallpaper, window rules and hotkeys again if necessary.

Click the plus card to create a desktop. Click its preview to switch or use the three-dot menu to manage it. Use the top-right buttons to page through cards. Check Explorer before writing files. Ctrl+Alt+I opens the icon filter. Ctrl+Alt+1 through 9 switch desktops. Mode A leaves windows alone, B minimizes windows assigned elsewhere, C prioritizes saved application paths. This is not a security boundary. Use the tray menu to exit. Restore converted public shortcuts before uninstalling.

After a crash, stop all instances. DskLayer.exe /recover attempts to restore the original directory, managed attributes and public shortcuts. Do not delete any directories. See BUILD.md and TESTS.md. The project license is undecided. Review rights before distribution.

The default, current and original desktops cannot be removed. Force removal moves live items to the default desktop. Review the list and restore matched Recycle Bin items or explicitly confirm permanent deletion. Unidentified items stay in the bin. Back up files first. BeforeForce-* contains metadata only. Partial operations do not roll back.
