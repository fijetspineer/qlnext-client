#include "game/cgame.h"
#include "render/styles.h"
#include "game/bytedirs.h"

const char* const kWeaponNames[WP_COUNT] = {
    "", "Gauntlet", "Machine Gun", "Shotgun", "Grenade Launcher", "Rocket Launcher", "Lightning Gun", "Railgun",
    "Plasma Gun", "BFG", "Grapple", "Nailgun", "Prox Launcher", "Chaingun", "Heavy Machine Gun"
};

const char* const kWeaponKeys[WP_COUNT] = {
    "", "g", "mg", "sg", "gl", "rl", "lg", "rg", "pg", "bfg", "gh", "ng", "prox", "cg", "hmg"
};

// Same order as the server's item list: entities refer to items by index.
#define A(c, m, i, n, t, g) {c, m, nullptr, i, n, t, g}
#define B(c, m, m2, i, n, t, g) {c, m, m2, i, n, t, g}
const ItemDef kItems[] = {
    A("", "", "", "", 0, 0),
    B("item_armor_shard", "models/powerups/armor/shard.md3", "models/powerups/armor/shard_sphere.md3",
        "icons/iconr_shard", "Armor Shard", 3, 4),
    A("item_armor_combat", "models/powerups/armor/armor_yel.md3", "icons/iconr_yellow", "Yellow Armor", 3, 2),
    A("item_armor_body", "models/powerups/armor/armor_red.md3", "icons/iconr_red", "Red Armor", 3, 1),
    A("item_armor_jacket", "models/powerups/armor/armor_grn.md3", "icons/iconr_green", "Green Armor", 3, 3),
    B("item_health_small", "models/powerups/health/small_cross.md3", "models/powerups/health/small_sphere.md3",
        "icons/iconh_green", "5 Health", 4, 4),
    B("item_health", "models/powerups/health/medium_cross.md3", "models/powerups/health/medium_sphere.md3",
        "icons/iconh_yellow", "25 Health", 4, 3),
    B("item_health_large", "models/powerups/health/large_cross.md3", "models/powerups/health/large_sphere.md3",
        "icons/iconh_red", "50 Health", 4, 2),
    B("item_health_mega", "models/powerups/health/mega_cross.md3", "models/powerups/health/mega_sphere.md3",
        "icons/iconh_mega", "Mega Health", 4, 1),
    A("weapon_gauntlet", "models/weapons2/gauntlet/gauntlet.md3", "icons/iconw_gauntlet", "Gauntlet", 1, 1),
    A("weapon_shotgun", "models/weapons2/shotgun/shotgun.md3", "icons/iconw_shotgun", "Shotgun", 1, 3),
    A("weapon_machinegun", "models/weapons2/machinegun/machinegun.md3", "icons/iconw_machinegun", "Machine Gun", 1, 2),
    A("weapon_grenadelauncher", "models/weapons2/grenadel/grenadel.md3", "icons/iconw_grenade", "Grenade Launcher", 1,
        4),
    A("weapon_rocketlauncher", "models/weapons2/rocketl/rocketl.md3", "icons/iconw_rocket", "Rocket Launcher", 1, 5),
    A("weapon_lightning", "models/weapons2/lightning/lightning.md3", "icons/iconw_lightning", "Lightning Gun", 1, 6),
    A("weapon_railgun", "models/weapons2/railgun/railgun.md3", "icons/iconw_railgun", "Railgun", 1, 7),
    A("weapon_plasmagun", "models/weapons2/plasma/plasma.md3", "icons/iconw_plasma", "Plasma Gun", 1, 8),
    A("weapon_bfg", "models/weapons2/bfg/bfg.md3", "icons/iconw_bfg", "BFG10K", 1, 9),
    A("weapon_grapplinghook", "models/weapons2/grapple/grapple.md3", "icons/iconw_grapple", "Grappling Hook", 1, 10),
    A("ammo_shells", "models/powerups/ammo/shotgunam.md3", "icons/icona_shotgun", "Shells", 2, 3),
    A("ammo_bullets", "models/powerups/ammo/machinegunam.md3", "icons/icona_machinegun", "Bullets", 2, 2),
    A("ammo_grenades", "models/powerups/ammo/grenadeam.md3", "icons/icona_grenade", "Grenades", 2, 4),
    A("ammo_cells", "models/powerups/ammo/plasmaam.md3", "icons/icona_plasma", "Cells", 2, 8),
    A("ammo_lightning", "models/powerups/ammo/lightningam.md3", "icons/icona_lightning", "Lightning", 2, 6),
    A("ammo_rockets", "models/powerups/ammo/rocketam.md3", "icons/icona_rocket", "Rockets", 2, 5),
    A("ammo_slugs", "models/powerups/ammo/railgunam.md3", "icons/icona_railgun", "Slugs", 2, 7),
    A("ammo_bfg", "models/powerups/ammo/bfgam.md3", "icons/icona_bfg", "BFG Ammo", 2, 9),
    A("holdable_teleporter", "models/powerups/holdable/teleporter.md3", "icons/teleporter", "Personal Teleporter", 6,
        1),
    B("holdable_medkit", "models/powerups/holdable/medkit.md3", "models/powerups/holdable/medkit_sphere.md3",
        "icons/medkit", "Medkit", 6, 2),
    B("item_quad", "models/powerups/instant/quad.md3", "models/powerups/instant/quad_ring.md3", "icons/quad",
        "Quad Damage", 5, 4),
    B("item_enviro", "models/powerups/instant/enviro.md3", "models/powerups/instant/enviro_ring.md3",
        "icons/envirosuit", "Battle Suit", 5, 5),
    B("item_haste", "models/powerups/instant/haste.md3", "models/powerups/instant/haste_ring.md3", "icons/haste",
        "Haste", 5, 6),
    B("item_invis", "models/powerups/instant/invis.md3", "models/powerups/instant/invis_ring.md3", "icons/invis",
        "Invisibility", 5, 7),
    B("item_regen", "models/powerups/instant/regen.md3", "models/powerups/instant/regen_ring.md3", "icons/regen",
        "Regeneration", 5, 8),
    B("item_flight", "models/powerups/instant/flight.md3", "models/powerups/instant/flight_ring.md3", "icons/flight",
        "Flight", 6, 6),
    A("team_CTF_redflag", "models/flags/r_flag.md3", "gfx/2d/flag_status/red_flag_at_base", "Red Flag", 8, 1),
    A("team_CTF_blueflag", "models/flags/b_flag.md3", "gfx/2d/flag_status/blue_flag_at_base", "Blue Flag", 8, 2),
    A("holdable_kamikaze", "models/powerups/kamikazi.md3", "icons/kamikaze", "Kamikaze", 6, 3),
    A("holdable_portal", "models/powerups/holdable/porter.md3", "icons/portal", "Portal", 6, 4),
    A("holdable_invulnerability", "models/powerups/holdable/invulnerability.md3", "icons/invulnerability",
        "Invulnerability", 6, 5),
    A("ammo_nails", "models/powerups/ammo/nailgunam.md3", "icons/icona_nailgun", "Nails", 2, 11),
    A("ammo_mines", "models/powerups/ammo/proxmineam.md3", "icons/icona_proxlauncher", "Proximity Mines", 2, 12),
    A("ammo_belt", "models/powerups/ammo/chaingunam.md3", "icons/icona_chaingun", "Chaingun Belt", 2, 13),
    A("item_scout", "models/powerups/scout.md3", "icons/scout", "Scout", 7, 1),
    A("item_guard", "models/powerups/guard.md3", "icons/guard", "Guard", 7, 2),
    A("item_doubler", "models/powerups/doubler.md3", "icons/doubler", "Damage", 7, 3),
    A("item_armorregen", "models/powerups/ammo.md3", "icons/armor_regen", "Armor Regen", 7, 4),
    A("team_CTF_neutralflag", "models/flags/n_flag.md3", "gfx/2d/flag_status/flag_at_base", "Neutral Flag", 8, 3),
    A("item_redcube", "models/powerups/orb/r_orb.md3", "icons/iconh_rorb", "Red Skull", 8, 0),
    A("item_bluecube", "models/powerups/orb/b_orb.md3", "icons/iconh_borb", "Blue Skull", 8, 0),
    A("weapon_nailgun", "models/weapons/nailgun/nailgun.md3", "icons/iconw_nailgun", "Nailgun", 1, 11),
    A("weapon_prox_launcher", "models/weapons/proxmine/proxmine.md3", "icons/iconw_proxlauncher", "Prox Launcher", 1,
        12), A("weapon_chaingun", "models/weapons/vulcan/vulcan.md3", "icons/iconw_chaingun", "Chaingun", 1, 13),
    A("item_spawnarmor", "", "icons/spawnarmor", "Spawn Armor", 5, 0),
    A("weapon_hmg", "models/weapons3/hmg/hmg.md3", "icons/weap_hmg", "Heavy Machinegun", 1, 14),
    A("ammo_hmg", "models/powerups/ammo/hmgam.md3", "icons/ammo_hmg", "Heavy Bullets", 2, 14),
    A("ammo_pack", "models/powerups/ammo/ammopack.md3", "icons/ammo_pack", "Ammo Pack", 2, 15),
    A("item_key_silver", "models/powerups/keys/key_silver.md3", "icons/key_silver", "Silver Key", 9, 1),
    A("item_key_gold", "models/powerups/keys/key_gold.md3", "icons/key_gold", "Gold Key", 9, 2),
    A("item_key_master", "models/powerups/keys/key_master.md3", "icons/key_master", "Master Key", 9, 4)
};
#undef A
#undef B
const int kNumItems = int(sizeof kItems / sizeof *kItems);
static Color mulc(Color c, float f) {
    return {u8(std::clamp(c.r * f, 0.0f, 255.0f)), u8(std::clamp(c.g * f, 0.0f, 255.0f)),
        u8(std::clamp(c.b * f, 0.0f, 255.0f)), c.a};
}

static Color mixc(Color a, Color b, float t) {
    return {u8(lerp(float(a.r), float(b.r), t)), u8(lerp(float(a.g), float(b.g), t)),
        u8(lerp(float(a.b), float(b.b), t)), u8(lerp(float(a.a), float(b.a), t))};
}

static Color unpackColor(u32 v) { return {u8(v >> 24), u8(v >> 16), u8(v >> 8), u8(v)}; }

void registerGameVars(Console& con) {
    registerLookVars(con);
    for (auto [n, v, h] : std::initializer_list<std::array<const char*, 3>>{
        {"cg_fov", "100", "horizontal field of view"},
        {"cg_zoomfov", "30", "field of view while zoomed"},
        {"cg_zoomScaling", "1", "smooth the zoom transition"},
        {"cg_drawGun", "1", "show the held weapon"},
        {"cg_drawCrosshair", "2", "0 off, 1-29 the game's, 30 dot, 31 square, 32 cross, 33 T, 34 X, 35 circle, 36 box, 37 corners, 38 diamond, 39 cg_crosshairFile"},
        {"cg_crosshairFile", "", "a picture in the crosshairs folder, for cg_drawCrosshair 39"},
        {"cg_crosshairSize", "32", ""},
        {"cg_crosshairColor", "25", "1-26, 25 is white"},
        {"cg_crosshairHitStyle", "1", "0 off, 1 another colour, 2 grows, 3 both"},
        {"cg_crosshairHitTime", "0", "how many ms the hit colour stays after the last hit; 0: until a shot misses"},
        {"cg_crosshairHitColor", "1", ""},
        {"cg_simpleItems", "0", "flat icons instead of item models"},
        {"cg_simpleItemsRadius", "15", ""},
        {"cg_simpleItemsHeightOffset", "8", ""},
        {"cg_simpleItemsBob", "0", ""},
        {"cg_itemFx", "7", "1 bob, 2 rotate, 4 scale in"},
        {"cg_forceEnemyModel", "", ""},
        {"cg_forceEnemySkin", "", ""},
        {"cg_forceTeamModel", "", ""},
        {"cg_forceTeamSkin", "", ""},
        {"cg_scalePlayerModelsToBB", "1", "scale player models to the 56-unit hitbox height like Quake Live"},
        {"cg_enemyHeadColor", "0x2a8000FF", ""},
        {"cg_enemyUpperColor", "0x2a8000FF", ""},
        {"cg_enemyLowerColor", "0x2a8000FF", ""},
        {"cg_enemyArmsColor", "", "empty: like the body"},
        {"cg_enemyHandsColor", "", "empty: like the arms"},
        {"cg_enemyFeetColor", "", "empty: like the legs"},
        {"cg_teamArmsColor", "", ""},
        {"cg_teamHandsColor", "", ""},
        {"cg_teamFeetColor", "", ""},
        {"cg_teamHeadColor", "0x808080FF", ""},
        {"cg_teamUpperColor", "0x808080FF", ""},
        {"cg_teamLowerColor", "0x808080FF", ""},
        {"cg_forceEnemyWeaponColor", "0", ""},
        {"cg_forceTeamWeaponColor", "0", ""},
        {"cg_deadBodyDarken", "1", ""},
        {"cg_peeColor", "0xffde40ff", "of what +pee does"},
        {"cg_peePower", "1", "how far it goes"},
        {"cg_peeCamera", "95", "how far away the camera is"},
        {"cg_peePuddles", "1", ""},
        {"cg_peeSound", "1", ""},
        {"cg_smokeRadius_RL", "32", "rocket trail size, 0 off"},
        {"cg_smokeRadius_GL", "0", ""},
        {"cg_railTrailTime", "400", "ms"},
        {"cg_lightningStyle", "1", "1-5"},
        {"cg_damagePlum", "1", "floating damage numbers"},
        {"cg_speedometer", "0", "1 number, 2 number and graph"},
        {"cg_drawFPS", "1", ""},
        {"cg_lagometer", "1", "network graph"},
        {"cg_hitBeep", "2", "0 off, 1 single, 2 pitch by damage"},
        {"cg_killBeep", "7", "0 off, 1-8 which sound"},
        {"cg_announcer", "1", "0 off, 1 standard, 2 evil, 3 female"},
        {"s_announcerVolume", "1", ""},
        {"cg_announcerLeadsVO", "1", "lead taken and lost"},
        {"cg_announcerTiesVO", "1", "tied for the lead"},
        {"cg_announcerRewardsVO", "1", "says the medals"},
        {"cg_announcerLastStandingVO", "1", ""},
        {"cg_buzzerSound", "1", "at the end of a match"},
        {"cg_drawRewards", "1", "medals"},
        {"cg_drawPregameMessages", "1", "what the warmup is waiting for"},
        {"cg_lowAmmoWarningSound", "1", ""},
        {"cg_lowAmmoWarningPercentile", "0.20", ""},
        {"cg_chatbeep", "0", ""},
        {"cg_teamChatBeep", "0", ""},
        {"cg_drawItemPickups", "3", ""},
        {"cg_weaponBar", "1", "0 off, 1 bottom, 2 left, 3 right"},
        {"cg_teammateNames", "1", ""},
        {"cg_enemyCrosshairNames", "1", ""},
        {"cg_isolate", "1", "hear only your opponent during a fight: 0 off, 1 on lightning servers, 2 in every free for all"},
        {"cg_hudScale", "1", "HUD size"},
        {"cg_kickScale", "0.25", "view kick on damage"},
        {"cg_bob", "0.25", "how much the view moves with your steps"},
        {"cg_drawFragMessages", "1", ""},
        {"cg_marks", "1", "holes and burns on walls"},
        {"cg_impactMarkTime", "10000", "ms until they are gone"},
        {"cg_shadows", "1", "a round shadow under players"},
        {"cg_drawSprites", "1", "signs over players: writing, no connection, medals"},
        {"cg_teammatePOIs", "1", "marks teammates who are frozen or carry the flag"},
        {"cg_autoswitch", "0", "changes to a weapon when you pick it up"},
        {"cg_switchToEmpty", "1", "weapons without ammunition can be chosen"},
        {"cg_crosshairHealth", "0", "the crosshair takes the colour of your health"},
        {"cg_crosshairPulse", "1", "the crosshair grows for a moment when you pick something up"},
        {"cg_crosshairX", "0", "moves the crosshair, on a screen of 640 by 480"},
        {"cg_crosshairY", "0", ""},
        {"cg_drawAmmoWarning", "2", "says when ammunition runs low: 0 off, 1 in the middle, 2 small"},
        {"cg_screenDamage", "0", "the edges of the screen take this colour when you are hurt; 0 is off"},
        {"cg_followKiller", "0", "while you watch somebody and they die, goes on with whoever killed them"},
        {"cg_specNames", "1", "names over players you can see while you watch"},
        {"cg_teamChatsOnly", "0", "only messages from your team"},
        {"cg_raceBeep", "7", "at the start and at checkpoints of a race: 0 off, 1-8 which sound"},
        {"cg_drawStatus", "1", ""},
        {"cg_drawInputCmds", "0", "show the keys being pressed"},
        {"cg_lightningImpact", "1", "sparks and light where the beam hits"},
        {"ui_hud", "0", "0 picks the layout by server, 1 LG, 2 classic"},
        {"cg_lgPanel", "1", "live lightning accuracy and damage"},
        {"cg_lgRecap", "1", "summary card after each fight"},
        {"cg_drawInputCmdsX", "320", "0-640"},
        {"cg_drawInputCmdsY", "400", "0-480"},
        {"cg_drawInputCmdsSize", "24", ""},
        {"cg_gunX", "0", "move the held weapon"},
        {"cg_gunY", "0", ""},
        {"cg_gunZ", "0", ""},
        {"cg_impactSparks", "1", "blood where bullets hit players"},
        {"cg_enemyStyle", "0", "0 textured, 1 flat, 2 bright, 3 metal, 4 matte, 5 comic, 6 rim, up to 22 see the menu"},
        {"cg_teamStyle", "0", "same for teammates"},
        {"cg_enemyOutline", "0", "line around visible enemies, 0-6 pixels"},
        {"cg_enemyOutlineColor", "0x000000ff", ""},
        {"cg_teamOutline", "0", ""},
        {"cg_teamOutlineColor", "0x000000ff", ""},
        {"cg_enemyDetail", "0", "how much of the texture shows through the material, 0-1"},
        {"cg_teamDetail", "0", ""},
        {"cg_enemyGun", "0", "weapons in enemy hands: 0 as they are, 1 like the body, 2 black"},
        {"cg_teamGun", "0", ""},
        {"cg_explosionSize", "1", "0.2-1.5"},
        {"cg_projectileColor", "", "rockets, grenades and plasma in one colour; empty is off"},
        {"cg_brightItems", "0", "items ignore dark corners"},
        {"cg_enemyHitFlash", "0", "enemies blink when you hit them, 0-1"},
        {"cg_deadBodies", "1", "draw dead players"},
        {"cg_gibs", "1", ""},
        {"cg_hitTiming", "1",
            "1 plays hit sounds the moment your shot touches an enemy on screen, 0 waits for the server"},
        {"cg_showHitbox", "0", "true hitbox in demos, while watching and against bots, never against other players"},
        {"cg_hitboxColor", "0xff3c3cff", ""},
        {"cg_gunBob", "1", "weapon sway"},
        {"cg_muzzleFlash", "1", "the flash at your own weapon"},
        {"cg_levelTimerDirection", "1", "1 time left, 0 time played"},
        {"cg_gunSize", "1", ""},
        {"cg_beam", "0", "0 game texture, 1 plain line, 7 hidden"},
        {"cg_beamColor", "0xffffffff", ""},
        {"cg_beamWidth", "8", ""},
        {"cg_beamOpacity", "1", ""},
        {"cg_beamStart", "0", "0 right, 1 centre, 2 left"},
        {"cg_beamHit", "0", "beam changes colour while it hits"},
        {"cg_beamHitColor", "0xff3c50ff", ""},
        {"cg_enemyBeam", "-1", "-1 same as yours"},
        {"cg_enemyBeamColor", "0xffffffff", ""},
        {"cg_enemyBeamWidth", "8", ""},
        {"cg_railStyle", "0", "0 classic, 1 plain line"},
        {"cg_railWidth", "6", ""},
        {"cg_damageDirection", "0", "shows where damage came from"},
        {"cg_crosshairRGB", "", "any colour; empty uses cg_crosshairColor"},
        {"cg_crosshairThickness", "2", "of the lines, from shape 32 on"},
        {"cg_crosshairGap", "4", "free space in the middle, shapes 32 to 34"},
        {"cg_crosshairDot", "0", "a dot in the middle, from shape 32 on"},
        {"cg_crosshairOutline", "1", "black edge, from shape 30 on"},
        {"cg_crosshairHitRGB", "", "hit colour; empty uses cg_crosshairHitColor"},
        {"cg_hitMarker", "0", "0 off, 1 hits, 2 kills only"},
        {"cg_hudColor", "", "numbers and names on the HUD, empty for the standard"},
        {"cg_hudAccent", "", "your own numbers on the HUD, empty for orange"},
        {"cg_damagePlumMode", "0", "0 one number per hit, 1 one running total"},
        {"cg_damagePlumSize", "1", ""},
        {"cg_damagePlumColor", "", "empty colours by damage"},
        {"cg_streakCounter", "0", "count consecutive lightning hits next to the crosshair"},
        {"cg_hudOpacity", "0.84", ""},
        {"cg_hudStyle", "0", "0 simple, 1 full"},
        {"cg_hudVitals", "0", "0 bars, 1 numbers only, 2 rings around the crosshair, 3 hidden"},
        {"cg_hudRise", "0", "move health and armour up"},
        {"cg_hudPlaces", "", "what was moved on the full HUD: name, right, down, in 1080ths of the height"},
        {"cg_hudPlacesSimple", "", "the same for the simple one"},
        {"cg_hudHealthColor", "", "health bar, empty for white with blue above 100"},
        {"cg_hudArmorColor", "", "armour bar, empty for green"},
        {"cg_hudTop", "1", "clock and score"},
        {"cg_hudKillFeed", "1", ""},
        {"cg_hudChat", "1", "chat and messages"},
        {"cg_aliases", "1", "shows what you call people instead of their name"},
        {"cg_drawClock", "0", "local time"},
        {"r_aspect", "0", "0 native, 1 stretched 4:3, 2 stretched 5:4, 3 stretched 16:10"},
        {"cg_hitSound", "", "empty for the original, tone:<name>, or file:<name> from the sounds folder"},
        {"cg_hitVolume", "1", "0-2"},
        {"cg_hitTone", "0", "lightning hits: 0 a beep each, 1 one soft tone while you hit, 2 a bright one"},
        {"cg_hitInterval", "50", "time between two hit sounds while you keep hitting in ms, 10-50; the lightning gun hits every 50"},
        {"cg_replayTiming", "1", "recordings: 1 enemies where the player saw them, 0 where the server had them"},
        {"cg_hitPitch", "0", "0 fixed, 1 by damage, 2 rises with your streak"},
        {"cg_hitTune", "1", "pitch of the hit sound"},
        {"cg_killSound", "", ""},
        {"cg_killVolume", "1", "0-2"},
        {"cg_killTune", "1", ""},
        {"s_ambient", "1", "map background noise, 0 removes it"},
        {"s_weapons", "1", "your own weapons"},
        {"s_enemyWeapons", "1", "everyone else's weapons"},
        {"s_beamHum", "1", "lightning gun hum"},
        {"s_steps", "1", "footsteps and landing"},
        {"s_voices", "1", "pain, jumps, taunts"},
        {"cg_ownPain", "1", "your own voice when you are hurt, as in Quake Live"},
        {"s_items", "1", "pickups and respawns"},
        {"s_other", "1", "teleporters, jump pads, messages"}
    })
        con.cvar(n, v, h);
    for (auto [n, v, h] : std::initializer_list<std::array<const char*, 3>>{
        {"cg_projectileNudge", "-1",
            "draws rockets and plasma this many ms further along, where they will be when your dodge "
            "arrives; -1 " "measures it, 0 off"},
        {"cg_predictItems", "1", "small items are gone when you run into them, not one ping later"},
        {"cg_predictWeapons", "1", "your own rail beams and rockets appear at once instead of one ping later"},
        {"cg_weaponLight", "0", "firing guns light up the walls and floor around a player"},
        {"cg_itemTimers", "1", "show when an item comes back, on servers that allow it"},
        {"cg_drawTeamOverlay", "1", "health and armour of your team"},
        {"cg_weaponConfig", "", "commands run when you change to any weapon"}
    })
        con.cvar(n, v, h);
    for (int w = 1; w < WP_COUNT; w++) {
        const std::string k = kWeaponKeys[w];
        con.cvar("w_" + k + "_sens", "100", "sensitivity with this weapon, in percent");
        con.cvar("w_" + k + "_fov", "0", "field of view with this weapon, 0 = the normal one");
        con.cvar("w_" + k + "_zoom", "0", "zoomed field of view with this weapon, 0 = the normal one");
        con.cvar("w_" + k + "_crosshair", "", "shape for this weapon like cg_drawCrosshair, empty = the normal one");
        con.cvar("cg_weaponConfig_" + k, "", "commands run when you change to this weapon");
    }
}

