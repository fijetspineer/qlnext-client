// Texture rework: every map texture is rebuilt at load from the user's own files.
//  - 2x edge-directed upscale with halo-free sharpening
//  - surface relief (normals) and gloss derived from the artwork
//  - gamma-correct mip chains with alpha coverage kept, so distant detail neither darkens nor shimmers
#pragma once
#include "render/material.h"

struct MipChain { int w = 0, h = 0; std::vector<Bytes> levels; };   // RGBA8

Image upscale2x(const Image& in, bool wrap);
Image deriveSurface(const Image& albedo);   // rg = tangent-space normal, b = gloss
MipChain buildMips(const Image& in, bool wrap, bool colour, bool alphaTested);
