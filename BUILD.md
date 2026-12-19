# Build / 构建

Linux x86-64, Bash, GCC 12+, MinGW-w64 POSIX, NSIS 3 with amd64-unicode support, zip. The nlohmann/json headers are vendored. No previous EXE is used.

    sudo apt-get update
    sudo apt-get install g++ g++-mingw-w64-x86-64-posix binutils-mingw-w64-x86-64 nsis zip
    bash build.sh
    bash package.sh

build.sh 先运行四个本机测试，再编译资源与单个 Windows 主程序。package.sh 生成安装包和便携包。GitHub Actions 会上传构建产物，不会自动公开发布。

icons.cpp contains the message loop and icon operations. engine.hpp manages desktop transactions. pages.hpp and navigation.hpp implement the UI. windows.hpp handles window ownership. model.hpp validates desktop records.
