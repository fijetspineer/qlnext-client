// What there is to choose from: skies, materials for the map and materials for players. The numbers are what the settings
// store, so they stay the same forever; the order is the one in the menu.
#pragma once
#include <cstddef>

struct StyleName { int id; const char *name, *about; };
enum { SKY_MAP = 0, SKY_COLOUR = 1, SKY_DUSK = 6, SKY_STUDIO = 14, SKY_PICTURE = 15, SKY_SIDES = 16 };

inline constexpr StyleName kSkies[] = {
    {SKY_MAP, "Map Default", "The sky the map was made with."},
    {SKY_COLOUR, "Solid Colour", "One flat colour. The calmest choice."},
    {SKY_STUDIO, "Studio", "Your sky colour, softly lit like the backdrop of a photo studio."},
    {2, "Clear Day", "Blue sky and white clouds over the sea."},
    {3, "Golden Hour", "A low sun behind warm clouds, glittering on the water."},
    {4, "Storm", "Heavy clouds with light breaking in at the horizon."},
    {5, "Above the Clouds", "You fight high over a sea of clouds."},
    {SKY_DUSK, "Dusk", "The sun is gone, the first stars are out over the mountains."},
    {7, "Milky Way", "A clear night far away from any city."},
    {8, "Aurora", "Northern lights over dark mountains."},
    {9, "Nebula", "Glowing gas and dust. Every variation has other colours."},
    {10, "Ringed Planet", "A gas giant with rings and a small moon."},
    {11, "Black Hole", "Light bent around a black hole, worked out ray by ray."},
    {12, "Eclipse", "The moon in front of the sun."},
    {13, "Red Planet", "Dust, flat-topped rocks and a small blue sun."}
};

inline constexpr StyleName kSurfaces[] = {
    {0, "Map Default", ""}, {1, "Concrete", ""}, {2, "Plaster", ""}, {3, "Brick", ""}, {4, "Stone Blocks", ""}, {5, "Cobblestone", ""},
    {16, "Sandstone", ""}, {22, "Slate", ""}, {8, "Marble", ""}, {9, "Terrazzo", ""}, {6, "Tiles", ""}, {7, "Hexagons", ""},
    {10, "Planks", ""}, {21, "Linen", ""}, {11, "Bolted Plates", ""}, {12, "Brushed Steel", ""}, {14, "Corrugated", ""}, {19, "Tread Plate", ""},
    {17, "Tech Panels", ""}, {13, "Carbon Fibre", ""}, {18, "Acoustic Foam", ""}, {15, "Ice", ""}, {20, "Map Lines", ""}
};
inline constexpr int kSurfaceIds = 23;   // one more than the highest number above

inline constexpr StyleName kPlayerStyles[] = {
    {0, "Texture", "The model as it was painted."},
    {1, "Flat", "One colour without any shading."},
    {2, "Bright", "Your colour with a light edge."},
    {4, "Matte", "Soft light from above."},
    {5, "Comic", "Three clean tones."},
    {18, "Two-Tone", "Light on top, dark below. You see at once which way a body is turned."},
    {13, "Low Poly", "Every triangle of the model in one tone."},
    {12, "Wax", "Light goes a little way in, so nothing turns black."},
    {9, "Velvet", "Deep in the middle with a soft sheen around it."},
    {8, "Satin", "A wide, soft shine."},
    {7, "Gloss", "Like painted plastic."},
    {11, "Pearl", "The colour shifts towards the edges."},
    {3, "Metal", "Polished, in your colour."},
    {10, "Chrome", "A mirror for the sky you picked."},
    {21, "Crystal", "Cut like a stone, every face catches other light."},
    {20, "Carbon", "Woven, with a gloss on top."},
    {6, "Rim", "A dark figure with a bright edge."},
    {19, "Core", "Bright in the middle, dark at the edge. Made for white walls."},
    {22, "Heat", "White in the middle, your colour around it."},
    {14, "Halftone", "Printed dots, larger where it is darker."},
    {15, "Hatching", "Shaded with a pen."},
    {16, "Scanlines", "Fine level stripes."},
    {17, "Height Lines", "Lines at the same height, like on a map."}
};
inline constexpr int kPlayerStyleMax = 22;

template <size_t N> const StyleName* styleById(const StyleName (&l)[N], int id) {
    for (auto& s : l) if (s.id == id) return &s;
    return nullptr;
}