ClientGame::ClientGame(Renderer& r, Audio& a, Console& c, const Vfs& fs, const MaterialLib& lib) : r_(r), audio_(a),
    con_(c), fs_(fs), lib_(lib) {
    registerGameVars(con_);
    auto M = [&](const char* n, Surface k = Surface::Ui) { return r_.registerMaterial(n, k); };
    for (int i = 0; i < 64; i++) {
        itemModels_[i][0] = itemModels_[i][1] = itemIcons_[i] = -1;
        if (i && i < kNumItems) {
            if (*kItems[i].model) itemModels_[i][0] = r_.registerModel(kItems[i].model);
            if (kItems[i].model2) itemModels_[i][1] = r_.registerModel(kItems[i].model2);
            itemIcons_[i] = M(kItems[i].icon);
        }
    }
    for (int w = 0; w < WP_COUNT; w++) {
        weaponModels_[w] = flashModels_[w] = handModels_[w] = weaponIcons_[w] = -1;
        for (int i = 1; i < kNumItems; i++)
            if (w && kItems[i].type == 1 && kItems[i].tag == w) {
                std::string p = kItems[i].model;
                weaponModels_[w] = itemModels_[i][0];
                weaponIcons_[w] = itemIcons_[i];
                p.resize(p.size() - 4);
                flashModels_[w] = r_.registerModel(p + "_flash.md3");
                handModels_[w] = r_.registerModel(p + "_hand.md3");
                if (handModels_[w] < 0) handModels_[w] = r_.registerModel("models/weapons2/shotgun/shotgun_hand.md3");
            }
    }
    mRocket_ = r_.registerModel("models/ammo/rocket/rocket.md3");
    mGrenade_ = r_.registerModel("models/ammo/grenade1.md3");
    matPuff_ = M("smokePuff");
    matShot_ = M("shotgunSmokePuff");
    matRocketEx_ = M("rocketExplosion");
    matGrenEx_ = M("grenadeExplosion");
    matPlasmaEx_ = M("plasmaExplosion");
    matRailEx_ = M("railExplosion");
    matBulletEx_ = M("bulletExplosion");
    matBfgEx_ = M("bfgExplosion");
    boltStyle_ = std::clamp(con_.find("cg_lightningStyle")->i, 1, 5);
    matBolt_ = M(strf("lightningBolt%d", boltStyle_).c_str());
    matRail_ = M("railCore");
    matPlasma_ = M("sprites/plasma1");
    matBlood_ = M("bloodSpray1");
    matFlare_ = M("flareShader");
    matShadow_ = M("markShadow");
    mBeamCore_ = M("*beamcore");
    mBeamGlow_ = M("*beamglow");
    mDrop_ = M("*drop");
    mPuddle_ = M("*puddle");
    mNail_ = r_.registerModel("models/weaphits/nail.md3");
    mProx_[0] = r_.registerModel("models/weaphits/proxmine.md3");
    mProx_[1] = r_.registerModel("models/weaphits/proxmineb.md3");
    mBfg_ = r_.registerModel("models/weaphits/bfg.md3");
    auto all = [&](int* out, Surface k, std::initializer_list<const char*> names) { for (auto n : names) *out++ = M(n, k); };
    all(mSpawn_, Surface::Model, {"powerups/spawnArmor", "powerups/spawnArmor2"});
    all(mIce_, Surface::Model, {"powerups/ice1", "powerups/ice2", "powerups/ice3"});
    mQuad_ = M("powerups/quad", Surface::Model);
    mSuit_ = M("powerups/battleSuit", Surface::Model);
    mUnseen_ = M("powerups/invisibility", Surface::Model);
    mRegen_ = M("powerups/regen", Surface::Model);
    all(mMarks_, Surface::Ui, {"gfx/damage/bullet_mrk", "gfx/damage/burn_med_mrk", "gfx/damage/plasma_mrk", "gfx/damage/hole_lg_mrk"});
    all(mSigns_, Surface::Ui, {"disconnected", "sprites/balloon3", "medal_impressive", "medal_excellent", "medal_gauntlet",
        "medal_defense", "medal_assist", "medal_capture"});
    all(mMates_, Surface::Ui, {"sprites/friend", "sprites/frozen", "sprites/flagcarrier", "sprites/flagcarrier_neutral"});
    int* flag = mFlags_;
    for (auto n : {"models/flags/r_flag.md3", "models/flags/b_flag.md3", "models/flags/n_flag.md3"}) *flag++ = r_.registerModel(n);
    std::vector<std::string> s = {
        "sound/feedback/hit.wav", "sound/feedback/hit0", "sound/feedback/hit1", "sound/feedback/hit2",
        "sound/feedback/hit3", "sound/feedback/hit_teammate", "sound/player/land1", "sound/player/talk",
        "sound/player/watr_in", "sound/player/watr_out", "sound/player/watr_un", "sound/items/respawn1",
        "sound/world/telein", "sound/world/teleout", "sound/world/jumppad", "sound/weapons/noammo",
        "sound/weapons/change", "sound/player/gibsplt1", "sound/weapons/rocket/rocklx1a",
        "sound/weapons/plasma/plasmx1a", "sound/weapons/lightning/lg_hum", "sound/weapons/rocket/rockfly",
        "sound/weapons/plasma/lasfly", "sound/weapons/machinegun/ric1", "sound/weapons/machinegun/ric2",
        "sound/weapons/machinegun/ric3", "sound/weapons/melee/fsthum", "sound/weapons/railgun/rg_hum",
        "sound/weapons/bfg/bfg_hum", "sound/weapons/grenade/hgrenb1a", "sound/weapons/grenade/hgrenb2a"
    };
    for (auto p : {
        "sound/weapons/rocket/rocklf1a", "sound/weapons/railgun/railgf1a", "sound/weapons/grenade/grenlf1a",
        "sound/weapons/plasma/hyprbf1a", "sound/weapons/lightning/lg_fire", "sound/weapons/lightning/lg_hit",
        "sound/weapons/lightning/lg_hit2", "sound/weapons/lightning/lg_hit3", "sound/weapons/shotgun/sshotf1b",
        "sound/weapons/bfg/bfg_fire", "sound/weapons/melee/fstatck", "sound/weapons/nailgun/wnalfire",
        "sound/weapons/proxmine/wstbfire"
    })
        s.push_back(p);
    for (int i = 1; i < 5; i++) {
        s.push_back(strf("sound/weapons/machinegun/machgf%db", i));
        s.push_back(strf("sound/weapons/hmg/machgf%db", i));
        s.push_back(strf("sound/weapons/vulcan/vulcanf%db", i));
        for (auto k : {"step", "clank", "boot", "splash", "energy", "flesh", "mech", "snow", "wood"})
            s.push_back(strf("sound/player/footsteps/%s%d", k, i));
    }
    audio_.preload(s);
}

void ClientGame::print(const std::string& s, bool chat) {
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find('\n', i);
        if (e == s.npos) e = s.size();
        if (e > i) {
            lines_.push_back({s.substr(i, e - i), now_, chat});
            logf("%s", stripColors(s.substr(i, e - i)).c_str());
        }
        i = e + 1;
    }
    while (lines_.size() > 200) lines_.pop_front();
}

// ---- stream input ------------------------------------------------------------------------------
void ClientGame::setGamestate(const Gamestate& gs) {
    std::string old = mapName;
    gs_ = gs;
    snaps_.clear();
    cur_ = nxt_ = nullptr;
    processed_ = processedOthers_ = -1;
    others_ = othersNext_ = nullptr;
    lateFor_ = -1;
    for (auto& e : ents_) e = CEnt{};
    self_ = CEnt{};
    fx_.clear();
    beams_.clear();
    marks_.clear();
    plums_.clear();
    obits_.clear();
    scores_.clear();
    race_ = {};
    foreseen_.clear();
    mapVoteHidden_ = false;
    wantWeapon = 0;
    killer_ = -1;
    mapPick = 0;
    csModels_.fill(0);
    csSounds_.fill(0);
    psEventSeq_ = -1;
    psClient_ = -1;
    baseTime_ = -1;
    haveState_ = false;
    audio_.stopAll();
    fights.reset();
    health_.reset();
    armor_.reset();
    armorSeen_ = false;
    hurtAt_ = hitTime_ = centerTime_ = pickupTime_ = killAt_ = streakAt_ = hurtDirAt_ = crossTime_ = -1e9;
    shotsSeen_ = damageSeen_ = 0;
    previewing_ = false;
    guesses_.clear();
    rival_ = {};
    aim.reset();
    trust_ = 0.9f;
    guessing_ = true;
    arrivedClient_ = -1;
    pendingShot_ = guessStreak_ = 0;
    shots_.clear();
    rails_.clear();
    lastShot_ = shotDue_ = 0;   // times of the last server mean nothing on this one
    lit_ = false;
    errOffset_ = {};
    errTime_ = stepTime_ = duckAt_ = landAt_ = kickAt_ = zoomAt_ = crackleAt_[0] = crackleAt_[1] = lastFireSound_ = -1e9;
    stepAmount_ = liveStep_ = 0;
    mapName = lower(infoValue(gs_.cs[CS_SERVERINFO], "mapname"));
    syncHudCs();
    if (mapName != old || !mapLoaded_) loadMap();
    parsePmove();
    for (int i = 0; i < 64; i++) parseClient(i);
    std::vector<std::string> s;
    for (int i = 1; i < 256; i++) {
        const std::string& n = gs_.cs[size_t(CS_SOUNDS + i)];
        if (!n.empty() && n[0] != '*') s.push_back(n);
    }
    audio_.preload(s);
    for (int i = 1; i < 256; i++)
        if (!gs_.cs[size_t(CS_MODELS + i)].empty()) r_.registerModel(gs_.cs[size_t(CS_MODELS + i)]);
    std::vector<std::string> voices;
    for (int i = 0; i < 64; i++)
        if (clients_[size_t(i)].valid) {
            for (asIf_ = 1; asIf_ >= 0; asIf_--) {
                modelFor(i, false);
                for (auto& n : voiceOf(i)) voices.push_back(n);
            }
        }
    audio_.preload(voices);
    playerModel("sarge", "", "default");
    loadVoices();
    resetMatch(true);
    std::string sv = infoValue(gs_.cs[0], "sv_hostname");
    print("^3" + sv);
}

void ClientGame::forgetMissing() {
    std::erase_if(models_, [](auto& m) { return !m.second.ok; });
    worn_.fill({});
}

void ClientGame::loadMap() {
    map_ = Map{};
    mapLoaded_ = false;
    mapError.clear();
    i64 t = nowNs();
    if (!map_.load(fs_, "maps/" + mapName + ".bsp")) {
        mapError = map_.error;
        logf("map %s: %s", mapName.c_str(), mapError.c_str());
        return;
    }
    r_.loadMap(&map_);
    decals_.build(map_);
    marks_.clear();
    pieces_.assign(map_.models.size(), 0);
    mapLoaded_ = true;
    fights.map = mapName;
    findCamera();
    logf("loaded %s in %.0f ms", mapName.c_str(), nsToMs(nowNs() - t));
}

void ClientGame::parsePmove() {
    static const char* wn[16] = {
        "", "gauntlet", "mg", "sg", "gl", "rl", "lg", "rg", "pg", "bfg", "gh", "ng", "prox", "cg", "hmg", ""
    };
    static const int def[16] = {0, 400, 100, 1000, 800, 800, 50, 1500, 100, 300, 100, 1000, 800, 50, 75, 0};
    for (int i = 1; i < 15; i++) {
        std::string v = infoValue(gs_.cs[683], std::string("weapon_reload_") + wn[i]);
        reload_[i] = v.empty() ? def[i] : std::max(atoi(v.c_str()), 25);
    }
    {
        auto sc = [&](const char* k, float def) {
            std::string v = infoValue(gs_.cs[684], k);
            return v.empty() ? def : std::clamp(float(atof(v.c_str())), 0.5f, 2.0f);
        };
        modelScale_ = sc("g_playerModelScale", 1.1f);
        headScale_ = sc("g_playerheadScale", 1.0f);
        headScaleOffset_ = sc("g_playerheadScaleOffset", 1.0f);
    }
    pm_ = PmoveSettings{};
    pm_.parse(gs_.cs[CS_PMOVE], gs_.cs[CS_SERVERINFO]);
    for (int i = 0; i < 16; i++) pm_.reload[i] = reload_[i];
}

void ClientGame::parseClient(int n) {
    const std::string& s = gs_.cs[size_t(CS_PLAYERS + n)];
    Client& c = clients_[size_t(n)];
    if (s.empty()) { c = Client{}; return; }
    c.valid = true;
    c.real = infoValue(s, "n");
    c.clan = infoValue(s, "cn");
    c.ready = infoValue(s, "rp")[0] > '0';
    c.model = lower(infoValue(s, "model"));
    c.head = lower(infoValue(s, "hmodel"));
    c.team = atoi(infoValue(s, "t").c_str());
    c.c1 = atoi(infoValue(s, "c1").c_str());
    c.c2 = atoi(infoValue(s, "c2").c_str());
    // "hc" is not the handicap but the health that comes out of it: on a server with 200, everybody without one has 200. So the
    // server's sum is turned round here (qagame 0x1003a868). Bots get less for their skill; that is not shown, as in the original
    // (cgame 0x100262d9).
    c.handicap = 100;
    const int full = atoi(infoValue(gs_.cs[CS_SERVERINFO], "g_startingHealth").c_str()), own = atoi(infoValue(s, "hc").c_str());
    if (own > 0 && own < full && infoValue(s, "skill").empty()) {
        c.handicap = own * 100 / full;
        for (int h = 1; h < 100; h++) if (int(double(h) / 100 * full) == own) c.handicap = h;
    }
    c.steam = strtoull(infoValue(s, "st").c_str(), nullptr, 10);
    c.country = lower(infoValue(s, "c"));
    if (c.country.size() > 16 || std::any_of(c.country.begin(), c.country.end(), [](char x) { return x < 'a' || x > 'z'; }) || c.country == "none") c.country.clear();
    nameClient(c);
    if (pictureOf) pictureOf(c.steam, false);   // so it is there when the scoreboard opens
}

void ClientGame::serverCommand(const std::string& cmd) {
    auto a = Console::split(cmd);
    if (a.empty()) return;
    if (a[0] == "cs" && a.size() >= 3) {
        int i = atoi(a[1].c_str());
        if (i < 0 || i >= kMaxConfigstrings) return;
        const std::string old = gs_.cs[size_t(i)];
        gs_.cs[size_t(i)] = a[2];
        if (i == CS_SERVERINFO || i == CS_WARMUP || i == CS_LEVEL_START) syncHudCs();
        if (i == CS_WARMUP) {   // the countdown begins
            auto at = [](const std::string& w) {
                const std::string t = infoValue(w, "time");
                return atoi((t.empty() ? w : t).c_str());
            };
            attention |= at(a[2]) > 0 && at(old) <= 0;
        }
        if (i >= CS_PLAYERS && i < CS_PLAYERS + 64) {
            const int n = i - CS_PLAYERS, team = clients_[size_t(n)].team;
            const bool was = clients_[size_t(n)].valid;
            const u64 id = clients_[size_t(n)].steam;
            const std::string called = clients_[size_t(n)].real;
            parseClient(n);
            if (const Client& c = clients_[size_t(n)]; !c.valid || c.steam != id || (!id && c.real != called)) {   // somebody else has the number now
                std::erase_if(scores_, [&](auto& s) { return s.client == n; });
                if (hurtBy_ == n) hurtBy_ = -1;
                if (crossClient_ == n) crossClient_ = -1;
                if (killer_ == n) killer_ = -1;
            }
            if (clients_[size_t(n)].valid) {   // now, not when they come around the corner
                for (asIf_ = 1; asIf_ >= 0; asIf_--) {
                    modelFor(n, false);
                    audio_.preloadLater(voiceOf(n));
                }
            }
            // from the queue into the game
            attention |= was && haveState_ && n == snaps_.back().ps.clientNum && team == TEAM_SPEC
                && clients_[size_t(n)].team != TEAM_SPEC;
        } else if (i == CS_PMOVE || i == 0 || i == 683 || i == 684) {
            parsePmove();
            readMatch();
        } else if (i == CS_WARMUP || i == CS_ROUND || i == 9 || i == 14 || i == 669 || i == 670)
            matchChanged(i, old);
        else if (i > CS_SOUNDS && i < CS_SOUNDS + 256) {
            csSounds_[size_t(i - CS_SOUNDS)] = 0;
            if (!a[2].empty() && a[2][0] != '*') audio_.preloadLater({a[2]});
        } else if (i > CS_MODELS && i < CS_MODELS + 256) {
            csModels_[size_t(i - CS_MODELS)] = 0;
            r_.registerModel(a[2]);
        }
    } else if (a[0] == "print" && a.size() > 1) {
        print(withAlias(a[1], -1));
        const std::string s = lower(a[1]);
        if (s.starts_with("vote passed") || s.starts_with("team vote passed")) say("vote_passed");
        if (s.starts_with("vote failed") || s.starts_with("team vote failed")) say("vote_failed");
    } else if (a[0] == "pcp" && a.size() > 1) {
        print(a[1]);
        center_ = a[1];
        centerTime_ = now_;
    } else if (a[0] == "clearChat")
        std::erase_if(lines_, [](auto& l) { return l.chat; });
    if (a[0] == "cp" && a.size() > 1) {
        center_ = a[1];
        centerTime_ = now_;
    } else if ((a[0] == "chat" || a[0] == "tchat" || a[0] == "bchat") && a.size() > 1) {
        std::string s = a[1];
        size_t sp = s.find(' ');
        if (sp != s.npos && sp > 0 && sp <= 2 && std::all_of(s.begin(), s.begin() + long(sp), [](char c) {
            return c >= '0' && c <= '9';
        })) {
            if (const int from = atoi(s.c_str()); from < 64 && muted_.count(chatKey(from))) return;
            s = withAlias(s.substr(sp + 1), atoi(s.c_str()));
        } else
            s = withAlias(s, -1);
        if (a[0] == "chat" && con_.find("cg_teamChatsOnly")->i) return;
        print((a[0] == "tchat" ? "^5" : "") + s, true);
        if (haveState_ && !snaps_.empty()) {
            const std::string me = lower(stripColors(clients_[size_t(snaps_.back().ps.clientNum & 63)].real)),
                t = lower(stripColors(s));
            const size_t say = t.find(": ");
            attention |= me.size() > 2 && say != t.npos && t.find(me, say) != t.npos;
        }
        if (a[0] == "bchat" || con_.find(a[0] == "tchat" ? std::string("cg_teamChatBeep") : std::string("cg_chatbeep"))->i)
            audio_.playLocal(sound("sound/player/talk"), 0.5f);
    } else if (a[0] == "playSound" && a.size() > 1)
        audio_.playLater(a[1], 1, SND_OTHER);
    else if (a[0] == "clearSounds")
        audio_.stopAll();
    else if (a[0] == "enable_vote_ui" || a[0] == "disable_vote_ui")
        mapVoteHidden_ = a[0][0] == 'd';
    else if (a[0] == "race_init")
        race_ = {};
    else if (a[0] == "race_info" && a.size() > 3) {
        race_.on = atoi(a[1].c_str()) != 0;
        race_.start = atoi(a[2].c_str());
        race_.last = atoi(a[3].c_str());
    } else if (a[0] == "record" || a[0] == "screenshot") {
        if (appCommand) appCommand(a);
    }
    else if (a[0] == "acc") {   // one share of hits per weapon
        for (size_t i = 0; i < 15; i++) acc_[i] = i + 1 < a.size() ? atoi(a[i + 1].c_str()) : 0;
        accAt_ = now_;
    }
    else if (a[0] == "map_restart") {
        fx_.clear();
        beams_.clear();
        marks_.clear();
        race_ = {};
        for (auto& e : ents_) e.valid = false;
        psClient_ = arrivedClient_ = -1;   // hits are counted from nought again, and fewer than before is not a teammate
        guesses_.clear();
        center_.clear();
        resetMatch(false);
        match_.known = false;
        const int gt = match_.gametype;
        if (!match_.warm && gt != 4 && gt != 9 && gt != 11 && gt != 12) fight();
    } else if (a[0].starts_with("scores") || a[0] == "smscores")
        parseScores(a);
}

