#!/usr/bin/env bash
# 打包实验三提交文件：实验3_学号_姓名.zip
# 用法：把 实验报告.pdf 放到本目录，然后 ./package.sh
set -euo pipefail
cd "$(dirname "$0")"

NAME="实验3_221098218_凌志豪"
ZIP="${NAME}.zip"

if [ ! -f "实验报告.pdf" ]; then
  echo "缺少 实验报告.pdf：请先把实验三报告放到仓库根目录（本目录）" >&2
  exit 1
fi
if [ ! -d "UML" ] || [ ! -d "code" ]; then
  echo "缺少 UML/ 或 code/ 目录" >&2
  exit 1
fi

rm -rf "${NAME}" "${ZIP}"
mkdir -p "${NAME}"
cp "实验报告.pdf" "${NAME}/"
cp -R "UML" "${NAME}/"
mkdir -p "${NAME}/code"
rsync -a --exclude 'build' --exclude '*.db' --exclude '.DS_Store' \
  "code/" "${NAME}/code/"

# macOS 自带的 zip 不写 UTF-8 文件名标志，Windows 上会乱码，改用 Python 打包。
python3 - "${NAME}" "${ZIP}" <<'PY'
import os
import sys
import zipfile

root, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
    for base, dirs, files in os.walk(root):
        dirs.sort()
        for name in sorted(files):
            full = os.path.join(base, name)
            archive.write(full, os.path.relpath(full, "."))
print("已生成", out)
PY

python3 - "${ZIP}" <<'PY'
import sys
import zipfile

with zipfile.ZipFile(sys.argv[1]) as archive:
    names = archive.namelist()
    bad = [n for n in names if not n.isascii()
           and not archive.getinfo(n).flag_bits & 0x800]
print("文件数", len(names), "| 非 ASCII 文件名 UTF-8 标志异常", len(bad))
PY
