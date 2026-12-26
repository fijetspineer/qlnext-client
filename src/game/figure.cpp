// Somebody for the scene behind the menu: a model of the game, standing the way a photographer would ask for it.
#include "game/cgame.h"

void ClientGame::pose(Scene& s, const std::string& who, int weapon, double t, bool aims, float yaw, Vec2 look) {
    std::string model = lower(who), skin = "default";
    if (const size_t c = model.find('/'); c != model.npos) { skin = model.substr(c + 1); model.resize(c); }
    const PlayerModel* m = &playerModel(model, "", skin);
    if (!m->ok) { model = "sarge"; skin = "default"; m = &playerModel(model, "", skin); }
    s.legs = s.torso = s.head = s.gun = {};
    if (!m->ok) return;
    const std::string dir = "models/players/" + model + "/";
    auto part = [&](Scene::Piece& p, const char* name, int anim, float slow) {
        p.model = dir + name + ".md3";
        p.skin = dir + name + "_" + skin + ".skin";
        if (!fs_.exists(p.skin)) p.skin = dir + name + "_default.skin";
        if (anim < 0) return;
        const Anim& a = m->anims[size_t(anim)];
        const double f = t / (double(a.ms) * double(slow));
        p.old = a.first + int(i64(f) % a.num);
        p.frame = a.first + int((i64(f) + 1) % a.num);
        p.back = 1 - float(f - std::floor(f));
    };
    enum { STAND = 11, STAND2 = 12, IDLE = 22 };   // see cgame.cpp
    const float breath = float(std::sin(t * 0.0011)), lean = float(std::sin(t * 0.00047 + 1));
    part(s.legs, "lower", IDLE, 1.15f);
    part(s.torso, "upper", aims ? STAND : STAND2, 1);
    part(s.head, "head", -1, 1);
    const float hips = aims ? -15.0f : -8.0f;
    s.legs.turn = anglesToAxis({0, yaw + hips, 0});
    // looking to the side starts in the shoulders, the head does the rest as far as a neck goes
    const Vec2 chest{std::clamp(look.x * 0.4f, -22.0f, 22.0f), std::clamp(look.y * 0.2f, -5.0f, 6.0f)};
    const Vec2 neck{std::clamp(look.x - chest.x, -40.0f, 40.0f), std::clamp(look.y - chest.y, -18.0f, 22.0f)};
    s.torso.turn = anglesToAxis({breath * 0.8f + (aims ? 1.5f : 0.0f) + chest.y, -hips + lean * 0.7f + chest.x, 0});
    s.head.turn = anglesToAxis({neck.y - breath * 0.5f, neck.x - lean * 0.7f, 0});
    if (weapon > 0 && weapon < WP_COUNT) s.gun.model = weaponPath(weapon);
    s.size = m->bbScale;
    s.at = {0, 0, (m->bbScale - 1) * 24};
    s.round = model == "orbb" ? 0.6f : 1.0f;
    // Everybody sees bright skins in the colours of their own settings. Here they get your rail colour.
    const Color c = crosshairWheel(con_.find("color1")->i);
    s.dye = Vec3{float(c.r), float(c.g), float(c.b)} * (1 / 255.0f);
}

std::string ClientGame::weaponPath(int w) {
    for (int i = 0; i < kNumItems; i++)
        if (kItems[i].type == 1 && kItems[i].tag == w && *kItems[i].model) return kItems[i].model;
    return "";
}