// Every game type sends its own row layout. Row length is worked out from the message; rows start after the player
// count and, except in duels, both team scores. Team modes put item statistics in front of the player count. Layouts
// were checked against recorded matches and the retail server.
void ClientGame::parseScores(const Console::Args& a) {
    const auto V = [&](size_t i) { return i < a.size() ? atoi(a[i].c_str()) : 0; };
    const size_t np = a[0] == "scores_tdm" || a[0] == "scores_ft" ? 29 : a[0] == "scores_ctf" ? 35 : 1;
    const int n = V(np);
    if (n < 1 || n > 64 || a[0] == "scores_ad") return;   // that one is about the rounds of attack and defend, not about players
    size_t head = 0, stride = 0;
    for (size_t h : {np + 3, np + 1}) {   // the right header length is the one that makes every row name a real player
        if (a.size() <= h || (a.size() - h) % size_t(n)) continue;
        const size_t st = (a.size() - h) / size_t(n);
        if (st < 4) continue;
        bool ok = true;
        u64 seen = 0;
        for (int i = 0; i < n && ok; i++) {
            const int c = V(h + size_t(i) * st);
            ok = c >= 0 && c < 64 && clients_[size_t(c)].valid && !(seen >> c & 1);
            if (ok) seen |= 1ull << c;
        }
        if (ok) {
            head = h;
            stride = st;
            break;
        }
    }
    if (!stride) return;
    const bool sm = a[0] == "smscores", ca = a[0] == "scores_ca", ffa = a[0] == "scores_ffa",
        duel = a[0] == "scores_duel", race = a[0] == "scores_race", rover = a[0] == "scores_rr";
    std::vector<ScoreLine> out;
    for (int i = 0; i < n; i++) {
        // team modes put the team first
        const size_t o = head + size_t(i) * stride;
        ScoreLine s;
        s.client = V(o);
        const size_t p = ca || !(sm || ffa || duel || race) ? 1 : 0;
        s.score = V(o + 1 + (rover ? 0 : p));   // red rover has the round's points where others have the team
        s.ping = V(o + 2 + p);
        s.time = V(o + 3 + p);
        if (sm) {
            s.alive = V(o + 5);
            if (stride >= 8) { s.kills = V(o + 6); s.deaths = V(o + 7); }
        } else if (ca) {
            s.kills = V(o + 5);
            s.deaths = V(o + 6);
            s.accuracy = V(o + 7);
            s.damage = V(o + 10);
            s.alive = V(o + 15);
        } else if (ffa && stride >= 18) {
            s.accuracy = V(o + 4);
            s.kills = V(o + 13);
            s.deaths = V(o + 14);
            s.damage = V(o + 17);
        } else if (duel) {
            s.kills = V(o + 4);
            s.deaths = V(o + 5);
            s.accuracy = V(o + 6);
        } else if (!sm && !ffa && stride >= 8) {
            s.kills = V(o + 5);
            s.deaths = V(o + 6);
            s.accuracy = V(o + 7);
            if (rover) s.damage = V(o + 10);
        }
        if (sm) for (auto& q : scores_) if (q.client == s.client) { s.accuracy = q.accuracy; s.damage = q.damage; }
        out.push_back(s);
    }
    std::stable_sort(out.begin(), out.end(), [&](auto& x, auto& y) {   // in a race the shortest time wins, and some have none yet
        return race ? u32(x.score - 1) < u32(y.score - 1) : x.score > y.score;
    });
    scores_ = std::move(out);
}

void ClientGame::addSnapshot(const Snapshot& s) {
    if (!snaps_.empty() && s.serverTime <= snaps_.back().serverTime) return;
    snaps_.push_back(s);
    if (snaps_.size() > 128) {
        if (cur_ == &snaps_.front()) cur_ = nullptr;
        if (nxt_ == &snaps_.front()) nxt_ = nullptr;
        if (others_ == &snaps_.front()) others_ = nullptr;
        if (othersNext_ == &snaps_.front()) othersNext_ = nullptr;
        snaps_.pop_front();
    }
    hitArrival(s);
}

// ---- snapshots and events ----------------------------------------------------------------------------
void ClientGame::transitionOthers(const Snapshot& s) {
    const double shown = s.serverTime + late_;
    for (auto& e : s.entities) {
        CEnt& c = ents_[size_t(e.number)];
        const bool fresh = !c.valid || c.lastSeen < double(s.serverTime) - 200,
            tele = !fresh && ((c.cur.eFlags ^ e.eFlags) & i32(EF_TELEPORT));
        if (fresh || c.cur.eType != e.eType) {
            const double keep = c.lastSeen, due = c.cur.eType == ET_SPEAKER && e.eType == ET_SPEAKER ? c.soundAt : 0;
            c = CEnt{};
            c.soundAt = due;
            c.trail = shown;
            c.spawn = keep < 0 ? shown - 1000 : shown;
            c.legs.yaw = c.torso.yaw = e.apos.trBase.y;
            c.prevEvent = e.eType > ET_EVENTS ? 0 : fresh && processedOthers_ < 0 ? e.event : 0;
        }
        if (tele) { c.posed = false; c.trail = shown; }
        // Numbers are reused at once: a rocket or plasma ball with another path is a new one. Grenades change theirs
        // whenever they bounce.
        if (e.eType == ET_MISSILE && c.cur.eType == ET_MISSILE && e.weapon != WP_GRENADE
            && (e.pos.trTime != c.cur.pos.trTime || e.weapon != c.cur.weapon)) {
            c.nudgeAt = -1;
            c.nudge = 0;
            c.drift = {};
            c.trail = shown;
        }
        {
            const double gap = double(s.serverTime) - c.lastSeen;
            if (c.valid && !tele && c.cur.eType == e.eType && gap > 5 && gap < 60) {
                c.befAt = c.cur.pos.trBase;
                c.befVel = c.cur.pos.trDelta;
                c.befGap = float(gap);
            } else
                c.befGap = 0;
            if (tele || fresh) c.drawnAt = -1e9;
        }
        c.cur = e;
        c.valid = true;
        c.lastSeen = s.serverTime;
        c.origin = evalTrajectory(e.pos, s.serverTime);
        processEntityEvents(c, shown);
    }
    processedOthers_ = s.messageNum;
}

void ClientGame::transition(const Snapshot& s) {
    const PlayerState& p = s.ps;
    bool same = psClient_ == p.clientNum;
    if (!same || psEventSeq_ < 0 || psEventSeq_ > p.eventSequence) {
        psEventSeq_ = p.eventSequence;
        psExternal_ = p.externalEvent;
        lastHits_ = p.persistant[PERS_HITS];
        lastHealth_ = p.stats[STAT_HEALTH];
        lastWeapon_ = p.weapon;
    }
    const EntityState e = asEntity(p);
    for (int i = std::max(psEventSeq_, p.eventSequence - 2); i < p.eventSequence; i++) {
        EntityState q = e;
        q.eventParm = p.eventParms[i & 1];
        if ((p.events[i & 1] & 255) == 20 && p.weapon == WP_LIGHTNING) {
            shotsSeen_++;
            if (p.persistant[PERS_HITS] <= lastHits_ && !hitsAtArrival(p) && !eyes) missed();
        }
        if (input.predict && baseTime_ >= 0 && ownEvent(p.events[i & 1] & 255)) continue;   // already heard
        fireEvent(p.events[i & 1] & 255, q, p.origin, s.serverTime);
    }
    if (p.externalEvent && p.externalEvent != psExternal_) {
        EntityState q = e;
        q.eventParm = p.externalEventParm;
        fireEvent(p.externalEvent & 255, q, p.origin, s.serverTime);
    }
    psEventSeq_ = p.eventSequence;
    psExternal_ = p.externalEvent;
    trackFight(s, same);
    matchStep(p, s.serverTime);
    if (same && lastHealth_ > 0 && p.stats[STAT_HEALTH] <= 0) {   // see followKiller
        killer_ = p.persistant[PERS_ATTACKER];
        killerAt_ = s.serverTime;
    }
    if (same && p.persistant[PERS_HITS] > lastHits_) {
        int dmg = (p.persistant[PERS_ATTACKEE_ARMOR] >> 8) & 255;
        if (!hitsAtArrival(p)) { soundStreak_ = fights.streak; hitFeedback(dmg, s.serverTime, -1); }
    } else if (same && p.persistant[PERS_HITS] < lastHits_ && !hitsAtArrival(p))
        audio_.playLocal(sound("sound/feedback/hit_teammate"));
    lastHits_ = p.persistant[PERS_HITS];
    psClient_ = p.clientNum;
    lastHealth_ = p.stats[STAT_HEALTH];
    if (p.weapon != lastWeapon_) { lastWeapon_ = p.weapon; }
    processed_ = s.messageNum;
}

void ClientGame::processEntityEvents(CEnt& c, double t) {
    int ev = c.cur.eType > ET_EVENTS ? c.cur.eType - ET_EVENTS : c.cur.event;
    if (ev == c.prevEvent) return;
    c.prevEvent = ev;
    if (!(ev & 255)) return;
    if (c.cur.eType == ET_PLAYER && cur_ && c.cur.number == cur_->ps.clientNum) return;
    fireEvent(ev & 255, c.cur, c.origin, t);
}

std::vector<std::string> ClientGame::voiceOf(int client) {
    std::vector<std::string> r;
    for (auto n : {"jump1", "pain25_1", "pain50_1", "pain75_1", "pain100_1", "death1", "death2", "death3", "fall1", "gasp", "drown", "taunt"})
        r.push_back(playerSound(client, n));
    return r;
}

std::string ClientGame::playerSound(int client, const char* n) {
    std::string m = "sarge";
    if (client >= 0 && client < 64 && clients_[size_t(client)].valid) {
        m = clients_[size_t(client)].model;
        // whoever looks like Keel sounds like Keel
        if ((cur_ && client != cur_->ps.clientNum) || asIf_ >= 0)
            if (const std::string f = lower(con_.find(isEnemy(client) ? "cg_forceEnemyModel" : "cg_forceTeamModel")->value); !f.empty()) m = f;
        m = m.substr(0, m.find('/'));
    }
    std::string s = "sound/player/" + m + "/" + n;
    return fs_.exists(s + ".wav") || fs_.exists(s + ".ogg") ? s : std::string("sound/player/sarge/") + n;
}

static Vec3 byteDir(int b) { return b >= 0 && b < 162 ? kByteDirs[b] : Vec3{0, 0, 1}; }

void ClientGame::puff(int mat, Vec3 p, Vec3 v, float ms, float r0, float r1, Color a, Color b, float grav) {
    if (fx_.size() < 2048)
        fx_.push_back({mat, p, v, now_, now_ + double(ms), r0, r1, grav, frnd() * 360, 0, a, b, false});
}

void ClientGame::explode(int w, Vec3 p, Vec3 n, double t, bool quiet, Color tint) {
    struct E {
        int mat;
        float r, ms, light;
        Vec3 c;
        const char* s;
    };
    E e{matBulletEx_, 8, 600, 0, {}, "sound/weapons/machinegun/ric1"};
    switch (w) {
    case WP_ROCKET: e = {matRocketEx_, 50, 900, 300, {1.5f, 1.1f, 0.4f}, "sound/weapons/rocket/rocklx1a"}; break;
    case WP_GRENADE:
    case WP_PROX: e = {matGrenEx_, 50, 700, 300, {1.5f, 1.1f, 0.4f}, "sound/weapons/rocket/rocklx1a"}; break;
    case WP_PLASMA: e = {matPlasmaEx_, 20, 600, 140, {0.4f, 0.6f, 1.2f}, "sound/weapons/plasma/plasmx1a"}; break;
    case WP_RAILGUN: e = {matRailEx_, 24, 600, 0, {}, "sound/weapons/plasma/plasmx1a"}; break;
    case WP_BFG: e = {matBfgEx_, 70, 600, 300, {0.5f, 1.4f, 0.5f}, "sound/weapons/rocket/rocklx1a"}; break;
    case WP_NAILGUN: e = {matBulletEx_, 8, 300, 0, {}, "sound/weapons/nailgun/wnalimpd"}; break;
    default: {
        static const char* r[] = {"sound/weapons/machinegun/ric1", "sound/weapons/machinegun/ric2",
            "sound/weapons/machinegun/ric3"};
        e.s = r[random(3)];
    }
    }
    if (e.light > 0) {   // only the ones that can hide somebody
        const float k = std::clamp(con_.find("cg_explosionSize")->f, 0.2f, 1.5f);
        e.r *= k;
        e.light *= std::min(k, 1.0f);
    }
    fx_.push_back({
        e.mat,
        p + n * std::min(e.r * 0.3f, 12.0f),
        {},
        t,
        t + double(e.ms),
        e.r,
        e.r,
        0,
        float(random(360)),
        0,
        {},
        {},
        true
    });
    if (e.light > 0) fx_.push_back({-1, p + n * 8, e.c, t, t + 350, e.light, e.light * 0.6f, 0, 0, 0, {}, {}, true});
    if (!quiet) audio_.play(sound(e.s), p, -1, CHAN_AUTO, w == WP_MACHINEGUN || w == WP_HMG || w == WP_CHAINGUN ? 0.6f : 1.0f);
    leaveMark(w, p, n, t, tint);
}

// Lightning on a wall: a soft crackle and nothing to see. It comes 20 times a second, so it is thinned out to stay one
// sound.
void ClientGame::beamOnWall(Vec3 p, double t) {
    Vec3 eye = pred_.origin, f;
    eye.z += float(pred_.viewheight);
    angleVectors(pred_.viewangles, &f, nullptr, nullptr);
    const Vec3 d = p - eye;
    const bool mine = haveState_ && pred_.weapon == WP_LIGHTNING && (pred_.eFlags & i32(EF_FIRING)) && dot(d, f) > 0
        && length(cross(d, f)) < 60;
    if (!mine && alone()) {   // the server does not say whose beam it was
        const CEnt& r = ents_[size_t(rival_.who)];
        Vec3 to;
        angleVectors(r.angles, &to, nullptr, nullptr);
        const Vec3 at = p - (r.origin + Vec3{0, 0, 26});
        if (dot(at, to) <= 0 || length(cross(at, to)) > 60) return;
    }
    double& last = crackleAt_[mine];
    if (t - last >= 0 && t - last < 110) return;
    last = t;
    static const char* s[4] = {"sound/weapons/lightning/lg_hit2", "sound/weapons/lightning/lg_hit2",
        "sound/weapons/lightning/lg_hit", "sound/weapons/lightning/lg_hit3"};
    audio_.play(sound(s[random(4)]), p, -1, CHAN_AUTO, 0.45f, mine ? SND_WEAPONS : SND_ENEMY_WEAPONS);
}

void ClientGame::railTrail(int c, Vec3 a, Vec3 b, double t) {
    const Color k = weaponColor(c);
    const double ms = std::max(con_.find("cg_railTrailTime")->i, 50);
    const float w = std::clamp(con_.find("cg_railWidth")->f, 1.0f, 40.0f);
    if (cur_ && c == cur_->ps.clientNum) a.z -= 6;
    if (con_.find("cg_railStyle")->i)
        beams_.push_back({mBeamCore_, a, b, t, t + ms, w * 0.5f, w * 0.5f, k, true});
    else {
        beams_.push_back({matRail_, a, b, t, t + ms, w, w, k});
        beams_.push_back({matRail_, a, b, t, t + ms * 0.4, w * 2.3f, 2, mulc(k, 0.6f)});
    }
}

Color ClientGame::weaponColor(int c) {
    if (c < 0 || c > 63) return {};
    bool en = isEnemy(c), self = cur_ && c == cur_->ps.clientNum;
    if (!self && en && con_.find("cg_forceEnemyWeaponColor")->i) {
        Color k = unpackColor(parseColor(con_.find("cg_enemyUpperColor")->value, 0xff0000ff));
        return k;
    }
    if (!self && !en && con_.find("cg_forceTeamWeaponColor")->i)
        return unpackColor(parseColor(con_.find("cg_teamUpperColor")->value, 0x80ff80ff));
    return crosshairWheel(clients_[size_t(c)].c1);
}

bool ClientGame::isEnemy(int c) const {
    if (asIf_ >= 0) return asIf_;
    if (previewing_) return c == 63;
    if (!cur_ || c < 0 || c > 63 || c == cur_->ps.clientNum) return false;
    int me = clients_[size_t(cur_->ps.clientNum & 63)].team, him = clients_[size_t(c)].team;
    return me == TEAM_FREE || me == TEAM_SPEC || him == TEAM_FREE || me != him;
}

void ClientGame::obituary(const EntityState& e, double t) {
    int target = e.otherEntityNum, att = e.otherEntityNum2;
    if (target < 0 || target > 63) return;
    if (target == rival_.who || (cur_ && target == cur_->ps.clientNum)) rival_ = {};   // it is over: everybody is back
    bool world = att < 0 || att > 63 || att == target;
    if (cur_) fights.death(target, world ? -1 : att, cur_->ps.clientNum);
    // how somebody can die, in the server's order (cgamex86.dll, 0x100199b4)
    static const struct { int weapon; const char *by, *with, *alone; } ways[] = {
        {0, "was killed by", "", "died"}, {WP_SHOTGUN, "was gunned down by", "", ""}, {WP_GAUNTLET, "was pummeled by", "", ""},
        {WP_MACHINEGUN, "was machinegunned by", "", ""}, {WP_GRENADE, "ate", "'s grenade", "tripped on their own grenade"},
        {WP_GRENADE, "was shredded by", "'s shrapnel", "tripped on their own grenade"},
        {WP_ROCKET, "ate", "'s rocket", "blew themselves up"}, {WP_ROCKET, "almost dodged", "'s rocket", "blew themselves up"},
        {WP_PLASMA, "was melted by", "'s plasmagun", "melted themselves"},
        {WP_PLASMA, "was melted by", "'s plasmagun", "melted themselves"}, {WP_RAILGUN, "was railed by", "", ""},
        {WP_LIGHTNING, "was electrocuted by", "", ""}, {WP_BFG, "was blasted by", "'s BFG", "should have used a smaller gun"},
        {WP_BFG, "was blasted by", "'s BFG", "should have used a smaller gun"}, {0, "", "", "sank like a rock"},
        {0, "", "", "melted"}, {0, "", "", "does a back flip into the lava"}, {0, "", "", "was squished"},
        {0, "tried to invade", "'s personal space", ""}, {0, "", "", "cratered"}, {0, "", "", "suicides"},
        {0, "", "", "saw the light"}, {0, "", "", "was in the wrong place"}, {WP_NAILGUN, "was nailed by", "", ""},
        {WP_CHAINGUN, "got lead poisoning from", "'s Chaingun", ""},
        {WP_PROX, "was too close to", "'s Prox Mine", "found their own prox mine"},
        {0, "falls to", "'s Kamikaze blast", "goes out with a bang"}, {0, "was juiced by", "", ""},
        {WP_GRAPPLE, "was caught by", "", ""}, {0, "", "", "switched teams"}, {0, "was thawed by", "", "was auto-thawed"},
        {WP_LIGHTNING, "was discharged by", "", "was discharged"}, {WP_HMG, "was ripped up by", "'s HMG", ""},
        {WP_RAILGUN, "was railed by", "", ""}
    };
    const auto& how = ways[e.eventParm >= 0 && e.eventParm < int(sizeof ways / sizeof *ways) ? e.eventParm : 0];
    const int w = how.weapon;
    {   // in the console, for reading up on it later
        const std::string who = stripColors(clients_[size_t(target)].name);
        if (world || !*how.by) logf("%s %s.", who.c_str(), *how.alone ? how.alone : "killed themselves");
        else logf("%s %s %s%s", who.c_str(), how.by, stripColors(clients_[size_t(att)].name).c_str(), how.with);
    }
    auto col = [&](int c) {
        int q = clients_[size_t(c)].team;
        return q == TEAM_RED ? Color{255, 90, 80} : q == TEAM_BLUE ? Color{90, 150, 255} : Color{235, 235, 235};
    };
    int me = cur_ ? cur_->ps.clientNum : -1;
    obits_.push_back({world ? "" : clients_[size_t(att)].name, clients_[size_t(target)].name, w, t,
        world ? Color{} : col(att), col(target), att == me || target == me, att == me && target != me});
    if (obits_.size() > 6) obits_.pop_front();
    if (att == me && !world && con_.find("cg_drawFragMessages")->i) {
        const bool mate = !isEnemy(target);
        center_ = "You fragged " + clients_[size_t(target)].name + (mate ? "^7, your teammate" : "");
        if (!mate && match_.gametype < 3 && !match_.warm) {
            const int rank = cur_->ps.persistant[PERS_RANK], n = (rank & 0x3fff) + 1, ten = n % 100;
            center_ += strf("\n%s%d%s place with %d", rank & 0x4000 ? "Tied for " : "", n, ten > 10 && ten < 14 ? "th" : n % 10 == 1 ? "st"
                : n % 10 == 2 ? "nd" : n % 10 == 3 ? "rd" : "th", cur_->ps.persistant[PERS_SCORE]);
        }
        centerTime_ = t;
    }
    if (att == me && !world) { killAt_ = t; playKill(); }
}

