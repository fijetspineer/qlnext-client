// The name of the program and its sign, drawn from their outlines at exactly the size they are shown at, so every edge is sharp.
#pragma once
#include "render/material.h"

Image drawLogo(int height);   // of its capitals, in pixels; the stroke of the Q reaches a sixth further down
Image drawIcon(int size);   // the Q on an orange tile
bool saveIcon(const std::string& path);   // a Windows icon in every usual size
