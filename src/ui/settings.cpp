// The settings: a table of every option, the rows that show it, and the few tabs that need more than rows.
#include "ui/menu.h"
#include <cctype>
#include <chrono>
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

static const char* kTabs[Menu::TabCount] = {"Presets", "Player", "Mouse and view", "Video", "Map", "Enemies and team", "Weapons",
    "Crosshair", "HUD", "Sound", "Network", "Keys", "Configs"};
static constexpr float kRowsX = 268, kRowsW = 690, kPaneX = 998, kHelpH = 116;
static constexpr int kTuned[] = {WP_LIGHTNING, WP_ROCKET, WP_RAILGUN, WP_PLASMA, WP_SHOTGUN, WP_GRENADE, WP_MACHINEGUN,
    WP_HMG, WP_GAUNTLET};

const std::vector<Menu::Setting>& Menu::tabSettings(int t) {
    using S = Setting;
    using Opt = std::vector<std::pair<std::string, std::string>>;
    static const Opt onOff = {{"Off", "0"}, {"On", "1"}};
    auto H = [](const char* l, const char* need = "") { S s{S::Header, l, "", "", {}, 0, 1, 1, "", need}; return s; };
    auto T = [](const char* l, const char* help, std::string var, const char* need = "") {
        return S{S::Toggle, l, help, std::move(var), onOff, 0, 1, 1, "", need};
    };
    auto C = [](const char* l, const char* help, std::string var, Opt o, const char* need = "") {
        return S{S::Choice, l, help, std::move(var), std::move(o), 0, 1, 1, "", need};
    };
    auto N = [](const char* l, const char* help, std::string var, float lo, float hi, float step, const char* fmt,
        const char* need = "") {
        return S{S::Slider, l, help, std::move(var), {}, lo, hi, step, fmt, need};
    };
    auto K = [](const char* l, const char* help, std::string var, const char* need = "", bool clear = false) {
        return S{S::Colour, l, help, std::move(var), {}, 0, 1, 1, "", need, clear};
    };
    static const Opt materials = {{"Texture", "0"}, {"Flat", "1"}, {"Bright", "2"}, {"Matte", "4"}, {"Comic", "5"},
        {"Rim", "6"}, {"Metal", "3"}};
    static const Opt inHand = {{"Original", "0"}, {"Like the body", "1"}, {"Black", "2"}};
    static const std::vector<std::vector<S>> v = {
        {},
        {},
        {
            N("Sensitivity", "Same scale as Quake Live. Click the number to type it.", "sensitivity", 0.05f, 15, 0.05f,
                "%.2f"),
            N("Your mouse's DPI", "Only used to work out how far you move your hand for a full turn.", "ui_dpi", 200,
                6400, 50, "%.0f"),
            N("Acceleration", "0 is off.", "cl_mouseAccel", 0, 1, 0.01f, "%.2f"),
            H("Zoom"),
            C("Zoom key", "Hold it, or press once to zoom in and again to zoom out.", "cg_zoomToggle",
                {{"Hold", "0"}, {"Toggle", "1"}}),
            N("Zoomed view", "Smaller is closer.", "cg_zoomfov", 10, 90, 1, "%.0f"),
            C("Sensitivity while zoomed", "Scaled keeps the feel the same.", "cg_zoomSensitivity",
                {{"Unchanged", "0"}, {"Scaled", "1"}}),
            T("Glide into the zoom", "Off changes the view in one step.", "cg_zoomScaling"),
            H("View"),
            N("Field of view", "Wider makes targets look slower and smaller. Weapons can have their own.", "cg_fov", 60,
                130, 1, "%.0f"),
            C("Picture shape", "Stretching a narrower picture over the screen makes everyone look wider.", "r_aspect",
                {{"Normal", "0"}, {"4:3", "1"}, {"5:4", "2"}, {"16:10", "3"}}),
            N("View bob", "How much the view moves with your steps. Quake Live has 0.25.", "cg_bob", 0, 1, 0.05f, "%.2f"),
            N("View kick when hit", "0 keeps your aim perfectly still.", "cg_kickScale", 0, 1, 0.05f, "%.2f")
        },
        { C("Screen", "Alt+Enter or F11 switches at any time. Fullscreen has no extra delay.", "r_fullscreen",
            {{"Window", "0"}, {"Fullscreen", "1"}}),
            C("Frame cap", "Without a cap the picture is always the newest possible. A cap runs cooler.", "com_maxfps", {
            {"2x refresh", "0"},
            {"500", "500"},
            {"1000", "1000"},
            {"None", "-1"}
        }), T("Vertical sync", "Removes tearing but adds delay.", "r_vsync"),
            C("Edge smoothing", "The first thing to lower on a slow graphics card.", "r_msaa",
            {{"Off", "1"}, {"2x", "2"}, {"4x", "4"}, {"8x", "8"}}),
            N("Render scale", "Below 1 is faster, above 1 is smoother.", "r_renderScale", 0.5f, 2, 0.1f, "%.1f"),
            H("Picture"), N("Brightness", "", "r_brightness", 0.5f, 2, 0.05f, "%.2f"),
            N("Lift dark areas", "Brightens dark corners and leaves the rest alone.", "r_shadowLift", 0, 1, 0.05f,
            "%.2f"),
            N("Contrast", "", "r_contrast", 0.5f, 2, 0.05f, "%.2f"),
            N("Colour", "0 is black and white.", "r_saturation", 0, 2.5f, 0.05f, "%.2f"),
            N("Sharpness", "", "r_sharpen", 0, 1.5f, 0.05f, "%.2f"),
            T("Bloom", "Glow around bright things.", "r_bloom"),
            N("Bloom strength", "", "r_bloomStrength", 0, 1.5f, 0.05f, "%.2f", "r_bloom") },
        {
            {S::Style, "Style",
                "Sets everything below at once. Your enemy colours, crosshair and sounds stay as they are.", "ui_look"},
            H("Surfaces"),
            C("Textures", "Plain replaces every texture by its average colour.", "r_picmip",
                {{"Full", "0"}, {"Soft", "4"}, {"Plain", "10"}}),
            C("Texture detail", "Sharpened adds detail and relief to the original art.", "r_textureQuality",
                {{"Original", "0"}, {"Filtered", "1"}, {"Sharpened", "2"}}),
            T("White walls", "Every surface plain white, with its lighting kept.", "r_fullbright"),
            N("Wall colour strength", "0 leaves walls alone, 1 replaces them. In between it tints them.", "r_wallTint",
                0, 1, 0.05f, "%.2f"),
            K("Wall colour", "", "r_wallColor", "r_wallTint"),
            N("Floor colour strength", "", "r_floorTint", 0, 1, 0.05f, "%.2f"),
            K("Floor colour", "", "r_floorColor", "r_floorTint"),
            N("Ceiling colour strength", "", "r_ceilingTint", 0, 1, 0.05f, "%.2f"),
            K("Ceiling colour", "", "r_ceilingColor", "r_ceilingTint"),
            N("Map brightness", "Players stay as bright as they are.", "r_worldBrightness", 0.1f, 2.5f, 0.05f, "%.2f"),
            N("Map colour", "Players keep their colours. 0 is grey.", "r_worldSaturation", 0, 2, 0.05f, "%.2f"),
            H("Light"),
            C("Lighting", "Smooth light has no hard shadows.", "r_vertexLight", {{"Shadows", "0"}, {"Smooth", "1"}}),
            N("World light", "How strong the map's lamps are.", "r_mapOverBrightBits", 0, 4, 1, "%.0f"),
            N("Brightness limit", "Lower values tame glaring walls.", "r_mapOverBrightCap", 60, 255, 5, "%.0f"),
            N("Shade by direction", "Every wall direction gets its own brightness, so corners stay clear on plain walls.",
                "r_corners", 0, 1, 0.05f, "%.2f"),
            H("Lines on corners"),
            N("Corner lines", "Draws the map's corners like a technical drawing.", "r_edges", 0, 1, 0.05f, "%.2f"),
            K("Line colour", "", "r_edgeColor", "r_edges"),
            N("Line width", "In pixels, the same near and far.", "r_edgeWidth", 0.5f, 5, 0.25f, "%.2f", "r_edges"),
            H("Distance"),
            N("Fade into the distance", "Only the map fades. Players far away stand out more.", "r_fade", 0, 1, 0.05f,
                "%.2f"),
            K("Fade colour", "Looks best close to the colour of the sky.", "r_fadeColor", "r_fade"),
            N("Fade distance", "Lightning reaches 768 units.", "r_fadeDistance", 300, 6000, 100, "%.0f", "r_fade"),
            H("Pattern and sky"),
            C("Pattern", "On plain surfaces it makes your own speed easier to feel.", "r_grid", {
                {"Off", "0"},
                {"Everywhere", "1"},
                {"Floors", "2"},
                {"Walls", "3"}
            }),
            C("Pattern shape", "", "r_gridStyle",
                {{"Lines", "0"}, {"Crosses", "1"}, {"Dots", "2"}, {"Squares", "3"}}, "r_grid"),
            K("Pattern colour", "", "r_gridColor", "r_grid"),
            N("Pattern strength", "", "r_gridStrength", 0, 1, 0.05f, "%.2f", "r_grid"),
            N("Line thickness", "", "r_gridWidth", 0.5f, 6, 0.25f, "%.2f", "r_grid&!r_gridStyle=3"),
            N("Pattern size", "In game units. A player is 30 wide.", "r_gridSize", 16, 256, 8, "%.0f", "r_grid"),
            C("Sky", "", "r_sky", {{"The map's", "0"}, {"One colour", "1"}}),
            K("Sky colour", "", "r_skyColor", "r_sky"),
            H("Items"),
            T("Flat item icons", "Icons instead of models.", "cg_simpleItems"),
            T("Bright items", "Items ignore the light of the map, so none hides in a dark corner.", "cg_brightItems"),
            T("Item timers", "Counts down where an item was picked up, on servers that allow it.", "cg_itemTimers")
        },
        {
            C("Material",
                "Bright adds a light edge, Matte is soft and shaded, Comic has three clean tones, Rim is dark with a "
                "bright edge.", "cg_enemyStyle", materials),
            N("Texture detail", "How much of the model's own texture shows through.", "cg_enemyDetail", 0, 1, 0.05f,
                "%.2f", "cg_enemyStyle"),
            {S::Model, "Model",
                "One model for everyone keeps size and movement familiar. The hitbox is the same for all of them.",
                "cg_forceEnemyModel"},
            C("Skin", "Bright skins take the colours below.", "cg_forceEnemySkin",
                {{"Their own", ""}, {"Bright", "bright"}}),
            K("Head", "", "cg_enemyHeadColor"),
            K("Body", "", "cg_enemyUpperColor"),
            K("Legs", "", "cg_enemyLowerColor"),
            N("Outline", "A sharp line around the part of the enemy you can see. In pixels.", "cg_enemyOutline", 0, 6,
                0.5f, "%.1f"),
            K("Outline colour", "", "cg_enemyOutlineColor", "cg_enemyOutline"),
            N("Glow", "A soft halo made from the part of the enemy you can really see. It never shows through walls.",
                "cg_enemyGlow", 0, 2, 0.05f, "%.2f"),
            N("Glow size", "", "cg_enemyGlowSize", 0.3f, 3, 0.1f, "%.1f", "cg_enemyGlow"),
            K("Glow colour", "Automatic uses the body colour. Black gives a shadow on white walls.", "cg_enemyGlowColor",
                "cg_enemyGlow", true),
            C("Weapon in their hands", "", "cg_enemyGun", inHand),
            N("Blink when hit", "The enemy lights up for a moment on each of your hits.", "cg_enemyHitFlash", 0, 1,
                0.05f, "%.2f"),
            T("Light around firing players", "Guns light up the walls and floor while they fire.", "cg_weaponLight"),
            T("Name under the crosshair", "", "cg_enemyCrosshairNames"),
            T("Show hitboxes",
                "Everything inside the line is a hit. Shown in demos, while watching and on your own server. It "
                "stays hidden " "in matches against others, because they do not have it and it could get you banned.",
                "cg_showHitbox"),
            K("Hitbox colour", "", "cg_hitboxColor", "cg_showHitbox"),
            H("Your team"),
            T("Health and armour of your team", "A short list at the left edge in team games.", "cg_drawTeamOverlay"),
            T("Names above teammates", "", "cg_teammateNames"),
            C("Material", "", "cg_teamStyle", materials),
            {S::Model, "Model", "Give your team another one than the enemies and you never mix them up.",
                "cg_forceTeamModel"},
            C("Skin", "Bright skins take the colours below.", "cg_forceTeamSkin",
                {{"Their own", ""}, {"Bright", "bright"}}),
            K("Head", "", "cg_teamHeadColor"),
            K("Body", "", "cg_teamUpperColor"),
            K("Legs", "", "cg_teamLowerColor"),
            N("Outline", "", "cg_teamOutline", 0, 6, 0.5f, "%.1f"),
            K("Outline colour", "", "cg_teamOutlineColor", "cg_teamOutline"),
            N("Glow", "", "cg_teamGlow", 0, 2, 0.05f, "%.2f"),
            K("Glow colour", "Automatic uses the body colour.", "cg_teamGlowColor", "cg_teamGlow", true),
            C("Weapon in their hands", "", "cg_teamGun", inHand),
            H("The dead"),
            T("Show bodies", "", "cg_deadBodies"),
            T("Darken bodies", "So they do not look like targets.", "cg_deadBodyDarken", "cg_deadBodies"),
            T("Gibs", "", "cg_gibs"),
            T("Blood", "", "cg_impactSparks")
        },
        {},
        { C("Crosshair", "Your own is drawn from the parts below. The game has 29 pictures.", "cg_crosshairType",
            {{"Your own", "1"}, {"The game's", "0"}}),
            N("Picture number", "", "cg_drawCrosshair", 0, 29, 1, "%.0f", "!cg_crosshairType"),
            N("Size", "The same as in Quake Live.", "cg_crosshairSize", 4, 100, 1, "%.0f", "!cg_crosshairType"),
            N("Line length", "", "cg_chLength", 0, 60, 1, "%.0f", "cg_crosshairType"),
            N("Gap", "A wider gap hides less of the target.", "cg_chGap", 0, 40, 1, "%.0f", "cg_crosshairType"),
            N("Thickness", "", "cg_chThickness", 1, 12, 1, "%.0f", "cg_crosshairType"),
            N("Dot", "", "cg_chDot", 0, 16, 1, "%.0f", "cg_crosshairType"),
            N("Circle", "About 20 matches an enemy's width at normal lightning distance.", "cg_chCircle", 0, 80, 1,
            "%.0f", "cg_crosshairType"), T("Upper line", "Off gives a T.", "cg_chTop", "cg_crosshairType"),
            N("Square", "Turn it by 45 for a diamond.", "cg_chSquare", 0, 60, 1, "%.0f", "cg_crosshairType"),
            N("Open sides", "Leaves only the corners of the square.", "cg_chSquareOpen", 0, 0.9f, 0.05f, "%.2f",
            "cg_chSquare&cg_crosshairType"),
            N("Rotation", "", "cg_chRotate", 0, 90, 5, "%.0f", "cg_crosshairType"),
            K("Colour", "Cyan and green stand out on most maps.", "cg_crosshairRGB"),
            K("Dot colour", "Automatic is the same as the rest.", "cg_chDotRGB", "cg_chDot&cg_crosshairType", true),
            N("Opacity", "", "cg_crosshairOpacity", 0.1f, 1, 0.05f, "%.2f"),
            N("Outline", "Keeps the crosshair visible on any wall.", "cg_chOutline", 0, 4, 0.5f, "%.1f",
            "cg_crosshairType"),
            K("Outline colour", "", "cg_chOutlineRGB", "cg_chOutline&cg_crosshairType"), H("When you hit"),
            C("Colour change",
            "Each hit jumps between the two colours with every hit. Streak moves from the first to the second while you "
            "stay on target. Damage uses the second for big hits.", "cg_crosshairHitStyle", {
            {"Off", "0"},
            {"One colour", "1"},
            {"Each hit", "4"},
            {"Streak", "3"},
            {"Damage", "2"}
        }), K("Hit colour", "Pick something far from your normal colour, so you notice it without looking.",
            "cg_crosshairHitRGB", "cg_crosshairHitStyle"),
            K("Second colour", "", "cg_crosshairHitRGB2", "cg_crosshairHitStyle&!cg_crosshairHitStyle=1"),
            C("What changes", "", "cg_crosshairHitPart", {
            {"Everything", "0"},
            {"Dot", "1"},
            {"Lines", "2"},
            {"Outline", "3"}
        }, "cg_crosshairHitStyle&cg_crosshairType"),
            N("How long",
            "Lightning hits every 50 ms. From about 120 ms the colour stays steady while you are on target.",
            "cg_crosshairHitTime", 40, 800, 10, "%.0f ms", "cg_crosshairHitStyle"),
            T("Fade back", "Off switches straight back.", "cg_crosshairHitFade", "cg_crosshairHitStyle"),
            K("Kill colour", "Shown for half a second after a kill.", "cg_crosshairKillRGB", "", true),
            N("Grow when you hit", "", "cg_crosshairPulse", 0, 1, 0.05f, "%.2f"),
            C("Hit marker", "Four short lines around the crosshair.", "cg_hitMarker",
            {{"Off", "0"}, {"Hits and kills", "1"}, {"Kills", "2"}}),
            K("Hit marker colour", "", "cg_hitMarkerColor", "cg_hitMarker"),
            N("Hit marker size", "", "cg_hitMarkerSize", 0.5f, 2.5f, 0.1f, "%.1f", "cg_hitMarker") },
        {
            C("Layout", "Lightning shows only what matters while tracking. Automatic picks it on LG servers.", "ui_hud",
                {{"Automatic", "0"}, {"Lightning", "1"}, {"Classic", "2"}}),
            C("Health and armour", "Rings sit around the crosshair, so you never look down.", "cg_hudVitals", {
                {"Bars", "0"},
                {"Numbers", "1"},
                {"Rings", "2"},
                {"Hidden", "3"}
            }),
            N("Size", "", "cg_hudScale", 0.6f, 1.6f, 0.05f, "%.2f"),
            N("Background", "How dark the panels are.", "cg_hudOpacity", 0, 1, 0.05f, "%.2f"),
            K("Text colour", "", "cg_hudColor", "", true),
            K("Your numbers", "Your damage, accuracy and score.", "cg_hudAccent", "", true),
            N("Move the bottom row up", "", "cg_hudRise", 0, 300, 10, "%.0f"),
            H("Lightning gun"),
            T("Accuracy panel", "Accuracy, damage and the last 40 shots of the current fight.", "cg_lgPanel"),
            T("Result after a fight", "", "cg_lgRecap"),
            T("Streak counter", "Hits in a row, next to the crosshair.", "cg_streakCounter"),
            H("Hits"),
            T("Damage numbers", "", "cg_damagePlum"),
            C("Count", "One total adds up a whole beam.", "cg_damagePlumMode", {{"Every hit", "0"}, {"One total", "1"}},
                "cg_damagePlum"),
            N("Number size", "", "cg_damagePlumSize", 0.5f, 2.5f, 0.1f, "%.1f", "cg_damagePlum"),
            K("Number colour", "Automatic colours them by damage.", "cg_damagePlumColor", "cg_damagePlum", true),
            T("Where damage comes from", "A short arc around the crosshair points to the attacker.",
                "cg_damageDirection"),
            H("Parts"),
            T("Clock and score", "", "cg_hudTop"),
            T("Kill feed", "", "cg_hudKillFeed"),
            T("Frag message", "", "cg_drawFragMessages"),
            T("Chat", "Typing still works when it is off.", "cg_hudChat"),
            C("Weapon bar", "", "cg_weaponBar", {{"Off", "0"}, {"Bottom", "1"}, {"Left", "2"}, {"Right", "3"}}),
            C("Speed", "", "cg_speedometer", {{"Off", "0"}, {"Number", "1"}, {"Graph", "2"}}),
            C("Connection", "", "cg_lagometer", {{"Off", "0"}, {"Text", "1"}, {"Graph", "2"}}),
            T("Frame rate", "", "cg_drawFPS"),
            T("Time of day", "", "cg_drawClock"),
            T("Pressed keys", "Useful for looking at your strafes again.", "cg_drawInputCmds"),
            N("Key size", "", "cg_drawInputCmdsSize", 10, 60, 1, "%.0f", "cg_drawInputCmds"),
            N("Keys, left to right", "", "cg_drawInputCmdsX", 0, 640, 5, "%.0f", "cg_drawInputCmds"),
            N("Keys, top to bottom", "", "cg_drawInputCmdsY", 20, 480, 5, "%.0f", "cg_drawInputCmds")
        },
        {
            N("Volume", "", "s_volume", 0, 1, 0.02f, "%.2f"),
            C("Heard through",
                "Headphones adds the tiny delays and dullness your ears use to tell left from right, front " "from back and above from below.", "s_headphones", {{"Speakers", "0"}, {"Headphones", "1"}}),
            H("Your hits"),
            C("Hit sound", "The game's own change with damage. A sound picked on the right replaces them.",
                "cg_hitBeep", {
                {"Off", "0"},
                {"Single", "1"},
                {"By damage", "2"},
                {"Reversed", "3"}
            }),
            C("Timing",
                "Instant sounds when your beam touches an enemy on your screen. Confirmed waits for the server, "
                "about " "one ping.", "cg_hitTiming", {{"Instant", "1"}, {"Confirmed", "0"}}, "cg_hitBeep"),
            N("Hit volume", "", "cg_hitVolume", 0, 3, 0.05f, "%.2f", "cg_hitBeep"),
            N("Hit pitch", "", "cg_hitTune", 0.4f, 2.5f, 0.05f, "%.2f", "cg_hitBeep"),
            C("Pitch follows", "With the streak it climbs on every hit in a row, so you hear how well you track.",
                "cg_hitPitch", {{"Nothing", "0"}, {"Damage", "1"}, {"Streak", "2"}}, "cg_hitBeep"),
            T("Kill sound", "", "cg_killBeep"),
            N("Kill volume", "", "cg_killVolume", 0, 3, 0.05f, "%.2f", "cg_killBeep"),
            N("Kill pitch", "", "cg_killTune", 0.4f, 2.5f, 0.05f, "%.2f", "cg_killBeep"),
            H("Everything else"),
            N("Enemy weapons", "", "s_enemyWeapons", 0, 2, 0.05f, "%.2f"),
            N("Your weapons", "", "s_weapons", 0, 2, 0.05f, "%.2f"),
            N("Lightning gun hum", "", "s_beamHum", 0, 1, 0.05f, "%.2f"),
            N("Footsteps", "", "s_steps", 0, 2, 0.05f, "%.2f"),
            N("Voices", "Pain, jumps and taunts.", "s_voices", 0, 2, 0.05f, "%.2f"),
            N("Items", "", "s_items", 0, 2, 0.05f, "%.2f"),
            N("Map noise", "Wind, machines and hums of the map. 0 removes them.", "s_ambient", 0, 1, 0.05f, "%.2f"),
            N("Other", "Teleporters, jump pads and messages.", "s_other", 0, 2, 0.05f, "%.2f")
        },
        { C("Show enemies earlier",
            "The server judges your shots by what you saw, but only looks back 75 ms. Automatic moves "
            "enemies forward by " "what your ping needs.", "cl_viewAhead", {
            {"Automatic", "-1"},
            {"Off", "0"},
            {"10 ms", "10"},
            {"20 ms", "20"}
        }), C("Show rockets and plasma earlier",
            "Draws enemy projectiles where they will be when your dodge reaches the server, so dodging looks "
            "the way it " "works.", "cg_projectileNudge", {
            {"Automatic", "-1"},
            {"Off", "0"},
            {"40 ms", "40"},
            {"80 ms", "80"}
        }),
            T("Your shots at once",
            "Your rail beams, rockets, plasma and grenades appear when you fire, not one ping later.",
            "cg_predictWeapons"), C("Commands per second", "How often your movement is sent, whatever your frame rate.",
            "cl_cmdrate", {{"125", "125"}, {"250", "250"}}), H("Bad connections"),
            N("Loss protection", "Repeats recent commands. Raise it if packets get lost.", "cl_packetdup", 0, 5, 1,
            "%.0f"), N("Extra smoothing", "Delays enemies to hide an unsteady connection. Keep it at 0 if you can.",
            "cl_extraDelay", 0, 60, 1, "%.0f ms") },
        {},
        {}
    };
    if (t != Weapons) return v[size_t(std::clamp(t, 0, int(v.size()) - 1))];
    static std::map<int, std::vector<S>> guns;
    auto& g = guns[weapon_];
    if (!g.empty()) return g;
    const std::string k = std::string("w_") + kWeaponKeys[weapon_] + "_";
    g = { N("Sensitivity", "In percent of your normal one. It changes the moment you pick the weapon.", k + "sens", 25,
        200, 1, "%.0f%%"), N("Field of view", "", k + "fov", 59, 130, 1, "59=Same|%.0f"),
        N("Zoomed view", "", k + "zoom", 9, 90, 1, "9=Same|%.0f"),
        C("Crosshair", "Design one under Crosshair, then Use it to give it to this weapon.", k + "crosshair", {
        {"Same", ""},
        {"Dot", crosshairCode(kCrosshairs[0].second)},
        {"Cross", crosshairCode(kCrosshairs[2].second)},
        {"T", crosshairCode(kCrosshairs[6].second)},
        {"Ring", crosshairCode(kCrosshairs[7].second)}
    }) };
    auto add = [&](std::initializer_list<S> l) { g.insert(g.end(), l); };
    if (weapon_ == WP_LIGHTNING)
        add({
            H("Your beam"),
            C("Beam", "The game's uses the original picture and any beam pack you installed.", "cg_beam",
                {{"The game's", "0"}, {"Plain line", "1"}, {"Hidden", "7"}}),
            C("Which one", "Number 3 is the one the no-beam pack replaces.", "cg_lightningStyle",
                {{"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}}, "!cg_beam"),
            K("Colour", "", "cg_beamColor", "!cg_beam=7"),
            N("Width", "", "cg_beamWidth", 1, 30, 0.5f, "%.1f", "!cg_beam=7"),
            N("Opacity", "A faint beam hides less of your target.", "cg_beamOpacity", 0.05f, 1, 0.05f, "%.2f",
                "!cg_beam=7"),
            C("Starts from", "", "cg_beamStart", {{"Gun", "0"}, {"Centre", "1"}, {"Left", "2"}}, "!cg_beam=7"),
            T("Other colour while hitting", "You see that you are on target without looking elsewhere.", "cg_beamHit",
                "!cg_beam=7"),
            K("Colour while hitting", "", "cg_beamHitColor", "cg_beamHit&!cg_beam=7"),
            T("Light where it hits", "Off keeps the target fully visible.", "cg_lightningImpact"),
            H("Other players' beams"),
            C("Beam", "", "cg_enemyBeam", {{"Like mine", "-1"}, {"The game's", "0"}, {"Plain line", "1"}}),
            K("Colour", "", "cg_enemyBeamColor"),
            N("Width", "", "cg_enemyBeamWidth", 1, 30, 0.5f, "%.1f")
        });
    if (weapon_ == WP_RAILGUN)
        add({ H("Rail beam"), C("Beam", "Its colour is under Player.", "cg_railStyle",
            {{"The game's", "0"}, {"Plain line", "1"}}), N("Width", "", "cg_railWidth", 1, 30, 1, "%.0f"),
            N("Stays for", "", "cg_railTrailTime", 50, 3000, 50, "%.0f ms") });
    if (weapon_ == WP_ROCKET) add({H("Rocket"), N("Smoke", "", "cg_smokeRadius_RL", 0, 64, 4, "%.0f")});
    if (weapon_ == WP_GRENADE) add({H("Grenade"), N("Smoke", "", "cg_smokeRadius_GL", 0, 64, 4, "%.0f")});
    add({ H("In your hand, every weapon"), T("Show the weapon", "", "cg_drawGun"),
        N("Size", "", "cg_gunSize", 0.4f, 1.6f, 0.05f, "%.2f", "cg_drawGun"),
        N("Sway", "", "cg_gunBob", 0, 2, 0.1f, "%.1f", "cg_drawGun"),
        N("Forward", "", "cg_gunX", -10, 10, 0.5f, "%.1f", "cg_drawGun"),
        N("Sideways", "", "cg_gunY", -10, 10, 0.5f, "%.1f", "cg_drawGun"),
        N("Up", "", "cg_gunZ", -10, 10, 0.5f, "%.1f", "cg_drawGun"),
        T("Change weapon when empty", "", "cg_switchOnEmpty"),
        H("Shots in the air, every weapon"),
        K("Rockets, grenades, plasma", "One colour for all of them, or the originals.", "cg_projectileColor", "", true),
        N("Explosion size", "Smaller ones hide less. Damage and range stay the same.", "cg_explosionSize", 0.2f, 1.5f,
        0.1f, "%.1f") });
    return g;
}

// A name alone means "set and not zero".
bool Menu::shown(const Setting& s) const {
    size_t i = 0;
    while (i < s.need.size()) {
        size_t e = s.need.find('&', i);
        if (e == s.need.npos) e = s.need.size();
        std::string p = s.need.substr(i, e - i);
        i = e + 1;
        const bool no = p[0] == '!';
        if (no) p = p.substr(1);
        const size_t eq = p.find('=');
        Cvar* c = sh.con->find(p.substr(0, eq));
        const bool yes = c && (eq == p.npos ? !c->value.empty() && c->value != "0"
            && (c->f != 0 || !isdigit(u8(c->value[0]))) : c->value == p.substr(eq + 1));
        if (yes == no) return false;
    }
    return true;
}

bool Menu::changed(const Setting& s) const {
    const Cvar* c = sh.con->find(s.var);
    if (!c || s.type == Setting::Header || s.type == Setting::Style || iequals(c->value, c->def)) return false;
    return !(s.type == Setting::Slider && std::fabs(c->f - float(atof(c->def.c_str()))) < 0.0005f);
}

// Sliders that can also say "Same" keep 0 for it: "59=Same|%.0f" shows the word at 59 and stores 0.
static float offAt(const char* fmt) { return isdigit(u8(fmt[0])) ? float(atof(fmt)) : -1e9f; }

static std::string modelName(const std::string& m) {
    if (m.empty()) return "Their own";
    if (m == "tankjr") return "Tank Jr";
    std::string r = m;
    r[0] = char(toupper(u8(r[0])));
    return r;
}

static std::string modelOnly(const std::string& v) { return lower(v.substr(0, v.find('/'))); }

const std::vector<std::string>& Menu::playerModels() {
    if (models_.empty()) {
        for (auto& f : sh.fs->list("models/players/", "lower.md3")) {
            std::string m = f.substr(15);
            m = m.substr(0, m.find('/'));
            if (std::find(models_.begin(), models_.end(), m) == models_.end()
                && !resolveImage(*sh.fs, "models/players/" + m + "/icon_default").empty())
                models_.push_back(m);
        }
        std::sort(models_.begin(), models_.end());
    }
    return models_;
}

void Menu::forceModel(const std::string& v, const std::string& m) {   // a skin written as keel/bright stays
    const std::string old = var(v);
    set(v, m.empty() || old.find('/') == old.npos ? m : m + old.substr(old.find('/')));
}

static constexpr int kModelCols = 10;

float Menu::rowHeight(const Setting& s) const {
    if (s.type == Setting::Header) return 52;
    if (colorVar_ != s.var) return 40;
    if (s.type == Setting::Colour) return 232;
    return s.type == Setting::Model ? 52 + std::ceil(float(models_.size() + 1) / kModelCols) * 92 : 40;
}

void Menu::adjust(const Setting& s, int dir) {   // from the keyboard
    Cvar* c = sh.con->find(s.var);
    if (!c) return;
    if (s.type == Setting::Slider) {
        const float off = offAt(s.fmt), v = c->f == 0 && off > 0 ? off : c->f,
            n = std::clamp(v + float(dir) * s.step, s.lo, s.hi);
        set(s.var, n <= off ? "0" : trimmed(n));
    } else if (s.type == Setting::Toggle)
        set(s.var, dir > 0 ? "1" : "0");
    else if (s.type == Setting::Choice) {
        int k = 0;
        for (size_t i = 0; i < s.opt.size(); i++) if (iequals(c->value, s.opt[i].second)) k = int(i);
        set(s.var, s.opt[size_t(std::clamp(k + dir, 0, int(s.opt.size()) - 1))].second);
    } else if (s.type == Setting::Model) {
        auto& m = playerModels();
        const int k = int(std::find(m.begin(), m.end(), modelOnly(c->value)) - m.begin());
        const int now = k < int(m.size()) ? k + 1 : 0, n = std::clamp(now + dir, 0, int(m.size()));
        if (n != now) forceModel(s.var, n ? m[size_t(n - 1)] : "");
    } else if (s.type == Setting::Style) {
        int k = -1;
        for (size_t i = 0; i < kMapStyles.size(); i++) if (c->value == kMapStyles[i].name) k = int(i);
        k = std::clamp(k + dir, 0, int(kMapStyles.size()) - 1);
        useStyle(*sh.con, kMapStyles[size_t(k)].commands);
        set(s.var, kMapStyles[size_t(k)].name);
    }
}

float Menu::settingRow(Rect q, const Setting& s) {
    if (s.type == Setting::Header) { ui.text(Font::Title, 21, q.x + 12, q.y + 20, s.label, hi); return 52; }
    const bool open = (s.type == Setting::Colour || s.type == Setting::Model) && colorVar_ == s.var;
    const float h = rowHeight(s), cx = q.x + 268, cw = q.w - 268 - 78, y = q.y + 4;
    const Rect b{q.x, q.y, q.w, h};
    if (ui.moved && ui.hot(b)) focus_ = &s;
    const bool on = focus_ == &s;
    if (on) ui.box(b, {25, 26, 28, 255});
    ui.textFit(Font::Strong, 18, q.x + 12, q.y + 10, 250, s.label, on ? hi : dim);
    Cvar* c = sh.con->find(s.var);
    if (!c) return h;
    const int i = (ui.id(s.var) & 0x3fffff) * 64 + (1 << 28);
    if (s.type == Setting::Toggle) {
        const bool v = !c->value.empty() && c->value != "0";
        if (ui.choice(cx, y, {"Off", "On"}, v) >= 0) set(s.var, v ? "0" : "1");
    } else if (s.type == Setting::Slider) {
        const float off = offAt(s.fmt);
        float v = c->f == 0 && off > 0 ? off : c->f;
        std::string word, fmt = s.fmt;
        if (off > 0) {
            const size_t e = fmt.find('='), p = fmt.find('|');
            word = fmt.substr(e + 1, p - e - 1);
            fmt = v <= off ? word : fmt.substr(p + 1);
        }
        if (ui.slider({cx, y, cw, 32}, v, s.lo, s.hi, s.step, i + 4, fmt.c_str()))
            set(s.var, v <= off ? "0" : trimmed(v));
    } else if (s.type == Setting::Choice || s.type == Setting::Style) {
        std::vector<std::string> n;
        int sel = -1;
        if (s.type == Setting::Style)
            for (size_t k = 0; k < kMapStyles.size(); k++) {
                n.push_back(kMapStyles[k].name);
                if (c->value == kMapStyles[k].name) sel = int(k);
            }
        for (size_t k = 0; k < s.opt.size(); k++) {
            n.push_back(s.opt[k].first);
            if (iequals(c->value, s.opt[k].second)) sel = int(k);
        }
        if (sel < 0)
            for (size_t k = 0; k < s.opt.size(); k++)
                if (!s.opt[k].second.empty() && !c->value.empty() && (isdigit(u8(c->value[0])) || c->value[0] == '-')
                    && atof(s.opt[k].second.c_str()) == double(c->f))
                    sel = int(k);
        if (const int r = ui.choice(cx, y, n, sel, cw + 70); r >= 0) {
            if (s.type == Setting::Style) {
                useStyle(*sh.con, kMapStyles[size_t(r)].commands);
                set(s.var, kMapStyles[size_t(r)].name);
            } else
                set(s.var, s.opt[size_t(r)].second);
        }
    } else if (s.type == Setting::Model) {
        auto& all = playerModels();
        const std::string now = modelOnly(c->value);
        auto icon = [&](const std::string& m) {
            return ui.r.registerMaterial("models/players/" + m + "/icon_default", Surface::Ui);
        };
        const Rect cur{cx, y, 200, 32};
        ui.box(cur, open || ui.hot(cur) ? hover : panel);
        if (!now.empty() && ui.r.imageReady(icon(now)))
            ui.image({cx + 2, y + 2, 28, 28}, icon(now), {255, 255, 255, 255});
        ui.textFit(Font::Strong, 18, cx + (now.empty() ? 12 : 40), y + 6, 130, modelName(now), hi);
        ui.text(Font::Body, 14, cx + 188, y + 9, open ? "\u25B2" : "\u25BC", mute, 2);
        if (ui.clicked(cur)) colorVar_ = open ? "" : s.var;
        const float w = (q.w - 24) / kModelCols;
        for (size_t k = 0; open && k <= all.size(); k++) {
            const std::string m = k ? all[k - 1] : "";
            const Rect t{q.x + 12 + float(k % kModelCols) * w, q.y + 46 + float(k / kModelCols) * 92, w - 4, 88};
            const bool sel = m == now;
            ui.box(t, sel ? hi : ui.hot(t) ? hover : panel);
            const Rect pic{t.x + (t.w - 58) / 2, t.y + 5, 58, 58};
            if (!k)
                ui.text(Font::Title, 30, t.x + t.w / 2, t.y + 18, "?", sel ? ink : mute, 1);
            else if (ui.r.imageReady(icon(m)))
                ui.image(pic, icon(m), {255, 255, 255, 255});
            ui.textFit(Font::Strong, 14, t.x + t.w / 2, t.y + 69, t.w - 4, modelName(m), sel ? ink : dim, 1);
            if (ui.clicked(t)) forceModel(s.var, m);
        }
    } else {
        const bool none = c->value.empty();
        u32 v = parseColor(c->value, 0xffffffff);
        if (none) {   // left empty it follows an older setting or another colour; show which one that is
            const Color k = s.var == "cg_crosshairRGB" ? crosshairFromSettings(*sh.con).color
                : s.var == "cg_crosshairHitRGB" ? reactionFromSettings(*sh.con).hit : s.var == "cg_enemyGlowColor"
                ? toColor(var("cg_enemyUpperColor")) : s.var == "cg_teamGlowColor" ? toColor(var("cg_teamUpperColor"))
                : s.var == "cg_chDotRGB" ? crosshairFromSettings(*sh.con).color : s.var == "cg_hudColor" ? hi
                : s.var == "cg_hudAccent" ? accent : Color{0, 0, 0, 0};
            v = k.a ? u32(k.r) << 24 | u32(k.g) << 16 | u32(k.b) << 8 | 255 : 0;
        }
        const bool seen = v != 0 || !none;
        const Rect sw{cx, y, 78, 32}, hx{cx + 94, y, 112, 32};
        ui.box(sw, !seen ? panel : Color{u8(v >> 24), u8(v >> 16), u8(v >> 8), 255}, 0, ui.hot(sw) || open ? hi : hair);
        if (!seen) ui.text(Font::Strong, 16, sw.x + 39, y + 7, s.var == "cg_crosshairKillRGB" ? "Off" : "Auto", dim, 1);
        if (ui.clicked(sw)) colorVar_ = open ? "" : s.var;
        if (hexVar_ != s.var || ui.editing != &hex_) {
            const bool ho = ui.hot(hx);
            ui.box(hx, ho ? hover : panel);
            ui.text(Font::Mono, 16, hx.x + 12, y + 8, !seen ? "" : strf("%06X", v >> 8), none ? mute : hi);
            if (ui.clicked(hx)) {
                hexVar_ = s.var;
                hex_ = !seen ? "" : strf("%06X", v >> 8);
                ui.editing = &hex_;
            }
        } else if (ui.field(hx, hex_, "") && hex_.size() >= 6) {
            const std::string t = hex_[0] == '#' ? hex_.substr(1) : hex_;
            set(s.var, "0x" + lower(t.substr(0, 6)) + "ff");
            ui.editing = nullptr;
        }
        if (s.clearable && !none) {
            float lx = hx.x + hx.w + 16;
            if (ui.link(lx, y + 6, s.var == "cg_crosshairKillRGB" ? "Off" : "Automatic", false, 16)) {
                set(s.var, "");
                colorVar_.clear();
            }
        }
        if (open) {
            u32 n = v;
            if (ui.colorPicker({cx, q.y + 44, 360, 176}, n, i + 4)) set(s.var, strf("0x%08x", n));
        }
    }
    if (on && changed(s) && s.type != Setting::Choice) {
        float rx = q.x + q.w - 12;
        if (ui.link(rx, q.y + 11, "Reset", true, 16)) { set(s.var, c->def); colorVar_.clear(); }
    }
    return h;
}

float Menu::rows(Rect q, const std::vector<const Setting*>& l, int scrollId, float above) {
    std::vector<float> at(l.size());
    float total = above;
    for (size_t i = 0; i < l.size(); i++) {
        at[i] = total;
        total += rowHeight(*l[i]);
    }
    if (openShown_ != colorVar_) {   // what just unfolded is scrolled into view
        openShown_ = colorVar_;
        for (size_t i = 0; i < l.size(); i++)
            if (!colorVar_.empty() && l[i]->var == colorVar_)
                ui.reveal(scrollId, at[i], at[i] + rowHeight(*l[i]) + 8, q.h);
    }
    if (std::find(l.begin(), l.end(), focus_) == l.end()) focus_ = nullptr;
    if (!focus_) for (auto* s : l) if (s->type != Setting::Header) { focus_ = s; break; }
    if (focus_ && !ui.editing && !ask_.go) {
        int k = int(std::find(l.begin(), l.end(), focus_) - l.begin());
        const int step = ui.key == "DOWNARROW" ? 1 : ui.key == "UPARROW" ? -1 : 0;
        if (step) {
            for (int n = k + step; n >= 0 && n < int(l.size()); n += step)
                if (l[size_t(n)]->type != Setting::Header) { k = n; break; }
            focus_ = l[size_t(k)];
            ui.reveal(scrollId, k ? at[size_t(k)] - 52 : 0, at[size_t(k)] + 44, q.h);
        }
        if (ui.key == "LEFTARROW") adjust(*focus_, -1);
        if (ui.key == "RIGHTARROW") adjust(*focus_, 1);
        if (ui.key == "ENTER" && (focus_->type == Setting::Colour || focus_->type == Setting::Model))
            colorVar_ = colorVar_ == focus_->var ? "" : focus_->var;
        if (ui.key == "BACKSPACE" && changed(*focus_)) set(focus_->var, sh.con->find(focus_->var)->def);
    }
    const float off = ui.scroll({q.x, q.y, q.w + 14, q.h}, total + 12, scrollId);
    ui.clip({q.x, q.y, q.w, q.h});
    for (size_t i = 0; i < l.size(); i++)
        if (at[i] - off < q.h && at[i] - off > -rowHeight(*l[i])) settingRow({q.x, q.y + at[i] - off, q.w, 0}, *l[i]);
    ui.unclip();
    return off;
}

void Menu::helpText(Rect q) {
    ui.box(q, bg);
    ui.rule(q.x, q.y, q.w);
    if (!focus_) return;
    ui.text(Font::Title, 20, q.x + 20, q.y + 14, focus_->label, hi);
    ui.text(Font::Mono, 15, q.x + q.w - 20, q.y + 17, focus_->var, mute, 2);
    std::string h = focus_->help;
    if (focus_->type == Setting::Style) for (auto& m : kMapStyles) if (var("ui_look") == m.name) h = m.about;
    if (focus_->var.ends_with("_sens") && focus_->var.starts_with("w_"))
        h += strf(" Now %.2f.", double(sh.con->find("sensitivity")->f * sh.con->find(focus_->var)->f / 100));
    ui.paragraph(Font::Body, 17, q.x + 20, q.y + 44, q.w - 40, h, dim);
}

Rect Menu::window() const {
    if (page != Settings || !find_.empty() || (tab != Presets && (tab < Video || tab > Hud))) return {};
    return {kPaneX - 20, 65, ui.W - kPaneX + 20, ui.H - 65 - kHelpH};
}

ClientGame::Preview Menu::preview() const {
    using P = ClientGame::Preview;
    return window().w <= 0 ? P::None : tab == Presets ? P::Fight : tab == Weapons && weapon_ == WP_LIGHTNING ? P::Beam : P::Enemy;
}

void Menu::settingsPage(Rect q) {
    // sections, with a search over all of them on top
    ui.field({q.x, q.y, 190, 36}, find_, "Find a setting");
    float y = q.y + 50;
    int to = -1;
    for (int i = 0; i < TabCount; i++) {
        const Rect b{q.x, y, 190, 36};
        const bool on = tab == i && find_.empty();
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        ui.text(Font::Strong, 19, q.x + 12, y + 7, kTabs[i], on ? ink : ui.hot(b) ? hi : dim);
        if (ui.clicked(b)) to = i;
        y += 36;
    }
    if (!ui.editing && !ask_.go && capture_.empty()) {
        if (ui.key == "PGDN") to = (tab + 1) % TabCount;
        if (ui.key == "PGUP") to = (tab + TabCount - 1) % TabCount;
        if (ui.key == "/") ui.editing = &find_;
    }
    if (to >= 0) {
        tab = to;
        find_.clear();
        ui.editing = nullptr;
        colorVar_.clear();
        capture_.clear();
        name_.clear();
        focus_ = nullptr;
        ui.key.clear();
    }
    if (find_.empty() && tab == Presets)
        hints({{"\u2191 \u2193 \u2190 \u2192", "try another one"}, {"Home", "your own look"}, {"PgUp PgDn", "section"}});
    else if (find_.empty() && (tab == Keys || tab == Configs || tab == Player))
        hints({{"PgUp PgDn", "section"}, {"/", "find"}});
    else
        hints({
            {"\u2191 \u2193", "setting"},
            {"\u2190 \u2192", "change"},
            {"Backspace", "reset"},
            {"PgUp PgDn", "section"},
            {"/", "find"}
        });
    const Rect left{kRowsX, q.y, kRowsW, q.h}, pane{kPaneX, q.y, ui.W - 48 - kPaneX, ui.H - kHelpH - q.y - 16},
        help{kPaneX - 20, ui.H - kHelpH, ui.W - kPaneX + 20, kHelpH};
    if (find_.empty()) {
        if (tab == Keys) { keysTab({kRowsX, q.y, ui.W - 48 - kRowsX, q.h}); return; }
        if (tab == Configs) { configsTab(left, {kPaneX, q.y, ui.W - 48 - kPaneX, q.h}); return; }
        if (tab == Presets) {
            ui.box({kPaneX - 20, 65, 1, ui.H - 65}, hair);
            presetsTab(left, help);
            return;
        }
        if (tab == Player) { playerTab(left, {kPaneX, q.y, ui.W - 48 - kPaneX, q.h}); return; }
    }
    std::vector<const Setting*> l;
    if (find_.empty()) {
        for (auto& s : tabSettings(tab)) if (shown(s)) l.push_back(&s);
        if (window().w > 0) ui.box({kPaneX - 20, 65, 1, ui.H - 65}, hair);
        float top = 0;
        if (tab == Weapons) top = weaponTop(left, q.y);
        if (tab == Crosshairs) top = crosshairTop(left, q.y);
        rows({left.x, left.y + top, left.w, left.h - top}, l, 530 + tab * 10);
        if (tab == Mouse) mousePane(pane);
        if (tab == Sound) soundPane(pane);
        if (tab == Network) networkPane(pane);
        if (tab == Crosshairs) crosshairPane(window());
        if (tab == Hud) {
            const Rect o = window();
            sh.game->hudPreview({o.x * ui.s, o.y * ui.s, o.w * ui.s, o.h * ui.s});
        }
    } else {
        const std::string f = lower(find_);
        for (int t = 0; t < TabCount; t++)
            for (auto& s : tabSettings(t))
                if (s.type != Setting::Header && lower(s.label + " " + s.help + " " + s.var + " " + kTabs[t]).find(f)
                    != std::string::npos)
                    l.push_back(&s);
        if (l.empty()) {
            ui.text(Font::Body, 19, left.x + 12, left.y + 6, "No setting is called that.", mute);
            focus_ = nullptr;
        } else
            rows(left, l, 690);
    }
    helpText(help);
}

// ---- weapons -----------------------------------------------------------------------------------------------------
float Menu::weaponTop(Rect q, float y) {
    const float w = q.w / float(std::size(kTuned));
    float x = q.x;
    for (int k : kTuned) {
        const Rect b{x, y, w, 62};
        const bool on = weapon_ == k;
        ui.box(b, on || ui.hot(b) ? hover : panel);
        if (on) ui.box({x, y + 37, w, 25}, hi);
        ui.image({x + w / 2 - 14, y + 4, 28, 28}, sh.game->weaponIcon(k), {255, 255, 255, 255});
        bool own = false;   // a mark on the ones that differ from the normal settings
        for (auto n : {"sens", "fov", "zoom", "crosshair"}) {
            const Cvar* c = sh.con->find(std::string("w_") + kWeaponKeys[k] + "_" + n);
            own |= c && c->value != c->def;
        }
        ui.text(Font::Strong, 15, x + w / 2, y + 39, Console::upper(kWeaponKeys[k]), on ? ink : own ? accent : dim, 1);
        if (ui.clicked(b)) {
            weapon_ = k;
            focus_ = nullptr;
            colorVar_.clear();
        }
        x += w;
    }
    ui.text(Font::Title, 21, q.x + 12, y + 78, kWeaponNames[weapon_], hi);
    return 112;
}

// ---- crosshair ---------------------------------------------------------------------------------------------------
float Menu::crosshairTop(Rect q, float y) {   // shapes to start from; your colours stay
    const float w = q.w / float(kCrosshairs.size());
    const Crosshair mine = crosshairFromSettings(*sh.con);
    const std::string now = crosshairCode(mine);
    for (size_t i = 0; i < kCrosshairs.size(); i++) {
        const Rect b{q.x + float(i) * w, y, w, 56};
        Crosshair c = kCrosshairs[i].second;
        c.color = mine.color;
        c.opacity = mine.opacity;
        c.dotColor = mine.dotColor;
        c.dark = mine.dark;
        const bool on = now == crosshairCode(c);
        ui.box(b, ui.hot(b) ? hover : panel, 0, on ? hi : clear, 2);
        Crosshair show = c;   // a black one would be lost on this background
        if (int(c.color.r) + c.color.g + c.color.b < 200) show.color = hi;
        drawCrosshairAt(ui.r, show, {}, {}, (b.x + w / 2) * ui.s, (b.y + 28) * ui.s, 0.9f);
        if (ui.hot(b)) ui.tooltip(kCrosshairs[i].first);
        if (ui.clicked(b)) { crosshairToSettings(*sh.con, c); sh.apply(); }
    }
    return 68;
}

void Menu::crosshairPane(Rect o) {
    const Crosshair now = crosshairFromSettings(*sh.con);
    // At rest as long as you change its shape. On a setting about hits it shows a short fight over and over: on target,
    // slipping off, a kill.
    bool hits = false;
    if (focus_)
        for (auto n : {"Hit", "hitMarker", "Kill", "Pulse"}) hits |= focus_->var.find(n) != std::string::npos;
    const double t = nsToMs(nowNs()), ph = std::fmod(t, 4300.0), t0 = t - ph;
    CrosshairState s;
    s.t = t;
    s.live = hits;
    if (ph < 1900) {
        int k = int(ph / 50);
        s.streak = 1 + k % 23;
        while (k % 6 == 4) k--;
        s.hitAt = t0 + k * 50;
    } else {
        s.hitAt = ph < 2900 ? t0 + 1850 : t0 + 2900;
        s.streak = ph < 2900 ? 18 : 1;
        if (ph >= 2900) s.killAt = t0 + 2900;
    }
    s.damage = ph > 2850 ? 80 : 6;
    drawCrosshairAt(ui.r, now, reactionFromSettings(*sh.con), s, (o.x + o.w / 2) * ui.s, (o.y + o.h * 0.5f) * ui.s,
        zoomCross_ ? 4.0f : 1.0f);
    const Rect strip{o.x, o.y + o.h - 52, o.w, 52};
    ui.box(strip, bg);
    if (const int c = ui.choice(o.x + 20, strip.y + 10, {"Real size", "4x"}, zoomCross_); c >= 0) zoomCross_ = c;
    ui.text(Font::Body, 17, o.x + 180, strip.y + 17, hits ? "While you hit" : "At rest", mute);
    float x = ui.W - 48;
    const std::string code = crosshairCode(now);
    if (ui.link(x, strip.y + 16, "Copy code", true)) { sh.copy(code); ui.toast("Crosshair code copied"); }
    const float fw = std::min(o.w * 0.34f, 260.0f), fx = x - fw - 8;
    if (ui.field({fx, strip.y + 10, fw, 32}, crossCode_, "Paste a code, then Enter")) {
        Crosshair c;
        if (crosshairFromCode(crossCode_, c)) {
            crosshairToSettings(*sh.con, c);
            sh.apply();
            crossCode_.clear();
            ui.editing = nullptr;
        } else
            ui.toast("That is not a crosshair code", bad);
    }
    const std::string v = std::string("w_") + kWeaponKeys[weapon_] + "_crosshair";
    x = fx - 20;
    if (o.w > 800 && ui.link(x, strip.y + 16, strf("Use for %s", Console::upper(kWeaponKeys[weapon_]).c_str()), true)) {
        set(v, code);
        ui.toast(std::string("Only used with the ") + kWeaponNames[weapon_] + " now");
    }
}

// ---- mouse -------------------------------------------------------------------------------------------------------
void Menu::mousePane(Rect q) {
    const float sn = std::max(sh.con->find("sensitivity")->f, 0.001f),
        yaw = std::max(std::fabs(sh.con->find("m_yaw")->f), 0.0001f), dpi = std::max(sh.con->find("ui_dpi")->f, 50.0f);
    ui.text(Font::Number, 58, q.x, q.y - 10, strf("%.1f cm", double(360 / (yaw * sn * dpi) * 2.54f)), accent);
    ui.text(Font::Body, 18, q.x, q.y + 58, "of mouse movement for a full turn", dim);
    float y = q.y + 126;
    ui.text(Font::Title, 21, q.x, y, "Coming from another game?", hi);
    y += 38;
    if (const int c = ui.choice(q.x, y, {"CS2, Apex", "Valorant", "Overwatch"}, senseGame_, q.w); c >= 0)
        senseGame_ = c;
    static const float per[3] = {0.022f, 0.07f, 0.0066f};
    y += 46;
    const bool enter = ui.field({q.x, y, 220, 36}, senseText_, "Your sensitivity there");
    const float there = float(atof(senseText_.c_str())), here = there * per[senseGame_] / yaw;
    if (ui.button({q.x + 232, y, 160, 36}, there > 0 ? strf("Use %.3f", double(here)) : "Use", Ui::Primary, there > 0)
        || (enter && there > 0)) {
        set("sensitivity", trimmed(here));
        ui.editing = nullptr;
    }
    y += 50;
    ui.paragraph(Font::Body, 17, q.x, y, std::min(q.w, 480.0f),
        "A full turn then takes the same hand movement as in that game.", mute);
}

// ---- sound -------------------------------------------------------------------------------------------------------
void Menu::soundPane(Rect q) {
    if (const int c = ui.choice(q.x, q.y, {"Hit sound", "Kill sound"}, killSound_, q.w, 36); c >= 0) killSound_ = c;
    const std::string v = killSound_ ? "cg_killSound" : "cg_hitSound", sw = killSound_ ? "cg_killBeep" : "cg_hitBeep";
    float lx = q.x + q.w;
    if (ui.link(lx, q.y + 8, "Open folder", true)) sh.openFolder(sh.home + "/sounds");
    if (ui.link(lx, q.y + 8, "Add a file", true))
        if (std::string f = sh.pickSound(); !f.empty()) {
            std::error_code ec;
            stdfs::create_directories(sh.home + "/sounds", ec);
            const stdfs::path to = stdfs::path(sh.home) / "sounds" / stdfs::path(f).filename();
            if (!stdfs::equivalent(f, to, ec)) stdfs::copy_file(f, to, stdfs::copy_options::overwrite_existing, ec);
            sh.game->forgetSounds();
            soundsAt_ = 0;
            if (stdfs::exists(to, ec)) {
                set(v, "file:" + to.filename().string());
                if (var(sw) == "0") set(sw, "1");
                sh.game->previewSound(killSound_);
            }
        }
    if (nowNs() - soundsAt_ > 1500000000LL) {
        soundsAt_ = nowNs();
        std::vector<std::string> f;
        std::error_code ec;
        for (auto& e : stdfs::directory_iterator(sh.home + "/sounds", ec)) {
            const std::string x = lower(e.path().extension().string());
            if (x == ".wav" || x == ".ogg" || x == ".mp3" || x == ".flac" || x == ".m4a" || x == ".wma")
                f.push_back(e.path().filename().string());
        }
        if (f != sounds_) { sounds_ = f; sh.game->forgetSounds(); }
    }
    std::vector<std::pair<std::string, std::string>> it{{"The game's own", ""}};
    for (auto& [k, l] : toneNames()) it.push_back({l, std::string("tone:") + k});
    for (auto& f : sounds_) it.push_back({f, "file:" + f});
    const Rect lv{q.x, q.y + 52, q.w, q.h - 52};
    const float off = ui.scroll(lv, float(it.size()) * 34, 9520);
    ui.clip(lv);
    const std::string cur = var(v);
    for (size_t i = 0; i < it.size(); i++) {
        const Rect b{q.x, lv.y + float(i) * 34 - off, q.w - 10, 34};
        const bool on = cur == it[i].second;
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        ui.textFit(Font::Strong, 18, b.x + 12, b.y + 7, b.w - 24, it[i].first, on ? ink : hi);
        if (ui.clicked(b)) {
            set(v, it[i].second);
            if (var(sw) == "0" || var(sw).empty()) set(sw, "1");
            sh.game->previewSound(killSound_);
        }
    }
    ui.unclip();
}

// ---- network -----------------------------------------------------------------------------------------------------
// Where the time goes between hand, screen and server, measured while it runs.
void Menu::networkPane(Rect q) {
    const DelayInfo d = sh.delays ? sh.delays() : DelayInfo{};
    const float hz = float(std::max(d.hz, 30)), mouse = d.mouseRate > 0 ? 500.0f / float(d.mouseRate) : 0,
        draw = d.draw + d.frame / 2, scan = 500 / hz + (d.path == 0 ? 1000 / hz : 0) + (d.vsync ? 500 / hz : 0);
    ui.text(Font::Number, 46, q.x, q.y - 8, strf("%.1f ms", double(mouse + draw + scan)), accent);
    ui.text(Font::Body, 18, q.x, q.y + 46, "from your hand to the screen", dim);
    if (d.match) {
        ui.text(Font::Number, 46, q.x + q.w * 0.5f, q.y - 8, strf("%.0f ms", double(d.key + d.ping / 2)), accent);
        ui.text(Font::Body, 18, q.x + q.w * 0.5f, q.y + 46, "from a key to the server", dim);
    }
    float y = q.y + 96;
    auto part = [&](const char* name, std::string value, const std::string& text, bool trouble) {
        ui.rule(q.x, y, q.w);
        ui.text(Font::Strong, 19, q.x, y + 10, name, hi);
        ui.text(Font::Number, 21, q.x + q.w, y + 9, value, trouble ? warn : hi, 2);
        y = std::max(ui.paragraph(Font::Body, 16, q.x, y + 34, q.w - 90, text, trouble ? warn : mute) + 6, y + 60);
    };
    part("Mouse", d.mouseRate ? strf("%.2f ms", double(mouse)) : "-",
        !d.mouseRate ? "Move the mouse to measure it."
        : strf("%d reports a second%s", d.mouseRate,
        d.mouseRate < 700 ? ". Set it to 1000 or more in the mouse's own software." : "."),
        d.mouseRate && d.mouseRate < 700);
    part("Frame", strf("%.1f ms", double(draw)),
        strf("%.0f frames a second, the picture is done %.2f ms after the mouse is read.",
        d.frame > 0 ? 1000 / double(d.frame) : 0, double(d.draw)), d.gpu > 3);
    part("Screen", strf("%.1f ms", double(scan)),
        strf("%d Hz. ", d.hz) + (d.vsync ? "Vertical sync makes frames wait." : d.path == 0
        ? "The picture takes a detour through the Windows desktop. Use fullscreen and close overlays."
        : "The picture goes straight to the screen."), d.vsync || d.path == 0);
    part("Sound", d.sound > 0 ? strf("%.1f ms", double(d.sound)) : "-",
        d.block > 4 ? strf("Your sound driver only takes blocks of %.0f ms. Windows' own driver often allows 3.",
        double(d.block)) : "Mixed at the last moment.", d.block > 4);
    if (!d.match) {
        ui.rule(q.x, y, q.w);
        ui.text(Font::Body, 16, q.x, y + 12, "Join a match to measure the connection.", mute);
        return;
    }
    part("Ping", strf("%.0f ms", double(d.ping)),
        "Only a nearer server, or a cable instead of Wi-Fi, makes it shorter.", d.ping > 90);
    part("Enemies on your screen", strf("%.0f ms", double(std::max(d.ping / 2 + d.view, 0.0f))),
        d.rewind > 78
        ? strf("How old their position is. The server looks back 75 ms and you need %.0f: aim slightly ahead.",
        double(d.rewind)) : "How old their position is. Your shots are judged by what you see.", d.rewind > 78);
}

// ---- keys --------------------------------------------------------------------------------------------------------
void Menu::giveKey(const std::string& k) {
    if (capture_.empty() || (k == "MOUSE1" && nowNs() - captureAt_ < 200000000LL)) return;
    const std::string cmd = capture_;
    capture_.clear();
    if (k == "ESCAPE") return;
    if (k == "BACKSPACE" || k == "DEL")
        sh.con->unbindCommand(cmd);
    else
        sh.con->bind(k, cmd);
    sh.rebind();
}

void Menu::keysTab(Rect q) {
    static const std::vector<std::pair<const char*, std::vector<std::pair<const char*, const char*>>>> g = {
        {"Movement", {
            {"Forward", "+forward"},
            {"Back", "+back"},
            {"Left", "+moveleft"},
            {"Right", "+moveright"},
            {"Jump", "+moveup"},
            {"Crouch", "+movedown"},
            {"Walk", "+speed"},
            {"Use item", "+button2"},
            {"Taunt", "+button3"}
        }},
        {"Weapons", {
            {"Fire", "+attack"},
            {"Zoom", "+zoom"},
            {"Lightning Gun", "weapon 6"},
            {"Rocket Launcher", "weapon 5"},
            {"Railgun", "weapon 7"},
            {"Plasma Gun", "weapon 8"},
            {"Shotgun", "weapon 3"},
            {"Grenade Launcher", "weapon 4"},
            {"Machine Gun", "weapon 2"},
            {"Heavy Machine Gun", "weapon 14"},
            {"Gauntlet", "weapon 1"},
            {"Last weapon", "weaplast"},
            {"Next weapon", "weapnext"},
            {"Previous weapon", "weapprev"},
            {"Lightning while held", "+weapon 6"},
            {"Rocket while held", "+weapon 5"},
            {"Rail while held", "+weapon 7"},
            {"Best close weapon", "weapon 6 8 3 5"},
            {"Best far weapon", "weapon 7 14 6 2"}
        }},
        {"Match and tools", {
            {"Scoreboard", "+scores"},
            {"Chat", "messagemode"},
            {"Team chat", "messagemode2"},
            {"Older messages", "+chat"},
            {"Ready", "readyup"},
            {"Vote yes", "vote yes"},
            {"Vote no", "vote no"},
            {"Drop weapon", "dropweapon"},
            {"Screenshot", "screenshot"},
            {"Console", "toggleconsole"},
            {"Fullscreen", "togglefullscreen"},
            {"Hitboxes in practice", "toggle cg_showHitbox"}
        }}
    };
    ui.text(Font::Body, 18, q.x, q.y,
        "Click an action, then press a key or mouse button. Delete clears it, Escape cancels.", dim);
    const float cw = (q.w - 80) / 3;
    for (size_t c = 0; c < g.size(); c++) {
        const float x = q.x + float(c) * (cw + 40);
        float y = q.y + 46;
        ui.text(Font::Title, 21, x + 12, y, g[c].first, hi);
        y += 36;
        for (auto& [l, cmd] : g[c].second) {
            const Rect b{x, y, cw, 36};
            const bool cap = capture_ == cmd;
            if (cap || ui.hot(b)) ui.box(b, cap ? hi : panel);
            ui.text(Font::Strong, 18, x + 12, y + 8, l, cap ? ink : dim);
            if (cap)
                ui.text(Font::Strong, 18, x + cw - 12, y + 8, "Press a key", ink, 2);
            else {
                std::string keys;
                int n = 0;
                for (auto& [k, v] : sh.con->binds)
                    if (std::string first = v.substr(0, v.find(';'));
                        iequals(first.substr(0, first.find_last_not_of(' ') + 1), cmd) && n++ < 2)
                        keys += (keys.empty() ? "" : ", ") + k;
                ui.text(Font::Strong, 18, x + cw - 12, y + 8, keys.empty() ? "-" : keys, keys.empty() ? mute : hi, 2);
            }
            if (ui.clicked(b)) { capture_ = cmd; captureAt_ = nowNs(); }
            y += 36;
        }
    }
}

// ---- player ------------------------------------------------------------------------------------------------------
void Menu::playerTab(Rect q, Rect p) {
    if (name_.empty() && ui.editing != &name_) name_ = var("name").empty() ? sh.steam->personaName() : var("name");
    float y = q.y;
    ui.textFit(Font::Display, 44, q.x + 12, y - 8, q.w - 24, name_.empty() ? "Your name" : name_, hi);
    y += 62;
    const bool enter = ui.field({q.x + 12, y, 420, 40}, name_, "Type a name");
    while (name_.size() > 35) name_.pop_back();
    const bool now = !name_.empty() && name_ != var("name");
    if (ui.button({q.x + 444, y, 120, 40}, "Save", Ui::Primary, now) || (enter && now)) {
        set("name", name_);
        ui.editing = nullptr;
        sh.identity();
        ui.toast("You are now " + name_ + "^7");
    }
    y += 54;
    ui.text(Font::Body, 17, q.x + 12, y + 5, "Colour from here on", mute);
    float x = q.x + 170;
    for (int k : {7, 1, 3, 2, 5, 4, 6, 0}) {
        const Rect b{x, y, 30, 30};
        ui.box(b, colorCode(char('0' + k)), 0, ui.hot(b) ? hi : hair);
        if (ui.clicked(b)) {
            if (name_.size() < 33) name_ += strf("^%d", k);
            ui.editing = &name_;
        }
        x += 34;
    }
    x += 14;
    if (sh.steam->ready() && ui.link(x, y + 5, "Use my Steam name")) {
        set("name", "");
        name_ = sh.steam->personaName();
        sh.identity();
    }
    y += 70;
    auto wheel = [&](const char* l, const char* v) {   // the game's own 26 weapon colours
        ui.text(Font::Strong, 18, q.x + 12, y + 7, l, dim);
        const int at = sh.con->find(v)->i;
        const float w = (q.w - 190) / 26;
        for (int i = 1; i <= 26; i++) {
            const Rect b{q.x + 178 + float(i - 1) * w, y, w, 34};
            ui.box(b, crosshairWheel(i));
            if (i == at) ui.box({b.x, b.y - 6, w, 4}, hi);
            if (ui.clicked(b)) { set(v, std::to_string(i)); sh.identity(); }
        }
        y += 52;
    };
    wheel("Rail colour", "color1");
    wheel("Second colour", "color2");
    ui.paragraph(Font::Body, 17, q.x + 12, y + 8, 560,
        "Name, model and colours are what others see. How you see them is under Enemies and team.", mute);
    // model
    playerModels();
    const std::string cur = lower(var("model")), base = cur.substr(0, cur.find('/')),
        skin = cur.find('/') == cur.npos ? "default" : cur.substr(cur.find('/') + 1);
    static const std::vector<std::string> sk = {"default", "red", "blue", "sport", "bright"};
    auto pick = [&](const std::string& m, const std::string& s) {
        const std::string v = s == "default" ? m : m + "/" + s;
        set("model", v);
        set("headmodel", v);
        sh.identity();
    };
    int si = -1;
    for (size_t i = 0; i < sk.size(); i++) if (sk[i] == skin) si = int(i);
    if (const int r = ui.choice(p.x, p.y, {"Default", "Red", "Blue", "Sport", "Bright"}, si, p.w, 36); r >= 0)
        pick(base, sk[size_t(r)]);
    const Rect lv{p.x, p.y + 52, p.w, p.h - 52};
    const int cols = std::max(int((p.w - 10) / 112), 2);
    const float w = (p.w - 10) / float(cols), h = w + 22;
    const float off = ui.scroll(lv, std::ceil(float(models_.size()) / float(cols)) * h, 9620);
    ui.clip(lv);
    for (size_t i = 0; i < models_.size(); i++) {
        const Rect b{lv.x + float(i % size_t(cols)) * w, lv.y + float(i / size_t(cols)) * h - off, w - 4, h - 4};
        if (b.y > lv.y + lv.h || b.y + b.h < lv.y) continue;
        const bool on = models_[i] == base;
        ui.box(b, on ? hi : ui.hot(b) ? hover : panel);
        const int ic = ui.r.registerMaterial("models/players/" + models_[i] + "/icon_default", Surface::Ui);
        if (ui.r.imageReady(ic)) ui.image({b.x + 2, b.y + 2, b.w - 4, b.w - 4}, ic, {255, 255, 255, 255});
        ui.textFit(Font::Strong, 15, b.x + b.w / 2, b.y + b.w - 1, b.w - 6, models_[i], on ? ink : dim, 1);
        if (ui.clicked(b)) pick(models_[i], skin);
    }
    ui.unclip();
}

// ---- configs -----------------------------------------------------------------------------------------------------
void Menu::offerConfig(const std::string& p) {
    ConfigFile c;
    if (!loadConfig(p, *sh.con, c)) {
        notice = "That file does not contain any Quake Live settings.";
        noticeBad = true;
        return;
    }
    c.owner = "Opened file";
    if (!configsRead_) { findAll(); configsRead_ = true; }
    std::erase_if(configs_, [&](auto& x) { return x.path == c.path; });
    configs_.insert(configs_.begin(), c);
    configSel_ = c.path;
    open(Settings);
    tab = Configs;
}

void Menu::saveConfigRow(Rect q) {
    const bool enter = ui.field({q.x, q.y, q.w - 132, 40}, saveName_, "Keep these settings under a name");
    if (!(ui.button({q.x + q.w - 120, q.y, 120, 40}, "Save", Ui::Secondary, !saveName_.empty())
        || (enter && !saveName_.empty())))
        return;
    std::string n;
    for (char ch : saveName_) if (isalnum(u8(ch)) || ch == ' ' || ch == '-' || ch == '_') n += ch;
    std::error_code ec;
    stdfs::create_directories(sh.home + "/configs", ec);
    if (n.empty() || !saveConfig(*sh.con, sh.home + "/configs/" + n + ".cfg")) { ui.toast("Could not save it", bad); return; }
    ui.toast("Saved as " + n);
    saveName_.clear();
    ui.editing = nullptr;
    findAll();
    for (auto& c : configs_) if (c.owner == "Saved by you" && iequals(c.name, n)) configSel_ = c.path;
}

void Menu::configsTab(Rect q, Rect p) {
    if (!configsRead_) { configsRead_ = true; findAll(); }
    ui.text(Font::Body, 18, q.x + 12, q.y + 8, "Every change is saved by itself. Quake Live configs work here too.", dim);
    float lx = q.x + q.w;
    if (ui.link(lx, q.y + 8, "Open the folder", true)) sh.openFolder(sh.home);
    if (ui.link(lx, q.y + 8, "Open a file", true)) if (std::string f = sh.pickFile(); !f.empty()) offerConfig(f);
    if (configSel_.empty() && !configs_.empty()) configSel_ = configs_[0].path;
    const Rect lv{q.x, q.y + 44, q.w, q.h - 100};
    int si = 0;
    for (size_t i = 0; i < configs_.size(); i++) if (configs_[i].path == configSel_) si = int(i);
    if (listKeys(si, int(configs_.size()), 505, 40, lv.h)) configSel_ = configs_[size_t(si)].path;
    const float off = ui.scroll(lv, float(configs_.size()) * 40, 505);
    ui.clip(lv);
    for (size_t i = 0; i < configs_.size(); i++) {
        auto& c = configs_[i];
        const Rect b{q.x, lv.y + float(i) * 40 - off, q.w - 10, 40};
        const bool on = int(i) == si;
        if (on || ui.hot(b)) ui.box(b, on ? hi : panel);
        ui.textFit(Font::Strong, 19, b.x + 12, b.y + 9, q.w * 0.55f, c.name, on ? ink : hi);
        const i64 d = (i64(::time(nullptr)) - c.time) / 86400;
        ui.text(Font::Body, 17, b.x + b.w - 12, b.y + 10, c.owner + (d < 1 ? ", today" : strf(", %d days ago", int(d))),
            on ? ink : mute, 2);
        if (ui.clicked(b)) configSel_ = c.path;
    }
    if (configs_.empty())
        ui.text(Font::Body, 19, q.x + 12, lv.y + 8, "No configs found in your Quake Live folder.", mute);
    ui.unclip();
    saveConfigRow({q.x, q.y + q.h - 44, q.w, 40});
    if (configs_.empty()) return;
    const ConfigFile& c = configs_[size_t(std::clamp(si, 0, int(configs_.size()) - 1))];
    ui.textFit(Font::Title, 26, p.x, p.y, p.w, c.name, hi);
    float y = p.y + 44;
    auto num = [&](const char* k) {
        const std::string v = c.get(k);
        return v.empty() ? "-" : trimmed(float(atof(v.c_str())));
    };
    auto fact = [&](const char* l, const std::string& v) {
        ui.text(Font::Body, 18, p.x, y, l, mute);
        ui.textFit(Font::Strong, 18, p.x + 190, y, p.w - 190, v, hi);
        y += 28;
    };
    fact("Sensitivity", num("sensitivity"));
    fact("Field of view", num("cg_fov"));
    fact("Walls", c.get("r_fullbright") == "1" ? "white" : atoi(c.get("r_picmip", "0").c_str()) > 4 ? "plain colours"
        : "textures");
    fact("Enemy", c.get("cg_forceenemymodel").empty() ? "their own model"
        : c.get("cg_forceenemymodel") + (c.get("cg_forceenemyskin").empty() ? "" : ", " + c.get("cg_forceenemyskin")));
    if (!c.get("cg_drawcrosshair").empty())
        fact("Crosshair", "number " + num("cg_drawcrosshair") + ", size " + num("cg_crosshairsize"));
    y += 20;
    ui.text(Font::Title, 21, p.x, y, "Take over", hi);
    y += 36;
    const bool ours = c.version > 0;
    int& parts = ours ? oursParts_ : parts_;
    for (auto& t : kSettingParts) {
        if (t.part == PART_SYSTEM && !ours) continue;
        int n = 0;
        if (t.part == PART_BINDS)
            n = int(c.data.binds.size());
        else
            for (auto& [k, v] : c.data.vars)
                if (settingPart(k) == t.part && (ours || fromQuakeLive(k))) { Cvar* x = sh.con->find(k); n += x && x->known; }
        const bool on = (parts & t.part) && n;
        if (ui.choice(p.x, y, {"No", "Yes"}, on, 120) >= 0 && n) parts ^= t.part;
        const float w = ui.text(Font::Strong, 18, p.x + 134, y + 6, t.title, n ? hi : mute);
        ui.textFit(Font::Body, 17, p.x + 146 + w, y + 7, p.w - 152 - w, n ? t.about : "not in this config", mute);
        y += 40;
    }
    if (!ours && c.unused)
        ui.paragraph(Font::Body, 16, p.x, y + 10, p.w,
            strf("%d settings stay out: what only the old engine uses, passwords, fps limits and network workarounds.",
            c.unused), mute);
    const float by = p.y + p.h - 92;
    auto after = [&] {
        sh.rebind();
        sh.apply();
        sh.identity();
        name_.clear();
    };
    if (ui.button({p.x, by, p.w, 50}, "Load", Ui::Primary)) {
        const ConfigFile pick = c;
        const int take = parts;
        std::error_code ec;
        stdfs::create_directories(sh.home + "/configs", ec);
        saveConfig(*sh.con, sh.home + "/configs/Before the last load.cfg");   // so that it can be undone tomorrow, too
        undo_ = sh.con->state();
        ui.toast(importConfig(pick, take, *sh.con));
        canUndo_ = true;
        after();
        findAll();
        return;
    }
    lx = p.x;
    if (canUndo_ && ui.link(lx, p.y + p.h - 26, "Undo")) {
        sh.con->restore(undo_);
        canUndo_ = false;
        after();
        ui.toast("Your previous settings are back");
    }
    if (c.owner == "Saved by you" && ui.link(lx, p.y + p.h - 26, "Save over it")) {
        const std::string path = c.path, name = c.name;
        ask_ = {"Save over " + name + "?", "It will hold your settings as they are now.", "Save", [this, path] {
            ui.toast(saveConfig(*sh.con, path) ? "Saved" : "Could not save it");
            findAll();
        }};
        return;
    }
    if (c.owner == "Saved by you" && ui.link(lx, p.y + p.h - 26, "Delete")) {
        const std::string path = c.path;
        ask_ = {"Delete " + c.name + "?", "The file is removed for good.", "Delete", [this, path] {
            std::error_code ec;
            stdfs::remove(path, ec);
            findAll();
            configSel_.clear();
        }};
    }
}
