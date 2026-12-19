set -eu
cp README.md README_EN.md BUILD.md RECOVERY.md TESTS.md LICENSE-json.txt release/
makensis -V2 setup.nsi
(cd release && zip -q -FS ../DskLayer-Portable-x64.zip *)
sha256sum DskLayer-Setup-x64.exe DskLayer-Portable-x64.zip > SHA256SUMS
