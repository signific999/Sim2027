// Repeatable paint review at fixed flight time. Use the simulator's actual material and livery paths.
auto target = gpu.make({D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, 1920, 1080, 1, 1, gpu.format, {1, 0},
                        D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET},
                       D3D12_RESOURCE_STATE_COMMON);
filesystem::create_directories("build/fighter-paint");
auto paintReview = [&](string aircraft, string livery = "") {
    Camera entry;
    entry.enter(placeIndex("slc"), world, 0);
    fleet::Session jet(aircraft, entry, world, "", false, livery);
    jet.rig->cockpit = false;
    jet.u.throttle = jet.lever;
    for (int i = 0; i < 60; ++i)
        jet.advance(1. / 60, world);
    string label = aircraft + (livery.empty() ? "" : "-" + livery);
    auto capturePaint = [&](string view, double orbit, double elevation, double zoom, double focal) {
        jet.orbit = orbit;
        jet.elevation = elevation;
        jet.zoom = zoom;
        jet.draw(camera, gpu, world, false);
        camera.viewZoom = focal;
        gpu.render(target.Get(), camera.frame(world, 16.f / 9, 2));
        dump(gpu, target, "build/fighter-paint/" + label + "-" + view + ".rgba");
    };
    capturePaint("overview", 2.15, .42, .85, 1.34);
    capturePaint("top", -.35, 1.52, .72, 1.3);
    capturePaint("detail", 1.45, .18, .65, 3.6);
};
paintReview("F16");
paintReview("F15D");
paintReview("F14B", "checkmates");
paintReview("F14B", "redrippers");
paintReview("F14B", "swordmen");
return 0;
