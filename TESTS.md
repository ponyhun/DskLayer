# Windows acceptance checklist / Windows 待验证

- Fresh local account, portable and installed builds, one tray entry, four pages, resizing at 100/150/200%, Explorer restart.
- Use dummy documents with identical names. Switch both ways, verify paths, contents, layout, search, filtered selection and copy. Test default and last desktop.
- Check static wallpaper and minimized windows in modes A/B/C. Check hotkey conflicts, login startup and exit.
- 在隔离账户测试跨盘、公共快捷方式授权取消及恢复、异常退出后 /recover、旧数据迁移和卸载。核对备份、原始路径和全部文件内容。
- Test unavailable target directories and externally changed desktop paths. Unknown paths must never be overwritten.

Beta 4 Windows 手动验证（仅用测试账户和可丢弃的文件）
- 轮流切换四页，确认只有当前页蓝色。切换默认标记，检查移除菜单随之更新。
- 在测试预设中隐藏文件，再移入回收站，切回默认桌面并重启。确认可切换并保留回收站内容。
- 用不同内容的同名文件、跨盘目录和无关回收站项目验证取消、选择性迁移和跳过同名项。核对文件名、隐藏属性及内容。不能读取原位置的项目必须保留。
- 模拟文件被占用或传输取消。确认配置保留并核对已完成的部分。

Beta 5 Windows 验收
- 切换三种窗口模式，应用后验证最小化、恢复、规则优先级及重启后的模式。
- 从旧版加载自定义数字键和禁用项。录入组合键，验证取消、重复提示、外部占用、禁用单项和重启持久化。
- 关闭总开关后保存，确认方向键、图标管理、新建及指定桌面的快捷键均不响应。恢复默认后重新开启并保存。

Beta 6 Windows 验收
- 在桌面 2 下载两个测试文件，另放入一个与原桌面同名的文件。打开迁移清单，应仅有新增的两项。取消一项并迁移，确认预设及未勾选项保留。
- 将同名文件改名后重新打开清单，应出现改名项。核对普通移除仍独立可用。再次迁移不得重复生成文件。

Beta 7 Windows 验收
- 给两个桌面分别设置 A、B 两张本地静态图片。从桌面 2 直接关机，重新登录启动程序后等待 5 秒，分别核对卡片缩略图、实际壁纸以及切换回来后的图片。
- 分别开启和关闭记忆上次桌面，验证默认桌面、正常退出、注销、重启 Explorer 和外接显示器变更。
- 复制壁纸后切换至目标再重启。移走原图后确认保留原配置，恢复文件后重新切换。
