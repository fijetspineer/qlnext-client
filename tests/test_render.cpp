// Renders a map offscreen and writes a PNG, then measures frame cost.
//   test_render [map] [out.png] [x y z pitch yaw] [quality]
#include "render/renderer.h"

int main(int argc, char** argv) {
    std::string mapName = argc > 1 ? argv[1] : "campgrounds", out = argc > 2 ? argv[2] : "";
    Vfs fs;
    fs.mountDir(findQuakeLive() + "/baseq3");
    MaterialLib lib;
    lib.loadScripts(fs);
    Renderer r;
    if (argc > 8) {
        int q = atoi(argv[8]);
        r.set.textureQuality = std::min(q, 2);
        if (q == 9) {
            r.set.textureQuality = 0;
            r.set.picmip = 10;
            r.set.vertexLight = true;
        }
    }
    i64 t = nowNs();
    if (!r.init(nullptr, 2560, 1440, &fs, &lib)) { puts("FAIL no Direct3D 11 device"); return 1; }
    logf("%s: device and font ready in %.0f ms", r.adapterName.c_str(), nsToMs(nowNs() - t));
    Map m;
    t = nowNs();
    if (!m.load(fs, "maps/" + mapName + ".bsp")) { logf("FAIL %s", m.error.c_str()); return 1; }
    i64 t2 = nowNs();
    r.loadMap(&m);
    logf("map parsed in %.0f ms, textures rebuilt and uploaded in %.0f ms", nsToMs(t2 - t), nsToMs(nowNs() - t2));
    View v;
    Vec3 ang;
    Lexer lx(m.entities);
    std::string k, val, cls, org, an;
    while (lx.next(k)) {
        if (k == "{") {
            cls.clear();
            org.clear();
            an = "0";
        } else if (k == "}") {
            if (cls == "info_player_deathmatch") {
                sscanf(org.c_str(), "%f %f %f", &v.origin.x, &v.origin.y, &v.origin.z);
                v.origin.z += 35;
                ang.y = float(atof(an.c_str()));
                break;
            }
        } else {
            lx.next(val);
            if (k == "classname")
                cls = val;
            else if (k == "origin")
                org = val;
            else if (k == "angle")
                an = val;
        }
    }
    if (argc > 7) {
        v.origin = {float(atof(argv[3])), float(atof(argv[4])), float(atof(argv[5]))};
        ang = {float(atof(argv[6])), float(atof(argv[7])), 0};
    }
    v.axis = anglesToAxis(ang);
    v.fovX = 106;
    v.fovY = 2 * rad2deg(std::atan(std::tan(deg2rad(53)) * 9 / 16));
    v.timeMs = 5000;
    auto frame = [&] {
        r.beginFrame();
        r.renderView(v);
        r.text(40, 30, 48, "^1ql^7next ^3" + mapName, {});
        r.endFrame();
    };
    frame();
    if (!out.empty()) logf("%s wrote %s", r.capture(out) ? "ok  " : "FAIL", out.c_str());
    double cpu = 0, gpu = 0;
    const int N = 600;
    for (int i = 0; i < N; i++) {
        v.timeMs += 1;
        frame();
        cpu += r.stats.cpuMs;
        gpu += r.stats.gpuMs;
    }
    logf("ok   %d draws, %d triangles, CPU %.3f ms, GPU %.3f ms per frame at 2560x1440 %dxMSAA", r.stats.draws,
        r.stats.triangles, cpu / N, gpu / N, r.set.msaa);
    return 0;
}
