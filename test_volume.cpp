#include "volume.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
namespace fs = std::filesystem;
long device(const fs::path &path) {
  struct stat st{};
  assert(stat(path.c_str(), &st) == 0);
  return st.st_dev;
}
int main(int argc, char **argv) {
  auto simulated = dmvol::plan("C:/Users/Test/AppData/Local/DesktopManager",
                               "E:/Desktop", "{sample}", true);
  assert(simulated.hidden ==
         fs::path("E:/DesktopManager-{sample}/HiddenIcons"));
  auto standard =
      dmvol::plan("C:/data", "C:/Users/Test/Desktop", "{sample}", false);
  assert(standard.hidden == fs::path("C:/data/Desktops/{sample}/HiddenIcons"));
  if (argc == 1) {
    std::cout << "PASS C:/data and E:/Desktop path planning\n";
    return 0;
  }
  fs::path a = argv[1], b = argv[2];
  assert(argc == 3 && device(a) != device(b));
  auto desk = b / "Desktop", backup = a / "public.lnk";
  fs::create_directory(desk);
  auto plan = dmvol::plan(a, desk, "{sample}", true);
  for (auto &d : {plan.stage, plan.hidden, plan.retired}) {
    fs::create_directories(d);
    assert(device(d) == device(desk));
  }
  std::ofstream(backup) << "public-original";
  auto tmp = plan.stage / "new.tmp", item = desk / "暴雪战网.lnk",
       hidden = plan.hidden / item.filename(),
       archived = plan.retired / "done.retired";
  assert(rename(backup.c_str(), item.c_str()) == -1 && errno == EXDEV);
  assert(fs::copy_file(backup, tmp));
  auto move = [](auto src, auto dst) {
    return renameat2(AT_FDCWD, src.c_str(), AT_FDCWD, dst.c_str(),
                     RENAME_NOREPLACE) == 0;
  };
  assert(move(tmp, item));
  assert(move(item, hidden));
  std::ofstream(item) << "conflict";
  assert(!move(hidden, item));
  assert(move(item, desk / "other.lnk"));
  assert(move(hidden, item));
  assert(move(item, archived));
  std::string a1, b1, c1;
  std::ifstream(backup) >> a1;
  std::ifstream(archived) >> b1;
  std::ifstream(desk / "other.lnk") >> c1;
  assert(a1 == "public-original" && b1 == a1 && c1 == "conflict");
  std::cout << "PASS real two-device EXDEV, copy, park, conflict, restore, "
               "archive and original contents\n";
}
