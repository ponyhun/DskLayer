# 恢复与回退

正常退出使用托盘右键菜单。崩溃后先保留全部文件，关闭所有实例。确认需要恢复公共快捷方式后，从 Beta 目录在 PowerShell 运行

    Start-Process .\DskLayer.exe -ArgumentList '/recover' -Wait -PassThru

检查 ExitCode 为 0 并核对桌面。该命令可能要求管理员确认，亦会尝试恢复已转换的公共快捷方式。卸载检查不执行公共转换。若要移除 Beta，先在图标管理中恢复公共图标，关闭自启，恢复并退出，再运行 Uninstall.exe。

若提示旧版事务未结束，请使用旧版恢复。不要删除 pending.json、session.json 或 beta-switch.json。若路径仍不正确，先看 %LOCALAPPDATA%\DesktopManager\original.json 中 original 对应条目的 path。确认备份和路径无误后，在资源管理器用户桌面属性的位置页恢复原路径，拒绝移动文件，必要时注销后登录。不同目录中可能有同名文件，切勿直接覆盖。

回退时先核对文件和转换记录。BeforeBeta-* 只有初始 JSON，若此后有文件移动，直接替换 JSON 可能破坏对应关系。优先在独立测试账户验证。