void ClientGame::fireEvent(int ev, const EntityState& es, Vec3 pos, double t) {
    const int cl = es.eType > ET_EVENTS ? es.clientNum : es.number;
    // the server names the player only for some of the events that stand alone
    const bool quiet = (es.eType == ET_PLAYER || ev <= 36 || ev == 39 || ev == 40 || ev == 50 || (ev >= 53 && ev <= 57)
        || ev == 63 || (ev >= 74 && ev <= 82)) && muted(cl);
    auto S = [&](const std::string& n, int ch = CHAN_AUTO, float v = 1, int g = SND_OTHER) {
        if (quiet) return;
        audio_.play(sound(n), pos, cl, ch, v, ch == CHAN_VOICE ? int(SND_VOICES) : g);
    };
    const bool me = cur_ && cl == cur_->ps.clientNum && es.eType == ET_PLAYER;
    auto step = [&](const char* k) {
        S(strf("sound/player/footsteps/%s%d", k, 1 + random(4)), CHAN_BODY, 0.7f, SND_STEPS);
    };
    if (me && ev >= EV_LAND && ev <= EV_FALL_FAR) { landChange_ = float(EV_LAND - 1 - ev) * 8; landAt_ = t; }
    switch (ev) {
    case 1: step(cl >= 0 && cl < 64 && clients_[size_t(cl)].valid ? modelFor(cl, me).steps.c_str() : "step"); break;
    case 2: step("clank"); break;
    case 3:
    case 4:
    case 5: step("splash"); break;
    case 6: S("sound/player/land1", CHAN_AUTO, 1, SND_STEPS); break;
    case 7: S(playerSound(cl, "pain100_1"), CHAN_VOICE); break;
    case 8:
        S(playerSound(cl, "fall1"), CHAN_AUTO);
        if (cl >= 0 && cl < 64) ents_[size_t(cl)].painTime = t;   // no pain on top of it
        break;
    case 9: {   // once per contact, even when the server or a dropped update makes it look like several
        double& last = padHeard_[size_t(cl & 63)];
        const bool again = t >= last && t - last < 250;
        last = t;
        if (again) break;
        predictStats.padHeard++;
        S("sound/world/jumppad", CHAN_ITEM);
        S(playerSound(cl, "jump1"), CHAN_VOICE);
        break;
    }
    case 10: S(playerSound(cl, "jump1"), CHAN_VOICE); break;
    case 11: S("sound/player/watr_in"); break;
    case 12: S("sound/player/watr_out"); break;
    case 13: S("sound/player/watr_un"); break;
    case 14: S(playerSound(cl, "gasp")); break;
    case 15:
    case 16:
    case 83: {
        int i = es.eventParm;
        if (i < 1 || i >= kNumItems) break;
        if (me && !foreseeing_) {   // heard already, when you ran into it
            while (!foreseen_.empty() && (t - foreseen_.front().at > net.ping + 500 || foreseen_.front().at > t + 50)) foreseen_.pop_front();
            const auto was = std::find_if(foreseen_.begin(), foreseen_.end(), [&](auto& f) { return f.item == i; });
            if (was != foreseen_.end()) { foreseen_.erase(was); break; }
        }
        static const char* snd[] = {"", "sound/misc/w_pkup", "sound/misc/am_pkup", "sound/misc/ar2_pkup",
            "sound/items/n_health", "sound/items/holdable", "sound/items/holdable", "sound/items/scout", "",
            "sound/items/key_gold"};
        std::string s = snd[kItems[i].type];
        if (i == 1)
            s = "sound/misc/ar1_pkup";
        else if (i == 5)
            s = "sound/items/s_health";
        else if (i == 7)
            s = "sound/items/l_health";
        else if (i == 8)
            s = "sound/items/m_health";
        else if (i == 29)
            s = "sound/items/damage3";
        if (ev == 15 && kItems[i].type == 5) s = "sound/items/n_health";   // everybody hears the real one
        if (ev == 16) {
            static const char* named[] = {"", "quad_damage", "battlesuit", "haste", "invisibility", "regeneration"};
            audio_.playLocal(sound(s), 1, SND_ITEMS);
            if (kItems[i].type == 5 && kItems[i].tag > 0 && kItems[i].tag < 6) say(named[kItems[i].tag]);
        }
        else
            S(s, CHAN_AUTO, 1, SND_ITEMS);
        if (me) {
            pickup_ = kItems[i].name;
            pickupIcon_ = itemIcons_[i];
            pickupTime_ = t;
            if (kItems[i].type == 1 && net.live && con_.find("cg_autoswitch")->i) wantWeapon = kItems[i].tag;
        }
        break;
    }
    case 17:
        if (me) S("sound/weapons/noammo");
        break;
    case 18: S("sound/weapons/change", CHAN_AUTO, 0.7f, me ? SND_WEAPONS : SND_ENEMY_WEAPONS); break;
    case 20: {
        int w = es.weapon;
        static const char* f[WP_COUNT] = {
            "", "sound/weapons/melee/fstatck", "machinegun/machgf", "sound/weapons/shotgun/sshotf1b",
            "sound/weapons/grenade/grenlf1a", "sound/weapons/rocket/rocklf1a", "sound/weapons/lightning/lg_fire",
            "sound/weapons/railgun/railgf1a", "sound/weapons/plasma/hyprbf1a", "sound/weapons/bfg/bfg_fire",
            "sound/weapons/grapple/grfire", "sound/weapons/nailgun/wnalfire", "sound/weapons/proxmine/wstbfire",
            "vulcan/vulcanf", "hmg/machgf"
        };
        if (w <= 0 || w >= WP_COUNT) break;
        CEnt& c = me ? self_ : ents_[size_t(cl & 1023)];
        const bool held = w == WP_LIGHTNING && t - c.fireTime < 200;
        c.fireTime = t;
        if (held) break;
        S(f[w][0] == 's' ? f[w] : strf("sound/weapons/%s%db", f[w], 1 + random(4)), CHAN_WEAPON, 1,
            me ? SND_WEAPONS : SND_ENEMY_WEAPONS);
        break;
    }
    case 21: if (me) S("sound/items/use_nothing"); break;   // 21 to 35: things carried and used
    case 23: S("sound/items/use_medkit", CHAN_ITEM, 1, SND_ITEMS); break;
    case 26: S("sound/items/invul_activate", CHAN_ITEM, 1, SND_ITEMS); break;
    case 38: S("sound/items/respawn1", CHAN_AUTO, 1, SND_ITEMS); break;
    case 44: teamEvent(es.eventParm); break;
    case 59: S("sound/items/damage3", CHAN_ITEM, 1, SND_ITEMS); break;
    case 60: S("sound/items/protect3", CHAN_ITEM, 1, SND_ITEMS); break;
    case 61: S("sound/items/regen", CHAN_ITEM, 1, SND_ITEMS); break;
    case 62: S("sound/misc/ar1_pkup", CHAN_ITEM, 1, SND_ITEMS); break;
    case 65: S("sound/weapons/proxmine/wstbimpd", CHAN_AUTO, 1, SND_ENEMY_WEAPONS); break;
    case 66: S("sound/weapons/proxmine/wstbactv", CHAN_AUTO, 1, SND_ENEMY_WEAPONS); break;
    case 67: S("sound/items/kam_explode", CHAN_AUTO, 1, SND_ENEMY_WEAPONS); break;
    case 81: step("snow"); break;
    case 82: step("wood"); break;
    case 84:
        audio_.playLocal(sound("sound/world/klaxon2"), 1, SND_FEEDBACK);
        center_ = strf("Overtime! %d seconds added", match_.overtime);
        centerTime_ = t;
        say("overtime");
        break;
    case 85: gameOver(); break;
    case 88: S("sound/misc/tim_pump", CHAN_BODY); break;
    case 93:
    case 94:
    case 95: {   // start, checkpoint, finish
        if (!cur_ || es.clientNum != cur_->ps.clientNum) break;
        if (const int b = con_.find("cg_raceBeep")->i; ev == 95)
            audio_.playLocal(sound("sound/world/klaxon1"), 1, SND_FEEDBACK);
        else if (b > 0 && b < 9)
            audio_.playLocal(sound(b < 7 ? strf("sound/feedback/impact%d", b) : b == 7 ? "sound/world/bell_01" : "sound/misc/chaching"), 1, SND_FEEDBACK);
        if (ev == 93) {
            race_.on = true;
            race_.start = es.time;
            race_.splitAt = -1e9;
        } else if (es.generic1) {
            if (ev == 94) { race_.split = es.time; race_.splitAt = t; }
            else { race_.last = es.time; race_.on = false; }
        }
        break;
    }
    case 97: if (cur_ && es.clientNum == cur_->ps.clientNum) awardEvent(es.generic1, es.modelindex2); break;
    case 98: say("infected"); break;
    case 99: say("new_high_score"); break;
    case 37:
        S("sound/items/respawn1", CHAN_AUTO, 1, SND_ITEMS);
        if (es.number < 1024) ents_[size_t(es.number)].spawn = t;
        break;
    case 39:
        S("sound/world/telein");
        puff(matFlare_, pos + Vec3{0, 0, 8}, {}, 400, 10, 60, {120, 160, 255, 255}, {0, 0, 0, 255});
        break;
    case 40:
        S("sound/world/teleout");
        puff(matFlare_, pos + Vec3{0, 0, 8}, {}, 400, 60, 5, {120, 160, 255, 255}, {0, 0, 0, 255});
        break;
    case 41: S(random(2) ? "sound/weapons/grenade/hgrenb1a" : "sound/weapons/grenade/hgrenb2a"); break;
    case 42:
    case 43: {
        int i = es.eventParm;
        if (i <= 0 || i >= 255) break;
        std::string n = gs_.cs[size_t(CS_SOUNDS + i)];
        if (n.empty()) break;
        if (n[0] == '*') {
            n = n.substr(1);
            n = n.substr(0, n.rfind('.'));
            S(playerSound(cl, n.c_str()), CHAN_VOICE);
        } else if (ev == 43)
            audio_.playLocal(sound(n));
        else
            S(n, CHAN_AUTO, 1, es.eType > ET_EVENTS || es.number > 63 ? SND_AMBIENT : SND_OTHER);
        break;
    }
    case 45: {
        if (!con_.find("cg_impactSparks")->i) break;
        for (int i = 0; i < 3; i++)
            puff(matBlood_, pos, Vec3{frnd() - 0.5f, frnd() - 0.5f, frnd() - 0.3f} * 80, 350, 5, 9,
                {255, 255, 255, 255}, {60, 0, 0, 255}, 300);
        break;
    }
    case 46: explode(WP_MACHINEGUN, pos, byteDir(es.eventParm), t); break;
    case 47:   // hit a player: only things that explode show anything; the beam and bullets draw their own effects
        if (es.weapon == WP_ROCKET || es.weapon == WP_GRENADE || es.weapon == WP_PLASMA || es.weapon == WP_BFG
            || es.weapon == WP_PROX)
            explode(es.weapon, pos, {0, 0, 1}, t);
        break;
        // hit the world; the server leaves the weapon out when it was the lightning gun
    case 48:
    case 49:
    case 86:
        if (es.weapon == WP_NONE || es.weapon == WP_LIGHTNING)
            beamOnWall(pos, t);
        else
            explode(es.weapon, pos, byteDir(es.eventParm), t);
        break;
    case 50: {
        const bool own = cur_ && es.clientNum == cur_->ps.clientNum;
        while (!rails_.empty() && (t - rails_.front() > net.ping + 400 || rails_.front() > t + 50)) rails_.pop_front();
        // drawn when it was fired
        if (own && !rails_.empty()) {
            rails_.pop_front();
            predictStats.rails++;
            break;
        }
        railTrail(es.clientNum, es.origin2, es.pos.trBase, t);
        if (es.eventParm != 255) explode(WP_RAILGUN, es.pos.trBase, byteDir(es.eventParm), t, quiet, weaponColor(es.clientNum));
        if (!quiet) audio_.play(sound("sound/weapons/railgun/railgf1a"), es.origin2, es.clientNum, CHAN_WEAPON, 1,
            own ? SND_WEAPONS : SND_ENEMY_WEAPONS);
        break;
    }
    case 89:
    case 51: {   // the server sends a seed; pellets are spread around the aim direction and traced against the map
        Vec3 o = es.pos.trBase, f = normalize(es.origin2), rt = normalize(cross(f, {0, 0, 1})), up = cross(rt, f);
        u32 seed = u32(es.eventParm);
        auto rn = [&] { seed = seed * 69069u + 1; return float(seed & 0xffff) / 32768.0f - 1; };
        for (int i = 0; i < 20; i++) {
            Vec3 e = o + f * 131072.0f * 0.0625f + rt * (rn() * 700 * 16 * 0.0625f) + up * (rn() * 700 * 16 * 0.0625f);
            Trace tr;
            map_.trace(tr, o, e, {}, {}, CONTENTS_SOLID);
            if (tr.fraction < 1 && !(tr.surfaceFlags & SURF_NOIMPACT)) {
                leaveMark(WP_SHOTGUN, tr.endpos, tr.plane.n, t, {});
                fx_.push_back({
                    matBulletEx_,
                    tr.endpos + tr.plane.n * 2,
                    {},
                    t,
                    t + 400,
                    5,
                    5,
                    0,
                    float(random(360)),
                    0,
                    {},
                    {},
                    true
                });
            }
        }
        puff(matShot_, o + f * 24, f * 40, 600, 6, 20, {200, 200, 200, 90}, {200, 200, 200, 0});
        break;
    }
    case 53: {
        if (me && !con_.find("cg_ownPain")->i) break;
        int h = es.eventParm;
        if (cl >= 0 && cl < 64) {   // at most twice a second, like the original
            CEnt& c = ents_[size_t(cl)];
            if (t - c.painTime >= 0 && t - c.painTime < 500) break;
            c.painTime = t;
            c.painSide = !c.painSide;
        }
        S(playerSound(cl, h < 25 ? "pain25_1" : h < 50 ? "pain50_1" : h < 75 ? "pain75_1" : "pain100_1"), CHAN_VOICE);
        break;
    }
    case 54:
    case 55:
    case 56: S(playerSound(cl, strf("death%d", ev - 53).c_str()), CHAN_VOICE); break;
    case 57: S(playerSound(cl, "drown"), CHAN_VOICE); break;
    case 58: obituary(es, t); break;
    case 63:
        S(strf("sound/misc/electrogib_0%d", 1 + random(4)), CHAN_BODY, 1, SND_VOICES);
        if (!con_.find("cg_gibs")->i) break;
        for (int i = 0; i < 14; i++)
            puff(matBlood_, pos + Vec3{0, 0, 10}, Vec3{frnd() - 0.5f, frnd() - 0.5f, frnd()} * 380, 700, 10, 4,
                {255, 255, 255, 255}, {60, 0, 0, 255}, 800);
        break;
    case 74: S(playerSound(cl, "taunt"), CHAN_VOICE); break;
    case 96:
        if (es.generic1 > 0 && cur_ && es.clientNum == cur_->ps.clientNum) damageSeen_ += es.generic1;
        if (plumOn() && es.generic1 > 0 && cur_ && es.clientNum == cur_->ps.clientNum) {
            int d = es.generic1;
            Color k = d >= 80 ? Color{255, 80, 70} : d >= 50 ? Color{255, 170, 60} : d >= 20 ? Color{255, 235, 90}
                : Color{235, 235, 235};
            k = col("cg_damagePlumColor", k);
            if (con_.find("cg_damagePlumMode")->i) {
                if (!plums_.empty() && t - plums_.back().start < 700) {
                    plums_.back().value += d;
                    plums_.back().pos = pos;
                    plums_.back().start = t;
                    plums_.back().c = k;
                } else
                    plums_.push_back({pos, {0, 0, 0}, t, d, k});
            } else
                plums_.push_back({pos, {(frnd() - 0.5f) * 40, (frnd() - 0.5f) * 40, 60}, t, d, k});
        }
        break;
    default: break;
    }
}

// ---- prediction ----------------------------------------------------------------------------------------
void ClientGame::predict(double t) {
    const PlayerState& snap = snaps_.back().ps;
    const bool can = input.predict && !input.cmds.empty() && !(snap.pm_flags & PMF_FOLLOW)
        && snap.pm_type < PM_INTERMISSION && mapLoaded_;
    if (!can) {   // demos and spectating: interpolate between the two states around the render time
        pred_ = cur_->ps;
        baseTime_ = -1;
        if (!nxt_ || nxt_->ps.clientNum != cur_->ps.clientNum
            || ((nxt_->ps.eFlags ^ cur_->ps.eFlags) & i32(EF_TELEPORT)))
            return;
        float f = float((t - cur_->serverTime) / std::max(nxt_->serverTime - cur_->serverTime, 1));
        f = std::clamp(f, 0.0f, 1.0f);
        if (length(nxt_->ps.origin - cur_->ps.origin) > 300) return;
        pred_.origin = lerp(cur_->ps.origin, nxt_->ps.origin, f);
        pred_.velocity = lerp(cur_->ps.velocity, nxt_->ps.velocity, f);
        pred_.viewangles = lerpAngles(cur_->ps.viewangles, nxt_->ps.viewangles, f);
        return;
    }
    const double upTo = snaps_.back().serverTime;
    // other players block where the server last put them, not where they are drawn
    solids_.clear();
    for (auto& e : snaps_.back().entities)
        if (e.solid && e.eType != ET_ITEM && e.eType < ET_EVENTS && e.number != snap.clientNum) solids_.push_back(&e);
    Usercmd live;   // the tick in progress; its sounds come with the real command
    if (baseTime_ < 0) {
        eventCmd_ = lastShot_ = input.cmds.back().serverTime;
        shotDue_ = 0;
    }
    const bool items = con_.find("cg_predictItems")->i;
    auto run = [&](PlayerState& ps, const Usercmd& cmd) {
        Pmove pm;
        pm.ps = &ps;
        pm.cmd = cmd;
        pm.base = &pm_;
        pm.contents = [&](Vec3 p) { return map_.pointContents(p); };
        pm.trace = [&](Trace& tr, Vec3 a, Vec3 b, Vec3 mn, Vec3 mx, int, u32 mask) {
            map_.trace(tr, a, b, mn, mx, mask);
            for (const EntityState* se : solids_) {
                const EntityState& e = *se;
                const int n = e.number;
                Trace k;
                if (e.solid == 0xffffff) {
                    if (e.eType != ET_MOVER && !e.modelindex) continue;
                    Vec3 o = evalTrajectory(e.pos, upTo);   // where the update had it: you are moved along afterwards
                    map_.trace(k, a - o, b - o, mn, mx, mask, e.modelindex);
                    if (k.fraction < tr.fraction || k.allsolid) {
                        k.endpos += o;
                        k.entityNum = n;
                        tr = k;
                    }
                } else if (mask & CONTENTS_BODY) {
                    float x = float(e.solid & 255), zd = float((e.solid >> 8) & 255),
                        zu = float((e.solid >> 16) & 255) - 32;
                    Vec3 o = e.pos.trBase;
                    k.endpos = b;
                    Map::traceBox(k, a, b, mn, mx, o + Vec3{-x, -x, -zd}, o + Vec3{x, x, zu}, CONTENTS_BODY);
                    if (k.fraction < tr.fraction || k.allsolid) { k.entityNum = n; tr = k; }
                }
            }
        };
        pm.run();
        touchPads(ps, pm);
        if (items) touchItems(ps, cmd.serverTime, cmd.serverTime > eventCmd_ && &cmd != &live, t);
        noteShot(pm, cmd.serverTime);
        if (cmd.serverTime > eventCmd_ && &cmd != &live) ownEvents(pm, cmd.serverTime, t);
        return pm.stepUp;
    };
    auto step = [&](float up) {
        if (up <= 0) return;
        double left = std::max(0.0, 1 - (t - stepTime_) / 100);
        stepAmount_ = std::min(float(double(stepAmount_) * left) + up, 32.0f);
        stepTime_ = t;
    };
    if (snaps_.back().serverTime != baseTime_) {
        // new server state: replay everything it has not seen yet, then blend out any disagreement
        PlayerState ps = snap;
        bool checked = baseTime_ < 0;
        // on very low ping the server is already ahead: catch up first, so both sides are compared at the same instant
        if (!checked) {
            base_.origin += carried(base_, baseTime_, upTo);
            for (auto& c : input.cmds)
                if (c.serverTime > base_.commandTime && c.serverTime <= ps.commandTime) step(run(base_, c));
            lastPredOrg_ = base_.origin;
            lastPredTime_ = base_.commandTime;
        }
        const Vec3 at = lastPredOrg_;
        const PlayerState was = base_;
        auto compare = [&] {
            checked = true;
            if (baseTime_ >= 0) {
                predictStats.checked++;
                predictStats.weapon += was.weapon != ps.weapon || was.weaponstate != ps.weaponstate
                    || std::abs(was.weaponTime - ps.weaponTime) > 1;
                predictStats.steps += was.bobCycle != ps.bobCycle;
                predictStats.ammo += was.ammo[was.weapon & 15] != ps.ammo[was.weapon & 15];
            }
            Vec3 d = at - ps.origin;
            float l = length(d);
            lastError = l;
            if (l > 0.1f && l < 64) {
                float k = std::max(0.0f, 1 - float(t - errTime_) / 100);
                errOffset_ = errOffset_ * k + d;
                errTime_ = t;
                stepErrors++;
            } else if (l >= 64)
                errOffset_ = {};
        };
        if (!checked && lastPredTime_ == ps.commandTime) compare();
        for (auto& c : input.cmds) {
            if (c.serverTime <= ps.commandTime) continue;
            if (!checked && c.serverTime > lastPredTime_) { checked = true; }
            const float up = run(ps, c);
            if (c.serverTime > lastPredTime_) step(up);
            if (!checked && c.serverTime == lastPredTime_) compare();
        }
        base_ = ps;
        baseTime_ = snaps_.back().serverTime;
    } else
        for (auto& c : input.cmds) if (c.serverTime > base_.commandTime) step(run(base_, c));
    lastPredOrg_ = base_.origin;
    lastPredTime_ = base_.commandTime;
    pred_ = base_;
    // The tick in progress: run the real movement code up to this exact millisecond with the keys held right now,
    // so starting, stopping, landing and touching a wall show up immediately instead of on the next tick.
    double sub = std::clamp(input.subMs, 0.0, 20.0);
    if (int whole = int(sub); whole > 0) {
        live = input.live;
        live.serverTime = base_.commandTime + whole;
        for (int i = 0; i < 3; i++) live.angles[i] = angleToShort(input.rawAngles[i]);
        liveStep_ = std::max(run(pred_, live), 0.0f);
        sub -= whole;
    } else
        liveStep_ = 0;
    Vec3 want = pred_.origin + pred_.velocity * float(sub * 0.001);
    const Vec3 mn = pred_.pm_type == PM_SPECTATOR ? Vec3{-8, -8, -8} : Vec3{-15, -15, -24};
    const Vec3 mx = pred_.pm_type == PM_SPECTATOR ? Vec3{8, 8, 16}
        : pred_.pm_type == PM_DEAD ? Vec3{15, 15, -8}
        : Vec3{15, 15, (pred_.pm_flags & PMF_DUCKED) ? 16.0f : 32.0f};
    Trace tr;
    map_.trace(tr, pred_.origin, want, mn, mx, MASK_PLAYERSOLID);
    if (!tr.startsolid) pred_.origin = tr.endpos;
    float k = std::max(0.0f, 1 - float(t - errTime_) / 100);
    pred_.origin += errOffset_ * k + carried(pred_, upTo, t);
    for (int i = 0; i < 3; i++)
        pred_.viewangles[i] = std::remainder(input.rawAngles[i] + shortToAngle(i16(base_.delta_angles[i])), 360.0f);
}

