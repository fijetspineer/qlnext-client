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
static constexpr float kRowsW = 640, kHelpH = 84, kRow = 50, kStyleRow = 50, kHead = 70;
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
            N("Sensitivity", "Same scale as in Quake Live.", "sensitivity", 0.05f, 15, 0.05f,
                "%.2f"),
            N("Mouse DPI", "Only for the distance shown here.", "ui_dpi", 200,
                6400, 50, "%.0f"),
            N("Mouse Acceleration", "", "cl_mouseAccel", 0, 1, 0.01f, "0=Off|%.2f"),
            N("Acceleration Power", "2 grows evenly. Higher comes late and steeply.", "cl_mouseAccelPower",
                1, 5, 0.05f, "%.2f", "cl_mouseAccel"),
            N("Acceleration Offset", "Slower than this nothing happens, in counts per ms.", "cl_mouseAccelOffset", 0, 50, 0.5f, "%.1f",
                "cl_mouseAccel"),
            N("Sensitivity Cap", "", "cl_mouseSensCap", 0, 50, 0.5f, "0=None|%.1f", "cl_mouseAccel"),
            C("Vertical Look", "", "m_pitch", {{"Normal", "0.022"}, {"Inverted", "-0.022"}}),
            T("Auto Bunny Hop", "", "cg_autoHop"),
            H("Zoom"),
            C("Zoom Mode", "", "cg_zoomToggle",
                {{"Hold", "0"}, {"Toggle", "1"}}),
            N("Zoom FOV", "Smaller is closer.", "cg_zoomfov", 10, 90, 1, "%.0f"),
            C("Zoom Sensitivity", "Scaled follows the zoom. Classic is Quake Live at 0.", "cg_zoomSensitivity",
                {{"Classic", "0"}, {"Scaled", "1"}, {"Unchanged", "-1"}}),
            T("Zoom Animation", "", "cg_zoomScaling"),
            H("Camera"),
            N("Field of View", "", "cg_fov", 60,
                130, 1, "%.0f"),
            C("Aspect Ratio", "Stretches a narrower picture, so players look wider.", "r_aspect",
                {{"Normal", "0"}, {"4:3", "1"}, {"5:4", "2"}, {"16:10", "3"}}),
            N("View Bobbing", "Quake Live has 0.25.", "cg_bob", 0, 1, 0.05f, "%.2f"),
            N("Damage Kick", "How far a hit throws your view.", "cg_kickScale", 0, 1, 0.05f, "%.2f")
        },
        { H("Display"), C("Display Mode", "Alt+Enter switches, too.", "r_fullscreen",
            {{"Windowed", "0"}, {"Fullscreen", "1"}}),
            C("FPS Limit", "", "com_maxfps", {
            {"2x refresh", "0"},
            {"500", "500"},
            {"1000", "1000"},
            {"Unlimited", "-1"}
        }), T("VSync", "No tearing, but more delay.", "r_vsync"),
            C("Frame Pacing", "Automatic picks what suits your graphics card.", "r_lowLatency", {{"Auto (Fast)", "2"}, {"Max FPS", "0"}, {"Low Latency", "1"}}),
            C("Anti-Aliasing", "CMAA2 costs almost nothing. MSAA is smoother.", "r_msaa",
            {{"Off", "1"}, {"CMAA2 (Fast)", "0"}, {"2x MSAA", "2"}, {"4x MSAA", "4"}, {"8x MSAA", "8"}}),
            N("Render Scale", "Below 1 is faster, above 1 sharper.", "r_renderScale", 0.5f, 2, 0.1f, "%.1f"),
            H("Image"), N("Brightness", "", "r_brightness", 0.5f, 2, 0.05f, "%.2f"),
            N("Shadow Boost", "Brightens only the dark corners.", "r_shadowLift", 0, 1, 0.05f,
            "%.2f"),
            N("Contrast", "", "r_contrast", 0.5f, 2, 0.05f, "%.2f"),
            N("Saturation", "", "r_saturation", 0, 2.5f, 0.05f, "%.2f"),
            N("Sharpening", "", "r_sharpen", 0, 1.5f, 0.05f, "%.2f"),
            T("Bloom", "Glow around bright things.", "r_bloom"),
            N("Bloom Intensity", "", "r_bloomStrength", 0, 1.5f, 0.05f, "%.2f", "r_bloom") },
        {
            {S::Style, "Map Style",
                "", "ui_look"},
            H("Surfaces"),
            C("Texture Quality", "Flat turns every texture into its average colour.", "r_picmip",
                {{"Full", "0"}, {"Low", "4"}, {"Flat", "10"}}),
            C("Texture Filtering", "Sharpened adds detail and relief.", "r_textureQuality",
                {{"Original", "0"}, {"Filtered", "1"}, {"Sharpened", "2"}}),
            T("Fullbright Walls", "", "r_fullbright"),
            N("Wall Tint", "1 replaces the texture by the colour.", "r_wallTint",
                0, 1, 0.05f, "%.2f"),
            K("Wall Colour", "", "r_wallColor", "r_wallTint"),
            N("Floor Tint", "", "r_floorTint", 0, 1, 0.05f, "%.2f"),
            K("Floor Colour", "", "r_floorColor", "r_floorTint"),
            N("Ceiling Tint", "", "r_ceilingTint", 0, 1, 0.05f, "%.2f"),
            K("Ceiling Colour", "", "r_ceilingColor", "r_ceilingTint"),
            N("World Brightness", "Players stay as bright as they are.", "r_worldBrightness", 0.1f, 2.5f, 0.05f, "%.2f"),
            N("World Saturation", "Players keep their colours.", "r_worldSaturation", 0, 2, 0.05f, "%.2f"),
            H("Materials"),
            P("Wall Material", "", "r_wallMaterial", 1),
            P("Floor Material", "", "r_floorMaterial", 1),
            P("Ceiling Material", "", "r_ceilingMaterial", 1),
            N("Material Size", "", "r_materialSize", 0.25f, 4, 0.05f, "%.2f"),
            N("Material Relief", "", "r_materialRelief", 0, 2, 0.05f, "%.2f"),
            H("Sky"),
            P("Skybox", "", "r_sky", 0),
            K("Sky Colour", "", "r_skyColor", "r_sky=1/14"),
            N("Sky Variation", "Every number is another version of this sky.", "r_skySeed", 1, 99, 1, "%.0f", "r_sky>1&!r_sky>13"),
            N("Sky Direction", "", "r_skyTurn", 0, 355, 5, "%.0f", "r_sky>1"),
            N("Sky Brightness", "", "r_skyBrightness", 0.1f, 2, 0.05f, "%.2f", "!r_sky=1"),
            N("Sun Height", "", "r_skySun", 2, 80, 1, "2=Automatic|%.0f", "r_sky>1&!r_sky>5"),
            N("Cloud Cover", "", "r_skyClouds", 0.05f, 1, 0.05f, "0.05=Automatic|%.2f", "r_sky>1&!r_sky>6"),
            C("Sky Resolution", "4096 needs half a gigabyte on the graphics card.", "r_skyDetail",
                {{"1024", "1024"}, {"2048", "2048"}, {"4096", "4096"}}, "r_sky>1"),
            H("Lighting"),
            C("Lighting Mode", "", "r_vertexLight", {{"Shadows", "0"}, {"Smooth", "1"}}),
            N("Lightmap Intensity", "", "r_mapOverBrightBits", 0, 4, 1, "%.0f"),
            N("Lightmap Cap", "Lower tames glaring walls.", "r_mapOverBrightCap", 60, 255, 5, "%.0f"),
            N("Directional Shading", "Every wall direction gets its own brightness.", "r_corners", 0, 1, 0.05f, "%.2f"),
            H("Edge Lines"),
            N("Edge Opacity", "", "r_edges", 0, 1, 0.05f, "%.2f"),
            K("Edge Colour", "", "r_edgeColor", "r_edges"),
            N("Edge Width", "", "r_edgeWidth", 0.5f, 5, 0.25f, "%.2f", "r_edges"),
            H("Distance Fog"),
            N("Fog Density", "Only the map fades, not the players.", "r_fade", 0, 1, 0.05f,
                "%.2f"),
            K("Fog Colour", "", "r_fadeColor", "r_fade"),
            N("Fog Distance", "Lightning reaches 768.", "r_fadeDistance", 300, 6000, 100, "%.0f", "r_fade"),
            H("Surface Grid"),
            C("Grid", "", "r_grid", {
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
            N("Grid Size", "A player is 30 wide.", "r_gridSize", 16, 256, 8, "%.0f", "r_grid"),
            H("Shots and Shadows"),
            T("Impact Marks", "Lightning leaves none.", "cg_marks"),
            N("Mark Duration", "", "cg_impactMarkTime", 1000, 30000, 1000, "%.0f ms", "cg_marks"),
            T("Player Shadows", "", "cg_shadows"),
            H("Items"),
            T("Simple Items", "Icons instead of models.", "cg_simpleItems"),
            T("Fullbright Items", "", "cg_brightItems"),
            T("Item Timers", "On servers that allow it.", "cg_itemTimers")
        },
        {
            H("Enemies"),
            P("Player Material", "", "cg_enemyStyle", 2),
            N("Skin Detail", "How much of the model's own texture shows.", "cg_enemyDetail", 0, 1, 0.05f,
                "%.2f", "cg_enemyStyle"),
            {S::Model, "Force Model",
                "The hitbox is the same for all of them.",
                "cg_forceEnemyModel"},
            C("Force Skin", "", "cg_forceEnemySkin",
                {{"Default", ""}, {"Bright", "bright"}}),
            T("Scale Models to Hitbox", "As in Quake Live.", "cg_scalePlayerModelsToBB"),
            K("Head Colour", "", "cg_enemyHeadColor"),
            K("Body Colour", "", "cg_enemyUpperColor"),
            K("Legs Colour", "", "cg_enemyLowerColor"),
            N("Outline Width", "", "cg_enemyOutline", 0, 6,
                0.5f, "%.1f"),
            K("Outline Colour", "", "cg_enemyOutlineColor", "cg_enemyOutline"),
            C("Weapon Visibility", "", "cg_enemyGun", inHand),
            N("Hit Flash", "Enemies light up when you hit them.", "cg_enemyHitFlash", 0, 1,
                0.05f, "%.2f"),
            T("Muzzle Light", "Firing guns light up the walls around them.", "cg_weaponLight"),
            T("Crosshair Names", "", "cg_enemyCrosshairNames"),
            T("Signs Over Players", "Writing, connection trouble and medals.", "cg_drawSprites"),
            T("Hitbox Overlay", "In demos, while watching and against bots. Never against other players.", "cg_showHitbox"),
            K("Hitbox Colour", "", "cg_hitboxColor", "cg_showHitbox"),
            H("Teammates"),
            T("Team Overlay", "", "cg_drawTeamOverlay"),
            T("Teammate Names", "", "cg_teammateNames"),
            T("Teammate Markers", "Frozen teammates and the flag carrier.", "cg_teammatePOIs"),
            P("Player Material", "", "cg_teamStyle", 2),
            {S::Model, "Force Model", "",
                "cg_forceTeamModel"},
            C("Force Skin", "", "cg_forceTeamSkin",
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
            S{S::Shape, "Crosshair Style", "",
                "cg_drawCrosshair"},
            N("Crosshair Size", "", "cg_crosshairSize", 4, 100, 1, "%.0f", "cg_drawCrosshair"),
            N("Thickness", "", "cg_crosshairThickness", 1, 8, 1, "%.0f", "cg_drawCrosshair>31"),
            N("Centre Gap", "", "cg_crosshairGap", 0, 20, 1, "%.0f",
                "cg_drawCrosshair>31&!cg_drawCrosshair>34"),
            T("Centre Dot", "", "cg_crosshairDot", "cg_drawCrosshair>31"),
            T("Outline", "", "cg_crosshairOutline", "cg_drawCrosshair>29"),
            K("Crosshair Colour", "", "cg_crosshairRGB", "cg_drawCrosshair&!cg_crosshairHealth"),
            T("Colour by Health", "", "cg_crosshairHealth", "cg_drawCrosshair"),
            T("Pickup Pulse", "", "cg_crosshairPulse", "cg_drawCrosshair"),
            N("Horizontal Position", "Shots still go to the middle.", "cg_crosshairX", -100, 100, 1, "%.0f", "cg_drawCrosshair"),
            N("Vertical Position", "Shots still go to the middle.", "cg_crosshairY", -100, 100, 1, "%.0f", "cg_drawCrosshair"),
            H("Hits"),
            C("Hit Feedback", "", "cg_crosshairHitStyle",
                {{"Off", "0"}, {"Colour", "1"}, {"Pulse", "2"}, {"Both", "3"}}, "cg_drawCrosshair"),
            K("Hit Colour", "", "cg_crosshairHitRGB",
                "cg_drawCrosshair&cg_crosshairHitStyle&!cg_crosshairHitStyle=2"),
            N("Hit Feedback Hold", "At 0 it ends with the first miss.", "cg_crosshairHitTime",
                0, 500, 10, "%.0f ms", "cg_drawCrosshair&cg_crosshairHitStyle"),
            C("Hit Marker", "", "cg_hitMarker",
                {{"Off", "0"}, {"Hits and Kills", "1"}, {"Kills", "2"}})
        },
        {
            H("General"),
            C("HUD Style", "", "cg_hudStyle",
                {{"Simple", "0"}, {"Full", "1"}}),
            S{S::Button, "Element Positions", "", "cg_hudPlaces", {}, 0, 1, 1, "Move", "cg_hudStyle"},
            S{S::Button, "Element Positions", "", "cg_hudPlacesSimple", {}, 0, 1, 1, "Move", "!cg_hudStyle"},
            C("HUD Layout", "Automatic picks Lightning on LG servers.", "ui_hud",
                {{"Automatic", "0"}, {"Lightning", "1"}, {"Classic", "2"}}, "cg_hudStyle"),
            C("Health Display", "", "cg_hudVitals", {
                {"Bars", "0"},
                {"Numbers", "1"},
                {"Rings", "2"},
                {"Hidden", "3"}
            }, "cg_hudStyle"),
            K("Health Colour", "Still turns yellow and red when it gets low.", "cg_hudHealthColor", "cg_hudStyle", true),
            K("Armour Colour", "", "cg_hudArmorColor", "cg_hudStyle", true),
            N("HUD Scale", "", "cg_hudScale", 0.6f, 1.6f, 0.05f, "%.2f"),
            N("Panel Opacity", "", "cg_hudOpacity", 0, 1, 0.05f, "%.2f", "cg_hudStyle"),
            K("Text Colour", "", "cg_hudColor", "cg_hudStyle", true),
            K("Accent Colour", "Your damage, accuracy and score.", "cg_hudAccent", "cg_hudStyle", true),
            H("Lightning Gun"),
            T("Accuracy Panel", "", "cg_lgPanel", "!ui_hud=2&cg_hudStyle"),
            T("Fight Summary", "", "cg_lgRecap", "cg_hudStyle"),
            T("Hit Streak Counter", "", "cg_streakCounter", "cg_hudStyle"),
            H("Damage"),
            T("Damage Numbers", "", "cg_damagePlum"),
            C("Damage Number Mode", "", "cg_damagePlumMode", {{"Per Hit", "0"}, {"Cumulative", "1"}},
                "cg_damagePlum"),
            N("Damage Number Size", "", "cg_damagePlumSize", 0.5f, 2.5f, 0.1f, "%.1f", "cg_damagePlum"),
            K("Damage Number Colour", "", "cg_damagePlumColor", "cg_damagePlum", true),
            T("Damage Direction Indicator", "", "cg_damageDirection", "cg_hudStyle"),
            C("Damage Flash", "", "cg_screenDamage", {{"Off", "0"}, {"On", "0x700000C8"}}),
            H("Elements"),
            T("Scoreboard Bar", "", "cg_hudTop"),
            T("Kill Feed", "", "cg_hudKillFeed", "cg_hudStyle"),
            T("Item Pickup Notifications", "Not on lightning servers.", "cg_drawItemPickups", "cg_hudStyle"),
            T("Medal Display", "", "cg_drawRewards", "cg_hudStyle"),
            T("Warmup Messages", "", "cg_drawPregameMessages", "cg_hudStyle"),
            T("Frag Messages", "", "cg_drawFragMessages", "cg_hudStyle"),
            T("Chat Messages", "", "cg_hudChat"),
            T("Team Chat Only", "", "cg_teamChatsOnly"),
            C("Low Ammo Text", "", "cg_drawAmmoWarning", {{"Off", "0"}, {"Small", "2"}, {"Large", "1"}}),
            C("Weapon Bar", "", "cg_weaponBar", {{"Off", "0"}, {"Bottom", "1"}, {"Left", "2"}, {"Right", "3"}}, "!ui_hud=1&cg_hudStyle"),
            C("Speedometer", "", "cg_speedometer", {{"Off", "0"}, {"Number", "1"}, {"Graph", "2"}}),
            C("Network Graph", "", "cg_lagometer", {{"Off", "0"}, {"Text", "1"}, {"Graph", "2"}}),
            T("FPS Counter", "", "cg_drawFPS"),
            T("Local Time", "", "cg_drawClock", "cg_hudStyle"),
            C("Key Overlay", "", "cg_drawInputCmds",
                {{"Off", "0"}, {"On", "1"}, {"Spectating", "2"}}, "cg_hudStyle"),
            C("Match Timer", "", "cg_levelTimerDirection", {{"Countdown", "1"}, {"Elapsed", "0"}}),
            N("Key Overlay Size", "", "cg_drawInputCmdsSize", 10, 60, 1, "%.0f", "cg_drawInputCmds&cg_hudStyle"),
            H("Spectating"),
            T("Player Names", "", "cg_specNames"),
            T("Follow the Killer", "", "cg_followKiller"),
            C("After a Match", "What is kept by itself.", "cg_autoAction",
                {{"Nothing", "0"}, {"Demo", "1"}, {"Screenshot", "2"}, {"Both", "3"}})
        },
        {
            H("Output"),
            S{S::Style, "Audio Preset", "", "ui_sound"},
            N("Master Volume", "", "s_volume", 0, 1, 0.02f, "%.2f"),
            C("Audio Output", "Headphones tells front from back and above from below.", "s_headphones", {{"Speakers", "0"}, {"Headphones", "1"}}),
            T("Menu Sounds", "", "ui_sounds"),
            H("Hit Sounds"),
            C("Hit Sound", "", "cg_hitBeep", {
                {"Off", "0"},
                {"Single Tone", "1"},
                {"By Damage", "2"},
                {"Reversed", "3"}
            }),
            C("Lightning Hits", "A steady tone lasts as long as you hit. A miss is a gap.", "cg_hitTone", {{"Beeps", "0"}, {"Steady, Soft", "1"}, {"Steady, Bright", "2"}}, "cg_hitBeep"),
            C("Hit Sound Timing", "Confirmed waits for the server, about one ping.", "cg_hitTiming", {{"Instant", "1"}, {"Confirmed", "0"}}, "cg_hitBeep"),
            N("Hit Sound Volume", "", "cg_hitVolume", 0, 3, 0.05f, "%.2f", "cg_hitBeep"),
            N("Hit Sound Pitch", "", "cg_hitTune", 0.4f, 2.5f, 0.05f, "%.2f", "cg_hitBeep"),
            C("Dynamic Pitch", "", "cg_hitPitch", {{"Nothing", "0"}, {"Damage", "1"}, {"Streak", "2"}}, "cg_hitBeep"),
            C("Kill Sound", "", "cg_killBeep",
                {{"Off", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}, {"8", "8"}}),
            N("Kill Sound Volume", "", "cg_killVolume", 0, 3, 0.05f, "%.2f", "cg_killBeep"),
            N("Kill Sound Pitch", "", "cg_killTune", 0.4f, 2.5f, 0.05f, "%.2f", "cg_killBeep"),
            H("Getting Hit"),
            T("Your Pain Sound", "", "cg_ownPain", "s_voices"),
            H("Announcer"),
            C("Announcer Voice", "", "cg_announcer",
                {{"Off", "0"}, {"Standard", "1"}, {"Evil", "2"}, {"Female", "3"}}),
            N("Announcer Volume", "", "s_announcerVolume", 0, 2, 0.05f, "%.2f", "cg_announcer"),
            T("Lead Change Calls", "", "cg_announcerLeadsVO", "cg_announcer"),
            T("Tie Calls", "", "cg_announcerTiesVO", "cg_announcer"),
            T("Medal Calls", "", "cg_announcerRewardsVO", "cg_announcer"),
            T("Last Standing Call", "", "cg_announcerLastStandingVO", "cg_announcer"),
            T("End Buzzer", "", "cg_buzzerSound"),
            H("Volume Mixer"),
            C("Audio Isolation", "In a fight you hear only your opponent, and whoever hurts you.", "cg_isolate", {{"Off", "0"}, {"LG Servers", "1"}, {"All FFA", "2"}}),
            T("Low Ammo Warning", "", "cg_lowAmmoWarningSound"),
            T("Chat Beep", "", "cg_chatbeep"),
            T("Team Chat Beep", "", "cg_teamChatBeep"),
            N("Enemy Weapon Volume", "", "s_enemyWeapons", 0, 2, 0.05f, "%.2f"),
            N("Weapon Volume", "", "s_weapons", 0, 2, 0.05f, "%.2f"),
            N("LG Hum Volume", "", "s_beamHum", 0, 1, 0.05f, "%.2f"),
            N("Footstep Volume", "", "s_steps", 0, 2, 0.05f, "%.2f"),
            N("Player Voice Volume", "Pain, jumps and taunts.", "s_voices", 0, 2, 0.05f, "%.2f"),
            N("Item Volume", "", "s_items", 0, 2, 0.05f, "%.2f"),
            N("Ambient Volume", "", "s_ambient", 0, 1, 0.05f, "%.2f"),
            N("Effects Volume", "Teleporters, jump pads and messages.", "s_other", 0, 2, 0.05f, "%.2f")
        },
        { H("Prediction"), C("Enemy Prediction", "The server looks back 75 ms at most. This covers the rest.", "cl_viewAhead", {
            {"Automatic", "-1"},
            {"Off", "0"},
            {"10 ms", "10"},
            {"20 ms", "20"}
        }), C("Replay Timing", "As Seen shows enemies where they were on your screen.", "cg_replayTiming",
            {{"As Seen", "1"}, {"Server Time", "0"}}), C("Projectile Prediction", "Shows enemy shots where they are when your dodge arrives.", "cg_projectileNudge", {
            {"Automatic", "-1"},
            {"Off", "0"},
            {"40 ms", "40"},
            {"80 ms", "80"}
        }),
            T("Weapon Prediction", "Your own shots appear when you fire.", "cg_predictWeapons"), T("Item Prediction", "Ammo, small health and weapons.", "cg_predictItems"), C("Command Rate", "", "cl_cmdrate", {{"125", "125"}, {"250", "250"}}), H("Updates"),
            T("Check for Updates", "", "cl_checkUpdates"),
            H("Connection Quality"),
            N("Packet Duplication", "Raise it if packets get lost.", "cl_packetdup", 0, 5, 1,
            "%.0f"), N("Extra Interpolation", "Hides an unsteady connection. Best at 0.", "cl_extraDelay", 0, 60, 1, "%.0f ms") },
        {},
        {}
    };
    if (t != Weapons) return v[size_t(std::clamp(t, 0, int(v.size()) - 1))];
    static std::map<int, std::vector<S>> guns;
    auto& g = guns[weapon_];
    if (!g.empty()) return g;
    const std::string k = std::string("w_") + kWeaponKeys[weapon_] + "_";
    g = { N("Sensitivity", "", k + "sens", 25,
        200, 1, "%.0f%%"), N("Field of View", "", k + "fov", 59, 130, 1, "59=Same|%.0f"),
        N("Zoom FOV", "", k + "zoom", 9, 90, 1, "9=Same|%.0f"),
        C("Crosshair Style", "", k + "crosshair",
            {{"Same", ""}, {"Dot", "30"}, {"Square", "31"}, {"Cross", "32"}, {"T", "33"}, {"Circle", "35"}}) };
    auto add = [&](std::initializer_list<S> l) { g.insert(g.end(), l); };
    if (weapon_ == WP_LIGHTNING)
        add({
            H("Lightning Beam"),
            C("Beam Style", "", "cg_beam",
                {{"Classic", "0"}, {"Line", "1"}, {"Hidden", "7"}}),
            C("Beam Texture", "", "cg_lightningStyle",
                {{"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}}, "!cg_beam"),
            K("Beam Colour", "", "cg_beamColor", "!cg_beam=7"),
            N("Beam Width", "", "cg_beamWidth", 1, 30, 0.5f, "%.1f", "!cg_beam=7"),
            N("Beam Opacity", "", "cg_beamOpacity", 0.05f, 1, 0.05f, "%.2f",
                "!cg_beam=7"),
            C("Beam Origin", "", "cg_beamStart", {{"Gun", "0"}, {"Centre", "1"}, {"Left", "2"}}, "!cg_beam=7"),
            T("Hit Beam Colour", "", "cg_beamHit",
                "!cg_beam=7"),
            K("Hit Colour", "", "cg_beamHitColor", "cg_beamHit&!cg_beam=7"),
            T("Impact Effect", "", "cg_lightningImpact"),
            H("Enemy Beams"),
            C("Beam Style", "", "cg_enemyBeam", {{"Same as Mine", "-1"}, {"Classic", "0"}, {"Line", "1"}}),
            K("Beam Colour", "", "cg_enemyBeamColor", "!cg_enemyBeam=-1"),
            N("Beam Width", "", "cg_enemyBeamWidth", 1, 30, 0.5f, "%.1f", "!cg_enemyBeam=-1")
        });
    if (weapon_ == WP_RAILGUN)
        add({ H("Rail Trail"), C("Trail Style", "Its colour is under Player Profile.", "cg_railStyle",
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
        T("Auto Switch on Pickup", "", "cg_autoswitch"),
        T("Select Empty Weapons", "", "cg_switchToEmpty"),
        H("Projectiles"),
        K("Projectile Colour", "", "cg_projectileColor", "", true),
        N("Explosion Scale", "Damage and range stay the same.", "cg_explosionSize", 0.2f, 1.5f,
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
                        s.also = {"cg_enemyHeadColor", "cg_enemyLowerColor"};
                    }
                    if (s.var == "cg_forceEnemyModel") s.label = "Enemy Model";
                    if (s.var == "cg_enemyStyle") s.label = "Enemy Material";
                    if (s.var == "r_wallMaterial") {
                        s.label = "World Material";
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

// A name alone means "set and not zero".
bool Menu::shown(const Setting& s) const {
    if (s.type != Setting::Header && !sh.con->find(s.var)) return false;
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
    std::replace(r.begin(), r.end(), '_', ' ');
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

static constexpr int kModelCols = 8, kShapeCols = 10;
static constexpr float kModelRow = 108, kShapeRow = 62;
static constexpr int kArtCols[3] = {3, 5, 6};
static constexpr float kArtRow[3] = {136, 126, 124};

static float artHeight(const auto& s, size_t n) {
    return 14 + std::ceil(float(n) / float(kArtCols[s.art])) * kArtRow[s.art] + (s.art ? 0.0f : 40.0f);
}

float Menu::rowHeight(const Setting& s) const {
    if (s.type == Setting::Header) return kHead;
    if (s.type == Setting::Shape) return kRow + 4 * kShapeRow + 14;
    if (s.type == Setting::Style) return kRow + std::ceil(float(styles(s.var).size()) / 3) * kStyleRow + 12;
    if (colorVar_ != s.var) return kRow;
    if (s.type == Setting::Picture) return kRow + artHeight(s, artOf(s).size());
    if (s.type == Setting::Colour) return kRow + 262;
    return s.type == Setting::Model ? kRow + 14 + std::ceil(float(models_.size() + 1) / kModelCols) * kModelRow : kRow;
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

// A name on the left, its control at the right edge. The one you are at has a block of its own.
float Menu::settingRow(Rect q, const Setting& s) {
    const bool open = (s.type == Setting::Colour || s.type == Setting::Model || s.type == Setting::Picture) && colorVar_ == s.var;
    const float h = rowHeight(s), right = q.x + q.w - 16, cw = 340, y = q.y + 8;
    const Rect b{q.x, q.y, q.w, h};
    struct Own { Ui& u; ~Own() { u.scope = 0; } } own{ui};
    ui.scope = ui.id(s.var, 9);
    if (ui.moved && ui.hot(b)) focus_ = &s;
    const bool on = focus_ == &s;
    const float lit = ui.anim(ui.id(s.var, 5), on ? 1.0f : 0.0f, 36);
    if (lit > 0.01f) ui.box(b, a(hi, int(20 * lit)));
    Cvar* c = sh.con->find(s.var);
    if (!c) return h;
    auto from = foundIn_.find(&s);
    const bool two = from != foundIn_.end(), off = changed(s);
    ui.textFit(Font::Strong, kText, q.x + 16, q.y + (two ? 3 : 12), q.w - cw - 40, s.label, on ? hi : dim);
    if (two) ui.textFit(Font::Body, 16, q.x + 16, q.y + 28, q.w - cw - 40, from->second, mute);
    if (advanced() && off) ui.box({q.x + 4, q.y + 22, 6, 6}, accent);   // not at its default
    const int i = (ui.id(s.var) & 0x3fffff) * 64 + (1 << 28);
    if (s.type == Setting::Shape)
        crosshairGrid({q.x + 16, q.y + kRow, q.w - 32, 4 * kShapeRow});
    else if (s.type == Setting::Toggle) {
        const bool v = !c->value.empty() && c->value != "0";
        if (ui.toggle(right, q.y + 12, v)) put(s, v ? "0" : "1");
        if (s.var == "cg_showHitbox" && sh.isLive && !sh.game->net.ownServer) ui.text(Font::Body, kNote, right - 68, q.y + 15, "Not in this match", mute, 2);
    } else if (s.type == Setting::Button) {
        if (ui.button({right - 150, y - 1, 150, 36}, s.fmt)) startPlacing();
    } else if (s.type == Setting::Slider) {
        const float same = offAt(s.fmt);
        float v = c->f == 0 && same > 0 ? same : c->f;
        std::string word, fmt = s.fmt;
        if (same >= 0) {
            const size_t e = fmt.find('='), p = fmt.find('|');
            word = fmt.substr(e + 1, p - e - 1);
            fmt = v <= same ? word : fmt.substr(p + 1);
        }
        if (ui.slider({right - cw, y, cw, 34}, v, s.lo, s.hi, s.step, i + 4, fmt.c_str())) put(s, same >= 0 && v <= same ? "0" : trimmed(v));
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
        if (w <= cw + 50) {   // few and short: side by side
            if (const int r = ui.choice(right - w, y, n, sel, w); r >= 0) put(s, s.opt[size_t(r)].second);
        } else if (const int d = ui.stepper(right, y, 300, sel < 0 ? c->value : n[size_t(sel)]))
            put(s, s.opt[size_t(std::clamp(sel + d, 0, int(s.opt.size()) - 1))].second);
        if (s.var == "cg_hitTone" && atoi(c->value.c_str()) != (sel < 0 ? 0 : atoi(s.opt[size_t(sel)].second.c_str()))) sh.game->previewSound(false);   // hear it at once
    } else if (s.type == Setting::Style) {
        const std::string now = styleNow(s);
        if (now.empty()) ui.text(Font::Body, kNote, right, q.y + 15, "Your own", mute, 2);
        for (size_t k = 0; k < styles(s.var).size(); k++) {
            auto& m = styles(s.var)[k];
            const float w = (q.w - 26) / 3;
            const Rect t{q.x + 16 + float(k % 3) * w, q.y + kRow + float(k / 3) * kStyleRow, w - 6, kStyleRow - 6};
            const bool sel = now == m.name;
            const float k2 = ui.anim(ui.id(m.name, 6), ui.hot(t) ? 1.0f : 0.0f, 34);
            ui.plate(t, sel ? hi : mix(panel, hover, k2), 10);
            ui.textFit(Font::Strong, 20, t.x + t.w / 2, t.y + 10, t.w - 16, m.name, sel ? ink : hi, 1);
            if (ui.clicked(t)) pickStyle(s, int(k));
        }
    } else if (s.type == Setting::Picture) {
        const auto l = artOf(s);
        const int k = artNow(s, l);
        const std::string name = k < 0 ? "Your own" : l[size_t(k)].name;
        const float pw = s.art ? 34.0f : 60.0f, nw = ui.width(Font::Strong, 20, name);
        const Rect cur{right - nw - pw - 58, y, nw + pw + 58, 34};
        const bool warm = ui.hot(cur);
        ui.box(cur, open || warm ? hover : panel);
        if (k >= 0) artImage({cur.x, y, pw, 34}, s, l[size_t(k)]);
        ui.text(Font::Strong, 20, right - 38, y + 5, name, hi, 2);
        ui.icon(open ? "\uE70E" : "\uE70D", 13, right - 18, y + 17, open || warm ? hi : dim);
        if (ui.clicked(cur)) colorVar_ = open ? "" : s.var;
        if (open) artGrid({q.x + 16, q.y + kRow + 6, q.w - 32, h - kRow - 12}, s);
    } else if (s.type == Setting::Model) {
        auto& all = playerModels();
        const std::string now = modelOnly(c->value);
        auto icon = [&](const std::string& m) {
            return ui.r.registerMaterial("models/players/" + m + "/icon_default", Surface::Ui);
        };
        const float nw = ui.width(Font::Strong, 20, modelName(now)), pw = now.empty() ? 14.0f : 44.0f;
        const Rect cur{right - nw - pw - 44, y, nw + pw + 44, 34};
        const bool warm = ui.hot(cur);
        ui.box(cur, open || warm ? hover : panel);
        if (!now.empty() && ui.r.imageReady(icon(now))) ui.image({cur.x, y, 34, 34}, icon(now), {255, 255, 255, 255});
        ui.text(Font::Strong, 20, right - 38, y + 5, modelName(now), hi, 2);
        ui.icon(open ? "\uE70E" : "\uE70D", 13, right - 18, y + 17, open || warm ? hi : dim);
        if (ui.clicked(cur)) colorVar_ = open ? "" : s.var;
        const float w = (q.w - 32) / kModelCols;
        for (size_t k = 0; open && k <= all.size(); k++) {
            const std::string m = k ? all[k - 1] : "";
            const Rect t{q.x + 16 + float(k % kModelCols) * w, q.y + kRow + 6 + float(k / kModelCols) * kModelRow, w - 5, kModelRow - 5};
            const bool sel = m == now;
            ui.box(t, sel ? hi : ui.hot(t) ? hover : panel);
            const Rect pic{t.x, t.y, t.w, t.w};
            if (!k)
                ui.text(Font::Display, 44, t.x + t.w / 2, t.y + 12, "?", sel ? ink : mute, 1);
            else if (ui.r.imageReady(icon(m)))
                ui.image(pic, icon(m), {255, 255, 255, 255});
            ui.textFit(Font::Strong, 16, t.x + t.w / 2, t.y + t.w + 4, t.w - 4, k ? modelName(m) : "Theirs", sel ? ink : dim, 1);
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
        const Rect sw{right - 88, y + 2, 88, 30};
        ui.box(sw, !seen ? panel : Color{u8(v >> 24), u8(v >> 16), u8(v >> 8), 255}, 0, ui.hot(sw) || open ? hi : hair, open || ui.hot(sw) ? 2.0f : 1.0f);
        if (!seen) ui.text(Font::Body, kNote, sw.x + 44, y + 7, "Automatic", dim, 1);
        if (ui.clicked(sw)) colorVar_ = open ? "" : s.var;
        if (open) {
            u32 n = v;
            if (ui.colorPicker({q.x + 16, q.y + kRow + 6, q.w - 32, 190}, n, i + 4)) put(s, strf("0x%08x", n));
            const Rect hx{q.x + 16, q.y + kRow + 206, 140, 40};   // the number, for a colour from somewhere else
            if (hexVar_ != s.var || ui.editing != &hex_) {
                ui.box(hx, ui.hot(hx) ? hover : panel);
                ui.text(Font::Mono, kNote, hx.x + 14, hx.y + 10, !seen ? "" : strf("%06X", v >> 8), hi);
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
            if (s.clearable && !none && ui.link(lx, hx.y + 10, "Automatic", true)) {
                put(s, "");
                colorVar_.clear();
            }
        }
    }
    return h;
}

void Menu::rows(Rect q, const std::vector<const Setting*>& l, int scrollId) {
    std::vector<float> at(l.size());
    float total = 0;
    int heads = 0;
    for (size_t i = 0; i < l.size(); i++) {
        if (l[i]->type == Setting::Header && !i) total -= 24;   // the first one needs no room above it
        at[i] = total;
        total += rowHeight(*l[i]);
        heads += l[i]->type == Setting::Header;
    }
    if (heads > 2) {   // what is on this page, to jump there
        float x = q.x + 16, y = q.y;
        size_t here = 0;
        for (size_t i = 0; i < l.size(); i++) if (l[i]->type == Setting::Header && (at[i] <= rowsAt_ + 60 || !i)) here = i;
        const bool end = rowsAt_ > 1 && rowsAt_ >= total + 12 - (q.h - 40) - 34;   // the last ones never get to the top
        if (end) for (size_t i = 0; i < l.size(); i++) if (l[i]->type == Setting::Header) here = i;
        for (size_t i = 0; i < l.size(); i++) {
            if (l[i]->type != Setting::Header) continue;
            const float w = ui.width(Font::Strong, 19, l[i]->label);
            if (x + w > q.x + q.w - 8) { x = q.x + 16; y += 32; }
            const Rect b{x - 9, y - 5, w + 18, 32};
            const bool on = i == here, warm = ui.hot(b);
            if (on) ui.box({x, y + 25, w, 2}, hi);
            ui.text(Font::Strong, 19, x, y, l[i]->label, on || warm ? hi : dim);
            if (ui.clicked(b)) ui.scrollTo(scrollId, i ? at[i] + 14 : 0);
            x += w + 22;
        }
        y += 44;
        q.h -= y - q.y;
        q.y = y;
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
            ui.reveal(scrollId, k > 1 ? at[size_t(k)] - kHead : 0, at[size_t(k)] + kRow + 4, q.h);
        }
        if (ui.key == "LEFTARROW") adjust(*focus_, -1);
        if (ui.key == "RIGHTARROW") adjust(*focus_, 1);
        if (ui.key == "ENTER" && (focus_->type == Setting::Colour || focus_->type == Setting::Model || focus_->type == Setting::Picture))
            colorVar_ = colorVar_ == focus_->var ? "" : focus_->var;
        if (ui.key == "ENTER" && focus_->type == Setting::Toggle) adjust(*focus_, var(focus_->var).empty() || var(focus_->var) == "0" ? 1 : -1);
        if (ui.key == "ENTER" && focus_->type == Setting::Button) startPlacing();
        if (ui.key == "BACKSPACE" && changed(*focus_)) set(focus_->var, sh.con->find(focus_->var)->def);
    }
    const float off = ui.scroll({q.x, q.y, q.w + 18, q.h}, total + 12, scrollId);
    rowsAt_ = off;
    rowsEnd_ = q.y + std::min(total + 12, q.h);
    ui.clip({q.x, q.y, q.w, q.h});
    for (size_t i = 0; i < l.size(); i++)
        if (at[i] - off < q.h && at[i] - off > -rowHeight(*l[i])) {
            const Rect b{q.x, q.y + at[i] - off, q.w, 0};
            if (l[i]->type != Setting::Header) settingRow(b, *l[i]);
            else ui.text(Font::Title, 26, b.x + 16, b.y + 30, l[i]->label, hi);
        }
    ui.unclip();
}

std::string Menu::usual(const Setting& s) const {
    const Cvar* c = sh.con->find(s.var);
    if (!c) return "";
    if (s.type == Setting::Toggle) return c->def.empty() || c->def == "0" ? "Off" : "On";
    if (s.type == Setting::Choice) for (auto& [n, v] : s.opt) if (iequals(v, c->def)) return n;
    if (s.type == Setting::Slider) {
        const float same = offAt(s.fmt), v = float(atof(c->def.c_str()));
        const std::string f = s.fmt;
        if (same < 0) return strf(f.c_str(), double(v));   // NOLINT: from the settings table
        return v <= same ? f.substr(f.find('=') + 1, f.find('|') - f.find('=') - 1) : strf(f.c_str() + f.find('|') + 1, double(v));   // NOLINT
    }
    return "";
}

void Menu::helpText(Rect q) {   // what the one you are at does, where its name does not say it already
    if (!focus_) return;
    std::string h = focus_->help;
    if (focus_->var == "ui_sound") for (auto& m : kSoundStyles) if (styleNow(*focus_) == m.name) h = m.about;
    if (focus_->var.ends_with("_sens") && focus_->var.starts_with("w_"))
        h = strf("Now %.2f.", double(sh.con->find("sensitivity")->f * sh.con->find(focus_->var)->f / 100));
    const float r = q.x + q.w - 16;
    const bool own = changed(*focus_), all = advanced();
    if (h.empty() && !own && !all) return;
    ui.box({q.x + 16, q.y, q.w - 32, 1}, theme::hair);
    ui.paragraph(Font::Body, 20, q.x + 16, q.y + 14, q.w - (all || own ? 270 : 32), h, dim);
    if (all) ui.text(Font::Mono, 16, r, q.y + 17, focus_->var, mute, 2);
    if (!own) return;
    const std::string u = usual(*focus_);
    float x = r;
    if (ui.link(x, q.y + q.h - 38, u.empty() ? "Reset" : "Reset to " + u, true)) {
        put(*focus_, sh.con->find(focus_->var)->def);
        colorVar_.clear();
    }
}

Rect Menu::rowsArea() const {
    const float x = kEdge + kColumn + 28;
    return {x, kTop, std::min(kRowsW, ui.W - x - kEdge), ui.H - kTop - kFoot};
}

Rect Menu::window() const {
    if (placing_) return {0, 0, ui.W, ui.H};
    if (page != Settings || !find_.empty() || onlyChanged_ || (tab != Presets && (tab < Video || tab > Hud))) return {};
    const Rect q = rowsArea();
    const float x = q.x + q.w + 24;
    return {x, 0, ui.W - x, ui.H};
}

ClientGame::Preview Menu::preview() const {
    using P = ClientGame::Preview;
    if (placing_) return P::Enemy;
    if (window().w > 0 && tab == World && (colorVar_.starts_with("r_sky") || (focus_ && focus_->var.starts_with("r_sky"))) && atoi(var("r_sky").c_str()) > SKY_COLOUR) return P::Sky;
    return window().w <= 0 ? P::None : tab == Presets ? P::Fight : tab == Weapons && weapon_ == WP_LIGHTNING ? P::Beam : P::Enemy;
}

std::vector<std::pair<int, const char*>> Menu::settingsTabs() const {
    if (!advanced()) return kEasyTabs;
    std::vector<std::pair<int, const char*>> v;
    for (int i = 0; i < TabCount; i++) v.push_back({i, kTabs[i]});
    return v;
}

std::vector<Menu::Item> Menu::settingsItems(int& sel) {
    std::vector<Item> v;
    sel = -1;
    for (auto& [i, name] : settingsTabs()) {
        if (i == tab && find_.empty() && !onlyChanged_) sel = int(v.size());
        v.push_back({name, ""});
    }
    if (advanced()) {
        if (onlyChanged_) sel = int(v.size());
        v.push_back({"Modified Settings", "", true});
    }
    return v;
}

void Menu::openSettings(int i) {
    const auto tabs = settingsTabs();
    onlyChanged_ = i >= int(tabs.size());
    if (!onlyChanged_) tab = tabs[size_t(i)].first;
    find_.clear();
    ui.editing = nullptr;
    colorVar_.clear();
    capture_.clear();
    name_.clear();
    focus_ = nullptr;
    ui.key.clear();
    ui.age = std::min(ui.age, 120.0f);   // the new one comes in, only shorter
}

void Menu::settingsPage(Rect) {
    const bool all = advanced();
    const auto tabs = settingsTabs();
    if (!all && std::none_of(tabs.begin(), tabs.end(), [&](auto& t) { return t.first == tab; }) && tab != Player && tab != Configs) tab = Presets;
    if (!all) onlyChanged_ = false;
    Rect q = rowsArea();
    const bool person = tab == Player && find_.empty() && !onlyChanged_;
    if (person) frost(q.x + q.w + 80, 110);
    else if (window().w > 0) frost(q.x + q.w + 150, 170);
    else frost(ui.W, 0);
    {
        int sel = -1;
        const auto items = settingsItems(sel);
        const int was = tab;
        const bool c = onlyChanged_;
        columnItems(items, sel);
        if (tab != was || c != onlyChanged_) return;   // another one from the next picture on
    }
    auto in = ui.enter(50, -24, 0);
    const std::string name = !find_.empty() ? "Search" : onlyChanged_ ? "Modified Settings" : [&] {
        for (auto& [i, n] : tabs) if (i == tab) return n;
        return kTabs[tab];
    }();
    // how much there is to set, and the search, which always looks through everything
    if (const int m = ui.segments({q.x + q.w - 226, q.y + 4, 226, 44}, {"Easy", "Advanced"}, all); m >= 0) {
        sh.con->set("ui_advanced", std::to_string(m));
        onlyChanged_ = false;
        find_.clear();
        focus_ = nullptr;
        colorVar_.clear();
        return;
    }
    title(q, name, "", 246);
    ui.field({q.x, q.y + 72, q.w, 48}, find_, "Search all settings");
    if (find_.empty() && ui.editing != &find_) ui.cap(q.x + q.w - 12, q.y + 96, "/", dim, hair);
    if (!find_.empty()) onlyChanged_ = false;
    if (!ui.editing && !ask_.go && capture_.empty()) {
        const int n = int(tabs.size());
        int at = 0;
        for (int k = 0; k < n; k++) if (tabs[size_t(k)].first == tab) at = k;
        if (ui.key == "PGDN") { openSettings((at + 1) % n); return; }
        if (ui.key == "PGUP") { openSettings((at + n - 1) % n); return; }
        if (ui.key == "/") ui.editing = &find_;
    }
    q.y += 142;
    q.h -= 142;
    const float px = q.x + q.w + 84;
    const Rect wide{q.x, q.y, ui.W - q.x - kEdge, q.h}, pane{px, kTop, ui.W - kEdge - px, ui.H - kTop - kFoot};
    if (find_.empty() && !onlyChanged_) {
        if (tab == Keys) { keysTab(wide); return; }
        if (tab == Configs) { configsTab(q, pane); return; }
        if (tab == Presets) { presetsTab({q.x, q.y, q.w, q.h - kHelpH - 12}, {q.x, q.y + q.h - kHelpH, q.w, kHelpH}); return; }
        if (tab == Player) { playerTab(q, pane); return; }
    }
    Rect list{q.x, q.y, q.w, q.h - kHelpH - 12};
    std::vector<const Setting*> l;
    foundIn_.clear();
    if (find_.empty() && !onlyChanged_) {
        for (auto& s : all ? tabSettings(tab) : easySettings(tab)) {
            if (s.type == Setting::Header) {
                if (!l.empty() && l.back()->type == Setting::Header) l.pop_back();   // nothing of it is shown right now
                l.push_back(&s);
            } else if (shown(s))
                l.push_back(&s);
        }
        if (!l.empty() && l.back()->type == Setting::Header) l.pop_back();
        if (tab == Weapons && all) {
            const float top = weaponTop(list);
            list.y += top;
            list.h -= top;
        }
        rows(list, l, 530 + tab * 10);
        if (tab == Mouse) mousePane(pane);
        if (tab == Sound) soundPane(pane);
        if (tab == Network) networkPane(pane);
        if (tab == Crosshairs) crosshairPane(window());
        if (tab == Hud) {
            const Rect o = window();   // below the bar at the top
            sh.game->hudPreview({o.x * ui.s, 100 * ui.s, o.w * ui.s, (o.h - 100) * ui.s});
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
            ui.text(Font::Body, kText, list.x + 16, list.y + 6, onlyChanged_ ? "Everything is at its default." : "No setting is called that.", mute);
            focus_ = nullptr;
        } else
            rows(list, l, 690);
    }
    if (focus_) helpText({q.x, std::min(rowsEnd_ + 8, q.y + q.h - kHelpH), q.w, kHelpH});   // close to what it is about
}

// ---- weapons -----------------------------------------------------------------------------------------------------
float Menu::weaponTop(Rect q) {
    const float w = q.w / float(std::size(kTuned));
    float x = q.x;
    for (int k : kTuned) {
        const Rect b{x, q.y, w, 74};
        const bool on = weapon_ == k, warm = ui.hot(b);
        ui.box({b.x, b.y, b.w - 4, 46}, on || warm ? hover : panel);
        if (on) ui.box({b.x, b.y + 46, b.w - 4, 28}, hi);
        ui.image({x + w / 2 - 19, q.y + 6, 34, 34}, sh.game->weaponIcon(k), {255, 255, 255, 255});
        bool own = false;   // a mark on the ones that differ from the normal settings
        for (auto n : {"sens", "fov", "zoom", "crosshair"}) {
            const Cvar* c = sh.con->find(std::string("w_") + kWeaponKeys[k] + "_" + n);
            own |= c && c->value != c->def;
        }
        ui.text(Font::Strong, kNote, x + w / 2 - 2, q.y + 49, Console::upper(kWeaponKeys[k]), on ? ink : own ? accent : warm ? hi : dim, 1);
        if (warm) ui.tooltip(kWeaponNames[k]);
        if (ui.clicked(b)) {
            weapon_ = k;
            focus_ = nullptr;
            colorVar_.clear();
        }
        x += w;
    }
    return 92;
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
        const Rect b{q.x + float(i % kShapeCols) * w, q.y + float(i / kShapeCols) * h, w - 4, h - 4};
        const bool on = l[i] == mine.shape;
        ui.box(b, on ? hi : ui.hot(b) ? hover : panel);
        Crosshair c = mine;
        c.shape = l[i];
        const int light = int(c.color.r) + c.color.g + c.color.b;
        if (on ? light > 520 : light < 200) c.color = on ? ink : hi;   // it must not get lost on what it stands on
        if (on) c.outline = false;
        c.size = l[i] < CROSS_DOT ? 17 : 34;   // all alike, so only the shapes differ
        c.marker = 0;
        c.thick = std::min(c.thick, 4.0f);
        c.gap = std::min(c.gap, 7.0f);
        if (l[i])
            drawCrosshairAt(ui.r, c, {}, (b.x + b.w / 2) * ui.s + ui.ox, (b.y + b.h / 2) * ui.s + ui.oy);
        else
            ui.text(Font::Strong, kNote, b.x + b.w / 2, b.y + b.h / 2 - 11, "Off", on ? ink : dim, 1);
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
        ui.box(q, toColor(var("r_skyColor")));
        return;
    } else if (!s.art && a.id > SKY_COLOUR)
        m = ui.r.skySample(a.id);
    ui.box(q, panel);
    if (m >= 0)
        ui.image(q, m, white);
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
        const bool on = int(i) == now, warm = ui.hot(t);
        ui.box(t, on ? hi : warm ? hover : panel);
        artImage({t.x, t.y + (s.art == 2 ? 4.0f : 0.0f), t.w, t.h - 30}, s, l[i]);
        ui.textFit(Font::Strong, 17, t.x + t.w / 2, t.y + t.h - 25, t.w - 8, l[i].name, on ? ink : warm ? hi : dim, 1);
        if (ui.clicked(t)) pickArt(s, l[i]);
    }
    if (s.art) return;
    float x = q.x + q.w - 4;
    const float y = q.y + q.h - 32;
    if (ui.link(x, y, "Open folder", true)) sh.openFolder(sh.home + "/skies");
    if (ui.link(x, y, "Add your own", true)) if (std::string f = sh.pickPicture(); !f.empty()) addSky(f);
    ui.textFit(Font::Body, kNote, q.x + 2, y + 1, x - q.x - 20, "Panoramas: jpg, png, hdr", mute);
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
    const Rect z{o.x + o.w - kEdge - 220, o.y + o.h - kFoot - 44, 220, 44};
    ui.glass(z);
    if (const int c = ui.segments(z, {"Real Size", "4x"}, zoomCross_); c >= 0) zoomCross_ = c;
}

// ---- mouse -------------------------------------------------------------------------------------------------------
void Menu::mousePane(Rect q) {
    const float sn = std::max(sh.con->find("sensitivity")->f, 0.001f),
        yaw = std::max(std::fabs(sh.con->find("m_yaw")->f), 0.0001f), dpi = std::max(sh.con->find("ui_dpi")->f, 50.0f);
    auto in = ui.enter(110, 30, 0);
    ui.text(Font::Display, 118, q.x, q.y - 34, strf("%.1f cm", double(360 / (yaw * sn * dpi) * 2.54f)), accent);
    ui.text(Font::Body, 24, q.x + 2, q.y + 104, "for a full turn", dim);
    float y = q.y + 206;
    ui.text(Font::Title, 26, q.x, y, "From Another Game", hi);
    y += 48;
    if (const int c = ui.choice(q.x, y, {"CS2, Apex", "Valorant", "Overwatch"}, senseGame_, q.w, 38); c >= 0) senseGame_ = c;
    static const float per[3] = {0.022f, 0.07f, 0.0066f};
    y += 54;
    const bool enter = ui.field({q.x, y, 250, 46}, senseText_, "Your sensitivity there");
    const float there = float(atof(senseText_.c_str())), here = there * per[senseGame_] / yaw;
    if (ui.button({q.x + 262, y, 180, 46}, there > 0 ? strf("Use %.3f", double(here)) : "Use", Ui::Primary, there > 0)
        || (enter && there > 0)) {
        set("sensitivity", trimmed(here));
        ui.editing = nullptr;
    }
}

// ---- sound -------------------------------------------------------------------------------------------------------
void Menu::soundPane(Rect q) {
    auto in = ui.enter(110, 30, 0);
    if (const int c = ui.segments({q.x, q.y + 4, 300, 44}, {"Hit Sound", "Kill Sound"}, killSound_); c >= 0) killSound_ = c;
    const std::string v = killSound_ ? "cg_killSound" : "cg_hitSound", sw = killSound_ ? "cg_killBeep" : "cg_hitBeep";
    float lx = q.x + q.w;
    if (ui.link(lx, q.y + 14, "Open folder", true)) sh.openFolder(sh.home + "/sounds");
    if (ui.link(lx, q.y + 14, "Add a file", true))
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
    const Rect lv{q.x, q.y + 72, q.w, q.h - 72};
    const float rh = 48, off = ui.scroll(lv, float(it.size()) * rh, 9520);
    ui.clip(lv);
    const std::string cur = var(v);
    Rect m{};
    for (size_t i = 0; i < it.size(); i++) if (cur == it[i].second) m = ui.glide(9525, {q.x, float(i) * rh, q.w - 14, rh - 2});
    m.y += lv.y - off;
    auto show = [&](bool on) { for (size_t i = 0; i < it.size(); i++) {
        const Rect b{q.x, lv.y + float(i) * rh - off, q.w - 14, rh - 2};
        const auto l = ui.tone(b, on);
        ui.textFit(Font::Strong, kText, b.x + 16, b.y + 10, b.w - 60, it[i].first, l.a);
        if (l.warm || l.on) ui.icon("\uE768", 15, b.x + b.w - 24, b.y + 23, l.on ? ink : hi);   // press to hear it
        if (!on && ui.clicked(b)) {
            set(v, it[i].second);
            if (var(sw) == "0" || var(sw).empty()) set(sw, "1");
            sh.game->previewSound(killSound_);
        }
    } };
    show(false);
    ui.mark(m, show);
    ui.unclip();
}

// ---- network -----------------------------------------------------------------------------------------------------
// Where the time goes between hand, screen and server, measured while it runs. Words only where something can be done.
void Menu::networkPane(Rect q) {
    const DelayInfo d = sh.delays ? sh.delays() : DelayInfo{};
    const float hz = float(std::max(d.hz, 30)), mouse = d.mouseRate > 0 ? 500.0f / float(d.mouseRate) : 0,
        draw = d.draw + d.frame / 2, scan = 500 / hz + (d.path == 0 ? 1000 / hz : 0) + (d.vsync ? 500 / hz : 0), all = mouse + draw + scan;
    auto in = ui.enter(110, 30, 0);
    ui.text(Font::Display, 118, q.x, q.y - 34, strf("%.1f ms", double(all)), accent);
    ui.text(Font::Body, 24, q.x + 2, q.y + 104, "from your hand to the screen", dim);
    if (d.match) {
        const float x = q.x + std::max(q.w * 0.5f, 330.0f);
        ui.text(Font::Display, 118, x, q.y - 34, strf("%.0f ms", double(d.key + d.ping / 2)), hi);
        ui.text(Font::Body, 24, x + 2, q.y + 104, "from your key to the server", dim);
    }
    // the three shares of it, as long as they take
    float x = q.x, y = q.y + 164;
    const std::pair<float, Color> share[3] = {{mouse, hi}, {draw, dim}, {scan, mute}};
    for (auto& [ms, c] : share) {
        const float w = q.w * ms / std::max(all, 0.01f);
        ui.box({x, y, std::max(w - 3, 1.0f), 16}, c);
        x += w;
    }
    y += 44;
    auto part = [&](const char* name, const std::string& value, const std::string& text, bool trouble, const Color* mark = nullptr) {
        if (mark) ui.box({q.x, y + 7, 12, 12}, *mark);
        ui.text(Font::Strong, kText, q.x + (mark ? 24 : 0), y, name, hi);
        ui.text(Font::Strong, kText, q.x + q.w, y, value, trouble ? warn : hi, 2);
        y += 32;
        if (!text.empty()) y = ui.paragraph(Font::Body, 19, q.x + (mark ? 24 : 0), y - 2, q.w - 110, text, trouble ? warn : mute);
        y += 12;
    };
    part("Mouse Polling", d.mouseRate ? strf("%.2f ms", double(mouse)) : "-", !d.mouseRate ? "Move the mouse to measure it."
        : d.mouseRate < 700 ? strf("%d reports a second. Its own software may allow 1000.", d.mouseRate) : "", d.mouseRate && d.mouseRate < 700, &share[0].second);
    part("Render Latency", strf("%.1f ms", double(draw)), "", d.gpu > 3, &share[1].second);
    part("Display Latency", strf("%.1f ms", double(scan)), d.vsync ? "VSync makes frames wait." : d.path == 0
        ? "The picture goes through the Windows desktop. Use fullscreen and close overlays." : "", d.vsync || d.path == 0, &share[2].second);
    y += 14;
    part("Audio Latency", d.sound > 0 ? strf("%.1f ms", double(d.sound)) : "-", "", false);
    if (!d.match) return;
    part("Ping", strf("%.0f ms", double(d.ping)), "", d.ping > 90);
    part("Interpolation Delay", strf("%.0f ms", double(std::max(d.ping / 2 + d.view, 0.0f))),
        d.rewind > 78 ? strf("The server looks back 75 ms and you need %.0f: aim slightly ahead.", double(d.rewind)) : "", d.rewind > 78);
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
            {"Use Item", "+button2"},
            {"Walk", "+speed"},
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
            {"Ready Up", "readyup"},
            {"Vote Yes", "vote yes"},
            {"Vote No", "vote no"},
            {"Console", "toggleconsole"},
            {"Save Match Demo", "savedemo"},
            {"Chat History", "+chat"},
            {"Accuracy Stats", "+acc"},
            {"Drop Weapon", "dropweapon"},
            {"Screenshot", "screenshot"},
            {"Toggle Fullscreen", "togglefullscreen"},
            {"Toggle Hitbox Overlay", "toggle cg_showHitbox"},
            {"Toggle Audio Isolation", "toggle cg_isolate"}
        }}
    };
    static constexpr size_t few[3] = {7, 11, 7};
    const bool all = advanced();
    const float gap = 44, cw = (q.w - gap * 2) / 3, rh = std::min(all ? 42.0f : 50.0f, (q.h - 48) / (all ? 19.0f : 11.0f));
    for (size_t c = 0; c < g.size(); c++) {
        const float x = q.x + float(c) * (cw + gap);
        float y = q.y;
        ui.text(Font::Title, 26, x + 14, y, g[c].first, hi);
        y += 46;
        size_t shown1 = 0;
        for (auto& [l, cmd] : g[c].second) {
            if (!all && shown1++ >= few[c]) break;
            const Rect b{x, y, cw, rh - 2};
            const bool cap = capture_ == cmd, warm = ui.hot(b);
            const float cy = y + rh / 2 - 1;
            if (cap || warm) ui.box(b, cap ? accent : theme::panel);
            ui.textFit(Font::Strong, 20, x + 14, cy - 12, cw - 150, l, cap ? ink : warm ? hi : dim);
            if (cap)
                ui.text(Font::Strong, kNote, x + cw - 14, cy - 11, cw > 400 ? "Press a key, Del clears" : "Press a key", ink, 2);
            else {
                float r = x + cw - 14;
                int n = 0;
                for (auto& [k, v] : sh.con->binds)
                    if (std::string first = v.substr(0, v.find(';'));
                        iequals(first.substr(0, first.find_last_not_of(' ') + 1), cmd) && n++ < 2) {
                        ui.cap(r, cy, k, hi, theme::hair);
                        r -= std::max(ui.width(Font::Strong, 16, k) + 16, 28.0f) + 6;
                    }
                if (!n) ui.text(Font::Body, kNote, r, cy - 11, "Not set", mute, 2);
            }
            if (ui.clicked(b)) { capture_ = cmd; captureAt_ = nowNs(); }
            y += rh;
        }
    }
}

// ---- player ------------------------------------------------------------------------------------------------------
void Menu::playerTab(Rect q, Rect p) {
    if (name_.empty() && ui.editing != &name_) name_ = var("name").empty() ? sh.steam->personaName() : var("name");
    float y = q.y;
    ui.textFit(Font::Display, 64, q.x, y - 12, q.w, name_.empty() ? "Your name" : name_, hi);
    y += 82;
    const bool enter = ui.field({q.x, y, q.w - 152, 48}, name_, "Name");
    while (name_.size() > 35) name_.pop_back();
    const bool now = !name_.empty() && name_ != var("name");
    if (ui.button({q.x + q.w - 140, y, 140, 48}, "Save", Ui::Primary, now) || (enter && now)) {
        set("name", name_);
        ui.editing = nullptr;
        sh.identity();
        ui.toast("You are now " + name_);
    }
    y += 64;
    float x = q.x;
    for (int k : {7, 1, 3, 2, 5, 4, 6, 0}) {   // colours what is typed next
        const Rect b{x, y, 40, 36};
        ui.box(b, colorCode(char('0' + k)), 0, ui.hot(b) ? hi : clear, 3);
        if (ui.clicked(b)) {
            if (name_.size() < 33) name_ += strf("^%d", k);
            ui.editing = &name_;
        }
        x += 44;
    }
    x += 20;
    if (sh.steam->ready() && ui.link(x, y + 7, "Use my Steam name")) {
        set("name", "");
        name_ = sh.steam->personaName();
        sh.identity();
    }
    y += 84;
    auto wheel = [&](const char* l, const char* v) {   // the game's own 26 weapon colours
        ui.text(Font::Strong, kText, q.x, y, l, hi);
        y += 36;
        const int at = sh.con->find(v)->i;
        const float w = q.w / 26;
        for (int i = 1; i <= 26; i++) {
            const Rect b{q.x + float(i - 1) * w, y, w, 44};
            ui.box(b, crosshairWheel(i));
            if (i == at) { ui.box({b.x, b.y - 8, w, 8}, hi); ui.box({b.x, b.y + b.h, w, 8}, hi); }
            if (ui.clicked(b)) { set(v, std::to_string(i)); sh.identity(); }
        }
        y += 78;
    };
    wheel("Rail Colour", "color1");
    wheel("Secondary Colour", "color2");
    // Model: the one you pick stands in front of you. Turn it with the mouse.
    const float gw = std::clamp(ui.W * 0.24f, 330.0f, 460.0f);
    p = {ui.W - kEdge - gw, kTop, gw, p.h};
    const Rect room{q.x + q.w + 120, kTop, p.x - q.x - q.w - 150, p.h};
    if (ui.hot(room) && ui.down) spin_ += (ui.mouse.x - turnFrom_) / ui.s * 0.35f;
    turnFrom_ = ui.mouse.x;
    ui.glass({p.x - 90, 0, p.w + 90 + kEdge, ui.H}, {8, 10, 14, 140}, -80);
    playerModels();
    const std::string cur = lower(var("model")), base = cur.substr(0, cur.find('/')),
        skin = cur.find('/') == cur.npos ? "default" : cur.substr(cur.find('/') + 1);
    static const std::vector<std::string> sk = {"default", "red", "blue", "sport", "bright"};
    auto use = [&](const std::string& m, const std::string& s) {
        const std::string v = s == "default" ? m : m + "/" + s;
        set("model", v);
        set("headmodel", v);
        sh.identity();
    };
    int si = -1;
    for (size_t i = 0; i < sk.size(); i++) if (sk[i] == skin) si = int(i);
    if (const int r = ui.segments({p.x, p.y, p.w - 14, 44}, {"Default", "Red", "Blue", "Sport", "Bright"}, si); r >= 0)
        use(base, sk[size_t(r)]);
    const Rect lv{p.x, p.y + 60, p.w, p.h - 60};
    const int cols = std::max(int((p.w - 14) / 108), 2);
    const float w = (p.w - 14) / float(cols), h = w + 28;
    const float off = ui.scroll(lv, std::ceil(float(models_.size()) / float(cols)) * h, 9620);
    ui.clip(lv);
    for (size_t i = 0; i < models_.size(); i++) {
        const Rect b{lv.x + float(i % size_t(cols)) * w, lv.y + float(i / size_t(cols)) * h - off, w - 6, h - 6};
        if (b.y > lv.y + lv.h || b.y + b.h < lv.y) continue;
        const bool on = models_[i] == base, warm = ui.hot(b);
        ui.box(b, on ? hi : warm ? hover : panel);
        const int ic = ui.r.registerMaterial("models/players/" + models_[i] + "/icon_default", Surface::Ui);
        if (ui.r.imageReady(ic)) ui.image({b.x, b.y, b.w, b.w}, ic, {255, 255, 255, 255});
        ui.textFit(Font::Strong, kNote, b.x + b.w / 2, b.y + b.w + 1, b.w - 6, modelName(models_[i]), on ? ink : warm ? hi : dim, 1);
        if (ui.clicked(b)) use(models_[i], skin);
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
    const bool enter = ui.field({q.x, q.y, q.w - 152, 48}, saveName_, "Save the current settings as");
    if (!(ui.button({q.x + q.w - 140, q.y, 140, 48}, "Save", Ui::Secondary, !saveName_.empty())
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
    float lx = q.x + 16;
    if (ui.link(lx, q.y, "Open a file")) if (std::string f = sh.pickFile(); !f.empty()) offerConfig(f);
    if (ui.link(lx, q.y, "Open folder")) sh.openFolder(sh.home);
    if (configSel_.empty() && !configs_.empty()) configSel_ = configs_[0].path;
    const float rh = 50;
    const Rect lv{q.x, q.y + 46, q.w, q.h - 46 - 70};
    int si = 0;
    for (size_t i = 0; i < configs_.size(); i++) if (configs_[i].path == configSel_) si = int(i);
    if (listKeys(si, int(configs_.size()), 505, rh, lv.h)) configSel_ = configs_[size_t(si)].path;
    const float off = ui.scroll(lv, float(configs_.size()) * rh, 505);
    ui.clip(lv);
    for (size_t i = 0; i < configs_.size(); i++) {
        auto& c = configs_[i];
        const Rect b{q.x, lv.y + float(i) * rh - off, q.w - 12, rh - 2};
        const auto l = ui.row(b, int(i) == si);
        ui.textFit(Font::Strong, kText, b.x + 16, b.y + 11, q.w * 0.55f, c.name, l.a);
        const i64 d = (i64(::time(nullptr)) - c.time) / 86400;
        ui.text(Font::Body, kNote, b.x + b.w - 16, b.y + 13, c.owner + (d < 1 ? ", today" : d < 2 ? ", yesterday" : strf(", %d days ago", int(d))), l.c, 2);
        if (ui.clicked(b)) configSel_ = c.path;
    }
    if (configs_.empty()) ui.text(Font::Body, kText, q.x + 16, lv.y + 8, "Nothing found in your Quake Live folder.", mute);
    ui.unclip();
    saveConfigRow({q.x, q.y + q.h - 48, q.w, 48});
    if (configs_.empty()) return;
    const ConfigFile& c = configs_[size_t(std::clamp(si, 0, int(configs_.size()) - 1))];
    auto in = ui.enter(110, 30, 0);
    title(p, c.name, "");
    float y = p.y + 84;
    auto num = [&](const char* k) {
        const std::string v = c.get(k);
        return v.empty() ? "-" : trimmed(float(atof(v.c_str())));
    };
    auto fact = [&](const char* l, const std::string& v) {
        ui.text(Font::Body, kText, p.x, y, l, mute);
        ui.textFit(Font::Strong, kText, p.x + 190, y, p.w - 190, v, hi);
        y += 34;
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
    y += 26;
    ui.text(Font::Title, 26, p.x, y, "Take Over", hi);
    y += 48;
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
        ui.text(Font::Strong, kText, p.x, y + 1, t.title, n ? hi : mute);
        if (!n) ui.text(Font::Body, kText, p.x + 300, y + 1, "not in it", mute, 2);
        else if (ui.toggle(p.x + 300, y, on)) parts ^= t.part;
        y += 44;
    }
    if (!ours && c.unused)
        ui.textFit(Font::Body, kNote, p.x, y + 8, p.w, strf("%d settings of the old engine stay out.", c.unused), mute);
    const float by = p.y + p.h - 72;
    auto after = [&] {
        sh.rebind();
        sh.apply();
        sh.identity();
        name_.clear();
    };
    if (ui.button({p.x, by, std::min(p.w, 480.0f), 72}, "Load", Ui::Primary)) {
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
    if (canUndo_ && ui.link(lx, by - 44, "Undo")) {
        sh.con->restore(undo_);
        canUndo_ = false;
        after();
        ui.toast("Your previous settings are back");
    }
    if (c.owner == "Saved by you" && ui.link(lx, by - 44, "Save over it")) {
        const std::string path = c.path, name = c.name;
        ask_ = {"Save over " + name + "?", "It will hold your settings as they are now.", "Save", [this, path] {
            ui.toast(saveConfig(*sh.con, path) ? "Saved" : "Could not save it");
            findAll();
        }};
        return;
    }
    if (c.owner == "Saved by you" && ui.link(lx, by - 44, "Delete")) {
        const std::string path = c.path;
        ask_ = {"Delete " + c.name + "?", "The file is removed for good.", "Delete", [this, path] {
            std::error_code ec;
            stdfs::remove(path, ec);
            findAll();
            configSel_.clear();
        }};
    }
}
