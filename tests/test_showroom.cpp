// Draws the scene behind the menu into a picture, to work on its light: test_showroom out.png 1600x900 key=value...
// With skins=bright,sport every model of the game in each of them on one sheet, to see that nothing is missing.
#include "render/renderer.h"
#include "core/fs.h"
#include "ui/logo.h"
#include <map>

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    int W = 1600, H = 900;
    sscanf(argv[2], "%dx%d", &W, &H);
    std::map<std::string, std::string> a;
    for (int i = 3; i < argc; i++) if (std::string s = argv[i]; s.find('=') != s.npos) a[s.substr(0, s.find('='))] = s.substr(s.find('=') + 1);
    auto str = [&](const char* k, const char* d) { return a.count(k) ? a[k] : std::string(d); };
    auto num = [&](const char* k, float d) { return a.count(k) ? float(atof(a[k].c_str())) : d; };
    auto vec = [&](const char* k, Vec3 d) { if (a.count(k)) sscanf(a[k].c_str(), "%f,%f,%f", &d.x, &d.y, &d.z); return d; };
    if (a.count("icon")) {   // the icon of the program, and a picture of it
        const Image im = drawIcon(256);
        if (!saveIcon(a["icon"])) return 1;
        return savePng(argv[1], im.w, im.h, im.rgba.data(), true) ? 0 : 1;
    }
    Vfs fs;
    fs.mountGame(findQuakeLive());
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    if (!r.init(nullptr, W, H, &fs, &lib)) return 1;
    const std::string who = str("who", "sarge"), dir = "models/players/" + who + "/", skin = str("skin", "default");
    struct { int first = 0, num = 1, loop = 1; float fps = 15; } anim[40];
    {
        const std::string t = fs.readText(dir + "animation.cfg");
        int n = 0;
        for (size_t i = 0; i < t.size() && n < 31;) {
            size_t e = t.find('\n', i);
            if (e == t.npos) e = t.size();
            const std::string l = t.substr(i, e - i);
            i = e + 1;
            auto& q = anim[n];
            if (sscanf(l.c_str(), "%d %d %d %f", &q.first, &q.num, &q.loop, &q.fps) == 4) n++;
        }
    }
    const int shift = anim[13].first - anim[6].first;
    const double ms = num("ms", 1200);
    auto pose = [&](Scene::Piece& p, int k, bool legs) {
        const auto& q = anim[k];
        const double f = ms * 0.001 * double(q.fps);
        const int n = std::max(q.num, 1), x = int(f) % n, base = q.first - (legs ? shift : 0);
        p.old = base + x;
        p.frame = base + (x + 1) % n;
        p.back = 1 - float(f - std::floor(f));
    };
    Scene s;
    s.picture = str("map", "bloodrun");
    s.blur = num("blur", 0.35f);
    s.light = num("light", 0.55f);
    s.colour = num("colour", 0.9f);
    s.zoom = num("zoom", 1.1f);
    s.legs = {dir + "lower.md3", dir + "lower_" + skin + ".skin"};
    s.torso = {dir + "upper.md3", dir + "upper_" + skin + ".skin"};
    s.head = {dir + "head.md3", dir + "head_" + skin + ".skin"};
    s.gun = {str("gun", "models/weapons2/lightning/lightning.md3"), ""};
    pose(s.legs, int(num("legs", 22)), true);
    pose(s.torso, int(num("torso", 11)), false);
    const float yaw = num("yaw", 205);
    s.legs.turn = anglesToAxis({0, yaw + num("hips", 20), 0});
    s.torso.turn = anglesToAxis({num("pitch", 0), -num("hips", 20) + num("twist", 0), 0});
    s.head.turn = anglesToAxis(vec("face", {0, 0, 0}));
    s.round = num("round", 1);
    s.eye = vec("eye", {-150, 0, 14});
    s.look = anglesToAxis(vec("look", {0, 0, 0}));
    s.fov = num("fov", 22);
    s.shiftX = num("sx", 0.4f);
    s.shiftY = num("sy", 0);
    s.key = {vec("key", {-0.6f, 0.75f, 0.7f}), vec("keyc", {2.2f, 1.9f, 1.6f}) * num("keyk", 1), num("soft", 0.25f)};
    s.back[0] = {vec("warm", {0.7f, 0.7f, 0.35f}), vec("warmc", {6, 2.6f, 1.1f}) * num("warmk", 1)};
    s.back[1] = {vec("cold", {0.75f, -0.65f, 0.45f}), vec("coldc", {2.2f, 4.2f, 8}) * num("coldk", 1)};
    s.gunLight = vec("glow", {1.2f, 2.0f, 4.0f}) * num("glowk", 1);
    s.gunReach = num("reach", 60);
    s.sky = vec("sky", {0.10f, 0.12f, 0.15f});
    s.ground = vec("ground", {0.05f, 0.04f, 0.035f});
    s.tone = vec("tone", {0.010f, 0.016f, 0.024f});
    s.toneK = num("tonek", 0.6f);
    s.haze = vec("haze", {0.9f, 0.55f, 0.35f});
    s.hazeK = num("hazek", 0.10f);
    s.sunX = num("sunx", 0.72f);
    s.sunY = num("suny", 0.40f);
    s.sunSize = num("suns", 0.42f);
    s.dust = num("dust", 0.6f);
    s.edges = num("edges", 0.55f);
    s.grain = num("grain", 0.018f);
    s.bloom = num("bloom", 0.12f);
    s.exposure = num("exp", 1);
    s.veilFrom = num("v0", 0.05f);
    s.veilTo = num("v1", 0.6f);
    s.veil = num("veil", 0.75f);
    s.veilLow = num("vlow", 0.3f);
    s.ms = ms;
    for (int i = 0; i < int(num("bolts", 0)); i++) s.bolts.push_back({{0, 0, 0}, {14.0f + float(i) * 3, float(i % 3 - 1) * 5, float(i % 2) * 5 - 2}, num("wide", 1.1f), 0.22f, {0.5f, 0.8f, 1.6f}, u32(i + 1 + int(num("seed", 0)))});
    s.dye = vec("dye", {0.2f, 1, 0.2f});
    if (num("hall", 0) > 0) {
        auto& h = s.hall;
        h.on = true;
        h.at = vec("gate", h.at);
        h.turn = num("turn", h.turn);
        h.half = num("half", h.half);
        h.open = num("open", h.open);
        h.glow = num("airglow", h.glow);
        h.mist = num("mist", h.mist);
        h.thick = num("thick", h.thick);
        h.rays = num("rays", h.rays);
        h.enter = num("enter", 0);
        h.line = vec("line", h.line) * num("linek", 1);
        h.light = vec("through", h.light) * num("throughk", 1);
        h.air = vec("air", h.air);
        s.at = vec("at", {0, 0, 0});
    }
    if (a.count("skins")) {
        std::vector<std::string> models, skins;
        for (auto& f : fs.list("models/players/", "/lower.md3")) models.push_back(f.substr(15, f.size() - 15 - 10));
        std::sort(models.begin(), models.end());
        for (size_t i = 0; i <= a["skins"].size();) {
            size_t e = a["skins"].find(',', i);
            if (e == std::string::npos) e = a["skins"].size();
            skins.push_back(a["skins"].substr(i, e - i));
            i = e + 1;
        }
        const int cols = 13, rows = int((models.size() + size_t(cols) - 1) / size_t(cols)) * int(skins.size());
        Image all;
        all.w = cols * W;
        all.h = rows * H;
        all.rgba.assign(size_t(all.w) * size_t(all.h) * 4, 255);
        for (i64 end = nowNs() + 400000000LL; !r.pictureReady(s.picture) && nowNs() < end;) sleepUntilNs(nowNs() + 5000000);
        int slow = 0;
        for (size_t k = 0; k < skins.size(); k++)
            for (size_t i = 0; i < models.size(); i++) {
                const std::string d = "models/players/" + models[i] + "/";
                auto wear = [&](Scene::Piece& p, const char* n) {
                    p.model = d + n + ".md3";
                    p.skin = d + n + "_" + skins[k] + ".skin";
                    if (!fs.exists(p.skin)) p.skin = d + n + "_default.skin";
                };
                wear(s.legs, "lower");
                wear(s.torso, "upper");
                wear(s.head, "head");
                for (int n = 0; n < 600 && !r.figureReady(s); n++) sleepUntilNs(nowNs() + 2000000);
                slow += !r.figureReady(s);
                for (int n = 0; n < 2; n++) { r.beginFrame(); r.renderScene(s); r.endFrame(); }
                const std::string t = std::string(argv[1]) + ".cell.png";
                r.capture(t);
                Image im;
                Bytes b;
                if (FILE* f = fopen(t.c_str(), "rb")) { fseek(f, 0, SEEK_END); b.resize(size_t(ftell(f))); rewind(f); b.resize(fread(b.data(), 1, b.size(), f)); fclose(f); }
                if (!decodeImage(b, "cell.png", im)) continue;
                const int cx = int(i % size_t(cols)) * W, cy = (int(k) * rows / int(skins.size()) + int(i / size_t(cols))) * H;
                for (int y = 0; y < std::min(im.h, H); y++) memcpy(&all.rgba[(size_t(cy + y) * size_t(all.w) + size_t(cx)) * 4], &im.rgba[size_t(y) * size_t(im.w) * 4], size_t(im.w) * 4);
                remove(t.c_str());
            }
        printf("%d models, %d of them never got ready\n", int(models.size() * skins.size()), slow);
        return savePng(argv[1], all.w, all.h, all.rgba.data()) ? 0 : 1;
    }
    r.pictureReady(s.picture);
    for (i64 end = nowNs() + 400000000LL; !r.pictureReady(s.picture) && nowNs() < end;) sleepUntilNs(nowNs() + 5000000);
    for (int i = 0; i < 400 && !r.figureReady(s); i++) {
        const i64 a = nowNs();
        r.figureReady(s);
        if (const double ms1 = nsToMs(nowNs() - a); ms1 > 0.5) printf("asking took %.1f ms\n", ms1);
        sleepUntilNs(nowNs() + 2000000);
    }
    for (int i = 0; i < 6; i++) {
        const i64 a = nowNs();
        r.beginFrame();
        r.renderScene(s);
        r.endFrame();
        printf("frame %d: %.1f ms\n", i, nsToMs(nowNs() - a));
    }
    if (const int n = int(num("speed", 0)); n > 0) {   // what a picture costs the card: many of them, until the last one is there
        r.capture(argv[1]);
        const i64 a = nowNs();
        for (int i = 0; i < n; i++) { r.beginFrame(); r.renderScene(s); r.endFrame(); }
        r.capture(argv[1]);
        printf("%.2f ms for each of %d pictures\n", nsToMs(nowNs() - a) / n, n);
        return 0;
    }
    return r.capture(argv[1]) ? 0 : 1;
}