// Jump pads: the server overwrites the speed of whoever touches one. Doing the same here means the jump starts under
// your feet and not one ping later.
void ClientGame::touchPads(PlayerState& ps, const Pmove& pm) const {
    if (ps.pm_type != PM_NORMAL || ps.stats[STAT_HEALTH] <= 0) return;
    int pad = 0;
    bool still = false;   // some maps have pads that overlap: touching both is one contact, not a new one every time
    for (auto& e : snaps_.back().entities) {
        if (e.eType != ET_PUSH_TRIGGER || e.solid != 0xffffff || !e.modelindex) continue;
        Trace k;
        map_.trace(k, ps.origin, ps.origin, pm.mins, pm.maxs, ~0u, e.modelindex);
        if (!k.startsolid) continue;
        pad = e.number;
        still |= ps.jumppad_ent == pad;
        ps.velocity = e.origin2;
    }
    if (pad && !still) const_cast<Pmove&>(pm).add(EV_JUMP_PAD);
    if (!still) ps.jumppad_ent = pad;
}

// Lifts move on between the update and the picture, and whoever stands on one goes with it.
Vec3 ClientGame::carried(const PlayerState& ps, double from, double to) const {
    if (ps.groundEntityNum <= 0 || ps.groundEntityNum >= kEntWorld) return {};
    for (const EntityState* e : solids_)
        if (e->number == ps.groundEntityNum && e->eType == ET_MOVER) return evalTrajectory(e->pos, to) - evalTrajectory(e->pos, from);
    return {};
}

// Small things you run into are gone and heard at once, after the same rules as in the original (cgamex86.dll, 0x100443c0).
// What people fight over, big armour, mega health and power-ups, waits for the server there, and here too.
void ClientGame::touchItems(PlayerState& ps, int cmdTime, bool count, double t) {
    if (ps.pm_type != PM_NORMAL || ps.stats[STAT_HEALTH] <= 0 || match_.warm > 0) return;
    static const int most[16] = {0, 0, 150, 25, 25, 25, 150, 25, 150, 25, 0, 25, 5, 200, 150, 0};
    constexpr u64 kContested = 1ull << 2 | 1ull << 3 | 1ull << 4 | 1ull << 8 | 1ull << 28 | 31ull << 29;
    for (auto& e : snaps_.back().entities) {
        if (e.eType != ET_ITEM || (e.eFlags & i32(EF_NODRAW)) || e.modelindex < 1 || e.modelindex >= kNumItems) continue;
        const Vec3 d = ps.origin - evalTrajectory(e.pos, cmdTime);
        if (std::fabs(d.x) > 36 || std::fabs(d.y) > 36 || d.z < -50 || d.z > 64) continue;
        const ItemDef& i = kItems[e.modelindex];
        const int full = ps.stats[STAT_MAX_HEALTH], tag = i.tag & 15;
        if ((kContested >> e.modelindex & 1) || i.type == 8) continue;
        if (e.modelindex2 && e.clientNum == ps.clientNum && cmdTime < e.time + 1000) continue;   // you just dropped it
        bool takes = false;
        switch (i.type) {
        case 1: takes = !(ps.pm_flags & 0x80000) && (weaponsGo_ || !(ps.stats[STAT_WEAPONS] & (1 << tag)) || !ps.ammo[tag] || e.modelindex2); break;
        case 2:
            takes = match_.gametype == 10 || (tag < 15 && ps.ammo[tag] < most[tag]);
            if (tag == 15) for (int w = 2; w < 16; w++) takes |= (ps.stats[STAT_WEAPONS] & (1 << w)) && most[w] && ps.ammo[w] < most[w];
            break;
        case 3: takes = !tiered_ && ps.stats[STAT_ARMOR] < full * 2; break;
        case 4: takes = ps.stats[STAT_HEALTH] < (i.tag == 4 ? full * 2 : full); break;
        case 6: takes = !ps.stats[STAT_HOLDABLE_ITEM]; break;
        case 7: {
            const int team = clients_[size_t(ps.clientNum & 63)].team;
            takes = !ps.stats[STAT_RUNE] && (!(e.generic1 & 2) || team == TEAM_RED) && (!(e.generic1 & 4) || team == TEAM_BLUE);
            break;
        }
        default: takes = i.type == 9; break;
        }
        if (!takes) continue;
        CEnt& c = ents_[size_t(e.number)];
        if (count && !(t - c.takenAt >= 0 && t - c.takenAt < net.ping + 300)) {
            c.takenAt = t;
            foreseen_.push_back({e.modelindex, t});
            EntityState q{};
            q.eType = ET_PLAYER;
            q.number = q.clientNum = ps.clientNum;
            q.eventParm = e.modelindex;
            foreseeing_ = true;
            fireEvent(15, q, ps.origin, t);
            foreseeing_ = false;
        }
        if (i.type == 1) {   // so changing to it need not wait either
            ps.stats[STAT_WEAPONS] |= 1 << tag;
            if (!ps.ammo[tag]) ps.ammo[tag] = 1;
        }
    }
}

// Plays what the player just did. Each command counts once, however often it is replayed.
void ClientGame::ownEvents(const Pmove& pm, int cmdTime, double t) {
    eventCmd_ = cmdTime;
    for (int i = 0; i < pm.numEvents; i++) {
        const int ev = pm.events[size_t(i)];
        if (ev == EV_FIRE) continue;   // see noteShot
        EntityState e{};
        e.eType = ET_PLAYER;
        e.number = e.clientNum = pm.ps->clientNum;
        e.weapon = pm.ps->weapon;
        fireEvent(ev, e, pm.ps->origin, t);
        predictStats.padUsed += ev == EV_JUMP_PAD;
    }
}

ClientGame::WeaponTune ClientGame::tune() const {
    WeaponTune w;
    const int n = weaponInHand();
    if (n <= 0 || n >= WP_COUNT) return w;
    static std::array<std::array<Cvar*, 4>, WP_COUNT> v{};
    static Console* owner = nullptr;
    if (owner != &con_) { owner = &con_; v = {}; }
    auto& c = v[size_t(n)];
    if (!c[0]) {
        const std::string k = std::string("w_") + kWeaponKeys[n];
        c = {con_.find(k + "_sens"), con_.find(k + "_fov"), con_.find(k + "_zoom"), con_.find(k + "_crosshair")};
    }
    w.sens = c[0]->f > 0 ? c[0]->f / 100 : 1;
    w.fov = c[1]->f;
    w.zoomFov = c[2]->f;
    w.crosshair = c[3]->value;
    return w;
}

// ---- entities ------------------------------------------------------------------------------------------------
void ClientGame::lerpEntity(CEnt& c, double t, float f) {
    // Players move in straight lines between two server updates. That is deliberate: the server rewinds players the
    // same way when it checks a shot, so what is under the crosshair is what the server tests.
    if (c.cur.pos.trType == TR_INTERPOLATE || (c.cur.pos.trType == TR_LINEAR_STOP && c.cur.number < 64)) {
        if (c.cur.number < 64) {
            // Every update brings the true position; what the prediction got wrong (well under a unit) fades out over
            // 25 ms.
            const double known = c.hasNext ? double(othersNext_->serverTime) : double(others_->serverTime);
            Vec3 p;
            if (c.hasNext)
                p = lerp(c.cur.pos.trBase, c.next.pos.trBase, f);
            else {
                const float ms = float(std::clamp(t - late_ - others_->serverTime, 0.0, 60.0));
                p = c.befGap > 0 ? predictAhead(c.cur.pos.trBase, c.cur.pos.trDelta, c.befAt, c.befVel, ms, c.befGap)
                    : c.cur.pos.trBase + c.cur.pos.trDelta * (ms * 0.001f);
            }
            const double since = t - c.drawnAt;
            if (known != c.drawnFor) {
                c.drift = {};
                if (c.ran && since >= 0 && since < 30) {
                    const Vec3 gone = c.drawn + c.vel * float(since * 0.001) - p;
                    if (length(gone) < 16) { c.drift = gone; c.driftAt = t; }
                }
                c.drawnFor = known;
            }
            const float k = float(1 - (t - c.driftAt) / 25);
            c.origin = k > 0 && k <= 1 ? p + c.drift * k : p;
            c.vel = c.hasNext ? lerp(c.cur.pos.trDelta, c.next.pos.trDelta, f) : c.cur.pos.trDelta;
            c.angles = c.hasNext ? lerpAngles(c.cur.apos.trBase, c.next.apos.trBase, f) : c.cur.apos.trBase;
            c.drawn = c.origin;
            c.drawnAt = t;
            c.ran = !c.hasNext;
            return;
        }
        if (c.hasNext) {
            c.origin = lerp(c.cur.pos.trBase, c.next.pos.trBase, f);
            c.angles = lerpAngles(c.cur.apos.trBase, c.next.apos.trBase, f);
            c.vel = lerp(c.cur.pos.trDelta, c.next.pos.trDelta, f);
            return;
        }
        // update late or lost: carry on briefly instead of freezing
        const float ahead = float(std::clamp(t - late_ - others_->serverTime, 0.0, 25.0)) * 0.001f;
        c.vel = c.cur.pos.trDelta;
        c.origin = c.cur.pos.trBase + c.vel * (c.cur.number < 64 ? ahead : 0);
        c.angles = c.cur.apos.trBase;
        return;
    }
    c.origin = evalTrajectory(c.cur.pos, t - late_);
    c.angles = evalTrajectory(c.cur.apos, t - late_);
    c.vel = evalTrajectoryDelta(c.cur.pos, t - late_);
}

ClientGame::PlayerModel& ClientGame::playerModel(const std::string& model, const std::string& head,
    const std::string& skin) {
    std::string key = model + "|" + head + "|" + skin;
    auto& m = models_[key];
    if (m.tried) return m;
    m.tried = true;
    std::string p = "models/players/" + model + "/", h = "models/players/" + (head.empty() ? model : head) + "/";
    m.legs = r_.registerModel(p + "lower.md3");
    m.torso = r_.registerModel(p + "upper.md3");
    m.head = r_.registerModel(h + "head.md3");
    auto sk = [&](const std::string& b, const char* part) {
        int s = r_.registerSkin(b + part + "_" + skin + ".skin");
        return s >= 0 ? s : r_.registerSkin(b + part + "_default.skin");
    };
    m.skinL = sk(p, "lower");
    m.skinU = sk(p, "upper");
    m.skinH = sk(h, "head");
    std::string cfg = fs_.readText(p + "animation.cfg");
    size_t i = 0;
    int n = 0;
    while (i < cfg.size() && n < 25) {
        size_t e = cfg.find('\n', i);
        if (e == cfg.npos) e = cfg.size();
        std::string l = cfg.substr(i, e - i);
        i = e + 1;
        int a, b, c;
        float fps;
        if (sscanf(l.c_str(), "%d %d %d %f", &a, &b, &c, &fps) == 4) {
            if (fps == 0) fps = 1;
            m.anims[size_t(n)] = {a, std::max(std::abs(b), 1), c, std::max(int(1000 / fps), 1), b < 0};
            n++;
        } else if (l.starts_with("fixedlegs"))
            m.fixedLegs = true;
        else if (l.starts_with("fixedtorso"))
            m.fixedTorso = true;
        else if (l.starts_with("footsteps")) {
            char k[32] = {};
            if (sscanf(l.c_str() + 9, " %31[a-zA-Z]", k) == 1)
                for (auto x : {"boot", "flesh", "mech", "energy"}) if (iequals(k, x)) m.steps = x;
        }
    }
    if (n >= 23) {
        int skip = m.anims[ANIM_WALKCR].first - m.anims[ANIM_GESTURE].first;
        for (int k = ANIM_WALKCR; k < 25; k++) m.anims[size_t(k)].first -= skip;
    }
    if (n < 25) m.anims[24] = m.anims[ANIM_IDLE];
    for (int k = ANIM_TALK; k < ANIM_BACKCR; k++) m.anims[size_t(k)] = m.anims[ANIM_GESTURE];
    m.anims[ANIM_BACKCR] = m.anims[ANIM_WALKCR];   // the same steps played backwards
    m.anims[ANIM_BACKWALK] = m.anims[ANIM_WALK];
    m.anims[ANIM_BACKCR].reversed = m.anims[ANIM_BACKWALK].reversed = true;
    m.ok = m.legs >= 0 && m.torso >= 0 && n >= 23;
    // Same model normalization as Quake Live (cgamex86.dll, 0x1003d260 and 0x1003d5a7): every model except Orbb is
    // scaled to the 56-unit player bounding box (-24..+32) before applying g_playerModelScale.
    m.isOrbb = lower(model).starts_with("orbb");
    m.bbScale = 1.0f;
    if (m.ok && !m.isOrbb && m.head >= 0) {
        Tag torsoTag, headTag;
        const int legsIdle = m.anims[ANIM_IDLE].first, torsoStand = m.anims[ANIM_STAND].first;
        if (r_.lerpTag(torsoTag, m.legs, legsIdle, legsIdle, 1, "tag_torso")
            && r_.lerpTag(headTag, m.torso, torsoStand, torsoStand, 1, "tag_head")) {
            const float h = torsoTag.origin.z + 24.0f + headTag.origin.z + r_.modelInfo(m.head).maxs.z;
            if (h > 1.0f) m.bbScale = 56.0f / h;
        }
    }
    return m;
}

// How players move, exactly as in Quake Live. The rules below were read from its own code (cgamex86.dll: frames at
// 0x1003ee80, turning at 0x1003f140, the pose at 0x1003f350), so timing, turning, leaning and the twitch on a hit are
// the same. There is no setting for any of it.
void ClientGame::runAnim(const PlayerModel& m, Lerp& l, int anim, double t, float speed) {
    size_t a = size_t(anim & 127);
    if (a >= m.anims.size()) a = ANIM_IDLE;
    const Anim& n = m.anims[a];
    if (l.anim != anim) {   // the frame on screen blends into the first one of the new animation
        l.anim = anim;
        l.start = l.frameTime + n.ms;
    }
    if (t >= l.frameTime) {
        l.old = l.frame;
        l.oldTime = l.frameTime;
        l.frameTime = t < l.start ? l.start : l.oldTime + n.ms;
        int f = int(float(std::floor((l.frameTime - l.start) / n.ms + 1e-6)) * speed);
        if (f >= n.num) {
            if (n.loop)
                f = n.num - n.loop + (f - n.num) % n.loop;
            else {   // the last frame stays
                f = n.num - 1;
                l.frameTime = t;
            }
        }
        f = std::max(f, 0);
        l.frame = n.reversed ? n.first + n.num - 1 - f : n.first + f;
        if (t > l.frameTime) l.frameTime = t;
    }
    if (l.frameTime > t + 200) l.frameTime = t;
    if (l.oldTime > t) l.oldTime = t;
    l.back = l.frameTime == l.oldTime ? 0 : 1 - float((t - l.oldTime) / (l.frameTime - l.oldTime));
}

// Angles are kept in 16 bits and differences brought into range the way the original does it, so results match bit for
// bit.
static float angle16(float a) { return float(360.0 / 65536 * double(int(double(a) * (65536 / 360.0)) & 65535)); }

static float angleGap(float a, float b) {
    a -= b;
    while (a > 180) a -= 360;
    while (a < -180) a += 360;
    return a;
}

// Turns towards an angle: nothing happens inside the tolerance, then it follows faster the further it is behind.
static void swing(float to, float tolerance, float most, float speed, float ms, float& at, bool& moving) {
    if (!moving && std::fabs(angleGap(at, to)) > tolerance) moving = true;
    if (!moving) return;
    float off = angleGap(to, at);
    const float far0 = std::fabs(off), scale = far0 < tolerance * 0.5f ? 0.5f : far0 < tolerance ? 1.0f : 2.0f;
    float move = ms * scale * speed;
    if (move >= far0) { move = far0; moving = false; }
    at = angle16(off >= 0 ? at + move : at - move);
    off = angleGap(to, at);
    if (off > most)
        at = angle16(to - (most - 1));
    else if (off < -most)
        at = angle16(to + (most - 1));
}

void ClientGame::poseAngles(CEnt& c, const PlayerModel& m, double t, bool self, Vec3& legs, Vec3& torso, Vec3& head,
    Lerp& low, Lerp& up) {
    const EntityState& e = c.cur;
    const bool frozen = e.powerups & (1 << 15);
    static const float offset[8] = {0, 22, 45, -22, 0, 22, -45, -22};
    if (!c.posed || t < c.posedAt || t > c.posedAt + 1000) {   // just came into view
        auto fresh = [&](Lerp& l, int anim, float pitch) {
            size_t a = size_t(anim & 127);
            if (a >= m.anims.size()) a = ANIM_IDLE;
            l = {};
            l.anim = anim;
            l.frame = l.old = m.anims[a].reversed ? m.anims[a].first + m.anims[a].num - 1 : m.anims[a].first;
            l.frameTime = l.oldTime = t;
            l.start = t + m.anims[a].ms;
            l.yaw = c.angles.y;
            l.pitch = pitch;
        };
        fresh(c.legs, e.legsAnim, 0);
        fresh(c.torso, e.torsoAnim, 0);
        c.turnedAt = t;
    }
    c.posed = true;
    c.posedAt = t;
    head = {frozen ? 0 : c.angles.x, angle16(c.angles.y), 0};
    const bool still = (e.legsAnim & 127) == ANIM_IDLE && (e.torsoAnim & 127) == ANIM_STAND;
    const float turn = offset[e.eFlags & i32(EF_DEAD) ? 0 : std::clamp(int(e.angles2.y), 0, 7)];
    const float pace = frozen ? 0.0f : e.powerups & (1 << 6) ? 1.5f : 1.0f;   // haste
    auto step = [&](Lerp& l, Lerp& u, double at, float ms) {   // l the legs, u the upper body
        if (!still) u.yawing = u.pitching = l.yawing = true;
        swing(head.y + 0.25f * turn, 25, 90, 0.3f, ms, u.yaw, u.yawing);
        swing(head.y + turn, 40, 90, 0.3f, ms, l.yaw, l.yawing);
        if (!frozen) swing((head.x > 180 ? head.x - 360 : head.x) * 0.75f, 15, 30, 0.1f, ms, u.pitch, u.pitching);
        runAnim(m, l, l.yawing && (e.legsAnim & 127) == ANIM_IDLE ? int(ANIM_TURN) : e.legsAnim, at, pace);
        runAnim(m, u, e.torsoAnim, at, pace);
    };
    // The original turns once a frame and rounds every time, so its result depends on its frame rate, which ends at
    // 250. The same 4 ms steps are taken here; what lies between two of them is only shown and never kept.
    constexpr double kTurnStep = 4;
    for (int n = 0; t - c.turnedAt >= kTurnStep && n < 256; n++) {
        c.turnedAt += kTurnStep;
        step(c.legs, c.torso, c.turnedAt, float(kTurnStep));
    }
    if (t - c.turnedAt >= kTurnStep) c.turnedAt = t;
    low = c.legs;
    up = c.torso;
    if (t > c.turnedAt) step(low, up, t, float(t - c.turnedAt));
    torso = {0, up.yaw, 0};
    legs = {0, low.yaw, 0};
    if (!frozen) {
        torso.x = m.fixedTorso ? 0 : up.pitch;
        const Vec3 v = self || previewing_ ? c.vel : e.pos.trDelta;   // leans into the direction it runs
        const Axis ax = anglesToAxis(legs);
        legs.z -= 0.05f * dot(v, ax.l);
        legs.x += 0.05f * dot(v, ax.f);
    }
    if (m.fixedLegs) legs = {0, torso.y, 0};
    if (const double p = t - c.painTime; p >= 0 && p < 200) torso.z += (c.painSide ? 20 : -20) * float(1 - p / 200);
    auto minus = [](Vec3 a, Vec3 b) { return Vec3{angleGap(a.x, b.x), angleGap(a.y, b.y), angleGap(a.z, b.z)}; };
    head = minus(head, torso);
    torso = minus(torso, legs);
}

ClientGame::Pose ClientGame::posePlayer(const EntityState& e, Vec3 angles, double t, bool hurt,
    std::vector<std::array<int, 5>>* anims) {
    static CEnt c;
    PlayerModel& m = playerModel("keel", "", "default");
    if (anims) {
        c = {};
        for (auto& a : m.anims) anims->push_back({a.first, a.num, a.loop, a.ms, a.reversed});
    }
    c.cur = e;
    c.angles = angles;
    if (hurt) { c.painTime = t; c.painSide = !c.painSide; }
    Pose p;
    Lerp low, up;
    poseAngles(c, m, t, false, p.legs, p.torso, p.head, low, up);
    p.legsFrame = low.frame;
    p.legsOld = low.old;
    p.torsoFrame = up.frame;
    p.legsBack = low.back;
    return p;
}

// Picks the model a player is drawn with, after the viewer's forced-model settings.
ClientGame::PlayerModel& ClientGame::modelFor(int cl, bool self, std::string* skinOut) {
    const Client& ci = clients_[size_t(cl)];
    const bool en = isEnemy(cl);
    const Cvar *force = con_.find(en ? "cg_forceEnemyModel" : "cg_forceTeamModel"),
        *forceSkin = con_.find(en ? "cg_forceEnemySkin" : "cg_forceTeamSkin");
    Worn& w = worn_[size_t(cl)];
    if (w.m && w.en == en && w.self == self && w.team == ci.team && w.edits == force->edits + forceSkin->edits
        && w.model == ci.model && w.head == ci.head) {
        if (skinOut) *skinOut = w.skin;
        return *w.m;
    }
    std::string model = ci.model.empty() ? "sarge" : ci.model, head = ci.head, skin = "default";
    auto split = [&](std::string& m) {
        size_t s = m.find('/');
        if (s != m.npos) { skin = m.substr(s + 1); m = m.substr(0, s); }
    };
    split(head);
    split(model);
    std::string fm = lower(force->value), fs = lower(forceSkin->value);
    if (!self && !fm.empty()) {
        size_t s = fm.find('/');
        skin = s != fm.npos ? fm.substr(s + 1) : "default";
        model = head = fm.substr(0, s);
    }
    if (!self && !fs.empty()) skin = fs;
    if (skin == "default") skin = ci.team == TEAM_RED ? "red" : ci.team == TEAM_BLUE ? "blue" : skin;
    if (skinOut) *skinOut = skin;
    PlayerModel& found = playerModel(model, head, skin);
    PlayerModel& m = found.ok ? found : playerModel("sarge", "", "default");
    w = {&m, ci.model, ci.head, skin, ci.team, force->edits + forceSkin->edits, en, self};
    return m;
}

