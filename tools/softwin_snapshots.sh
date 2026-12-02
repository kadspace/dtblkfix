#!/bin/bash
mkdir -p "$2"
out="$(cd "$2" && pwd)"
cd "$1/tests" || exit 1
for scale in 1 1.25 1.5 2; do
  for skin in Original Dark Warm; do
    args=(--scale "$scale")
    [ "$skin" != Original ] && args+=(--skin "./dtblkfx/skins/$skin")
    ./dtblkfix_gui_snapshot . "$out/soft-$skin-$scale.png" "${args[@]}" > /dev/null || echo "FAILED $skin $scale"
  done
done
