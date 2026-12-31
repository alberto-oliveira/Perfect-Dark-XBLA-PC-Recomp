#!/bin/bash
# sheet.sh <name> <scene> [push] [first] [rows] [turn]: builds the lab and draws out/ragdoll-lab/<name>.png
cd "$(dirname "$0")/../.." || exit 1
O=out/ragdoll-lab
[ $O/lab.exe -nt src/pd_ragdoll_physics.h ] && [ $O/lab.exe -nt tools/ragdoll-lab/lab.cpp ] ||
  clang++ -std=c++20 -O2 -D_CRT_SECURE_NO_WARNINGS -o $O/lab.exe tools/ragdoll-lab/lab.cpp || exit 1
N=$1; shift
$O/lab.exe $O/mesh.txt $O/starts.txt $O/$N.ppm "$@" && python -c "from PIL import Image; Image.open('$O/$N.ppm').save('$O/$N.png')"; rm -f $O/$N.ppm