void ClientGame::addPlayer(CEnt& c, int num, double t, bool self) {
    const EntityState& e = c.cur;
    const int cl = e.clientNum & 63;
    if (e.eFlags & i32(EF_NODRAW)) return;
    const bool en = isEnemy(cl), dead = e.eFlags & i32(EF_DEAD), unseen = e.powerups & PW_INVIS;
    std::string skin;
    PlayerModel* pm = &modelFor(cl, self, &skin);
    if (!pm->ok) return;
    Vec3 lg, tr, hr;
    Lerp low, up;
    poseAngles(c, *pm, t, self, lg, tr, hr, low, up);
    if (peePose_ > 0) peePose(*pm, lg, tr, hr, up, t);
    Axis la3 = anglesToAxis(lg), ta3 = anglesToAxis(tr), ha3 = anglesToAxis(hr);
    const int style = self || unseen ? 0 : std::clamp(con_.find(en ? "cg_enemyStyle" : "cg_teamStyle")->i, 0, kPlayerStyleMax);
    const bool bright = skin.starts_with("bright") || skin == "sport" || skin == "color";
    auto colr = [&](const char* part) {
        Color k = unpackColor(parseColor(con_.find(part)->value, 0xffffffff));
        if ((!bright && !style) || self) k = {};
        if (const float w = c.wet * std::clamp(float(1 - (t - c.wetAt) / 8000), 0.0f, 1.0f); w > 0 && t >= c.wetAt) k = mixc(k, col("cg_peeColor"), w * 0.7f);
        if (dead && con_.find("cg_deadBodyDarken")->i) k = mulc(k, 0.35f);
        return k;
    };
    if (dead && !previewing_ && !con_.find("cg_deadBodies")->i) return;
    if (!unseen) addShadow(c, c.origin, lg.y, t);
    if (!self && !previewing_ && con_.find("cg_drawSprites")->i) addSign(e, c.origin);
    if (!dead) addCarried(c, t);
    // Power-ups lie over the model like a skin. Invisibility takes its place: whoever has it is a glimmer for everybody,
    // whatever look was chosen for enemies.
    std::array<int, 5> over{};
    size_t layers = 0;
    if (e.powerups & PW_SPAWN) over[layers++] = mSpawn_[(e.event & ~0x300) == 53 ? 0 : 1];
    if (e.powerups & PW_QUAD) over[layers++] = mQuad_;
    if (e.powerups & PW_SUIT) over[layers++] = mSuit_;
    if ((e.powerups & PW_REGEN) && (i64(t) / 100) % 10 == 1) over[layers++] = mRegen_;
    if (e.powerups & PW_FROZEN) over[layers++] = mIce_[e.generic1 & 2 ? 0 : e.generic1 & 1 ? 1 : 2];
    auto dress = [&](const RefEntity& r) {
        if (!unseen) r_.addEntity(r);
        if (!unseen && !layers) return;
        RefEntity s = r;
        s.skin = -1;
        s.style = s.rim = 0;
        s.parts = false;
        s.flash = s.detail = 0;
        s.color = {};
        if (unseen) { s.material = mUnseen_; r_.addEntity(s); return; }
        for (size_t i = 0; i < layers; i++) { s.material = over[i]; r_.addEntity(s); }
    };
    if (!self && !dead && !previewing_ && !muted(cl) && !(e.eFlags & i32(EF_FIRING) && e.weapon == WP_LIGHTNING)) {   // some weapons hum in the hand
        const char* hum = e.weapon == WP_LIGHTNING ? "sound/weapons/melee/fsthum" : e.weapon == WP_RAILGUN
            ? "sound/weapons/railgun/rg_hum" : e.weapon == WP_BFG ? "sound/weapons/bfg/bfg_hum" : nullptr;
        if (hum) audio_.loop(sound(hum), c.origin, num, 0.7f, SND_ENEMY_WEAPONS);
    }
    RefEntity legs;
    legs.style = style;
    if (en && !dead)
        if (const float fl = con_.find("cg_enemyHitFlash")->f; fl > 0 && t >= c.hitAt)
            legs.flash = fl * float(std::exp(-(t - c.hitAt) / 70));
    if (!self && !dead) {
        auto& rim = r_.set.rim[en ? 0 : 1];
        auto put = [](float* o, Color k, float a) {
            o[0] = float(k.r) / 255;
            o[1] = float(k.g) / 255;
            o[2] = float(k.b) / 255;
            o[3] = a;
        };
        put(rim.line, col(en ? "cg_enemyOutlineColor" : "cg_teamOutlineColor"),
            std::clamp(con_.find(en ? "cg_enemyOutline" : "cg_teamOutline")->f, 0.0f, 8.0f));
        legs.rim = en ? 1 : 2;
    }
    legs.detail = std::clamp(con_.find(en ? "cg_enemyDetail" : "cg_teamDetail")->f, 0.0f, 1.0f);
    // servers can enlarge models to fill the hitbox
    legs.model = pm->legs;
    legs.skin = pm->skinL;
    legs.origin = c.origin;
    legs.axis = la3;
    legs.frame = low.frame;
    legs.oldframe = low.old;
    legs.backlerp = low.back;
    legs.lightOrigin = c.origin;
    legs.hasLightOrigin = true;
    legs.color = colr(en ? "cg_enemyLowerColor" : "cg_teamLowerColor");
    auto partOr = [&](const char* enemy, const char* team, Color otherwise) {
        const char* name = en ? enemy : team;
        return con_.find(name)->value.empty() ? otherwise : colr(name);
    };
    auto parts = [](RefEntity& r, Color a, Color b) {
        auto same = [&](Color k) { return k.r == r.color.r && k.g == r.color.g && k.b == r.color.b; };
        r.parts = !same(a) || !same(b);
        r.part[0] = a;
        r.part[1] = b;
    };
    parts(legs, partOr("cg_enemyFeetColor", "cg_teamFeetColor", legs.color), legs.color);
    legs.flags = RF_MINLIGHT;
    // Same model scale as Quake Live (cgamex86.dll, 0x10041d2a): normalize to the 56-unit hitbox, then multiply by
    // g_playerModelScale (except Orbb, which stays at 1.0).
    const bool scaleBB = con_.find("cg_scalePlayerModelsToBB")->i != 0;
    legs.scale = scaleBB ? (pm->isOrbb ? 1.0f : pm->bbScale * modelScale_) : 1.0f;
    if (legs.scale != 1) legs.origin.z += (legs.scale - 1) * 24;
    dress(legs);
    auto attach = [&](RefEntity& ch, const RefEntity& p, const char* tag, const Axis& rel) {
        Tag g;
        if (!r_.lerpTag(g, p.model, p.oldframe, p.frame, 1 - p.backlerp, tag)) return false;
        ch.origin = p.origin + rotate(p.axis, g.origin) * p.scale;
        ch.axis = mul(mul(rel, g.axis), p.axis);
        return true;
    };
    RefEntity tor = legs;
    tor.model = pm->torso;
    tor.skin = pm->skinU;
    tor.frame = up.frame;
    tor.oldframe = up.old;
    tor.backlerp = up.back;
    tor.color = colr(en ? "cg_enemyUpperColor" : "cg_teamUpperColor");
    {
        const Color arms = partOr("cg_enemyArmsColor", "cg_teamArmsColor", tor.color);
        parts(tor, arms, partOr("cg_enemyHandsColor", "cg_teamHandsColor", arms));
    }
    if (!attach(tor, legs, "tag_torso", ta3)) return;
    dress(tor);
    RefEntity hd = legs;
    hd.parts = false;
    hd.model = pm->head;
    hd.skin = pm->skinH;
    hd.frame = hd.oldframe = 0;
    hd.backlerp = 0;
    hd.color = colr(en ? "cg_enemyHeadColor" : "cg_teamHeadColor");
    if (attach(hd, tor, "tag_head", ha3)) {
        if (net.live && (headScale_ != 1.0f || headScaleOffset_ != 1.0f)) {
            hd.origin.z += (headScaleOffset_ - 1.0f) * 24.0f;
            hd.scale *= headScale_;
        }
        dress(hd);
    }
    if (e.powerups & PW_QUAD) r_.addLight(c.origin, 220, {0.2f, 0.3f, 1.0f});
    if (e.weapon > 0 && e.weapon < WP_COUNT && !dead && weaponModels_[e.weapon] >= 0) {
        RefEntity gun = legs;
        gun.parts = false;
        gun.model = weaponModels_[e.weapon];
        gun.skin = -1;
        gun.frame = gun.oldframe = 0;
        gun.backlerp = 0;
        gun.color = weaponColor(cl);
        gun.flash = 0;
        const int plain = self ? 0 : con_.find(en ? "cg_enemyGun" : "cg_teamGun")->i;
        gun.style = plain == 1 ? std::max(style, 1) : plain == 2 ? 4 : 0;
        if (plain) gun.color = plain == 1 ? col(en ? "cg_enemyUpperColor" : "cg_teamUpperColor") : Color{26, 27, 30};
        if (attach(gun, tor, "tag_weapon", Axis{})) {
            dress(gun);
            if (t - c.fireTime < 25 && e.weapon != WP_LIGHTNING) {   // the lightning gun's only gets in the way
                RefEntity fl = gun;
                fl.rim = fl.style = 0;
                fl.model = flashModels_[e.weapon];
                if (!self && fl.model >= 0 && attach(fl, gun, "tag_flash", Axis{})) {
                    r_.addEntity(fl);
                    if (con_.find("cg_weaponLight")->i) r_.addLight(fl.origin, 200, {0.9f, 0.7f, 0.35f});
                }
            }
        }
        if (e.weapon == WP_LIGHTNING && (e.eFlags & i32(EF_FIRING)) && !self) {
            Vec3 fwd;
            angleVectors(c.angles, &fwd, nullptr, nullptr);
            lightning(cl, gun.origin + fwd * 18, fwd, t);
        }
    }
    // never against other people in a live match
    if (en && !dead && !unseen && con_.find("cg_showHitbox")->i
        && (previewing_ || !net.live || net.ownServer
        || (cur_ && (cur_->ps.pm_type == PM_SPECTATOR || (cur_->ps.pm_flags & PMF_FOLLOW)))))
        hitbox(c.origin, e.solid ? float((e.solid >> 16) & 255) - 32 : 32, col("cg_hitboxColor"));
    (void)num;
}

// When the gun really fires is worked out by the movement code, to the same millisecond as on the server. The unfinished
// tick finds a shot first; the command that follows brings it again a few ms later, and replays after every update as well.
void ClientGame::noteShot(const Pmove& pm, int cmdTime) {
    for (int i = 0; i < pm.numEvents; i++) {
        if (pm.events[size_t(i)] != EV_FIRE) continue;
        const int since = cmdTime - lastShot_;
        if (since < 0) continue;
        if (since > 20) shotDue_ = pm.ps->weapon;   // no gun reloads faster than 25 ms
        lastShot_ = cmdTime;
    }
}

// Shows the player's own shots the moment they happen; waiting for the server costs a full round trip.
void ClientGame::predictFire(double t) {
    const int w = pred_.weapon;
    if (!input.predict || baseTime_ < 0) { firing_ = false; shotDue_ = 0; return; }
    const bool can = (input.live.buttons & BUTTON_ATTACK) && !(input.live.buttons & BUTTON_TALK)
        && pred_.pm_type == PM_NORMAL && pred_.stats[STAT_HEALTH] > 0 && w > 0 && w < WP_COUNT && input.live.weapon == w
        && pred_.weaponstate != 1 && pred_.weaponstate != 2 && (pred_.ammo[w] != 0 || w == WP_GAUNTLET)
        && !(pred_.pm_flags & (PMF_RESPAWNED | PMF_NO_ATTACK));
    if (can)
        pred_.eFlags |= i32(EF_FIRING);
    else
        pred_.eFlags &= ~i32(EF_FIRING);
    if (!can && w == WP_LIGHTNING && instantHits() && t - hitTime_ > 30) lit_ = false;   // let go; a single shot still shows
    if (const int due = std::exchange(shotDue_, 0); due && due == w) {
        EntityState e{};
        e.eType = ET_PLAYER;
        e.number = e.clientNum = pred_.clientNum;
        e.weapon = w;
        fireEvent(20, e, pred_.origin, t);
        pendingShot_ = w;
        if (con_.find("cg_predictWeapons")->i) {
            Vec3 eye = pred_.origin, f;
            eye.z += float(pred_.viewheight);
            angleVectors(pred_.viewangles, &f, nullptr, nullptr);
            const Vec3 from = eye + f * 14;
            predictStats.shots += w == WP_ROCKET || w == WP_PLASMA || w == WP_GRENADE;
            if (w == WP_RAILGUN) {
                Trace tr;
                map_.trace(tr, eye, eye + f * 8192, {}, {}, CONTENTS_SOLID);
                railTrail(pred_.clientNum, from, tr.endpos, t);
                if (tr.fraction < 1 && !(tr.surfaceFlags & SURF_NOIMPACT)) explode(w, tr.endpos, tr.plane.n, t, false, weaponColor(pred_.clientNum));
                rails_.push_back(t);
            } else if (w == WP_ROCKET)
                shots_.push_back({w, from, f * 1000, t, false});
            else if (w == WP_PLASMA)
                shots_.push_back({w, from, f * 2000, t, false});
            else if (w == WP_GRENADE)
                shots_.push_back({w, from, normalize(f + Vec3{0, 0, 0.2f}) * 700, t, true});
        }
    }
    firing_ = can;
}

void ClientGame::lightning(int cl, Vec3 mz, Vec3 dir, double t) {
    if (int st = std::clamp(con_.find("cg_lightningStyle")->i, 1, 5); st != boltStyle_) {
        boltStyle_ = st;
        matBolt_ = r_.registerMaterial(strf("lightningBolt%d", st), Surface::Ui);
    }
    const bool mine = previewing_ ? cl == -1 : cl == psClient_;
    Vec3 eye = mz;
    if (mine) eye = view_.origin;
    if (!previewing_ && !muted(cl))
        audio_.loop(sound("sound/weapons/lightning/lg_hum"), mz, cl, con_.find("s_beamHum")->f,
            cl == psClient_ ? SND_WEAPONS : SND_ENEMY_WEAPONS);
    int st = con_.find("cg_beam")->i;
    if (const int o = mine ? -1 : con_.find("cg_enemyBeam")->i; o >= 0) st = o;
    const bool impact = con_.find("cg_lightningImpact")->i;
    if (st == 7 && !impact) return;   // nothing of it is shown
    Trace tr;
    map_.trace(tr, eye, eye + dir * 768, {}, {}, MASK_SHOT);
    Vec3 end = tr.endpos;
    auto body = [&](Vec3 o, int solid) {
        const float q = rayPlayer(eye, dir, 768, o, solid ? float((solid >> 16) & 255) - 32 : 32);
        if (q >= 0 && q / 768 < tr.fraction) { tr.fraction = q / 768; end = eye + dir * q; }
    };
    if (previewing_) {
        if (mine) body(pv_.origin, 0);
    } else
        for (auto& e : cur_->entities)
            if (e.eType == ET_PLAYER && e.number != cl && !(e.eFlags & i32(EF_DEAD)))
                body(ents_[size_t(e.number)].origin, e.solid);
    float width = con_.find("cg_beamWidth")->f;
    Color bc = col("cg_beamColor");
    if (!mine && con_.find("cg_enemyBeam")->i >= 0) {   // otherwise like your own
        width = con_.find("cg_enemyBeamWidth")->f;
        bc = col("cg_enemyBeamColor");
    }
    if (mine && con_.find("cg_beamHit")->i
        && (previewing_ ? tr.fraction < 1 && std::fmod(t, 900.0) < 450 : t - hitTime_ >= 0 && t - hitTime_ < 90))
        bc = col("cg_beamHitColor");
    bc.a = u8(std::clamp(con_.find("cg_beamOpacity")->f, 0.0f, 1.0f) * 255);
    width = std::clamp(width, 0.5f, 60.0f);
    if (st == 7) {
    } else if (st <= 0)
        beamPoly(matBolt_, mz, end, width, mulc(bc, bc.a / 255.0f), 45);
    else
        lineBeam(mz, end, width, bc);
    if (impact && con_.find("cg_weaponLight")->i) r_.addLight(mz, 160, {0.35f, 0.45f, 0.9f});
    if (tr.fraction < 1 && impact) {
        sprite(matFlare_, end - dir * 4, 14 + 5 * frnd(), {150, 180, 255, 255}, frnd() * 360);
        r_.addLight(end, 80, {0.12f, 0.16f, 0.4f});
    }
}

void ClientGame::addItem(CEnt& c, double t) {
    const EntityState& e = c.cur;
    int i = e.modelindex;
    if (i < 1 || i >= kNumItems || (e.eFlags & i32(EF_NODRAW))) return;
    if (t >= c.takenAt && t - c.takenAt < net.ping + 300) return;   // you just took it
    Vec3 p = c.origin;
    int fx = con_.find("cg_itemFx")->i;
    const bool flag = kItems[i].type == 8;
    if (con_.find("cg_simpleItems")->i && !flag && itemIcons_[i] >= 0) {
        float r = con_.find("cg_simpleItemsRadius")->f;
        p.z += con_.find("cg_simpleItemsHeightOffset")->f;
        if (con_.find("cg_simpleItemsBob")->i) p.z += std::sin(float(t * 0.004) + float(e.number)) * 3;
        sprite(itemIcons_[i], p, r, {});
        return;
    }
    float s = fx & 4 ? std::clamp(float((t - c.spawn) / 400), 0.05f, 1.0f) : 1;
    if (fx & 1) p.z += 4 + std::cos(float((t + 1000) * (0.005 + e.number * 0.00001))) * 4;
    RefEntity r;
    r.model = itemModels_[i][0];
    r.origin = p;
    float yaw = fx & 2 ? float(std::fmod(t, 2048.0) * 360 / 2048) : 0;
    r.axis = flag ? anglesToAxis(c.angles) : anglesToAxis({0, yaw, 0});
    r.scale = s * (kItems[i].type == 1 ? 1.5f : 1.0f);
    r.flags = con_.find("cg_brightItems")->i ? RF_FULLBRIGHT : RF_MINLIGHT;
    r.lightOrigin = c.origin;
    r.hasLightOrigin = true;
    r_.addEntity(r);
    if (itemModels_[i][1] >= 0) {
        r.model = itemModels_[i][1];
        if (kItems[i].type == 5) r.origin.z += 12;
        r.axis = anglesToAxis({0, -yaw, 0});
        r_.addEntity(r);
    }
}

// Projectiles start 25 ms along their path, like the server's.
Vec3 ClientGame::shotAt(const Shot& s, double t) const {
    const float k = float(t - s.at + 25) * 0.001f;
    Vec3 p = s.from + s.vel * k;
    if (s.gravity) p.z -= 0.5f * float(std::max(pred_.gravity, 1)) * k * k;
    return p;
}

void ClientGame::addShots(double t) {
    std::erase_if(shots_, [&](const Shot& s) { return t - s.at > net.ping + 250 || s.at > t + 50; });
    for (auto& s : shots_) {
        const Vec3 p = shotAt(s, t);
        Trace tr;
        map_.trace(tr, s.from, p, {}, {}, CONTENTS_SOLID);
        if (tr.fraction >= 1) drawMissile(s.weapon, 0, p, normalize(s.vel), {}, t);
    }
}

void ClientGame::addMissile(CEnt& c, double t) {
    const EntityState& e = c.cur;
    const bool own = e.otherEntityNum == pred_.clientNum && input.predict;
    if (c.nudgeAt < 0) {   // seen for the first time
        c.nudgeAt = t;
        if (own) {
            // the predicted one it belongs to: same direction, and ahead by about what the connection takes
            const Vec3 v = evalTrajectoryDelta(e.pos, t), at = evalTrajectory(e.pos, t);
            size_t best = shots_.size();
            float ms = 0, miss = 60;
            for (size_t i = 0; i < shots_.size(); i++) {
                const Shot& s = shots_[i];
                const Vec3 d = normalize(s.vel);
                if (s.weapon != e.weapon || dot(d, normalize(v)) < 0.98f) continue;
                const float a = dot(shotAt(s, t) - at, d) / std::max(length(v), 1.0f) * 1000;
                if (std::fabs(a - net.lead) < miss) {
                    miss = std::fabs(a - net.lead);
                    ms = a;
                    best = i;
                }
            }
            if (best < shots_.size()) {   // take over exactly there, then let the server's version catch up
                c.nudge = std::clamp(ms, 0.0f, 300.0f);
                predictStats.taken++;
                predictStats.ahead += c.nudge;
                c.drift = shotAt(shots_[best], t) - evalTrajectory(e.pos, t + double(c.nudge));   // blended out below
                predictStats.off = std::max(predictStats.off, length(c.drift));
                shots_.erase(shots_.begin() + long(best));
            }
        }
    }
    double at = t;
    if (own)
        at += double(c.nudge) * std::max(1 - (t - c.nudgeAt) / 400, 0.0);
    else if (input.predict) {
        // Somebody else's: a dodge pressed now reaches the server `lead` ms after what is drawn, so that is where the
        // projectile belongs.
        const float n = con_.find("cg_projectileNudge")->f;
        at += double(std::clamp(n < 0 ? net.lead : n, 0.0f, 150.0f));
    }
    Vec3 p = c.origin;
    if (at > t) {   // never through a wall
        Trace tr;
        map_.trace(tr, c.origin, evalTrajectory(e.pos, at), {}, {}, CONTENTS_SOLID);
        p = tr.endpos;
        if (tr.fraction < 1) at = t + (at - t) * double(tr.fraction);
    }
    if (own && t - c.nudgeAt < 150) p += c.drift * float(1 - (t - c.nudgeAt) / 150);
    const float rad = e.weapon == WP_ROCKET ? con_.find("cg_smokeRadius_RL")->f : e.weapon == WP_GRENADE
        ? con_.find("cg_smokeRadius_GL")->f : 0;
    if (rad > 0) {
        while (c.trail + 50 <= at) {
            c.trail += 50;
            fx_.push_back({
                matPuff_,
                evalTrajectory(e.pos, c.trail - late_),
                {0, 0, 6},
                std::min(c.trail, t),
                std::min(c.trail, t) + 1000,
                rad * 0.35f,
                rad,
                0,
                float(random(360)),
                0,
                {200, 200, 200, 85},
                {200, 200, 200, 0},
                false
            });
        }
    } else
        c.trail = at;
    drawMissile(e.weapon, e.number, p, normalize(evalTrajectoryDelta(e.pos, t - late_)), c.angles, t);
}

