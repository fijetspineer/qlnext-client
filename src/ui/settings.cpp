// The settings: a table of every option, the rows that show it, and the few tabs that need more than rows.
#include "ui/menu.h"
#include "render/styles.h"
#include <cctype>
#include <chrono>
#include <filesystem>
namespace stdfs = std::filesystem;
using namespace theme;

static const char* kTabs[Menu::TabCount] = {"Visual Presets", "Player Profile", "Mouse & Camera", "Video", "World", "Players", "Weapons",
    "Crosshair", "HUD", "Audio", "Network", "Key Bindings", "Configs"};
static constexpr float kRowsX = 312, kRowsW = 608, kPaneX = 968, kHelpH = 84, kRow = 50, kStyleRow = 56;
// Easy: what most people change, a handful on every page. The names say what is in there.
static const std::vector<std::pair<int, const char*>> kEasyTabs = {
    {Menu::Presets, "Presets"}, {Menu::World, "Map"}, {Menu::Enemies, "Enemies"}, {Menu::Weapons, "Weapons"}, {Menu::Crosshairs, "Crosshair"},
    {Menu::Hud, "HUD"}, {Menu::Sound, "Sound"}, {Menu::Mouse, "Mouse"}, {Menu::Video, "Display"}, {Menu::Keys, "Keys"}};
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
    auto P = [](const char* l, const char* help, const char* var, int art) {
        S s{S::Picture, l, help, var};
        s.art = art;
        return s;
    };
    static const Opt inHand = {{"Original", "0"}, {"Match Body", "1"}, {"Black", "2"}};
    static const std::vector<std::vector<S>> v = {
        {},
        {},
        {
            H("Mouse"),
            N("Sensitivity", "Same scale as Quake Live. Click the number to type it.", "sensitivity", 0.05f, 15, 0.05f,
                "%.2f"),
            N("Mouse DPI", "Only used to work out how far you move your hand for a full turn.", "ui_dpi", 200,
                6400, 50, "%.0f"),
            N("Mouse Acceleration", "0 is off.", "cl_mouseAccel", 0, 1, 0.01f, "%.2f"),
            C("Vertical Look", "", "m_pitch", {{"Normal", "0.022"}, {"Inverted", "-0.022"}}),
            T("Auto Bunny Hop", "", "cg_autoHop"),
            H("Zoom"),
            C("Zoom Mode", "Hold it, or press once to zoom in and again to zoom out.", "cg_zoomToggle",
                {{"Hold", "0"}, {"Toggle", "1"}}),
            N("Zoom FOV", "Smaller is closer.", "cg_zoomfov", 10, 90, 1, "%.0f"),
            C("Zoom Sensitivity", "Scaled follows the zoom. Classic is what Quake Live does at 0.", "cg_zoomSensitivity",
                {{"Classic", "0"}, {"Scaled", "1"}, {"Unchanged", "-1"}}),
            T("Zoom Animation", "Off changes the view in one step.", "cg_zoomScaling"),
            H("Camera"),
            N("Field of View", "Wider makes targets look slower and smaller. Weapons can have their own.", "cg_fov", 60,
                130, 1, "%.0f"),
            C("Aspect Ratio", "Stretching a narrower picture over the screen makes everyone look wider.", "r_aspect",
                {{"Normal", "0"}, {"4:3", "1"}, {"5:4", "2"}, {"16:10", "3"}}),
            N("View Bobbing", "How much the view moves with your steps. Quake Live has 0.25.", "cg_bob", 0, 1, 0.05f, "%.2f"),
            N("Damage Kick", "0 keeps your aim perfectly still.", "cg_kickScale", 0, 1, 0.05f, "%.2f")
        },
        { H("Display"), C("Display Mode", "Alt+Enter or F11 switches at any time. Fullscreen has no extra delay.", "r_fullscreen",
            {{"Windowed", "0"}, {"Fullscreen", "1"}}),
            C("FPS Limit", "Without a cap the picture is always the newest possible. A cap runs cooler.", "com_maxfps", {
            {"2x refresh", "0"},
            {"500", "500"},
            {"1000", "1000"},
            {"Unlimited", "-1"}
        }), T("VSync", "Removes tearing but adds delay.", "r_vsync"),
            C("Frame Pacing", "Auto pipelines for maximum FPS when your GPU is fast, and syncs on heavy scenes.",
                "r_lowLatency", {{"Auto (Fast)", "2"}, {"Max FPS", "0"}, {"Low Latency", "1"}}),
            C("Anti-Aliasing", "CMAA2 smooths edges at 1x speed with no blur. MSAA smooths sub-pixel detail.", "r_msaa",
            {{"Off", "1"}, {"CMAA2 (Fast)", "0"}, {"2x MSAA", "2"}, {"4x MSAA", "4"}, {"8x MSAA", "8"}}),
            N("Render Scale", "Below 1 is faster, above 1 is smoother.", "r_renderScale", 0.5f, 2, 0.1f, "%.1f"),
            H("Image"), N("Brightness", "", "r_brightness", 0.5f, 2, 0.05f, "%.2f"),
            N("Shadow Boost", "Brightens dark corners and leaves the rest alone.", "r_shadowLift", 0, 1, 0.05f,
            "%.2f"),
            N("Contrast", "", "r_contrast", 0.5f, 2, 0.05f, "%.2f"),
            N("Saturation", "0 is black and white.", "r_saturation", 0, 2.5f, 0.05f, "%.2f"),
            N("Sharpening", "", "r_sharpen", 0, 1.5f, 0.05f, "%.2f"),
            T("Bloom", "Glow around bright things.", "r_bloom"),
            N("Bloom Intensity", "", "r_bloomStrength", 0, 1.5f, 0.05f, "%.2f", "r_bloom") },
        {
            {S::Style, "Map Style",
                "Sets everything below at once. Your enemy colours, crosshair and sounds stay as they are.", "ui_look"},
            H("Surfaces"),
            C("Texture Quality", "Flat replaces every texture by its average colour.", "r_picmip",
                {{"Full", "0"}, {"Low", "4"}, {"Flat", "10"}}),
            C("Texture Filtering", "Sharpened adds detail and relief to the original art.", "r_textureQuality",
                {{"Original", "0"}, {"Filtered", "1"}, {"Sharpened", "2"}}),
            T("Fullbright Walls", "Every surface plain white, with its lighting kept.", "r_fullbright"),
            N("Wall Tint", "0 leaves walls alone, 1 replaces them. In between it tints them.", "r_wallTint",
                0, 1, 0.05f, "%.2f"),
            K("Wall Colour", "", "r_wallColor", "r_wallTint"),
            N("Floor Tint", "", "r_floorTint", 0, 1, 0.05f, "%.2f"),
            K("Floor Colour", "", "r_floorColor", "r_floorTint"),
            N("Ceiling Tint", "", "r_ceilingTint", 0, 1, 0.05f, "%.2f"),
            K("Ceiling Colour", "", "r_ceilingColor", "r_ceilingTint"),
            N("World Brightness", "Players stay as bright as they are.", "r_worldBrightness", 0.1f, 2.5f, 0.05f, "%.2f"),
            N("World Saturation", "Players keep their colours. 0 is grey.", "r_worldSaturation", 0, 2, 0.05f, "%.2f"),
            H("Materials"),
            P("Wall Material", "Lies on every wall. The tint above colours it.", "r_wallMaterial", 1),
            P("Floor Material", "", "r_floorMaterial", 1),
            P("Ceiling Material", "", "r_ceilingMaterial", 1),
            N("Material Size", "Larger is calmer.", "r_materialSize", 0.25f, 4, 0.05f, "%.2f"),
            N("Material Relief", "How deep joints and grain look. 0 is flat.", "r_materialRelief", 0, 2, 0.05f, "%.2f"),
            H("Sky"),
            P("Skybox", "Painted once by your graphics card, so it costs no fps.", "r_sky", 0),
            K("Sky Colour", "", "r_skyColor", "r_sky=1/14"),
            N("Sky Variation", "Every number is another version of the same sky.", "r_skySeed", 1, 99, 1, "%.0f", "r_sky>1&!r_sky>13"),
            N("Sky Direction", "Turns it, so its best side is where you look most.", "r_skyTurn", 0, 355, 5, "%.0f", "r_sky>1"),
            N("Sky Brightness", "A darker sky makes players in front of it easier to see.", "r_skyBrightness", 0.1f, 2, 0.05f, "%.2f", "!r_sky=1"),
            N("Sun Height", "In degrees. The colours of the sky follow from it.", "r_skySun", 2, 80, 1, "2=Automatic|%.0f", "r_sky>1&!r_sky>5"),
            N("Cloud Cover", "", "r_skyClouds", 0.05f, 1, 0.05f, "0.05=Automatic|%.2f", "r_sky>1&!r_sky>6"),
            C("Sky Resolution", "Pixels on each of its six sides. 4096 needs half a gigabyte on the card.", "r_skyDetail",
                {{"1024", "1024"}, {"2048", "2048"}, {"4096", "4096"}}, "r_sky>1"),
            H("Lighting"),
            C("Lighting Mode", "Smooth light has no hard shadows.", "r_vertexLight", {{"Shadows", "0"}, {"Smooth", "1"}}),
            N("Lightmap Intensity", "How strong the map's lamps are.", "r_mapOverBrightBits", 0, 4, 1, "%.0f"),
            N("Lightmap Cap", "Lower values tame glaring walls.", "r_mapOverBrightCap", 60, 255, 5, "%.0f"),
            N("Directional Shading", "Every wall direction gets its own brightness, so corners stay clear on plain walls.",
                "r_corners", 0, 1, 0.05f, "%.2f"),
            H("Edge Lines"),
            N("Edge Opacity", "Draws the map's corners like a technical drawing.", "r_edges", 0, 1, 0.05f, "%.2f"),
            K("Edge Colour", "", "r_edgeColor", "r_edges"),
            N("Edge Width", "In pixels, the same near and far.", "r_edgeWidth", 0.5f, 5, 0.25f, "%.2f", "r_edges"),
            H("Distance Fog"),
            N("Fog Density", "Only the map fades. Players far away stand out more.", "r_fade", 0, 1, 0.05f,
                "%.2f"),
            K("Fog Colour", "Looks best close to the colour of the sky.", "r_fadeColor", "r_fade"),
            N("Fog Distance", "Lightning reaches 768 units.", "r_fadeDistance", 300, 6000, 100, "%.0f", "r_fade"),
            H("Surface Grid"),
            C("Grid", "On plain surfaces it makes your own speed easier to feel.", "r_grid", {
                {"Off", "0"},
                {"Everywhere", "1"},
                {"Floors", "2"},
                {"Walls", "3"}
            }),
            C("Grid Type", "", "r_gridStyle",
                {{"Lines", "0"}, {"Crosses", "1"}, {"Dots", "2"}, {"Squares", "3"}}, "r_grid"),
            K("Grid Colour", "", "r_gridColor", "r_grid"),
            N("Grid Opacity", "", "r_gridStrength", 0, 1, 0.05f, "%.2f", "r_grid"),
            N("Grid Line Width", "", "r_gridWidth", 0.5f, 6, 0.25f, "%.2f", "r_grid&!r_gridStyle=3"),
            N("Grid Size", "In game units. A player is 30 wide.", "r_gridSize", 16, 256, 8, "%.0f", "r_grid"),
            H("Items"),
            T("Simple Items", "Icons instead of models.", "cg_simpleItems"),
            T("Fullbright Items", "Items ignore the light of the map, so none hides in a dark corner.", "cg_brightItems"),
            T("Item Timers", "Counts down where an item was picked up, on servers that allow it.", "cg_itemTimers")
        },
        {
            H("Enemies"),
            P("Player Material", "What enemies are made of. All of them keep your colours.", "cg_enemyStyle", 2),
            N("Skin Detail", "How much of the model's own texture shows through.", "cg_enemyDetail", 0, 1, 0.05f,
                "%.2f", "cg_enemyStyle"),
            {S::Model, "Force Model",
                "One model for everyone keeps size and movement familiar. The hitbox is the same for all of them.",
                "cg_forceEnemyModel"},
            C("Force Skin", "Bright skins take the colours below.", "cg_forceEnemySkin",
                {{"Default", ""}, {"Bright", "bright"}}),
            T("Scale Models to Hitbox", "Normalises every model to the 56-unit hitbox height like Quake Live.",
                "cg_scalePlayerModelsToBB"),
            K("Head Colour", "", "cg_enemyHeadColor"),
            K("Body Colour", "", "cg_enemyUpperColor"),
            K("Legs Colour", "", "cg_enemyLowerColor"),
            N("Outline Width", "A sharp line around the part of the enemy you can see. In pixels.", "cg_enemyOutline", 0, 6,
                0.5f, "%.1f"),
            K("Outline Colour", "", "cg_enemyOutlineColor", "cg_enemyOutline"),
            C("Weapon Visibility", "", "cg_enemyGun", inHand),
            N("Hit Flash", "The enemy lights up for a moment on each of your hits.", "cg_enemyHitFlash", 0, 1,
                0.05f, "%.2f"),
            T("Muzzle Light", "Guns light up the walls and floor while they fire.", "cg_weaponLight"),
            T("Crosshair Names", "", "cg_enemyCrosshairNames"),
            T("Hitbox Overlay",
                "Everything inside the line is a hit. Shown in demos, while watching and on your own server. It "
                "stays hidden " "in matches against others, because they do not have it and it could get you banned.",
                "cg_showHitbox"),
            K("Hitbox Colour", "", "cg_hitboxColor", "cg_showHitbox"),
            H("Teammates"),
            T("Team Overlay", "A short list at the left edge in team games.", "cg_drawTeamOverlay"),
            T("Teammate Names", "", "cg_teammateNames"),
            P("Player Material", "What teammates are made of.", "cg_teamStyle", 2),
            {S::Model, "Force Model", "Give your team another one than the enemies and you never mix them up.",
                "cg_forceTeamModel"},
            C("Force Skin", "Bright skins take the colours below.", "cg_forceTeamSkin",
                {{"Default", ""}, {"Bright", "bright"}}),
            K("Head Colour", "", "cg_teamHeadColor"),
            K("Body Colour", "", "cg_teamUpperColor"),
            K("Legs Colour", "", "cg_teamLowerColor"),
            N("Outline Width", "", "cg_teamOutline", 0, 6, 0.5f, "%.1f"),
            K("Outline Colour", "", "cg_teamOutlineColor", "cg_teamOutline"),
            C("Weapon Visibility", "", "cg_teamGun", inHand),
            H("Corpses"),
            T("Corpse Visibility", "", "cg_deadBodies"),
            T("Corpse Darkening", "So they do not look like targets.", "cg_deadBodyDarken", "cg_deadBodies"),
            T("Gibs", "", "cg_gibs"),
            T("Blood Effects", "", "cg_impactSparks")
        },
        {},
        {
            H("Shape"),
            S{S::Shape, "Crosshair Style", "The first row is drawn sharp at every size. The numbers are Quake Live's own.",
                "cg_drawCrosshair"},
            N("Crosshair Size", "The same scale as in Quake Live.", "cg_crosshairSize", 4, 100, 1, "%.0f", "cg_drawCrosshair"),
            N("Thickness", "", "cg_crosshairThickness", 1, 8, 1, "%.0f", "cg_drawCrosshair>31"),
            N("Centre Gap", "A wider gap hides less of the target.", "cg_crosshairGap", 0, 20, 1, "%.0f",
                "cg_drawCrosshair>31&!cg_drawCrosshair>34"),
            T("Centre Dot", "", "cg_crosshairDot", "cg_drawCrosshair>31"),
            T("Outline", "Keeps it visible on any wall.", "cg_crosshairOutline", "cg_drawCrosshair>29"),
            K("Crosshair Colour", "Cyan and green stand out on most maps.", "cg_crosshairRGB", "cg_drawCrosshair"),
            H("Hits"),
            C("Hit Feedback", "What the crosshair does while you hit.", "cg_crosshairHitStyle",
                {{"Off", "0"}, {"Colour", "1"}, {"Pulse", "2"}, {"Both", "3"}}, "cg_drawCrosshair"),
            K("Hit Colour", "Pick something far from your normal colour, so you notice it without looking.", "cg_crosshairHitRGB",
                "cg_drawCrosshair&cg_crosshairHitStyle&!cg_crosshairHitStyle=2"),
            N("Hit Feedback Hold", "How long it stays after your last hit. At 0 it ends with the first shot that misses.", "cg_crosshairHitTime",
                0, 500, 10, "%.0f ms", "cg_drawCrosshair&cg_crosshairHitStyle"),
            C("Hit Marker", "Four short lines around the crosshair.", "cg_hitMarker",
                {{"Off", "0"}, {"Hits and Kills", "1"}, {"Kills", "2"}})
        },
        {
            H("General"),
            C("HUD Style", "Simple is the plain one with white numbers. Full adds bars, accuracy, scores and a kill feed.", "cg_hudStyle",
                {{"Simple", "0"}, {"Full", "1"}}),
            S{S::Button, "Element Positions", "Drag everything on the screen to where you want it.", "cg_hudPlaces", {}, 0, 1, 1, "Move", "cg_hudStyle"},
            S{S::Button, "Element Positions", "Drag everything on the screen to where you want it.", "cg_hudPlacesSimple", {}, 0, 1, 1, "Move", "!cg_hudStyle"},
            C("HUD Layout", "Lightning shows only what matters while tracking. Automatic picks it on LG servers.", "ui_hud",
                {{"Automatic", "0"}, {"Lightning", "1"}, {"Classic", "2"}}, "cg_hudStyle"),
            C("Health Display", "A full bar is always 200. Red is what you lost in the last second, green what you won. Rings sit around the crosshair.", "cg_hudVitals", {
                {"Bars", "0"},
                {"Numbers", "1"},
                {"Rings", "2"},
                {"Hidden", "3"}
            }, "cg_hudStyle"),
            K("Health Colour", "Still turns yellow and red when it gets low. Automatic is white, with blue above 100.", "cg_hudHealthColor", "cg_hudStyle", true),
            K("Armour Colour", "Lightning servers have no armour, so health takes the whole width there.", "cg_hudArmorColor", "cg_hudStyle", true),
            N("HUD Scale", "", "cg_hudScale", 0.6f, 1.6f, 0.05f, "%.2f"),
            N("Panel Opacity", "How dark the panels are.", "cg_hudOpacity", 0, 1, 0.05f, "%.2f", "cg_hudStyle"),
            K("Text Colour", "", "cg_hudColor", "cg_hudStyle", true),
            K("Accent Colour", "Your damage, accuracy and score.", "cg_hudAccent", "cg_hudStyle", true),
            H("Lightning Gun"),
            T("Accuracy Panel", "Accuracy, damage and the last 40 shots of the current fight.", "cg_lgPanel", "!ui_hud=2&cg_hudStyle"),
            T("Fight Summary", "", "cg_lgRecap", "cg_hudStyle"),
            T("Hit Streak Counter", "Hits in a row, next to the crosshair.", "cg_streakCounter", "cg_hudStyle"),
            H("Damage"),
            T("Damage Numbers", "", "cg_damagePlum"),
            C("Damage Number Mode", "One total adds up a whole beam.", "cg_damagePlumMode", {{"Per Hit", "0"}, {"Cumulative", "1"}},
                "cg_damagePlum"),
            N("Damage Number Size", "", "cg_damagePlumSize", 0.5f, 2.5f, 0.1f, "%.1f", "cg_damagePlum"),
            K("Damage Number Colour", "Automatic colours them by damage.", "cg_damagePlumColor", "cg_damagePlum", true),
            T("Damage Direction Indicator", "A short arc around the crosshair points to the attacker.",
                "cg_damageDirection", "cg_hudStyle"),
            H("Elements"),
            T("Scoreboard Bar", "", "cg_hudTop"),
            T("Kill Feed", "", "cg_hudKillFeed", "cg_hudStyle"),
            T("Item Pickup Notifications", "Not shown on lightning servers.", "cg_drawItemPickups", "cg_hudStyle"),
            T("Medal Display", "", "cg_drawRewards", "cg_hudStyle"),
            T("Warmup Messages", "What the match is waiting for, and the key to get ready.", "cg_drawPregameMessages", "cg_hudStyle"),
            T("Frag Messages", "", "cg_drawFragMessages", "cg_hudStyle"),
            T("Chat Messages", "Typing still works when it is off.", "cg_hudChat"),
            C("Weapon Bar", "", "cg_weaponBar", {{"Off", "0"}, {"Bottom", "1"}, {"Left", "2"}, {"Right", "3"}}, "!ui_hud=1&cg_hudStyle"),
            C("Speedometer", "How fast you move. The graph shows the last five seconds, with a line at running speed.", "cg_speedometer", {{"Off", "0"}, {"Number", "1"}, {"Graph", "2"}}),
            C("Network Graph", "", "cg_lagometer", {{"Off", "0"}, {"Text", "1"}, {"Graph", "2"}}),
            T("FPS Counter", "", "cg_drawFPS"),
            T("Local Time", "", "cg_drawClock", "cg_hudStyle"),
            C("Key Overlay", "Useful for looking at your strafes again.", "cg_drawInputCmds",
                {{"Off", "0"}, {"On", "1"}, {"Spectating", "2"}}, "cg_hudStyle"),
            C("Match Timer", "Time left needs a match with a time limit.", "cg_levelTimerDirection", {{"Countdown", "1"}, {"Elapsed", "0"}}),
            N("Key Overlay Size", "", "cg_drawInputCmdsSize", 10, 60, 1, "%.0f", "cg_drawInputCmds&cg_hudStyle")
        },
        {
            H("Output"),
            S{S::Style, "Audio Preset", "Sets every volume at once. Your hit and kill sounds stay as you picked them.", "ui_sound"},
            N("Master Volume", "", "s_volume", 0, 1, 0.02f, "%.2f"),
            C("Audio Output",
                "Headphones adds the tiny delays and dullness your ears use to tell left from right, front " "from back and above from below.", "s_headphones", {{"Speakers", "0"}, {"Headphones", "1"}}),
            H("Hit Sounds"),
            C("Hit Sound", "The game's own change with damage. A sound picked on the right replaces them.",
                "cg_hitBeep", {
                {"Off", "0"},
                {"Single Tone", "1"},
                {"By Damage", "2"},
                {"Reversed", "3"}
            }),
            C("Lightning Hits", "Beeps are one for every hit. A steady tone goes on for as long as you hit, so a miss is a gap you hear at once.",
                "cg_hitTone", {{"Beeps", "0"}, {"Steady, Soft", "1"}, {"Steady, Bright", "2"}}, "cg_hitBeep"),
            C("Hit Sound Timing",
                "Instant sounds when your beam touches an enemy on your screen. Confirmed waits for the server, "
                "about " "one ping.", "cg_hitTiming", {{"Instant", "1"}, {"Confirmed", "0"}}, "cg_hitBeep"),
            N("Hit Sound Volume", "", "cg_hitVolume", 0, 3, 0.05f, "%.2f", "cg_hitBeep"),
            N("Hit Sound Pitch", "", "cg_hitTune", 0.4f, 2.5f, 0.05f, "%.2f", "cg_hitBeep"),
            C("Dynamic Pitch", "With the streak it climbs on every hit in a row, so you hear how well you track.",
                "cg_hitPitch", {{"Nothing", "0"}, {"Damage", "1"}, {"Streak", "2"}}, "cg_hitBeep"),
            C("Kill Sound", "The game's own eight. A sound picked on the right replaces them.", "cg_killBeep",
                {{"Off", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}, {"8", "8"}}),
            N("Kill Sound Volume", "", "cg_killVolume", 0, 3, 0.05f, "%.2f", "cg_killBeep"),
            N("Kill Sound Pitch", "", "cg_killTune", 0.4f, 2.5f, 0.05f, "%.2f", "cg_killBeep"),
            H("Getting Hit"),
            T("Your Pain Sound", "Your character cries out when you take damage, as in Quake Live. The volume is Player Voice Volume.", "cg_ownPain", "s_voices"),
            H("Announcer"),
            C("Announcer Voice", "Countdown, time left, votes and the end of a match.", "cg_announcer",
                {{"Off", "0"}, {"Standard", "1"}, {"Evil", "2"}, {"Female", "3"}}),
            N("Announcer Volume", "", "s_announcerVolume", 0, 2, 0.05f, "%.2f", "cg_announcer"),
            T("Lead Change Calls", "", "cg_announcerLeadsVO", "cg_announcer"),
            T("Tie Calls", "", "cg_announcerTiesVO", "cg_announcer"),
            T("Medal Calls", "Impressive, Excellent and so on.", "cg_announcerRewardsVO", "cg_announcer"),
            T("Last Standing Call", "", "cg_announcerLastStandingVO", "cg_announcer"),
            T("End Buzzer", "", "cg_buzzerSound"),
            H("Volume Mixer"),
            C("Audio Isolation", "From the first hit until one of you dies, nobody else makes a sound. Whoever hurts you is heard all "
                "the same.", "cg_isolate", {{"Off", "0"}, {"LG Servers", "1"}, {"All FFA", "2"}}),
            T("Low Ammo Warning", "", "cg_lowAmmoWarningSound"),
            T("Chat Beep", "A beep for every message.", "cg_chatbeep"),
            T("Team Chat Beep", "", "cg_teamChatBeep"),
            N("Enemy Weapon Volume", "", "s_enemyWeapons", 0, 2, 0.05f, "%.2f"),
            N("Weapon Volume", "", "s_weapons", 0, 2, 0.05f, "%.2f"),
            N("LG Hum Volume", "", "s_beamHum", 0, 1, 0.05f, "%.2f"),
            N("Footstep Volume", "", "s_steps", 0, 2, 0.05f, "%.2f"),
            N("Player Voice Volume", "Pain, jumps and taunts.", "s_voices", 0, 2, 0.05f, "%.2f"),
            N("Item Volume", "", "s_items", 0, 2, 0.05f, "%.2f"),
            N("Ambient Volume", "Wind, machines and hums of the map. 0 removes them.", "s_ambient", 0, 1, 0.05f, "%.2f"),
            N("Effects Volume", "Teleporters, jump pads and messages.", "s_other", 0, 2, 0.05f, "%.2f")
        },
        { H("Prediction"), C("Enemy Prediction",
            "The server judges your shots by what you saw, but only looks back 75 ms. Automatic moves "
            "enemies forward by " "what your ping needs.", "cl_viewAhead", {
            {"Automatic", "-1"},
            {"Off", "0"},
            {"10 ms", "10"},
            {"20 ms", "20"}
        }), C("Replay Timing",
            "As Seen puts enemies where they were on your screen, so in a replay hits look like hits. Also used while you follow somebody.", "cg_replayTiming",
            {{"As Seen", "1"}, {"Server Time", "0"}}), C("Projectile Prediction",
            "Draws enemy projectiles where they will be when your dodge reaches the server, so dodging looks "
            "the way it " "works.", "cg_projectileNudge", {
            {"Automatic", "-1"},
            {"Off", "0"},
            {"40 ms", "40"},
            {"80 ms", "80"}
        }),
            T("Weapon Prediction",
            "Your rail beams, rockets, plasma and grenades appear when you fire, not one ping later.",
            "cg_predictWeapons"), C("Command Rate", "How often your movement is sent, whatever your frame rate.",
            "cl_cmdrate", {{"125", "125"}, {"250", "250"}}), H("Updates"),
            T("Check for Updates", "Asks GitHub once at the start. A button appears in the menu when there is a new version.", "cl_checkUpdates"),
            H("Connection Quality"),
            N("Packet Duplication", "Repeats recent commands. Raise it if packets get lost.", "cl_packetdup", 0, 5, 1,
            "%.0f"), N("Extra Interpolation", "Delays enemies to hide an unsteady connection. Keep it at 0 if you can.",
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
        200, 1, "%.0f%%"), N("Field of View", "", k + "fov", 59, 130, 1, "59=Same|%.0f"),
        N("Zoom FOV", "", k + "zoom", 9, 90, 1, "9=Same|%.0f"),
        C("Crosshair Style", "A shape of its own for this weapon, in your normal size and colour.", k + "crosshair",
            {{"Same", ""}, {"Dot", "30"}, {"Square", "31"}, {"Cross", "32"}, {"T", "33"}, {"Circle", "35"}}) };
    auto add = [&](std::initializer_list<S> l) { g.insert(g.end(), l); };
    if (weapon_ == WP_LIGHTNING)
        add({
            H("Lightning Beam"),
            C("Beam Style", "The game's uses the original picture and any beam pack you installed.", "cg_beam",
                {{"Classic", "0"}, {"Line", "1"}, {"Hidden", "7"}}),
            C("Beam Texture", "Number 3 is the one the no-beam pack replaces.", "cg_lightningStyle",
                {{"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}}, "!cg_beam"),
            K("Beam Colour", "", "cg_beamColor", "!cg_beam=7"),
            N("Beam Width", "", "cg_beamWidth", 1, 30, 0.5f, "%.1f", "!cg_beam=7"),
            N("Beam Opacity", "A faint beam hides less of your target.", "cg_beamOpacity", 0.05f, 1, 0.05f, "%.2f",
                "!cg_beam=7"),
            C("Beam Origin", "", "cg_beamStart", {{"Gun", "0"}, {"Centre", "1"}, {"Left", "2"}}, "!cg_beam=7"),
            T("Hit Beam Colour", "You see that you are on target without looking elsewhere.", "cg_beamHit",
                "!cg_beam=7"),
            K("Hit Colour", "", "cg_beamHitColor", "cg_beamHit&!cg_beam=7"),
            T("Impact Effect", "Off keeps the target fully visible.", "cg_lightningImpact"),
            H("Enemy Beams"),
            C("Beam Style", "", "cg_enemyBeam", {{"Same as Mine", "-1"}, {"Classic", "0"}, {"Line", "1"}}),
            K("Beam Colour", "", "cg_enemyBeamColor", "!cg_enemyBeam=-1"),
            N("Beam Width", "", "cg_enemyBeamWidth", 1, 30, 0.5f, "%.1f", "!cg_enemyBeam=-1")
        });
    if (weapon_ == WP_RAILGUN)
        add({ H("Rail Trail"), C("Trail Style", "Its colour is under Player.", "cg_railStyle",
            {{"Classic", "0"}, {"Line", "1"}}), N("Trail Width", "", "cg_railWidth", 1, 30, 1, "%.0f"),
            N("Trail Duration", "", "cg_railTrailTime", 50, 3000, 50, "%.0f ms") });
    if (weapon_ == WP_ROCKET) add({H("Rocket Launcher"), N("Smoke Trail Size", "", "cg_smokeRadius_RL", 0, 64, 4, "%.0f")});
    if (weapon_ == WP_GRENADE) add({H("Grenade Launcher"), N("Smoke Trail Size", "", "cg_smokeRadius_GL", 0, 64, 4, "%.0f")});
    add({ H("Viewmodel"), T("Show Viewmodel", "", "cg_drawGun"),
        T("Muzzle Flash", "", "cg_muzzleFlash", "cg_drawGun"),
        N("Viewmodel Scale", "", "cg_gunSize", 0.4f, 1.6f, 0.05f, "%.2f", "cg_drawGun"),
        N("Weapon Bobbing", "", "cg_gunBob", 0, 2, 0.1f, "%.1f", "cg_drawGun"),
        N("Offset X (Forward)", "", "cg_gunX", -10, 10, 0.5f, "%.1f", "cg_drawGun"),
        N("Offset Y (Sideways)", "", "cg_gunY", -10, 10, 0.5f, "%.1f", "cg_drawGun"),
        N("Offset Z (Up)", "", "cg_gunZ", -10, 10, 0.5f, "%.1f", "cg_drawGun"),
        T("Auto Switch When Empty", "", "cg_switchOnEmpty"),
        H("Projectiles"),
        K("Projectile Colour", "One colour for all of them, or the originals.", "cg_projectileColor", "", true),
        N("Explosion Scale", "Smaller ones hide less. Damage and range stay the same.", "cg_explosionSize", 0.2f, 1.5f,
        0.1f, "%.1f") });
    return g;
}

const std::vector<Menu::Setting>& Menu::easySettings(int t) {
    static std::map<int, std::vector<Setting>> all;
    if (all.empty()) {
        static const std::pair<int, std::vector<const char*>> pages[] = {
            {World, {"ui_look", "r_wallMaterial", "r_sky", "r_skyColor", "r_skySeed", "r_brightness", "r_shadowLift", "r_worldSaturation"}},
            {Enemies, {"cg_forceEnemyModel", "cg_enemyStyle", "cg_enemyUpperColor", "cg_enemyOutline", "cg_enemyOutlineColor", "cg_deadBodies"}},
            {Weapons, {"cg_drawGun", "cg_beam", "cg_beamColor", "cg_beamOpacity", "cg_beamHit", "cg_lightningImpact"}},
            {Crosshairs, {"cg_drawCrosshair", "cg_crosshairSize", "cg_crosshairRGB", "cg_crosshairHitStyle", "cg_crosshairHitRGB", "cg_crosshairHitTime"}},
            {Hud, {"cg_hudStyle", "cg_hudPlaces", "cg_hudPlacesSimple", "cg_speedometer", "cg_drawFPS", "cg_lagometer", "cg_damagePlum", "cg_hudChat"}},
            {Sound, {"ui_sound", "s_volume", "cg_hitTone", "cg_hitVolume", "cg_ownPain", "s_headphones"}},
            {Mouse, {"sensitivity", "cg_fov", "cg_zoomfov", "cg_zoomToggle", "cl_mouseAccel"}},
            {Video, {"r_fullscreen", "com_maxfps", "r_msaa", "r_vsync"}}
        };
        const int was = weapon_;
        weapon_ = WP_LIGHTNING;
        for (auto& [tab_, vars] : pages)
            for (auto* v : vars)
                for (int k = 0; k < TabCount; k++) {
                    auto& l = tabSettings(k);
                    const auto i = std::find_if(l.begin(), l.end(), [&](auto& s) { return s.var == v && s.type != Setting::Header; });
                    if (i == l.end()) continue;
                    Setting s = *i;
                    if (s.var == "cg_enemyUpperColor") {
                        s.label = "Enemy Colour";
                        s.help = "Head, body and legs in one bright colour.";
                        s.also = {"cg_enemyHeadColor", "cg_enemyLowerColor"};
                    }
                    if (s.var == "cg_forceEnemyModel") s.label = "Enemy Model";
                    if (s.var == "cg_enemyStyle") s.label = "Enemy Material";
                    if (s.var == "r_wallMaterial") {
                        s.label = "World Material";
                        s.help = "Lies on walls, floors and ceilings. Advanced has one for each.";
                        s.also = {"r_floorMaterial", "r_ceilingMaterial"};
                    }
                    if (s.var == "cg_beam") s.label = "Lightning Beam";
                    if (s.var == "cg_drawGun") s.label = "Show Your Weapon";
                    if (s.var == "cg_lagometer") { s.type = Setting::Toggle; s.label = "Connection Graph"; }
                    all[tab_].push_back(std::move(s));
                    break;
                }
        weapon_ = was;
    }
    return all[t];
}

static const std::vector<MapStyle>& styles(const std::string& v) { return v == "ui_sound" ? kSoundStyles : kMapStyles; }

std::string Menu::styleNow(const Setting& s) const {
    for (auto& m : styles(s.var)) {
        if (s.var != "ui_sound") { if (var(s.var) == m.name) return m.name; continue; }
        bool same = true;   // by what is set, not by what it was called
        for (size_t i = 0; same && m.commands[i];) {
            const std::string all = m.commands;
            const size_t e = std::min(all.find(';', i), all.size());
            const auto a = Console::split(all.substr(i, e - i));
            if (a.size() > 1 && sh.con->find(a[0]) && std::fabs(sh.con->find(a[0])->f - float(atof(a[1].c_str()))) > 0.001f) same = false;
            i = e + (e < all.size());
        }
        if (same) return m.name;
    }
    return "";
}

void Menu::pickStyle(const Setting& s, int k) {
    auto& l = styles(s.var);
    k = std::clamp(k, 0, int(l.size()) - 1);
    if (s.var == "ui_sound") {
        sh.con->exec(l[size_t(k)].commands);
        if (k && var("cg_hitBeep") == "0") sh.con->set("cg_hitBeep", "1");   // all of these are about hearing your hits
    } else
        useStyle(*sh.con, l[size_t(k)].commands);
    set(s.var, l[size_t(k)].name);
}

bool Menu::sectionOpen(int t, const std::string& n, bool first) const {   // the first one of a page is open until you close it
    const std::string k = std::to_string(t) + n;
    return first ? !folded_.count(k) : opened_.count(k) > 0;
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
        const size_t eq = p.find_first_of("=>");
        Cvar* c = sh.con->find(p.substr(0, eq));
        const bool yes = c && (eq == p.npos ? !c->value.empty() && c->value != "0"
            && (c->f != 0 || !isdigit(u8(c->value[0]))) : p[eq] == '>' ? c->f > float(atof(p.c_str() + eq + 1))
            : ("/" + p.substr(eq + 1) + "/").find("/" + c->value + "/") != p.npos);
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
    if (m.empty()) return "Player Default";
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

static constexpr int kModelCols = 10, kShapeCols = 10;
static constexpr int kArtCols[3] = {4, 6, 7};
static constexpr float kArtRow[3] = {106, 112, 98};

static float artHeight(const auto& s, size_t n) {
    return 10 + std::ceil(float(n) / float(kArtCols[s.art])) * kArtRow[s.art] + (s.art ? 0.0f : 36.0f);
}

float Menu::rowHeight(const Setting& s) const {
    if (s.type == Setting::Header) return 58;
    if (s.type == Setting::Shape) return kRow + 4 * 58 + 12;
    if (s.type == Setting::Style) return kRow - 6 + float(styles(s.var).size()) * kStyleRow + 14;
    if (colorVar_ != s.var) return kRow;
    if (s.type == Setting::Picture) return kRow + artHeight(s, artOf(s).size());
    if (s.type == Setting::Colour) return kRow + 244;
    return s.type == Setting::Model ? kRow + 12 + std::ceil(float(models_.size() + 1) / kModelCols) * 92 : kRow;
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
    else if (s.type == Setting::Shape) {   // in the order they are shown
        const auto& l = crosshairOrder();
        const int k = int(std::find(l.begin(), l.end(), c->i) - l.begin());
        set(s.var, std::to_string(l[size_t(std::clamp(k + dir, 0, int(l.size()) - 1))]));
    } else if (s.type == Setting::Choice) {
        int k = 0;
        for (size_t i = 0; i < s.opt.size(); i++) if (iequals(c->value, s.opt[i].second)) k = int(i);
        set(s.var, s.opt[size_t(std::clamp(k + dir, 0, int(s.opt.size()) - 1))].second);
    } else if (s.type == Setting::Picture) {
        const auto l = artOf(s);
        pickArt(s, l[size_t(std::clamp(artNow(s, l) + dir, 0, int(l.size()) - 1))]);
    } else if (s.type == Setting::Model) {
        auto& m = playerModels();
        const int k = int(std::find(m.begin(), m.end(), modelOnly(c->value)) - m.begin());
        const int now = k < int(m.size()) ? k + 1 : 0, n = std::clamp(now + dir, 0, int(m.size()));
        if (n != now) forceModel(s.var, n ? m[size_t(n - 1)] : "");
    } else if (s.type == Setting::Style) {
        int k = -1;
        const std::string now = styleNow(s);
        for (size_t i = 0; i < styles(s.var).size(); i++) if (now == styles(s.var)[i].name) k = int(i);
        pickStyle(s, k + dir);
    }
}

// A name on the left, its control at the right edge. Nothing has a frame until you point at it.
float Menu::settingRow(Rect q, const Setting& s) {
    const bool open = (s.type == Setting::Colour || s.type == Setting::Model || s.type == Setting::Picture) && colorVar_ == s.var;
    const float h = rowHeight(s), right = q.x + q.w - 16, cw = 316, y = q.y + 9;
    const Rect b{q.x, q.y, q.w, h};
    if (ui.moved && ui.hot(b)) focus_ = &s;
    const bool on = focus_ == &s;
    if (on) ui.box({q.x, q.y + 1, q.w, h - 2}, {21, 23, 26, 255}, theme::round);
    Cvar* c = sh.con->find(s.var);
    if (!c) return h;
    auto from = foundIn_.find(&s);
    const bool two = from != foundIn_.end(), off = changed(s);
    ui.textFit(Font::Strong, 19, q.x + 16, q.y + (two ? 5 : 14), q.w - cw - 40, s.label, on ? hi : dim);
    if (two) ui.textFit(Font::Body, 15, q.x + 16, q.y + 27, q.w - cw - 40, from->second, mute);
    if (advanced() && off) ui.box({q.x + 4, q.y + 21, 5, 5}, accent, 2.5f);
    const int i = (ui.id(s.var) & 0x3fffff) * 64 + (1 << 28);
    if (s.type == Setting::Shape)
        crosshairGrid({q.x + 16, q.y + kRow - 2, q.w - 32, 4 * 58});
    else if (s.type == Setting::Toggle) {
        const bool v = !c->value.empty() && c->value != "0";
        if (ui.toggle(right, q.y + 12, v)) put(s, v ? "0" : "1");
    } else if (s.type == Setting::Button) {
        if (ui.button({right - 110, y - 1, 110, 34}, s.fmt)) startPlacing();
    } else if (s.type == Setting::Slider) {
        const float same = offAt(s.fmt);
        float v = c->f == 0 && same > 0 ? same : c->f;
        std::string word, fmt = s.fmt;
        if (same > 0) {
            const size_t e = fmt.find('='), p = fmt.find('|');
            word = fmt.substr(e + 1, p - e - 1);
            fmt = v <= same ? word : fmt.substr(p + 1);
        }
        if (ui.slider({right - cw, y, cw, 32}, v, s.lo, s.hi, s.step, i + 4, fmt.c_str())) put(s, v <= same ? "0" : trimmed(v));
    } else if (s.type == Setting::Choice) {
        std::vector<std::string> n;
        int sel = -1;
        for (size_t k = 0; k < s.opt.size(); k++) {
            n.push_back(s.opt[k].first);
            if (iequals(c->value, s.opt[k].second)) sel = int(k);
        }
        if (sel < 0)
            for (size_t k = 0; k < s.opt.size(); k++)
                if (!s.opt[k].second.empty() && !c->value.empty() && (isdigit(u8(c->value[0])) || c->value[0] == '-')
                    && atof(s.opt[k].second.c_str()) == double(c->f))
                    sel = int(k);
        const float w = ui.choiceWidth(n);
        if (w <= cw + 40) {   // few and short: side by side
            if (const int r = ui.choice(right - w + 4, y, n, sel, w); r >= 0) put(s, s.opt[size_t(r)].second);
        } else if (const int d = ui.stepper(right, y, 264, sel < 0 ? c->value : n[size_t(sel)]))
            put(s, s.opt[size_t(std::clamp(sel + d, 0, int(s.opt.size()) - 1))].second);
        if (s.var == "cg_hitTone" && atoi(c->value.c_str()) != (sel < 0 ? 0 : atoi(s.opt[size_t(sel)].second.c_str()))) sh.game->previewSound(false);   // hear it at once
    } else if (s.type == Setting::Style) {
        const std::string now = styleNow(s);
        if (now.empty()) ui.text(Font::Body, 17, right, q.y + 15, "Your own", mute, 2);
        for (size_t k = 0; k < styles(s.var).size(); k++) {
            auto& m = styles(s.var)[k];
            const Rect t{q.x + 10, q.y + kRow - 6 + float(k) * kStyleRow, q.w - 20, kStyleRow - 4};
            const bool sel = now == m.name;
            ui.box(t, sel ? pick : ui.hot(t) ? hover : panel, theme::round);
            ui.text(Font::Strong, 19, t.x + 14, t.y + 6, m.name, sel ? hi : dim);
            ui.textFit(Font::Body, 16, t.x + 14, t.y + 29, t.w - 28, m.about, mute);
            if (ui.clicked(t)) pickStyle(s, int(k));
        }
    } else if (s.type == Setting::Picture) {
        const auto l = artOf(s);
        const int k = artNow(s, l);
        const std::string name = k < 0 ? "Your own" : l[size_t(k)].name;
        const float pw = s.art ? 32.0f : 54.0f, nw = ui.width(Font::Strong, 19, name);
        const Rect cur{right - nw - pw - 48, y - 2, nw + pw + 54, 36};
        if (open || ui.hot(cur)) ui.box(cur, hover, theme::round);
        if (k >= 0) artImage({cur.x + 6, y, pw, 32}, s, l[size_t(k)]);
        ui.text(Font::Strong, 19, right - 32, y + 5, name, hi, 2);
        ui.icon(open ? "\uE70E" : "\uE70D", 13, right - 10, y + 16, dim);
        if (ui.clicked(cur)) colorVar_ = open ? "" : s.var;
        if (open) artGrid({q.x + 12, q.y + kRow + 4, q.w - 24, h - kRow - 8}, s);
    } else if (s.type == Setting::Model) {
        auto& all = playerModels();
        const std::string now = modelOnly(c->value);
        auto icon = [&](const std::string& m) {
            return ui.r.registerMaterial("models/players/" + m + "/icon_default", Surface::Ui);
        };
        const float nw = ui.width(Font::Strong, 19, modelName(now));
        const Rect cur{right - nw - 78, y - 2, nw + 84, 36};
        if (open || ui.hot(cur)) ui.box(cur, hover, theme::round);
        if (!now.empty() && ui.r.imageReady(icon(now))) ui.image({cur.x + 6, y + 1, 30, 30}, icon(now), {255, 255, 255, 255});
        ui.text(Font::Strong, 19, right - 32, y + 5, modelName(now), hi, 2);
        ui.icon(open ? "\uE70E" : "\uE70D", 13, right - 10, y + 16, dim);
        if (ui.clicked(cur)) colorVar_ = open ? "" : s.var;
        const float w = (q.w - 24) / kModelCols;
        for (size_t k = 0; open && k <= all.size(); k++) {
            const std::string m = k ? all[k - 1] : "";
            const Rect t{q.x + 12 + float(k % kModelCols) * w, q.y + kRow + 4 + float(k / kModelCols) * 92, w - 4, 88};
            const bool sel = m == now;
            ui.box(t, sel ? pick : ui.hot(t) ? hover : panel, theme::round);
            const Rect pic{t.x + (t.w - 54) / 2, t.y + 6, 54, 54};
            if (!k)
                ui.text(Font::Title, 28, t.x + t.w / 2, t.y + 18, "?", sel ? hi : mute, 1);
            else if (ui.r.imageReady(icon(m)))
                ui.image(pic, icon(m), {255, 255, 255, 255});
            ui.textFit(Font::Strong, 14, t.x + t.w / 2, t.y + 67, t.w - 4, k ? modelName(m) : "Theirs", sel ? hi : dim, 1);
            if (ui.clicked(t)) forceModel(s.var, m);
        }
    } else {
        const bool none = c->value.empty();
        u32 v = parseColor(c->value, 0xffffffff);
        if (none) {   // left empty it follows an older setting or another colour; show which one that is
            const Color k = s.var == "cg_crosshairRGB" ? crosshairFromSettings(*sh.con).color
                : s.var == "cg_crosshairHitRGB" ? crosshairFromSettings(*sh.con).hit : s.var == "cg_hudColor" ? hi
                : s.var == "cg_hudAccent" ? accent : s.var == "cg_hudHealthColor" ? hi : s.var == "cg_hudArmorColor" ? good : Color{0, 0, 0, 0};
            v = k.a ? u32(k.r) << 24 | u32(k.g) << 16 | u32(k.b) << 8 | 255 : 0;
        }
        const bool seen = v != 0 || !none;
        const Rect sw{right - 64, y + 2, 64, 28};
        ui.box(sw, !seen ? panel : Color{u8(v >> 24), u8(v >> 16), u8(v >> 8), 255}, theme::round, ui.hot(sw) || open ? hi : hair, open ? 2.0f : 1.0f);
        if (!seen) ui.text(Font::Body, 16, sw.x + 32, y + 7, "Auto", dim, 1);
        if (ui.clicked(sw)) colorVar_ = open ? "" : s.var;
        if (open) {
            u32 n = v;
            if (ui.colorPicker({q.x + 16, q.y + kRow + 6, q.w - 32, 176}, n, i + 4)) put(s, strf("0x%08x", n));
            const Rect hx{q.x + 16, q.y + kRow + 192, 130, 34};   // the number, for a colour from somewhere else
            if (hexVar_ != s.var || ui.editing != &hex_) {
                ui.box(hx, ui.hot(hx) ? hover : panel, theme::round);
                ui.text(Font::Mono, 16, hx.x + 14, hx.y + 8, !seen ? "" : strf("%06X", v >> 8), dim);
                if (ui.clicked(hx)) {
                    hexVar_ = s.var;
                    hex_ = !seen ? "" : strf("%06X", v >> 8);
                    ui.editing = &hex_;
                }
            } else if (ui.field(hx, hex_, "") && hex_.size() >= 6) {
                const std::string t = hex_[0] == '#' ? hex_.substr(1) : hex_;
                put(s, "0x" + lower(t.substr(0, 6)) + "ff");
                ui.editing = nullptr;
            }
            float lx = right;
            if (s.clearable && !none && ui.link(lx, hx.y + 8, "Automatic", true)) {
                put(s, "");
                colorVar_.clear();
            }
        }
    }
    if (on && off && s.type != Setting::Style && s.type != Setting::Shape && s.type != Setting::Picture && !(s.type == Setting::Choice)) {   // back to normal, only where you are
        const float used = s.type == Setting::Slider ? cw : s.type == Setting::Toggle ? 46 : s.type == Setting::Button ? 110 : s.type == Setting::Colour ? 64 : 230;
        const Rect u{right - used - 42, y + 2, 28, 28};
        const bool ho = ui.hot(u);
        ui.icon("\uE7A7", 14, u.x + 14, u.y + 14, ho ? hi : mute);
        if (ho) ui.tooltip("Back to normal");
        if (ui.clicked(u)) { put(s, c->def); colorVar_.clear(); }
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
            ui.reveal(scrollId, k ? at[size_t(k)] - 58 : 0, at[size_t(k)] + kRow + 4, q.h);
        }
        if (ui.key == "LEFTARROW") adjust(*focus_, -1);
        if (ui.key == "RIGHTARROW") adjust(*focus_, 1);
        if (ui.key == "ENTER" && (focus_->type == Setting::Colour || focus_->type == Setting::Model))
            colorVar_ = colorVar_ == focus_->var ? "" : focus_->var;
        if (ui.key == "ENTER" && focus_->type == Setting::Button) startPlacing();
        if (ui.key == "BACKSPACE" && changed(*focus_)) set(focus_->var, sh.con->find(focus_->var)->def);
    }
    const float off = ui.scroll({q.x, q.y, q.w + 14, q.h}, total + 12, scrollId);
    ui.clip({q.x, q.y, q.w, q.h});
    for (size_t i = 0; i < l.size(); i++)
        if (at[i] - off < q.h && at[i] - off > -rowHeight(*l[i])) {
            const Rect b{q.x, q.y + at[i] - off, q.w, 0};
            if (l[i]->type != Setting::Header) { settingRow(b, *l[i]); continue; }
            // a section: its name folds it open and shut
            const bool first = std::none_of(l.begin(), l.begin() + long(i), [](auto* s) { return s->type == Setting::Header; }),
                open = sectionOpen(tab, l[i]->label, first);
            const Rect h{b.x, b.y + 12, b.w, 42};
            const bool ho = ui.hot(h);
            ui.text(Font::Title, 23, h.x + 16, h.y + 8, l[i]->label, ho || open ? hi : dim);
            ui.icon(open ? "\uE70E" : "\uE70D", 13, h.x + h.w - 26, h.y + 21, ho ? hi : mute);
            if (!open) ui.box({h.x + 16, h.y + 45, h.w - 32, 1}, {30, 32, 36, 255});
            if (ui.clicked(h)) {
                auto& set = first ? folded_ : opened_;
                const std::string k = std::to_string(tab) + l[i]->label;
                if (!set.erase(k)) set.insert(k);
            }
        }
    ui.unclip();
    return off;
}

void Menu::helpText(Rect q) {   // one sentence about where you are
    ui.box(q, bg);
    if (!focus_) return;
    std::string h = focus_->help;
    if (focus_->var.ends_with("_sens") && focus_->var.starts_with("w_"))
        h += strf(" Now %.2f.", double(sh.con->find("sensitivity")->f * sh.con->find(focus_->var)->f / 100));
    ui.paragraph(Font::Body, 18, q.x + 24, q.y + 18, q.w - (advanced() ? 300 : 72), h.empty() ? focus_->label : h, dim);
    if (advanced()) ui.text(Font::Mono, 15, q.x + q.w - 48, q.y + 21, focus_->var, mute, 2);
}

Rect Menu::window() const {
    if (placing_) return {0, 0, ui.W, ui.H};
    if (page != Settings || !find_.empty() || onlyChanged_ || (tab != Presets && (tab < Video || tab > Hud))) return {};
    return {kPaneX, kBar, ui.W - kPaneX, ui.H - kBar - kHelpH};
}

ClientGame::Preview Menu::preview() const {
    using P = ClientGame::Preview;
    if (placing_) return P::Enemy;
    if (window().w > 0 && tab == World && (colorVar_.starts_with("r_sky") || (focus_ && focus_->var.starts_with("r_sky"))) && atoi(var("r_sky").c_str()) > SKY_COLOUR) return P::Sky;
    return window().w <= 0 ? P::None : tab == Presets ? P::Fight : tab == Weapons && weapon_ == WP_LIGHTNING ? P::Beam : P::Enemy;
}

void Menu::settingsPage(Rect q) {
    const bool all = advanced();
    std::vector<std::pair<int, const char*>> tabs = kEasyTabs;
    if (all) {
        tabs.clear();
        for (int i = 0; i < TabCount; i++) tabs.push_back({i, kTabs[i]});
    } else if (std::none_of(tabs.begin(), tabs.end(), [&](auto& t) { return t.first == tab; }) && tab != Player && tab != Configs)
        tab = Presets;
    const float cw = 216;
    float y = q.y;
    if (const int m = ui.segments({q.x, y, cw, 40}, {"Easy", "Advanced"}, all); m >= 0) {
        sh.con->set("ui_advanced", std::to_string(m));
        onlyChanged_ = false;
        find_.clear();
        focus_ = nullptr;
        colorVar_.clear();
        return;
    }
    y += 58;
    int to = -1;
    if (all) {
        ui.field({q.x, y, cw, 38}, find_, "Search");
        y += 52;
    } else {
        find_.clear();
        onlyChanged_ = false;
    }
    if (!find_.empty()) onlyChanged_ = false;
    const float rh = all ? 38.0f : 44.0f;
    for (auto& [i, name] : tabs) {
        const Rect b{q.x, y, cw, rh - 2};
        const bool on = tab == i && find_.empty() && !onlyChanged_;
        ui.row(b, on, ui.hot(b));
        ui.text(Font::Strong, all ? 19.0f : 21.0f, q.x + 14, y + rh / 2 - (all ? 12 : 14), name, on || ui.hot(b) ? hi : dim);
        if (ui.clicked(b)) to = i;
        y += rh;
    }
    y += 14;
    if (all) {
        const Rect b{q.x, y, cw, rh - 2};
        ui.row(b, onlyChanged_, ui.hot(b));
        ui.text(Font::Strong, 19, q.x + 14, y + rh / 2 - 12, "Modified Settings", onlyChanged_ || ui.hot(b) ? hi : dim);
        if (ui.clicked(b)) { onlyChanged_ = !onlyChanged_; find_.clear(); ui.editing = nullptr; focus_ = nullptr; }
    }
    if (!ui.editing && !ask_.go && capture_.empty()) {
        const int n = int(tabs.size());
        int at = 0;
        for (int k = 0; k < n; k++) if (tabs[size_t(k)].first == tab) at = k;
        if (ui.key == "PGDN") to = tabs[size_t((at + 1) % n)].first;
        if (ui.key == "PGUP") to = tabs[size_t((at + n - 1) % n)].first;
        if (ui.key == "/" && all) ui.editing = &find_;
    }
    if (to >= 0) {
        tab = to;
        onlyChanged_ = false;
        find_.clear();
        ui.editing = nullptr;
        colorVar_.clear();
        capture_.clear();
        name_.clear();
        focus_ = nullptr;
        ui.key.clear();
    }
    hints({{"\u2191 \u2193", "setting"}, {"\u2190 \u2192", "change"}, {"Backspace", "reset"}, {"PgUp PgDn", "section"}, {"/", "find"}});
    const Rect left{kRowsX, q.y, kRowsW, q.h}, pane{kPaneX + 24, q.y, ui.W - 72 - kPaneX, ui.H - kHelpH - q.y - 16},
        help{kPaneX, ui.H - kHelpH, ui.W - kPaneX, kHelpH};
    if (find_.empty() && !onlyChanged_) {
        if (tab == Keys) { keysTab({kRowsX, q.y, ui.W - 48 - kRowsX, q.h}); return; }
        if (tab == Configs) { configsTab(left, {kPaneX, q.y, ui.W - 48 - kPaneX, q.h}); return; }
        if (tab == Presets) {
            presetsTab(left, help);
            return;
        }
        if (tab == Player) { playerTab(left, {kPaneX, q.y, ui.W - 48 - kPaneX, q.h}); return; }
    }
    std::vector<const Setting*> l;
    foundIn_.clear();
    if (find_.empty() && !onlyChanged_) {
        bool open = true;
        for (auto& s : all ? tabSettings(tab) : easySettings(tab)) {
            if (s.type == Setting::Header) {
                if (!l.empty() && l.back()->type == Setting::Header && open) l.pop_back();   // nothing of it is shown right now
                open = sectionOpen(tab, s.label, std::none_of(l.begin(), l.end(), [](auto* x) { return x->type == Setting::Header; }));
                l.push_back(&s);
            } else if (open && shown(s))
                l.push_back(&s);
        }
        if (l.size() > 1 && l.back()->type == Setting::Header && open) l.pop_back();
        float top = 0;
        if (tab == Weapons && all) top = weaponTop(left, q.y);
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
        std::set<std::string> seen;
        auto look = [&](int t, const std::string& place) {
            std::string group;
            for (auto& s : tabSettings(t)) {
                if (s.type == Setting::Header) { group = s.label; continue; }
                if (onlyChanged_ && !changed(s)) continue;
                if (!shown(s) || lower(s.label + " " + s.help + " " + s.var + " " + place + " " + group).find(f) == std::string::npos
                    || !seen.insert(s.var).second)
                    continue;
                l.push_back(&s);
                foundIn_[&s] = place + (group.empty() ? "" : ", " + group);
            }
        };
        for (int t = 0; t < TabCount; t++)
            if (t != Weapons) look(t, kTabs[t]);
            else
                for (const int keep = weapon_; int k : kTuned) {   // every weapon, not only the one picked last
                    weapon_ = k;
                    look(t, std::string("Weapons, ") + Console::upper(kWeaponKeys[k]));
                    weapon_ = keep;
                }
        if (l.empty()) {
            ui.text(Font::Body, 19, left.x + 12, left.y + 6, onlyChanged_ ? "Everything is at its default." : "No setting is called that.", mute);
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
        if (on || ui.hot(b)) ui.box({b.x + 1, b.y, b.w - 2, b.h}, on ? pick : panel, theme::round);
        ui.image({x + w / 2 - 14, y + 4, 28, 28}, sh.game->weaponIcon(k), {255, 255, 255, 255});
        bool own = false;   // a mark on the ones that differ from the normal settings
        for (auto n : {"sens", "fov", "zoom", "crosshair"}) {
            const Cvar* c = sh.con->find(std::string("w_") + kWeaponKeys[k] + "_" + n);
            own |= c && c->value != c->def;
        }
        ui.text(Font::Strong, 15, x + w / 2, y + 39, Console::upper(kWeaponKeys[k]), on ? hi : own ? accent : dim, 1);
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
const std::vector<int>& Menu::crosshairOrder() {   // off, the drawn ones, the pictures
    static const std::vector<int> l = [] {
        std::vector<int> v{CROSS_NONE};
        for (int i = CROSS_DOT; i < CROSS_END; i++) v.push_back(i);
        for (int i = 1; i <= CROSS_PICTURES; i++) v.push_back(i);
        return v;
    }();
    return l;
}

void Menu::crosshairGrid(Rect q) {
    const Crosshair mine = crosshairFromSettings(*sh.con);
    const float w = q.w / kShapeCols, h = q.h / 4;
    const auto& l = crosshairOrder();
    for (size_t i = 0; i < l.size(); i++) {
        const Rect b{q.x + float(i % kShapeCols) * w, q.y + float(i / kShapeCols) * h, w - 3, h - 3};
        const bool on = l[i] == mine.shape;
        ui.box(b, on || ui.hot(b) ? hover : panel, 0, on ? hi : clear, 2);
        Crosshair c = mine;
        c.shape = l[i];
        if (int(c.color.r) + c.color.g + c.color.b < 200) c.color = hi;   // a black one would be lost on this background
        c.size = l[i] < CROSS_DOT ? 17 : 34;   // all alike, so only the shapes differ
        c.marker = 0;
        c.thick = std::min(c.thick, 4.0f);
        c.gap = std::min(c.gap, 7.0f);
        if (l[i])
            drawCrosshairAt(ui.r, c, {}, (b.x + b.w / 2) * ui.s + ui.ox, (b.y + b.h / 2) * ui.s + ui.oy);
        else
            ui.text(Font::Strong, 16, b.x + b.w / 2, b.y + b.h / 2 - 11, "Off", dim, 1);
        if (ui.hot(b)) ui.tooltip(l[i] && l[i] < CROSS_DOT ? strf("Quake Live %d", l[i]) : crosshairName(l[i]));
        if (ui.clicked(b)) set("cg_drawCrosshair", std::to_string(l[i]));
    }
}

// ---- things to choose by their picture -----------------------------------------------------------------------------
void Menu::findSkies() {
    if (nowNs() - skiesAt_ < 1500000000LL) return;
    skiesAt_ = nowNs();
    skies_.clear();
    std::error_code ec;
    for (auto& e : stdfs::directory_iterator(sh.home + "/skies", ec)) {
        const std::string x = lower(e.path().extension().string());
        if (x == ".jpg" || x == ".jpeg" || x == ".png" || x == ".hdr") skies_.push_back(e.path().filename().string());
    }
    std::sort(skies_.begin(), skies_.end());
}

void Menu::addSky(const std::string& f) {
    std::error_code ec;
    stdfs::create_directories(sh.home + "/skies", ec);
    const stdfs::path to = stdfs::path(sh.home) / "skies" / stdfs::path(f).filename();
    if (!stdfs::equivalent(f, to, ec)) stdfs::copy_file(f, to, stdfs::copy_options::overwrite_existing, ec);
    if (!stdfs::exists(to, ec)) { ui.toast("Could not copy that picture", bad); return; }
    skiesAt_ = 0;
    set("r_skyFile", to.filename().string());
    set("r_sky", std::to_string(int(SKY_PICTURE)));
    open(Settings);
    tab = World;
    colorVar_ = "r_sky";
}

std::vector<Menu::Art> Menu::artOf(const Setting& s) const {
    std::vector<Art> r;
    if (s.art == 1) for (auto& k : kSurfaces) r.push_back({k.id, k.name, k.about, ""});
    if (s.art == 2) for (auto& k : kPlayerStyles) r.push_back({k.id, k.name, k.about, ""});
    if (s.art) return r;
    for (auto& k : kSkies) r.push_back({k.id, k.name, k.about, ""});
    for (auto& f : skies_) r.push_back({SKY_PICTURE, stdfs::path(f).stem().string(), f, f});
    return r;
}

int Menu::artNow(const Setting& s, const std::vector<Art>& l) const {
    const int v = atoi(var(s.var).c_str());
    for (auto& a : s.also) if (atoi(var(a).c_str()) != v) return -1;   // one for each, picked in Advanced
    for (size_t i = 0; i < l.size(); i++) if (l[i].id == v && (l[i].file.empty() || l[i].file == var("r_skyFile"))) return int(i);
    return -1;
}

void Menu::pickArt(const Setting& s, const Art& a) {
    if (!a.file.empty()) set("r_skyFile", a.file);
    put(s, std::to_string(a.id));
}

void Menu::artImage(Rect q, const Setting& s, const Art& a) {
    const Color white{255, 255, 255, 255};
    int m = -1;
    if (s.art == 2 && a.id) {
        m = ui.r.playerSample(a.id, toColor(var(s.var == "cg_teamStyle" ? "cg_teamUpperColor" : "cg_enemyUpperColor")));
        const float d = std::min(q.w, q.h);
        ui.image({q.x + (q.w - d) / 2, q.y + (q.h - d) / 2, d, d}, m, white);
        return;
    }
    if (s.art == 1 && a.id) {
        const bool f = s.var == "r_floorMaterial", c = s.var == "r_ceilingMaterial";
        m = ui.r.surfaceSample(a.id, toColor(var(f ? "r_floorColor" : c ? "r_ceilingColor" : "r_wallColor")),
            std::clamp(float(atof(var(f ? "r_floorTint" : c ? "r_ceilingTint" : "r_wallTint").c_str())), 0.0f, 1.0f));
    } else if (!s.art && !a.file.empty())
        m = ui.r.fileSample(sh.home + "/skies/" + a.file);
    else if (!s.art && a.id == SKY_COLOUR) {
        ui.box(q, toColor(var("r_skyColor")), theme::round);
        return;
    } else if (!s.art && a.id > SKY_COLOUR)
        m = ui.r.skySample(a.id);
    ui.box(q, panel, theme::round);
    if (m >= 0)
        ui.image(q, m, white, 0, 0, 1, 1, theme::round);
    else
        ui.icon(a.file.empty() ? "\uE81E" : "\uE91B", q.h * 0.34f, q.x + q.w / 2, q.y + q.h / 2, mute);   // layers, picture
}

void Menu::artGrid(Rect q, const Setting& s) {
    if (!s.art) findSkies();
    const auto l = artOf(s);
    const int now = artNow(s, l), cols = kArtCols[s.art];
    const float w = q.w / float(cols), h = kArtRow[s.art];
    for (size_t i = 0; i < l.size(); i++) {
        const Rect t{q.x + float(int(i) % cols) * w, q.y + float(int(i) / cols) * h, w - 6, h - 6};
        const bool on = int(i) == now;
        const float side = s.art == 2 ? 6.0f : 0.0f;   // balls stand free
        if (on || ui.hot(t)) ui.box({t.x - 3, t.y - 3, t.w + 6, t.h + 3}, on ? pick : hover, theme::round);
        artImage({t.x + side, t.y, t.w - side * 2, t.h - 24}, s, l[i]);
        ui.textFit(Font::Strong, 15, t.x + t.w / 2, t.y + t.h - 21, t.w - 4, l[i].name, on ? hi : dim, 1);
        if (ui.hot(t) && !l[i].about.empty()) ui.tooltip(l[i].about);
        if (ui.clicked(t)) pickArt(s, l[i]);
    }
    if (s.art) return;
    float x = q.x + q.w - 4;
    const float y = q.y + q.h - 28;
    if (ui.link(x, y, "Open folder", true)) sh.openFolder(sh.home + "/skies");
    if (ui.link(x, y, "Add your own", true)) if (std::string f = sh.pickPicture(); !f.empty()) addSky(f);
    ui.textFit(Font::Body, 16, q.x + 2, y + 1, x - q.x - 20, "Panoramas as .jpg, .png or .hdr", mute);
}

void Menu::crosshairPane(Rect o) {
    // At rest as long as you change its shape. On a setting about hits it shows a short fight over and over: on target,
    // slipping off, a kill.
    const bool hits = focus_ && lower(focus_->var).find("hit") != std::string::npos;
    const double t = nsToMs(nowNs()), ph = std::fmod(t, 4300.0), t0 = t - ph;
    CrosshairState s;
    s.t = t;
    s.live = hits;
    if (ph < 1900) {
        int k = int(ph / 50);
        s.lit = k % 12 != 10;
        while (k % 12 == 10) k--;
        s.hitAt = t0 + k * 50;
    } else {
        s.hitAt = ph < 2900 ? t0 + 1850 : t0 + 2900;
        if (ph >= 2900) s.killAt = t0 + 2900;
        s.lit = ph >= 2900 && ph < 3020;
    }
    drawCrosshairAt(ui.r, crosshairFromSettings(*sh.con), s, (o.x + o.w / 2) * ui.s, (o.y + o.h * 0.5f) * ui.s, zoomCross_ ? 4.0f : 1.0f);
    const Rect strip{o.x, o.y + o.h - 52, o.w, 52};
    if (const int c = ui.segments({strip.x + strip.w - 208, strip.y, 184, 36}, {"Real Size", "4x"}, zoomCross_); c >= 0) zoomCross_ = c;
}

// ---- mouse -------------------------------------------------------------------------------------------------------
void Menu::mousePane(Rect q) {
    const float sn = std::max(sh.con->find("sensitivity")->f, 0.001f),
        yaw = std::max(std::fabs(sh.con->find("m_yaw")->f), 0.0001f), dpi = std::max(sh.con->find("ui_dpi")->f, 50.0f);
    ui.text(Font::Number, 58, q.x, q.y - 10, strf("%.1f cm", double(360 / (yaw * sn * dpi) * 2.54f)), accent);
    ui.text(Font::Body, 18, q.x, q.y + 58, "per 360° turn", dim);
    float y = q.y + 126;
    ui.text(Font::Title, 21, q.x, y, "Sensitivity Converter", hi);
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
        ui.row(b, on, ui.hot(b));
        ui.textFit(Font::Strong, 18, b.x + 12, b.y + 7, b.w - 24, it[i].first, on ? hi : hi);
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
    ui.text(Font::Body, 18, q.x, q.y + 46, "input latency, mouse to screen", dim);
    if (d.match) {
        ui.text(Font::Number, 46, q.x + q.w * 0.5f, q.y - 8, strf("%.0f ms", double(d.key + d.ping / 2)), accent);
        ui.text(Font::Body, 18, q.x + q.w * 0.5f, q.y + 46, "command latency, key to server", dim);
    }
    float y = q.y + 96;
    auto part = [&](const char* name, std::string value, const std::string& text, bool trouble) {
        ui.rule(q.x, y, q.w);
        ui.text(Font::Strong, 19, q.x, y + 10, name, hi);
        ui.text(Font::Number, 21, q.x + q.w, y + 9, value, trouble ? warn : hi, 2);
        y = std::max(ui.paragraph(Font::Body, 16, q.x, y + 34, q.w - 90, text, trouble ? warn : mute) + 6, y + 60);
    };
    part("Mouse Polling", d.mouseRate ? strf("%.2f ms", double(mouse)) : "-",
        !d.mouseRate ? "Move the mouse to measure it."
        : strf("%d reports a second%s", d.mouseRate,
        d.mouseRate < 700 ? ". Set it to 1000 or more in the mouse's own software." : "."),
        d.mouseRate && d.mouseRate < 700);
    part("Render Latency", strf("%.1f ms", double(draw)),
        strf("%.0f frames a second, the picture is done %.2f ms after the mouse is read.",
        d.frame > 0 ? 1000 / double(d.frame) : 0, double(d.draw)), d.gpu > 3);
    part("Display Latency", strf("%.1f ms", double(scan)),
        strf("%d Hz. ", d.hz) + (d.vsync ? "Vertical sync makes frames wait." : d.path == 0
        ? "The picture takes a detour through the Windows desktop. Use fullscreen and close overlays."
        : "The picture goes straight to the screen."), d.vsync || d.path == 0);
    part("Audio Latency", d.sound > 0 ? strf("%.1f ms", double(d.sound)) : "-",
        d.block > 4 ? strf("Your sound driver only takes blocks of %.0f ms. Windows' own driver often allows 3.",
        double(d.block)) : "Mixed at the last moment.", d.block > 4);
    if (!d.match) {
        ui.rule(q.x, y, q.w);
        ui.text(Font::Body, 16, q.x, y + 12, "Join a match to measure the connection.", mute);
        return;
    }
    part("Ping", strf("%.0f ms", double(d.ping)),
        "Only a nearer server, or a cable instead of Wi-Fi, makes it shorter.", d.ping > 90);
    part("Interpolation Delay", strf("%.0f ms", double(std::max(d.ping / 2 + d.view, 0.0f))),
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
    else {
        const std::string was = sh.con->binding(k);
        if (!was.empty() && !iequals(was, cmd)) ui.toast(k + " was \"" + was + "\" before", warn);
        sh.con->bind(k, cmd);
    }
    sh.rebind();
}

void Menu::keysTab(Rect q) {
    static const std::vector<std::pair<const char*, std::vector<std::pair<const char*, const char*>>>> g = {
        {"Movement", {
            {"Move Forward", "+forward"},
            {"Move Back", "+back"},
            {"Strafe Left", "+moveleft"},
            {"Strafe Right", "+moveright"},
            {"Jump", "+moveup"},
            {"Crouch", "+movedown"},
            {"Walk", "+speed"},
            {"Use Item", "+button2"},
            {"Taunt", "+button3"}
        }},
        {"Weapons", {
            {"Attack", "+attack"},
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
            {"Last Weapon", "weaplast"},
            {"Next Weapon", "weapnext"},
            {"Previous Weapon", "weapprev"},
            {"Hold Lightning Gun", "+weapon 6"},
            {"Hold Rocket Launcher", "+weapon 5"},
            {"Hold Railgun", "+weapon 7"},
            {"Best Close-Range Weapon", "weapon 6 8 3 5"},
            {"Best Long-Range Weapon", "weapon 7 14 6 2"}
        }},
        {"Match & Tools", {
            {"Scoreboard", "+scores"},
            {"Chat", "messagemode"},
            {"Team Chat", "messagemode2"},
            {"Chat History", "+chat"},
            {"Accuracy Stats", "+acc"},
            {"Ready Up", "readyup"},
            {"Vote Yes", "vote yes"},
            {"Vote No", "vote no"},
            {"Drop Weapon", "dropweapon"},
            {"Screenshot", "screenshot"},
            {"Save Match Demo", "savedemo"},
            {"Console", "toggleconsole"},
            {"Toggle Fullscreen", "togglefullscreen"},
            {"Toggle Hitbox Overlay", "toggle cg_showHitbox"},
            {"Toggle Audio Isolation", "toggle cg_isolate"}
        }}
    };
    ui.text(Font::Body, 18, q.x + 12, q.y + 4, "Click an action, then press a key. Delete clears it.", mute);
    const float cw = (q.w - 80) / 3;
    for (size_t c = 0; c < g.size(); c++) {
        const float x = q.x + float(c) * (cw + 40);
        float y = q.y + 46;
        ui.text(Font::Title, 21, x + 12, y, g[c].first, hi);
        y += 36;
        for (auto& [l, cmd] : g[c].second) {
            const Rect b{x, y, cw, 36};
            const bool cap = capture_ == cmd;
            ui.row(b, cap, ui.hot(b));
            ui.text(Font::Strong, 18, x + 12, y + 8, l, cap ? hi : dim);
            if (cap)
                ui.text(Font::Strong, 18, x + cw - 12, y + 8, "Press a key", accent, 2);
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
    wheel("Rail Colour", "color1");
    wheel("Secondary Colour", "color2");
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
        ui.box(b, on ? theme::pick : ui.hot(b) ? hover : panel, theme::round);
        const int ic = ui.r.registerMaterial("models/players/" + models_[i] + "/icon_default", Surface::Ui);
        if (ui.r.imageReady(ic)) ui.image({b.x + 2, b.y + 2, b.w - 4, b.w - 4}, ic, {255, 255, 255, 255});
        ui.textFit(Font::Strong, 15, b.x + b.w / 2, b.y + b.w - 1, b.w - 6, models_[i], on ? hi : dim, 1);
        if (ui.clicked(b)) pick(models_[i], skin);
    }
    ui.unclip();
}

// ---- configs -----------------------------------------------------------------------------------------------------
void Menu::offerConfig(const std::string& p) {
    if (const std::string e = lower(stdfs::path(p).extension().string()); e == ".jpg" || e == ".jpeg" || e == ".png" || e == ".hdr") { addSky(p); return; }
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
    ui.text(Font::Title, 23, q.x + 12, q.y + 4, "Configs", hi);
    float lx = q.x + q.w;
    if (ui.link(lx, q.y + 8, "Folder", true)) sh.openFolder(sh.home);
    if (ui.link(lx, q.y + 8, "Open File", true)) if (std::string f = sh.pickFile(); !f.empty()) offerConfig(f);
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
        ui.row(b, on, ui.hot(b));
        ui.textFit(Font::Strong, 19, b.x + 12, b.y + 9, q.w * 0.55f, c.name, on ? hi : hi);
        const i64 d = (i64(::time(nullptr)) - c.time) / 86400;
        ui.text(Font::Body, 17, b.x + b.w - 12, b.y + 10, c.owner + (d < 1 ? ", today" : strf(", %d days ago", int(d))),
            on ? hi : mute, 2);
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
        fact("Crosshair", (atoi(num("cg_drawcrosshair").c_str()) > CROSS_PICTURES ? crosshairName(atoi(num("cg_drawcrosshair").c_str()))
            : "number " + num("cg_drawcrosshair")) + ", size " + num("cg_crosshairsize"));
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
        if (ui.toggle(p.x + 58, y + 3, on) && n) parts ^= t.part;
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
