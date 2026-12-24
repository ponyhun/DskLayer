set -e
mkdir -p release
g++ -std=c++17 -I. test_wallpaper.cpp -o test-wallpaper
./test-wallpaper
g++ -std=c++17 -I. test_migration.cpp -o test-migration
./test-migration
g++ -std=c++17 -I. test_keys.cpp -o test-keys
./test-keys
g++ -std=c++17 -I. test_model.cpp -o test-model
./test-model
g++ -std=c++17 test_volume.cpp -o test-volume
./test-volume
g++ -std=c++17 -I. test.cpp -o test-layout
./test-layout
x86_64-w64-mingw32-windres --codepage=65001 app.rc app.o
x86_64-w64-mingw32-g++-posix -DUNICODE -D_UNICODE -I. -std=c++17 -Os -static -municode -mwindows -s icons.cpp app.o -o release/DskLayer.exe -lshell32 -lole32 -loleaut32 -luuid -lshlwapi -lcomctl32 -lbcrypt -lgdi32 -lcomdlg32 -lwindowscodecs