void ClientGame::drawMissile(int w, int num, Vec3 p, Vec3 dir, Vec3 angles, double t) {
    const bool own = !con_.find("cg_projectileColor")->value.empty();
    const Color k = col("cg_projectileColor");
    const Vec3 glow{float(k.r) / 255, float(k.g) / 255, float(k.b) / 255};
    if (w == WP_PLASMA) {
        if (own) {
            sprite(matFlare_, p, 15, k);
            sprite(matFlare_, p, 6, {255, 255, 255, 255});
        } else
            sprite(matPlasma_, p, 16, {}, 0, 0);
        r_.addLight(p, 120, own ? glow * 0.9f : Vec3{0.25f, 0.4f, 0.9f});
        if (num && !muted(ents_[size_t(num & 1023)].cur.otherEntityNum)) audio_.loop(sound("sound/weapons/plasma/lasfly"), p, num, 0.7f);
        return;
    }
    const int owner = num ? ents_[size_t(num & 1023)].cur.otherEntityNum : -1;
    RefEntity r;
    r.model = w == WP_ROCKET ? mRocket_ : w == WP_NAILGUN ? mNail_ : w == WP_BFG ? mBfg_
        : w == WP_PROX ? mProx_[owner >= 0 && owner < 64 && clients_[size_t(owner)].team == TEAM_BLUE] : mGrenade_;
    if (w == WP_BFG) r_.addLight(p, 200, {0.3f, 1.0f, 0.3f});
    r.origin = p;
    r.flags = RF_MINLIGHT;
    if (w == WP_ROCKET) {
        Vec3 a = vecToAngles(dir);
        a.z = float(std::fmod(t * 0.36, 360.0));
        r.axis = anglesToAxis(a);
        r_.addLight(p, 200, own ? glow : Vec3{1.0f, 0.75f, 0.3f});
        sprite(matFlare_, p - dir * 12, 12, own ? k : Color{255, 170, 80, 255});
        if (num && !muted(owner)) audio_.loop(sound("sound/weapons/rocket/rockfly"), p, num);
    } else if (w == WP_NAILGUN || w == WP_BFG) {
        r.axis = anglesToAxis(vecToAngles(dir));
        if (w == WP_BFG && num && !muted(owner)) audio_.loop(sound("sound/weapons/rocket/rockfly"), p, num);
    } else
        r.axis = anglesToAxis(angles);
    if (own) { r.style = 1; r.color = k; }
    r_.addEntity(r);
}

// The hook, and the rope to whoever threw it.
void ClientGame::addHook(CEnt& c, double t) {
    const EntityState& e = c.cur;
    const int by = e.otherEntityNum;
    Vec3 hand = c.origin;
    if (by == pred_.clientNum)
        hand = pred_.origin + Vec3{0, 0, float(pred_.viewheight) - 10} - view_.axis.l * 6;
    else if (by >= 0 && by < 64)
        hand = ents_[size_t(by)].origin + Vec3{0, 0, 16};
    if (length(hand - c.origin) >= 64) beamPoly(matBolt_, hand, c.origin, 6, {170, 190, 255, 255}, 45);
    RefEntity r;
    r.model = mRocket_;
    r.origin = c.origin;
    r.flags = RF_MINLIGHT;
    Vec3 a = vecToAngles(length(e.pos.trDelta) > 1 ? e.pos.trDelta : c.origin - hand);
    a.z = float(std::fmod(t * 0.36, 360.0));
    r.axis = anglesToAxis(a);
    r_.addEntity(r);
}

int ClientGame::csModel(int i) {
    int& m = csModels_[size_t(i & 255)];
    if (!m) m = r_.registerModel(gs_.cs[size_t(CS_MODELS + (i & 255))]) + 1;
    return m - 1;
}

int ClientGame::csSound(int i) {
    int& s = csSounds_[size_t(i & 255)];
    if (!s) s = sound(gs_.cs[size_t(CS_SOUNDS + (i & 255))]) + 1;
    return s - 1;
}

void ClientGame::addMover(CEnt& c, double t) {
    const EntityState& e = c.cur;
    RefEntity r;
    r.origin = c.origin;
    r.axis = anglesToAxis(c.angles);
    r.shaderTime = 0;
    r.flags = 0;
    if (e.modelindex && e.solid != 0xffffff) {
        r.model = csModel(e.modelindex);
        r_.addEntity(r);
    } else if (e.modelindex > 0 && size_t(e.modelindex) < pieces_.size()) {
        int& m = pieces_[size_t(e.modelindex)];
        if (!m) m = r_.registerModel("*" + std::to_string(e.modelindex)) + 1;
        r.model = m - 1;
        r_.addEntity(r);
    }
    if (e.modelindex2) {
        r.model = csModel(e.modelindex2);
        r_.addEntity(r);
    }
    if (e.loopSound > 0 && e.loopSound < 255) audio_.loop(csSound(e.loopSound), c.origin, e.number, 1, SND_AMBIENT);
    (void)t;
}

void ClientGame::sprite(int mat, Vec3 p, float rad, Color c, float rot, double time) {
    float s = std::sin(deg2rad(rot)) * rad, k = std::cos(deg2rad(rot)) * rad;
    Vec3 r = -view_.axis.l, u = view_.axis.u, a = r * k + u * s, b = u * k - r * s;
    PolyVert v[4] = {{p - a + b, {0, 0}, c}, {p + a + b, {1, 0}, c}, {p + a - b, {1, 1}, c}, {p - a - b, {0, 1}, c}};
    r_.addPoly(mat, v, 4, time);
}

void ClientGame::beamPoly(int mat, Vec3 a, Vec3 b, float w, Color c, float tex) {
    Vec3 d = b - a;
    float l = length(d);
    if (l < 1) return;
    Vec3 side = normalize(cross(d, view_.origin - a)) * (w * 0.5f);
    float s = l / tex;
    PolyVert v[4] = {{a + side, {0, 0}, c}, {b + side, {s, 0}, c}, {b - side, {s, 1}, c}, {a - side, {0, 1}, c}};
    r_.addPoly(mat, v, 4);
}

void ClientGame::addFx(double t) {
    std::erase_if(fx_, [&](const Fx& f) { return t >= f.end || t < f.start - 500; });
    std::erase_if(beams_, [&](const Beam& b) { return t >= b.end || t < b.start - 500; });
    std::erase_if(plums_, [&](const Plum& p) { return t > p.start + 900 || t < p.start - 500; });
    for (auto& f : fx_) {
        float k = std::clamp(float((t - f.start) / (f.end - f.start)), 0.0f, 1.0f), s = float((t - f.start) * 0.001);
        if (f.mat < 0) { r_.addLight(f.pos, lerp(f.r0, f.r1, k), f.vel * (1 - k)); continue; }
        Vec3 p = f.pos + f.vel * s;
        p.z -= 0.5f * f.grav * s * s;
        sprite(f.mat, p, lerp(f.r0, f.r1, k), f.additive ? Color{} : mixc(f.c0, f.c1, k), f.rot,
            f.additive ? f.start : 0);
    }
    for (auto& b : beams_) {
        float k = std::clamp(float((t - b.start) / (b.end - b.start)), 0.0f, 1.0f);
        if (!b.line) beamPoly(b.mat, b.a, b.b, lerp(b.w0, b.w1, k), mulc(b.c, 1 - k), 256);
    }
    for (auto& b : beams_)
        if (b.line) {
            const float k = std::clamp(float((t - b.start) / (b.end - b.start)), 0.0f, 1.0f);
            Color c = b.c;
            c.a = u8(255 * (1 - k));
            softLine(b.mat, b.a, b.b, b.w0, c);
        }
}

void ClientGame::viewWeapon(double t) {
    if (!con_.find("cg_drawGun")->i || third_ > 0 || zooming || pred_.weapon <= 0 || pred_.weapon >= WP_COUNT
        || pred_.stats[STAT_HEALTH] <= 0 || (pred_.pm_type != PM_NORMAL && !(pred_.pm_flags & PMF_FOLLOW)))
        return;
    int w = pred_.weapon;
    RefEntity h;
    h.model = handModels_[w];
    Vec3 ang = viewAngles_;
    h.origin = view_.origin;
    if (const float sway = con_.find("cg_drawGun")->i >= 2 ? 0 : con_.find("cg_gunBob")->f; sway > 0) {
        const float side = bobOdd_ ? -speed_ : speed_, drift = (speed_ + 40) * std::sin(float(t * 0.001)) * 0.01f;
        ang.x += sway * (speed_ * bobSin_ * 0.005f + drift);
        ang.y += sway * (side * bobSin_ * 0.01f + drift);
        ang.z += sway * (side * bobSin_ * 0.005f + drift);
        h.origin.z += sway * land_ * 0.25f;
    }
    h.axis = anglesToAxis(ang);
    if (const float fov = con_.find("cg_fov")->f; fov > 90) h.origin += h.axis.u * ((fov - 90) * -0.2f);
    int f = 0;
    int a = pred_.torsoAnim & 127;
    if (a == ANIM_DROP || a == ANIM_RAISE || a == ANIM_ATTACK || a == ANIM_ATTACK2) {
        PlayerModel& pm = playerModel("sarge", "", "default");
        if (pm.ok) {
            runAnim(pm, self_.torso, pred_.torsoAnim, t, 1);
            int fr = self_.torso.frame;
            auto& D = pm.anims[ANIM_DROP];
            auto& T = pm.anims[ANIM_ATTACK];
            f = a == ANIM_DROP || a == ANIM_RAISE ? std::clamp(fr - D.first + 6, 0, 15)
                : std::clamp(fr - T.first + 1, 0, 6);
        }
    }
    h.frame = h.oldframe = f;
    // as in the original: 20 ms after a shot (0x10052944), and all the time for what fires without a pause
    const bool steady = w == WP_LIGHTNING || w == WP_GAUNTLET || w == WP_GRAPPLE;
    gunInHand(h, w, view_.axis, pred_.origin, weaponColor(pred_.clientNum),
        t - self_.fireTime < 25 || (steady && (pred_.eFlags & i32(EF_FIRING))), t);
}

// The gun in the hand h, and the flash in front of it.
void ClientGame::gunInHand(const RefEntity& h, int w, const Axis& eye, Vec3 lit, Color colour, bool flash, double t) {
    Tag g;
    if (!r_.lerpTag(g, h.model, h.oldframe, h.frame, 1, "tag_weapon")) return;
    RefEntity gun;
    gun.model = weaponModels_[w];
    gun.origin = h.origin + rotate(h.axis, g.origin) + eye.f * con_.find("cg_gunX")->f + eye.l
        * con_.find("cg_gunY")->f + eye.u * con_.find("cg_gunZ")->f;
    gun.axis = mul(g.axis, h.axis);
    gun.flags = RF_VIEWMODEL | RF_MINLIGHT;
    gun.lightOrigin = lit;
    gun.hasLightOrigin = true;
    gun.color = colour;
    gun.scale = std::clamp(con_.find("cg_gunSize")->f, 0.3f, 2.0f);
    r_.addEntity(gun);
    if (flash) {
        RefEntity fl = gun;
        fl.model = flashModels_[w];
        if (fl.model >= 0 && r_.lerpTag(g, gun.model, 0, 0, 1, "tag_flash")) {
            fl.origin = gun.origin + rotate(gun.axis, g.origin) * gun.scale;
            muzzle_ = fl.origin;
            muzzleAt_ = t;
            fl.axis = mul(anglesToAxis({0, 0, frnd() * 20 - 10}), mul(g.axis, gun.axis));
            if (con_.find("cg_muzzleFlash")->i) r_.addEntity(fl);
            if (con_.find("cg_weaponLight")->i && con_.find("cg_muzzleFlash")->i) r_.addLight(fl.origin, 200, {0.9f, 0.7f, 0.35f});
        }
    }
}

void ClientGame::addEntities(double t) {
    const Snapshot *now = others_, *next = othersNext_;
    float f = next ? std::clamp(float((t - late_ - now->serverTime) / std::max(next->serverTime - now->serverTime, 1)), 0.0f,
        1.0f) : 0;
    for (auto& e : now->entities) ents_[size_t(e.number)].hasNext = false;
    if (next)
        for (auto& e : next->entities) {
            CEnt& c = ents_[size_t(e.number)];
            if (c.valid && c.lastSeen == now->serverTime && !((c.cur.eFlags ^ e.eFlags) & i32(EF_TELEPORT))
                && c.cur.eType == e.eType) {
                c.next = e;
                c.hasNext = true;
            }
        }
    for (auto& e : now->entities) {
        CEnt& c = ents_[size_t(e.number)];
        if (e.eType >= ET_EVENTS) continue;
        lerpEntity(c, t, f);
        switch (e.eType) {
        case ET_PLAYER:
            audio_.move(e.number, c.origin);
            if (e.number != pred_.clientNum && (third_ <= 0 || !net.live || inPlainSight(c))) addPlayer(c, e.number, t, false);
            break;
        case ET_ITEM: addItem(c, t); break;
        case ET_MISSILE: addMissile(c, t); break;
        case ET_GRAPPLE: addHook(c, t); break;
        case ET_MOVER: addMover(c, t); break;
        case ET_GENERAL:
        case ET_TEAM:
            if (e.modelindex && !(e.eFlags & i32(EF_NODRAW))) {
                RefEntity r;
                r.model = csModel(e.modelindex);
                r.origin = c.origin;
                r.axis = anglesToAxis(c.angles);
                r.frame = r.oldframe = e.frame;
                r.flags = RF_MINLIGHT;
                r_.addEntity(r);
            }
            break;
        case ET_BEAM: beams_.push_back({matRail_, e.pos.trBase, e.origin2, t, t + 1, 4, 4, {255, 80, 80, 255}}); break;
        case ET_SPEAKER:
            // Speakers with a pause, like thunder, are marked as looping as well. The original does both at once, and
            // the thunder never ends. Here it only comes when it is due.
            if (e.clientNum > 0) {
                const double most = (e.frame + e.clientNum) * 100.0,
                    gap = std::max((e.frame + e.clientNum * (random(2001) / 1000.0 - 1)) * 100, 200.0);
                if (c.soundAt <= 0 || c.soundAt > t + most)
                    c.soundAt = t + gap * (random(1001) / 1000.0);   // not all of them at once
                else if (t >= c.soundAt) {
                    c.soundAt = t + gap;
                    if (e.eventParm > 0 && e.eventParm < 256)
                        audio_.play(csSound(e.eventParm), c.origin, e.number, CHAN_ITEM, 1, SND_AMBIENT);
                }
            } else if (e.loopSound > 0 && e.loopSound < 256)
                audio_.loop(csSound(e.loopSound), c.origin, e.number, 0.8f, SND_AMBIENT);
            break;
        default: break;
        }
    }
    if ((pred_.eFlags & i32(EF_FIRING)) && pred_.weapon == WP_LIGHTNING && pred_.stats[STAT_HEALTH] > 0) {
        const int from = con_.find("cg_beamStart")->i;
        if (from == 0 && muzzleAt_ == t)
            lightning(pred_.clientNum, muzzle_, view_.axis.f, t);
        else
            lightning(pred_.clientNum, view_.origin + view_.axis.f * 14 - view_.axis.l
                * (from == 0 ? 6.0f : from == 2 ? -6.0f : 0.0f) - view_.axis.u * 8, view_.axis.f, t);
    }
}

// Where the eyes are and how the head moves, after the original (cgamex86.dll, 0x1004d160). None of it changes where shots
// go: those start at the real eye and follow the mouse.
void ClientGame::offsetView(Vec3& org, Vec3& ang, double t) {
    const auto& p = pred_;
    if (p.pm_type == PM_INTERMISSION) return;
    if (const int h = p.viewheight; h != duckTo_) {
        duckChange_ = std::abs(h - duckTo_) < 20 ? float(h - duckTo_) : 0;   // not when you respawn
        duckTo_ = h;
        duckAt_ = t;
    }
    speed_ = std::hypot(p.velocity.x, p.velocity.y);
    bobOdd_ = p.bobCycle & 128;
    bobSin_ = std::fabs(std::sin(float(p.bobCycle & 127) / 127 * kPi));
    const double down = t - landAt_;   // a landing: down for 150 ms, up again for 300
    land_ = down < 0 || down >= 450 ? 0 : landChange_ * float(down < 150 ? down / 150 : (450 - down) / 300);
    org.z += float(p.viewheight);
    if (behind_) {   // of yourself, 80 units back and a little up, or as far as a wall allows
        const float pitch = angleNormalize180(cur_->ps.viewangles.x), yaw = cur_->ps.viewangles.y;
        const Vec3 focus = org + anglesToAxis({std::min(pitch, 45.0f), yaw, 0}).f * 512, mn{-4, -4, -4}, mx{4, 4, 4};
        Vec3 at = org + Vec3{0, 0, 8} - anglesToAxis({pitch * 0.5f, yaw, 0}).f * 80;
        Trace tr;
        map_.trace(tr, org, at, mn, mx, CONTENTS_SOLID);
        if (tr.fraction < 1) {
            at = tr.endpos;
            at.z += (1 - tr.fraction) * 32;
            map_.trace(tr, org, at, mn, mx, CONTENTS_SOLID);
            at = tr.endpos;
        }
        const Vec3 d = focus - at;
        ang = {-rad2deg(std::atan2(d.z, std::max(std::hypot(d.x, d.y), 1.0f))), yaw, 0};
        org = at;
        return;
    }
    if (const double k = t - kickAt_; k >= 0 && k < 500) {
        const float r = float(k < 100 ? k / 100 : 1 - (k - 100) / 400) * con_.find("cg_kickScale")->f;
        ang.x += r * kickPitch_;
        ang.z += r * kickRoll_;
    }
    if (const float bob = con_.find("cg_bob")->f; bob != 0) {
        const Axis a = anglesToAxis(p.viewangles);
        ang.x += dot(p.velocity, a.f) * 0.002f;
        ang.z -= dot(p.velocity, a.l) * 0.005f;
        const float d = bobSin_ * bob * std::max(speed_, 200.0f) * (p.pm_flags & PMF_DUCKED ? 2 : 1);
        ang.x += d * 0.002f;
        ang.z += d * (bobOdd_ ? -0.002f : 0.002f);
        org.z += std::min(d * 0.005f, 5.0f);
    }
    auto fall = [&](double since, float by) { return since >= 0 && since < 100 ? by * float(1 - since / 100) : 0; };
    org.z -= fall(t - duckAt_, duckChange_) + fall(t - stepTime_, stepAmount_);
    if (baseTime_ >= 0) org.z -= liveStep_;
    org.z += land_;
}

// ---- frame -----------------------------------------------------------------------------------------------------
// An update holds a player as of their last command, but everybody else as of now. Shots are judged by what stood there at
// the time of the command, and that is also what was on the screen. So in recordings, and while following somebody, the
// others are drawn that much later; otherwise a beam that hits would be seen passing behind its target.
void ClientGame::findLate(const Snapshot& s) {
    const PlayerState& p = s.ps;
    const bool own = input.predict && !(p.pm_flags & PMF_FOLLOW);
    if (own || !con_.find("cg_replayTiming")->i || (p.pm_type != PM_NORMAL && p.pm_type != PM_DEAD)) {
        late_ = 0;
        lateFor_ = -1;
        return;
    }
    const double now = std::clamp(s.serverTime - p.commandTime, 0, lateMost);
    if (lateFor_ != p.clientNum || std::fabs(now - late_) > 40)
        late_ = now;
    else if (s.messageNum > processed_)   // evens out the few ms it jumps about
        late_ += (now - late_) * 0.04;
    lateFor_ = p.clientNum;
}

int ClientGame::facing() const {
    if (fights.active() && fights.opponent() < 64) return fights.opponent();
    const Snapshot* s = cur_ ? cur_ : snaps_.empty() ? nullptr : &snaps_.back();
    if (!s) return -1;
    int who = -1;
    float best = 0.5f;
    const Vec3 f = anglesToAxis(s->ps.viewangles).f;
    for (auto& e : s->entities)
        if (e.eType == ET_PLAYER && e.number != s->ps.clientNum && !(e.eFlags & i32(EF_DEAD)))
            if (const float k = dot(normalize(e.pos.trBase - s->ps.origin), f); k > best) { best = k; who = e.number; }
    return who;
}

