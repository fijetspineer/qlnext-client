// Our own letters. They are drawn here as outlines and handed to Windows as a TrueType font that only this program sees,
// so everything that can write text can write with them, at any size.
//
// Capitals and figures only: they are for the words that say where you are, and for numbers. What people type, such as
// names of servers and players, is written in another face that has every letter there is.
#pragma once
#include "core/fs.h"

// How a set of these letters is drawn: thickness of what stands and of what lies, how wide they are, how round the corners.
struct FaceStyle {
    const wchar_t* name;
    float up, level, wide, corner, inner, bend, gap;   // bend: 2 is a circle, more is squarer; gap: air on both sides
};
Bytes buildFace(const FaceStyle& s);
void loadFaces();   // once; from then on Windows knows them by name
std::vector<std::vector<Vec2>> faceOutline(char32_t c);   // of the wide ones, up is up, a capital is 700 high
float faceKern(char32_t a, char32_t b);   // pairs that stand closer together, in parts of the size
constexpr const wchar_t* kFaceWide = L"QN Wide";
constexpr const wchar_t* kFaceSlim = L"QN Slim";
