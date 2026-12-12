# Shaders from Britannia Relit

`occlusion.frag`, `blur.frag`, `lighting.frag`, `post.frag`, `frame.glsl` and
`trace.glsl`, and the SPIR-V headers `*.frag.spv.h`, are copied unchanged from
Britannia Relit (https://github.com/britannia-relit/britannia-relit), commit
`f2fdb21680d1b3383d1d5e1d78c749745df64479`, `imagewin/shaders/`.
Copyright (C) 2026 Britannia Relit, GPL-2.0-or-later (headers kept in each file).

Changed from there: nothing in the shaders. The `*.frag.msl.h` files are made
from the SPIR-V headers with `../spv_to_msl.py` (also theirs, GPL-2.0-or-later,
used without `--metallib`) and `spirv-cross` 1.4.363 (Homebrew):

    python3 ../spv_to_msl.py /opt/homebrew/bin/spirv-cross occlusion.frag.spv.h occlusion.frag.msl.h

glslang was not needed: their committed SPIR-V is used as it is. None of their
sounds (CC BY-NC) are taken.