void ClientGame::render(double t, double ms) {
    previewing_ = false;
    now_ = t;
    hudScale_ = std::clamp(con_.find("cg_hudScale")->f, 0.5f, 2.0f);
    if (const Cvar* h = con_.find("cg_showHitbox"); h->edits != std::exchange(hitboxEdits_, h->edits)   // switched on where it stays off: say why
        && h->i && net.live && !net.ownServer && pred_.pm_type != PM_SPECTATOR && !(pred_.pm_flags & PMF_FOLLOW))
        print("Hitboxes show in demos, while watching and against bots, never against other players.");
    if (names && names->changed(nameEdits_)) for (auto& p : clients_) nameClient(p);
    r_.beginFrame();
    if (!ready()) {
        r_.rect(0, 0, float(r_.width()), float(r_.height()), {12, 12, 14, 255});
        r_.text(float(r_.width()) / 2, float(r_.height()) / 2, float(r_.height()) / 36,
            mapError.empty() ? "Loading " + mapName : "^1Map " + mapName + " is not installed: ^7" + mapError, {}, 1);
        return;
    }
    const Snapshot *c = nullptr, *n = nullptr;
    for (auto& s : snaps_) {
        if (s.serverTime <= t || !c)
            c = &s;
        else {
            n = &s;
            break;
        }
    }
    if (c == n) n = nullptr;
    findLate(*c);
    others_ = othersNext_ = nullptr;
    for (auto& s : snaps_) {
        if (s.serverTime + late_ <= t || !others_)
            others_ = &s;
        else {
            othersNext_ = &s;
            break;
        }
    }
    auto due = [](const Snapshot& s, const Snapshot* last, int done) {   // the first one is where it starts
        return s.serverTime <= last->serverTime && (done < 0 ? &s == last : s.messageNum > done);
    };
    for (auto& s : snaps_) {
        if (s.serverTime > c->serverTime) break;
        const bool own = due(s, c, processed_);
        if (own) cur_ = &s;
        if (due(s, others_, processedOthers_)) transitionOthers(s);
        if (own) transition(s);
    }
    cur_ = c;
    nxt_ = n;
    predict(t);
    predictFire(t);
    haveState_ = true;
    const WeaponTune wt = tune();
    float want = std::clamp(zooming ? wt.zoomFov > 0 ? wt.zoomFov : con_.find("cg_zoomfov")->f : wt.fov > 0 ? wt.fov
        : con_.find("cg_fov")->f, 10.0f, 150.0f);
    if (zooming != zoomed_) { zoomed_ = zooming; zoomAt_ = t; zoomFrom_ = zoom; }
    const float zoomed = float(t - zoomAt_) / 150;
    zoom = zoom <= 0 || zoomed < 0 || zoomed >= 1 || !con_.find("cg_zoomScaling")->i ? want : lerp(zoomFrom_, want, zoomed);
    // cg_fov is defined for 4:3; widescreen shows more to the sides instead of cropping top and bottom.
    float tanV = std::tan(deg2rad(zoom) / 2) * 0.75f, asp = float(r_.width()) / float(r_.height());
    if (const int as = con_.find("r_aspect")->i; as > 0) asp = as == 1 ? 4.0f / 3 : as == 2 ? 1.25f : 1.6f;
    view_.fovY = 2 * rad2deg(std::atan(tanV));
    view_.fovX = 2 * rad2deg(std::atan(tanV * asp));
    Vec3 org = pred_.origin, ang = pred_.viewangles;
    behind_ = pred_.stats[STAT_HEALTH] <= 0 && pred_.pm_type != PM_SPECTATOR && pred_.pm_type < PM_INTERMISSION;
    offsetView(org, ang, t);
    aimEye_ = pred_.origin + Vec3{0, 0, float(pred_.viewheight)};
    aimDir_ = anglesToAxis(pred_.viewangles).f;
    const Vec3 ears = org;
    const Axis hears = anglesToAxis(ang);
    peeView(org, ang, t, ms);
    view_.origin = org;
    view_.axis = anglesToAxis(ang);
    viewAngles_ = ang;
    view_.timeMs = t;
    view_.areamask = cur_->areamask;
    if (!hidden) r_.startView(view_);
    self_.cur.weapon = pred_.weapon;
    mixer();
    audio_.frame(ears, hears, pred_.clientNum);
    viewWeapon(t);
    addEntities(t);
    if (behind_ && pred_.stats[STAT_HEALTH] > -40) {   // below that there is nothing left to see
        self_.cur = asEntity(pred_);
        self_.origin = pred_.origin;
        self_.angles = cur_->ps.viewangles;
        self_.vel = pred_.velocity;
        addPlayer(self_, pred_.clientNum, t, true);
    } else if (third_ > 0.3f) {   // before that the camera is inside of your head
        self_.cur = asEntity(pred_);
        self_.cur.weapon = 0;
        self_.origin = pred_.origin;
        self_.angles = pred_.viewangles;
        self_.vel = pred_.velocity;
        peePose_ = third_;
        addPlayer(self_, pred_.clientNum, t, true);
        peePose_ = 0;
    } else if (view_.axis.f.z < -0.3f && pred_.pm_type != PM_SPECTATOR && !pred_.powerups[7])
        addShadow(self_, pred_.origin, pred_.viewangles.y, t);
    addMarks(t);
    addPee(t);
    addShots(t);
    recordAim(t);
    guessHit(t);
    addFx(t);
    if (hidden) return;
    r_.renderView(view_);
    hud(t, ms);
}

// Quake Live stores a list of weapons here
bool ClientGame::plumOn() const {
    const std::string& v = con_.find("cg_damagePlum")->value;
    return !v.empty() && v != "0";
}

// Feeds the fight statistics with what this update says about the watched player.
void ClientGame::findRival(const Snapshot& s, int attacker, bool hurt) {
    const PlayerState& p = s.ps;
    const int mode = con_.find("cg_isolate")->i, w = p.stats[STAT_WEAPONS];
    const bool beams = (w & (1 << WP_LIGHTNING)) && !(w & (1 << WP_ROCKET | 1 << WP_RAILGUN | 1 << WP_PLASMA | 1 << WP_SHOTGUN));
    if (!mode || match_.gametype != 0 || (mode == 1 && !beams) || p.stats[STAT_HEALTH] <= 0) { rival_ = {}; return; }
    if (fights.active() && fights.opponent() != p.clientNum && fights.opponent() < 64) {
        rival_.who = fights.opponent();
        rival_.until = s.serverTime + 6000;
    }
    if (rival_.who < 0) return;
    const Client& c = clients_[size_t(rival_.who)];
    if (s.serverTime > rival_.until || !c.valid || c.team == TEAM_SPEC) { rival_ = {}; return; }
    if (hurt && attacker >= 0 && attacker != rival_.who) {
        rival_.other = attacker;
        rival_.otherUntil = s.serverTime + 4000;
    }
}

void ClientGame::trackFight(const Snapshot& s, bool same) {
    const PlayerState& p = s.ps;
    const int hp = std::max(p.stats[STAT_HEALTH], 0) + std::max(p.stats[STAT_ARMOR], 0);
    if (!same) {
        fights.reset();
        rival_ = {};
        shotsSeen_ = 0;
        totalHp_ = hp;
        damageTick_ = p.damageEvent;
    }
    FightTracker::Step k;
    k.time = s.serverTime;
    k.alive = p.stats[STAT_HEALTH] > 0;
    k.shots = shotsSeen_;
    k.hits = p.weapon == WP_LIGHTNING ? std::max(p.persistant[PERS_HITS] - lastHits_, 0) : 0;
    k.damage = damageSeen_ ? damageSeen_ : k.hits * 6;
    // What is gone since the last update. Where hits heal, one of yours in the same update hides part of it; the server's own count
    // of what the update brought does not have that.
    k.taken = p.damageEvent != damageTick_ ? std::max(totalHp_ - hp, same && k.alive ? p.damageCount : 0) : 0;
    k.attacker = p.persistant[PERS_ATTACKER];
    const bool hitNow = same && p.damageEvent != damageTick_ && p.damageCount > 0;
    if (k.attacker < 0 || k.attacker > 63 || k.attacker == p.clientNum) k.attacker = -1;
    if (p.damageEvent != damageTick_ && p.damageCount) {   // how a hit throws the view
        const float hp0 = float(p.stats[STAT_HEALTH]),
            kick = std::clamp(float(p.damageCount) * (hp0 < 40 ? 1 : 40 / hp0), 5.0f, 10.0f);
        kickPitch_ = -kick;
        kickRoll_ = 0;
        kickAt_ = s.serverTime;
        if (p.damageYaw != 255 || p.damagePitch != 255) {
            Vec3 from;
            angleVectors({float(p.damagePitch) / 255 * 360, float(p.damageYaw) / 255 * 360, 0}, &from, nullptr, nullptr);
            const Axis a = anglesToAxis(p.viewangles);
            kickRoll_ = -kick * dot(from, a.l);
            kickPitch_ = kick * dot(from, a.f);
        }
    }
    if (k.taken) {
        hurtAt_ = s.serverTime;
        if (p.damageYaw != 255 || p.damagePitch != 255) {
            hurtYaw_ = float(p.damageYaw) / 255 * 360;
            hurtDirAt_ = s.serverTime;
        }
    }
    shotsSeen_ = damageSeen_ = 0;
    totalHp_ = hp;
    damageTick_ = p.damageEvent;
    Vec3 eye = p.origin, f;
    eye.z += float(p.viewheight);
    angleVectors(p.viewangles, &f, nullptr, nullptr);
    float best = 90;
    const EntityState* seen = nullptr;
    for (auto& e : s.entities)
        if (e.eType == ET_PLAYER && !(e.eFlags & i32(EF_DEAD)) && e.number != p.clientNum) {
            Vec3 d = e.pos.trBase - eye;
            if (dot(d, f) > 0 && length(d) < 900)
                if (float off = length(cross(d, f)); off < best) { best = off; k.target = e.clientNum; }
            if (e.clientNum == fights.opponent()) seen = &e;
        }
    // damageCount is what one update brought, also when healing in the same update hides it
    if (hitNow && k.attacker >= 0 && k.attacker == fights.opponent()) k.theirHits = std::max(int(std::lround(float(p.damageCount) / 6)), 1);
    if (seen && seen->weapon == WP_LIGHTNING && seen->eFlags & i32(EF_FIRING))
        k.theirShots = float(std::clamp(s.serverTime - fightAt_, 0, 50)) / 50;
    fightAt_ = s.serverTime;
    if (seen) {
        k.targetSeen = true;
        k.targetPos = seen->pos.trBase;
        k.targetVel = seen->pos.trDelta;
    }
    k.pos = p.origin;
    k.vel = p.velocity;
    if (k.hits > 0) {
        streakAt_ = s.serverTime;
        if (k.target >= 0 && !hitsAtArrival(p))
            for (auto& e : s.entities)
                if (e.eType == ET_PLAYER && e.clientNum == k.target) ents_[size_t(e.number)].hitAt = s.serverTime;
    }
    if (!fights.extra)
        fights.extra = [this](LgFight& f) {
            AimReport r = aim.report();
            aim.reset();
            if (f.shots < 15) return;
            lastAim = r;
            f.aimed = r.ok;
            f.behind = r.behind;
            f.high = r.high;
            f.answer = r.answer;
        };
    if (!fights.nameOf)
        fights.nameOf = [this](int c) { return c >= 0 && c < 64 ? clients_[size_t(c)].real : std::string(); };
    if (!fights.steamOf) fights.steamOf = [this](int c) { return c >= 0 && c < 64 ? clients_[size_t(c)].steam : u64(0); };
    fights.step(k, net.live && !net.ownServer && !(p.pm_flags & PMF_FOLLOW));
    findRival(s, k.attacker, k.taken > 0);
}

// ---- the room behind the menu ------------------------------------------------------------------------------------
void ClientGame::leaveGame() {
    snaps_.clear();
    cur_ = nxt_ = nullptr;
    haveState_ = false;
    baseTime_ = -1;
    psClient_ = -1;
    processed_ = processedOthers_ = -1;
    others_ = othersNext_ = nullptr;
    lateFor_ = -1;
    fx_.clear();
    beams_.clear();
    plums_.clear();
    obits_.clear();
    lines_.clear();
    input.cmds.clear();
    input.predict = false;
}

void ClientGame::loadBackdrop(const std::string& m) {
    if (mapLoaded_ && mapName == m) return;
    mapName = m;
    loadMap();
}

// Finds a spawn point with open floor in front of it: there the preview enemy has room to strafe.
void ClientGame::findCamera() {
    float best = -1;
    spots_.clear();
    skySeen_ = -1;
    Lexer lx(map_.entities);
    std::string k, v;
    std::map<std::string, std::string> e;
    const Vec3 mn{-15, -15, -24}, mx{15, 15, 32};
    while (lx.next(k)) {
        if (k == "{") { e.clear(); continue; }
        if (k != "}") {
            if (lx.next(v)) e[lower(k)] = v;
            continue;
        }
        const std::string& c = e["classname"];
        if (!c.starts_with("info_player") && !c.starts_with("team_ctf")) continue;
        Vec3 o;
        if (sscanf(e["origin"].c_str(), "%f %f %f", &o.x, &o.y, &o.z) != 3) continue;
        o.z += 9;
        for (int i = 0; i < 12; i++) {
            const float yaw = float(i) * 30;
            Vec3 f;
            angleVectors({0, yaw, 0}, &f, nullptr, nullptr);
            const Vec3 l{-f.y, f.x, 0};
            Trace t;
            map_.trace(t, o, o + f * 300, mn, mx, MASK_PLAYERSOLID);
            if (t.startsolid || t.fraction < 1) continue;
            Vec3 st = t.endpos;
            map_.trace(t, st, st - Vec3{0, 0, 90}, mn, mx, MASK_PLAYERSOLID);
            if (t.fraction >= 1) continue;
            st = t.endpos;
            if (std::fabs(st.z - o.z) > 40) continue;
            Trace a, b, d;
            map_.trace(a, st, st + l * 110, mn, mx, MASK_PLAYERSOLID);
            map_.trace(b, st, st - l * 110, mn, mx, MASK_PLAYERSOLID);
            map_.trace(d, st, st + f * 900, {}, {}, MASK_SHOT);
            Vec3 amb, dir, ld;
            r_.lightAt(st, amb, dir, ld);
            const float score = std::min(a.fraction, b.fraction) * 4 + d.fraction * 1.5f
                + std::min((dir.x + dir.y + dir.z) * 0.5f, 1.0f);
            spots_.push_back({o, st, yaw, score});
            if (score > best) {
                best = score;
                cam_ = spots_.back();
            }
        }
    }
    if (best < 0 && !map_.models.empty()) {
        cam_.eye = (map_.models[0].mins + map_.models[0].maxs) * 0.5f;
        cam_.stand = cam_.eye + Vec3{250, 0, 0};
        cam_.yaw = 0;
    }
    pvPos_ = pvVel_ = {};
    pv_ = CEnt{};
}

// For the settings of the sky: the same kind of place, but one that shows map and sky.
bool ClientGame::findSky() {
    if (skySeen_ < 0) {
        float best = -1;
        skySeen_ = 0;
        for (auto& s : spots_) {
            int seen = 0;
            for (int i = 0; i < 24; i++) {
                Vec3 f;
                angleVectors({-3 - 9 * float(i / 6), s.yaw - 35 + 14 * float(i % 6), 0}, &f, nullptr, nullptr);
                const Vec3 eye = s.eye + Vec3{0, 0, 26};
                Trace t;
                map_.trace(t, eye, eye + f * 16384, {}, {}, MASK_SHOT);
                seen += t.fraction < 1 && (t.surfaceFlags & SURF_SKY);
            }
            const float part = float(seen) / 24, score = std::min(part, 0.6f) * 12 + s.score;
            if (part > 0.12f && score > best) { best = score; skyCam_ = s; skySeen_ = part; }
        }
    }
    return skySeen_ > 0;
}

void ClientGame::renderBackdrop(double ms, Preview pv, float sx, float sy, double gameTime) {
    const bool inGame = gameTime >= 0;
    const double t = inGame ? gameTime : nsToMs(nowNs()), keepKill = killAt_, keepHit = hitTime_;
    const Client keep = clients_[63], keep2 = clients_[62];
    // the clock changes between menu and match
    if (pvFlip_ > t + 2000) pvFlip_ = 0;
    now_ = t;
    r_.beginFrame();
    if (pv == Preview::None && !inGame) { mixer(); audio_.frame({}, {}, -2); return; }   // the page covers everything
    if (!mapLoaded_) {
        r_.box(0, 0, float(r_.width()), float(r_.height()), {{20, 24, 32, 255}, {9, 11, 15, 255}, {}, 0, 0, false});
        return;
    }
    const bool sky = pv == Preview::Sky && findSky();
    if (pv == Preview::Sky && !sky && con_.find("r_sky")->i > SKY_COLOUR) {   // indoors: only the sky
        if (!inGame) { mixer(); audio_.frame({}, {}, -2); }
        View v;
        const float a = float(r_.width()) / float(r_.height()), wide = std::tan(deg2rad(52)), high = wide / a;
        v.fovX = 104;
        v.fovY = 2 * rad2deg(std::atan(high));
        v.timeMs = t;
        v.noWorld = v.skyOnly = true;
        // its best side in the middle of the window, and slowly a little to both sides
        v.axis = anglesToAxis({-15 - rad2deg(std::atan((sy - 0.5f) * 2 * high)),
            con_.find("r_skyTurn")->f + rad2deg(std::atan((sx - 0.5f) * 2 * wide)) + 9 * float(std::sin(t * 0.00016)), 0});
        r_.renderView(v);
        return;
    }
    previewing_ = true;
    cur_ = nxt_ = others_ = othersNext_ = nullptr;
    const float asp = float(r_.width()) / float(r_.height());
    if (pv == Preview::Fun || lastFun_) { if (pv != Preview::Fun) pv_ = CEnt{}; lastFun_ = pv == Preview::Fun; }
    const Spot& at = sky ? skyCam_ : cam_;
    const bool gunUp = pv == Preview::Beam || pv == Preview::Gun;
    view_.fovY = sky ? 66 : gunUp ? 74 : 46;
    view_.fovX = 2 * rad2deg(std::atan(std::tan(deg2rad(view_.fovY / 2)) * asp));
    view_.areamask = nullptr;
    view_.timeMs = t;
    const bool show = pv != Preview::None;
    if (!show) {
        sx = 0.5f;
        sy = 0.5f;
        view_.fovX = 92;
        view_.fovY = 2 * rad2deg(std::atan(std::tan(deg2rad(46)) / asp));
    }
    view_.origin = at.eye + Vec3{0, 0, 26};
    if (!inGame) { mixer(); audio_.frame(view_.origin, {}, -2); }
    Vec3 to = vecToAngles(at.stand + Vec3{0, 0, 2} - view_.origin);
    if (to.x > 180) to.x -= 360;
    if (sky) to.x -= 14;
    const float ax = rad2deg(std::atan((sx - 0.5f) * 2 * std::tan(deg2rad(view_.fovX) / 2))),
        ay = rad2deg(std::atan((sy - 0.5f) * 2 * std::tan(deg2rad(view_.fovY) / 2)));
    view_.axis = anglesToAxis({to.x - ay, to.y + ax + (show ? 0 : float(std::sin(t * 0.00013)) * 5), 0});
    if (pv == Preview::Fun) {
        const bool was = peeOn_;
        previewPee(at, t);
        peeOn_ = was;
    } else if (show) {
        // strafes like a player: 320 u/s ground speed with Quake's acceleration, reversing every quarter to half second
        const float dt = float(std::clamp(ms, 0.0, 50.0)) * 0.001f;
        Vec3 f;
        angleVectors({0, at.yaw, 0}, &f, nullptr, nullptr);
        const Vec3 side{-f.y, f.x, 0};
        if (t > pvFlip_ || (pvPos_.x > 17 && pvDir_ > 0) || (pvPos_.x < -17 && pvDir_ < 0)) {
            pvDir_ = -pvDir_;
            pvFlip_ = t + 230 + random(280);
        }
        pvVel_.x += std::clamp(float(pvDir_) * 320 - pvVel_.x, -3000 * dt, 3000 * dt);
        pvPos_.x += pvVel_.x * dt;
        auto& e = pv_.cur;
        e.eType = ET_PLAYER;
        e.number = e.clientNum = 63;
        e.weapon = WP_LIGHTNING;
        e.legsAnim = ANIM_RUN;
        e.torsoAnim = ANIM_STAND;
        e.angles2.y = pvDir_ > 0 ? 6.0f : 2.0f;
        pv_.valid = true;
        pv_.origin = at.stand + side * pvPos_.x;
        pv_.angles = {0, at.yaw + 180, 0};
        pv_.vel = side * pvVel_.x;
        const bool fight = pv == Preview::Fight;
        e.eFlags = fight ? i32(EF_FIRING) : 0;
        if (fight)   // his beam misses you by a little
            pv_.angles = vecToAngles(view_.origin + side * (30 + 14 * float(std::sin(t * 0.0021))) - Vec3{0, 0, 34}
                - pv_.origin);
        clients_[63] = Client{};
        pv_.cur.solid = 0;
        addPlayer(pv_, 63, t, false);
        if (con_.find("cg_enemyHitFlash")->f > 0 && std::fmod(t, 700.0) < 20) pv_.hitAt = t;
        bool fromGun = false;
        if (gunUp && con_.find("cg_drawGun")->i) {   // yours, firing as fast as it does in a match
            const int w = std::clamp(previewGun, 1, WP_COUNT - 1);
            static const int each[WP_COUNT] = {0, 400, 100, 1000, 800, 800, 50, 1500, 100, 200, 400, 1000, 800, 50, 75};
            const double since = std::fmod(t, double(each[w]));
            RefEntity h;
            h.model = handModels_[w];
            h.origin = view_.origin;
            h.axis = anglesToAxis({to.x, to.y, 0});
            h.origin += h.axis.u * 2.8f;   // the window ends higher than the screen
            h.frame = h.oldframe = std::clamp(int(since / 66) + 1, 0, 6);
            if (each[w] > 400 && since > 500) h.frame = h.oldframe = 0;
            gunInHand(h, w, h.axis, view_.origin, crosshairWheel(con_.find("color1")->i), w == WP_LIGHTNING || w == WP_GAUNTLET || since < 25, t);
            fromGun = w == WP_LIGHTNING && muzzleAt_ == t && con_.find("cg_beamStart")->i == 0;
        }
        if (pv == Preview::Beam || fight) {
            if (length(pvAim_ - pv_.origin) > 300) pvAim_ = pv_.origin;
            pvAim_ += (pv_.origin - pvAim_) * (1 - std::exp(-dt / 0.055f));
            Vec3 d = normalize(pvAim_ + Vec3{0, 0, 6} - view_.origin);
            Axis ax2 = anglesToAxis(vecToAngles(d));
            lightning(-1, fromGun ? muzzle_ : view_.origin + ax2.f * 60 - ax2.l * 13 - ax2.u * 20, d, t);
        }
    }
    addFx(t);
    r_.renderView(view_);
    if (pv == Preview::Beam || pv == Preview::Fight) {
        float x, y, d;
        CrosshairState s;
        s.t = t;
        s.lit = std::fmod(t, 900.0) < 450;
        if (s.lit) s.hitAt = t - std::fmod(t, 50.0);   // as often as a beam hits
        s.live = pv == Preview::Fight;
        if (project(pvAim_ + Vec3{0, 0, 6}, x, y, d))
            drawCrosshairAt(r_, crosshairFromSettings(con_), s, x, y);
    }
    if (inGame) {
        clients_[63] = keep;
        clients_[62] = keep2;
        killAt_ = keepKill;
        hitTime_ = keepHit;
        previewing_ = false;
    }
}
