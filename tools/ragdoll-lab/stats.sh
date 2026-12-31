#!/bin/bash
# stats.sh [push] [count]: many deaths in every scene, all scenes at once; prints how many look odd and why
cd "$(dirname "$0")/../.." || exit 1
bash tools/ragdoll-lab/sheet.sh x flat 2 0 1 > /dev/null
S="flat wall stairs slope ledge crate corner pile"
for s in $S; do (LAB_STATS=1 bash tools/ragdoll-lab/sheet.sh s_$s $s ${1:-2.5} 0 ${2:-200} > out/ragdoll-lab/s_$s.txt) & done; wait
for s in $S; do echo "$s: $(tail -2 out/ragdoll-lab/s_$s.txt | head -1); $(tail -1 out/ragdoll-lab/s_$s.txt)"
  grep -oE "joint gap|energy gained|still moving|leg up|part up|pelvis upright|inside a box|overlap|in the other body" out/ragdoll-lab/s_$s.txt | sort | uniq -c | tr '\n' ' '; echo; done
