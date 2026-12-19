#include "migration_rules.hpp"
#include <cassert>
#include <iostream>
int main(){
 J cfg={{"original","original"},{"current","work"},{"betaDefault","base"},
 {"items",{{"original",1},{"base",2},{"work",3}}}};
 auto before=cfg;
 assert(migration::canMove(cfg,"work"));
 assert(!migration::canMove(cfg,"base")&&!migration::canMove(cfg,"original"));
 assert(!migration::canMove(cfg,"unknown"));
 migration::Names names;
 names.add(L"report.pdf");names.add(L"archive");names.add(L"TargetOnly.zip");
 J p;
 p["inherited"]["/work/report.pdf.lnk"]="/original/report.pdf";
 p["inherited"]["/work/archive.lnk"]="/original/archive";
 p["inherited"]["/work/archive (1).lnk"]="/original/archive";
 p["fromPublic"]["/work/browser.lnk"]="browser.lnk";
 names.excludeManaged(p);
 for(auto n:{L"REPORT.PDF",L"archive",L"report.pdf.lnk",L"archive.lnk",L"archive (1).lnk",L"Browser.LNK",L"targetonly.ZIP",L"desktop.ini",L"Thumbs.db"})assert(!names.eligible(n));
 for(auto n:{L"download.zip",L"report-new.pdf",L"archive (renamed).lnk",L"下载文件.mp3",L"Downloads"})assert(names.eligible(n));
 names.add(L"download.zip");
 assert(!names.eligible(L"download.zip")&&cfg==before);
 std::cout<<"PASS migration eligibility, inherited projections, public copies, destination conflicts, renamed and new files\n";
}
