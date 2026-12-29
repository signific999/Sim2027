#include "Capture.h"
#include "src/xr/xr.h"
void dump(GPU &g, Resource target, string name, ostream *strip, bool full)
{
    auto d = target->GetDesc();
    UINT64 bytes;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp;
    g.dev->GetCopyableFootprints(&d, 0, 1, 0, &fp, nullptr, nullptr, &bytes);
    auto buf = g.buffer(bytes, true);
    D3D12_TEXTURE_COPY_LOCATION to = {buf.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
    to.PlacedFootprint = fp;
    D3D12_TEXTURE_COPY_LOCATION from = {target.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    g.begin();
    auto state=target.Get()==g.depth.Get()?D3D12_RESOURCE_STATE_DEPTH_WRITE:D3D12_RESOURCE_STATE_COMMON;
    g.barrier(target.Get(), state, D3D12_RESOURCE_STATE_COPY_SOURCE);
    g.list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
    g.barrier(target.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, state);
    g.finish();
    char *p;
    DX(buf->Map(0, nullptr, (void **)&p));
    if (strip)
    {
        for (UINT i = full ? 0 : d.Height / 2 - 8; i < (full ? d.Height : d.Height / 2 + 8); ++i)
            strip->write(p + fp.Footprint.RowPitch * i, d.Width * 4);
    }
    else
    {
        ofstream out(name, ios::binary);
        for (UINT i = 0; i < d.Height; i++)
            out.write(p + fp.Footprint.RowPitch * i, d.Width * 4);
    }
    buf->Unmap(0, nullptr);
}
// Check a half-lit disc and its atmospheric rim independently of today's date.
void checkPlanetNight(GPU &g, Resource target, World &w)
{
    Camera c;
    c.planet = w.body;
    c.lat = -32.14689;
    c.lon = 85.70663;
    c.alt = 5581641. * bodyRadius(w.body) / bodyRadius(Body::Mars);
    c.pitch = -90 * rad;
    c.yaw = 0;
    c.hour = 24 * (Astronomy_MakeTime(2026, 12, 24, 14, 18, 0).ut - Astronomy_MakeTime(2026, 6, 21, 0, 0, 0).ut);
    g.beginObjects();
    auto frame = c.frame(w, 16.f / 9, 0);
    string name = string("build/") + bodyNames[int(w.body)];
    g.render(target.Get(), frame);
    dump(g, target, name + "-orbit.rgba");
    frame.sun = {1, 0, 0, frame.sun.w};
    g.render(target.Get(), frame);
    dump(g, target, name + "-phase.rgba");
    ostringstream strip;
    dump(g, target, "", &strip);
    auto pixels = strip.str();
    auto red = [&](int first, int last) {
        vector<int> samples;
        for (int row = 0; row < 16; ++row)
            for (int x = first; x < last; ++x)
                samples.push_back((unsigned char)pixels[4 * (1280 * row + x)]);
        sort(samples.begin(), samples.end());
        return samples[samples.size()/2]; // Ignore isolated stars.
    };
    // At 1280 x 720 the analytic limb is 238 pixels from center.
    int night = red(450, 550), day = red(740, 840), darkRim = red(397, 401), litRim = red(879, 883);
    cout << name << " night/day " << night << "/" << day << " rim " << darkRim << "/" << litRim << endl;
    if (night > 2 || day < 20 || darkRim > 2 || (w.body == Body::Mars && litRim < 8))
        throw runtime_error("Incorrect planetary night lighting");
}
// Same low sun and view with and without casters. Compare lit and occluded pixels
// in display space so the test includes the terrain, building and output shaders.
void checkPlanetShadows(GPU &g, Resource target, World &w, Camera c)
{
    auto f = c.frame(w, 16.f / 9, 0);
    f.sun = {.96f, .16f, sqrtf(1.f - .96f*.96f - .16f*.16f), f.sun.w};
    auto capture = [&]() {
        g.render(target.Get(), f);
        ostringstream pixels;
        dump(g, target, "", &pixels);
        return pixels.str();
    };
    g.shadowsEnabled = false;
    auto open = capture();
    g.shadowsEnabled = true;
    auto shaded = capture();
    dump(g, target, string("build/") + bodyNames[int(w.body)] + "-shadows.rgba");
    vector<double> ratios;
    for (size_t i = 0; i < open.size(); i += 4)
    {
        int a = (unsigned char)open[i], b = (unsigned char)shaded[i];
        if (a > 40 && b < a - 3)
            ratios.push_back(double(b) / a);
    }
    if (ratios.size() < 100)
        throw runtime_error("Missing base shadows");
    sort(ratios.begin(), ratios.end());
    // Use the lower quintile to exclude most partially filtered shadow edges.
    double ratio = ratios[ratios.size()/5];
    if (w.body == Body::Moon ? ratio >= .30 : (ratio <= .30 || ratio >= .65))
        throw runtime_error("Unexpected planetary shadow contrast");
    cout << "Low sun shadow brightness fraction " << ratio << endl;
}

// A millimeter across a grid boundary must not translate the soil by a whole cell.
void checkPlanetSoil(GPU &g, Resource target, World &w, Camera c)
{
    c.yaw = 0;
    c.pitch = -90 * rad;
    c.clearance = 6;
    c.lon = round(w.siteLon() * 16384) / 16384;
    c.lat = round(w.siteLat() * 16384) / 16384;
    c.alt = w.ground(c.lon, c.lat) + c.clearance;
    auto strip = [&](double meters) {
        Camera probe = c;
        probe.translate(meters, meters);
        g.render(target.Get(), probe.frame(w, 16.f / 9, 0));
        ostringstream pixels;
        dump(g, target, "", &pixels);
        return pixels.str();
    };
    auto before = strip(-.0005), after = strip(.0005);
    double difference = 0;
    for (size_t i = 0; i < before.size(); ++i)
        difference += abs(int((unsigned char)before[i]) - int((unsigned char)after[i]));
    difference /= before.size();
    cout << "Soil boundary mean byte difference " << difference << endl;
    if (difference > 1)
        throw runtime_error("Planet soil moved at grid boundary");
}
// At 2.1 m clearance a horizontal pixel spans about 7.23 mm.
// Capture a time series of scanlines across painted runway markings.
void runwaySweep(GPU &g, World &w)
{
    D3D12_RESOURCE_DESC d = {
        D3D12_RESOURCE_DIMENSION_TEXTURE2D,     0, 640, 360, 1, 1, g.format, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN,
        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    auto target = g.make(d, D3D12_RESOURCE_STATE_COMMON);
    for (int x : {233, 3389, 5215, 3435, -3435, 9001})
    {
        Camera c;
        bool north = x < 0;
        c.yaw = north ? -90 * rad : 0;
        c.pitch = -90 * rad;
        c.lon = -111.999 + x * .116 / 16384;
        c.lat = 40.811 - 3760 * .060 / 11264;
        if (x == 9001)
        {
            c.enter(placeIndex("kslch11"), w, 19.5);
            c.yaw = 0;
            c.pitch = -90 * rad;
        }
        if (abs(x) == 3435)
        {
            c.lon = -111.97468;
            c.lat = 40.788;
        }
        c.alt = w.ground(c.lon, c.lat) + 2.1;
        ofstream out("build/runway" + to_string(x) + ".rgba", ios::binary);
        for (int i = 0; i < 161; i++)
        {
            Frame frame = c.frame(w, 16.f / 9, 0);
            g.render(target.Get(), frame);
            dump(g, target, "", &out);
            c.translate(north ? 0 : .0072, north ? .0072 : 0);
        }
    }
}
void benchmark(GPU &g, World &w)
{
    D3D12_RESOURCE_DESC d = {
        D3D12_RESOURCE_DIMENSION_TEXTURE2D,     0, 2560, 1440, 1, 1, g.format, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN,
        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    auto target = g.make(d, D3D12_RESOURCE_STATE_COMMON);
    ofstream csv(g.trace ? g.trace->dir/"gpu.csv" : filesystem::path("build/gpu.csv"));
    csv << "case,frame,gpu_ms\n";
    vector<string> cases{"valley", "ground", "runway", "orbit", "pole", "seam", "transition", "airport", "sunset",
                        "terminator", "alps"};
    if(g.trace)cases.insert(cases.begin()+1,"valley_clear");
    const int cloudQuality=g.clouds;
    for(const string &name:cases)
    {
        g.clouds=name=="valley_clear"?0:cloudQuality;
        Camera c;
        if (name == "terminator")
        {
            c.lat = -51.95957;
            c.lon = 132.47311;
            c.alt = 6851661;
            c.pitch = -1.570796;
            c.yaw = 3.14159265 - .084;
            c.hour = 24 * (Astronomy_MakeTime(2026, 12, 22, 11, 3, 0).ut - Astronomy_MakeTime(2026, 6, 21, 0, 0, 0).ut);
        }
        if (name == "alps")
        {
            c.lat = 46.54451;
            c.lon = 7.93073;
            c.alt = 9905;
            c.pitch = -.4;
            c.yaw = 140 * 3.14159265 / 180 - .084;
            c.hour = 24 * (Astronomy_MakeTime(2026, 12, 22, 10, 0, 0).ut - Astronomy_MakeTime(2026, 6, 21, 0, 0, 0).ut);
            w.patch = Patch::load(int((c.lon + 180) * 240), int((90 - c.lat) * 240));
            w.upload(g);
        }
        if (name == "transition")
        {
            c.lat = 40.61;
            c.lon = -112.1;
            c.alt = 165000;
            c.yaw = -.084;
            c.pitch = -1.57079;
        }
        if (name == "airport")
        {
            c.alt = 2450;
            c.pitch = -1.4;
        }
        if (name == "sunset")
        {
            c.yaw = 5.0;
            c.hour = 26.8;
        }
        if (name == "runway")
        {
            c.lon = -111.97468;
            c.lat = 40.788;
            c.alt = w.ground(c.lon, c.lat) + 2.1;
            c.pitch = -.42;
            c.yaw = 0;
        }
        if (name == "ground")
        {
            c.alt = 1290;
            c.pitch = -.02;
        }
        if (name == "orbit")
        {
            c.alt = 15000000;
            c.pitch = -1.570796;
        }
        if (name == "pole")
        {
            c.lat = 89.98;
            c.alt = 600000;
            c.pitch = -1;
        }
        if (name == "seam")
        {
            c.lon = 179.99;
            c.alt = 600000;
            c.pitch = -1;
        }
        vector<double> samples;
        // Let clocks and lazy allocations settle before measuring the first view.
        for (int i = (g.trace && name=="valley") ? -120 : 0; i < 210; i++)
        {
            if(i>=0)c.yaw += .0004;
            if(g.trace)g.trace->begin(simperf::Clock::now(),name.c_str(),i>=10);
            auto frame=c.frame(w,16.f/9,0);
            if(g.trace)g.trace->streamEnd=g.trace->updateEnd=simperf::Clock::now();
            double ms = g.render(target.Get(),frame);
            if(g.trace)g.trace->end();
            if (i >= 10)
            {
                samples.push_back(ms);
                csv << name << ',' << i << ',' << ms << '\n';
            }
        }
        sort(samples.begin(), samples.end());
        cout << name << " median " << samples[100] << " p99 " << samples[197] << " max " << samples.back() << " ms"
             << endl;
        if(g.trace)g.trace->sample(name.c_str());
        else dump(g, target, "build/" + name + ".rgba");
    }
}
void stereoBenchmark(GPU &g, World &world)
{
    // Synthetic views exercise the same transform and shaders without a compositor.
    D3D12_RESOURCE_DESC d = {
        D3D12_RESOURCE_DIMENSION_TEXTURE2D,     0, 2160, 2160, 1, 1, g.format, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN,
        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    auto image = g.make(d, D3D12_RESOURCE_STATE_COMMON);
    Camera c;
    c.alt = 1320;
    vector<double> pairs;
    ofstream trace("build/stereo.csv");
    trace << "frame,left_ms,right_ms,pair_ms\n";
    for (int j = 0; j < 510; j++)
    {
        double times[2];
        Frame base = c.frame(world, 1, j / 90.f, true);
        for (int i = 0; i < 2; i++)
        {
            XrView v{XR_TYPE_VIEW};
            float yaw = .18f * sin(.018f * j);
            v.pose.orientation = {0, sin(yaw), 0, cos(yaw)};
            float offset = i ? .032f : -.032f;
            v.pose.position = {offset * cos(2 * yaw), 0, -offset * sin(2 * yaw)};
            v.fov = {i ? -.74f : -.86f, i ? .86f : .74f, .8f, -.8f};
            auto frame = XR::eyeFrame(base, v);
            times[i] = g.render(image.Get(), frame);
            if (j == 509)
                dump(g, image, i ? "build/right.rgba" : "build/left.rgba");
        }
        if (j >= 10)
        {
            pairs.push_back(times[0] + times[1]);
            trace << j << ',' << times[0] << ',' << times[1] << ',' << pairs.back() << '\n';
        }
    }
    sort(pairs.begin(), pairs.end());
    cout << "Synthetic stereo pair GPU times (ms), median " << pairs[250] << ", p99 " << pairs[494] << ", max "
         << pairs.back() << endl;
}
// Repeatable sub-grid camera movements for comparing terrain stability.
void terrainSweep(GPU &g, World &w)
{
    D3D12_RESOURCE_DESC d = {
        D3D12_RESOURCE_DIMENSION_TEXTURE2D,     0, 1280, 720, 1, 1, g.format, {1, 0}, D3D12_TEXTURE_LAYOUT_UNKNOWN,
        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET};
    auto target = g.make(d, D3D12_RESOURCE_STATE_COMMON);
    filesystem::create_directories("build/sweep");
    for (string scene : {"north", "dateLine", "belowOrbit", "aboveOrbit"})
    {
        Camera c;
        c.alt = scene == "aboveOrbit" ? 90001 : 89999;
        c.pitch = -1.55;
        if (scene == "north")
            c.lat = 89.98;
        if (scene == "dateLine")
            c.lon = 179.99;
        g.render(target.Get(), c.frame(w, 16.f / 9, 0));
        dump(g, target, "build/sweep/" + scene + ".rgba");
    }
    for (string route : {"climb", "strafe", "taxi"})
    {
        Camera c;
        c.pitch = route == "taxi" ? -.68 : 0;
        for (int i = 0; i < 49; ++i)
        {
            if (route == "climb")
                c.alt = 1550 + 5 * i;
            if (route == "strafe")
            {
                c.alt = 2400;
                c.translate(0, 4);
            }
            if (route == "taxi")
            {
                c.translate(.23, 0);
                c.alt = w.ground(c.lon, c.lat) + 2.1;
            }
            g.render(target.Get(), c.frame(w, 16.f / 9, 0));
            dump(g, target, "build/sweep/" + route + to_string(i) + ".rgba");
        }
    }
}
