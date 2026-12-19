Unicode true
Target amd64-unicode
RequestExecutionLevel user
Name "DskLayer"
Icon "DesktopSpaces.ico"
UninstallIcon "DesktopSpaces.ico"
OutFile "DskLayer-Setup-x64.exe"
InstallDir "$LOCALAPPDATA\Programs\DskLayer"
SetCompressor /SOLID lzma
LoadLanguageFile "${NSISDIR}\Contrib\Language files\SimpChinese.nlf"
!define Key "Software\Microsoft\Windows\CurrentVersion\Uninstall\DskLayer"
InstallDirRegKey HKCU "${Key}" "InstallLocation"
DirText "请选择当前用户可写的独立安装文件夹。安装后双击目录中的 Uninstall.exe 即可卸载。"
Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
Section
 FindWindow $0 "DM9162"
 StrCmp $0 0 +2
 Abort "请先从托盘退出 DesktopManager 再安装。"
 FindWindow $0 "#32770" "DesktopManager 2.0 Beta"
 StrCmp $0 0 +2
 Abort "请先退出 Beta。"
 IfFileExists "$INSTDIR\DesktopManagerCore.exe" 0 +2
 Abort "请为 DskLayer 选择独立安装目录。"
 FindWindow $0 "#32770" "DskLayer  |  禁止商用 · Non-Commercial Use Only"
 StrCmp $0 0 +2
 Abort "请先退出 DskLayer。"
 IfFileExists "$INSTDIR\DesktopManager.exe" 0 +2
 Abort "请选择独立目录，保留旧版 DesktopManager。"
 SetOutPath "$INSTDIR"
 File "release\*.*"
 ClearErrors
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 IfErrors 0 +2
 Abort "无法创建卸载程序，请检查安装目录权限。"
 CreateShortCut "$SMPROGRAMS\DskLayer.lnk" "$INSTDIR\DskLayer.exe" "" "$INSTDIR\DskLayer.exe" 0
 CreateShortCut "$SMPROGRAMS\DskLayer - 图标管理.lnk" "$INSTDIR\DskLayer.exe" "/icons" "$INSTDIR\DskLayer.exe" 0
 WriteRegStr HKCU "${Key}" "DisplayName" "DskLayer"
 WriteRegStr HKCU "${Key}" "DisplayIcon" '"$INSTDIR\DskLayer.exe",0'
 WriteRegStr HKCU "${Key}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${Key}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd
Section Uninstall
 ClearErrors
 ExecWait '"$INSTDIR\DskLayer.exe" /uninstall-check' $0
 IfErrors failed
 StrCmp $0 0 ok
 failed:
 MessageBox MB_OK "请先从托盘退出 DskLayer，并按 RECOVERY.md 恢复原始桌面。卸载已中止。"
 Abort
 ok:
 DeleteRegKey HKCU "${Key}"
 ReadRegStr $1 HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DskLayer"
 StrCmp $1 '"$INSTDIR\DskLayer.exe"' 0 +2
 DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "DskLayer"
 Delete "$SMPROGRAMS\DskLayer.lnk"
 Delete "$SMPROGRAMS\DskLayer - 图标管理.lnk"

 Delete "$INSTDIR\DskLayer.exe"
 Delete "$INSTDIR\README.md"
 Delete "$INSTDIR\BUILD.md"
 Delete "$INSTDIR\RECOVERY.md"
 Delete "$INSTDIR\TESTS.md"
 Delete "$INSTDIR\LICENSE-json.txt"
 Delete "$INSTDIR\README_EN.md"
 Delete "$INSTDIR\Uninstall.exe"
 RMDir "$INSTDIR"
SectionEnd
