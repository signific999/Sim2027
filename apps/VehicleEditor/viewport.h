#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include "document.h"
#include "src/rendering/vehicles/vehicle_viewport.h"
namespace studio
{
namespace gd = Gdiplus;
using P = gd::PointF;
using Color = gd::Color;
const DWORD palette[] = {0x5fbfff, 0x64efbf, 0x45d3ef, 0xff9560, 0xffda68, 0xcf92ff, 0xf9779c};
const DWORD rgb[] = {0xff6669, 0x7bed8c, 0x6faaff};
struct Viewport : fleet::VehicleViewport
{
    int mode = Components, selectedNode = -1;
    int levelIndex=-1,siteIndex=-1;
    unique_ptr<Document> guest;
    bool unsupported=false;
    bool visible[Types] = {true, true, false, true, true, true, true};
    bool moveGizmo=false;
    int hoverAxis=0;
    bool project(V pos, P &p) const
    {
        auto a = pos - eye;
        auto z = a.dot(forward);
        if (z <= .08)
            return false;
        p = {float(width * .5 + focal * a.dot(right) / z), float(height * .5 - focal * a.dot(up) / z)};
        return true;
    }
    // Project the tangent of each body axis at the selected point, including
    // perspective away from the centre of the viewport. The same handles
    // drive the overlay, hit testing and single-axis drag.
    struct AxisHandle
    {
        P direction;
        double slope;
        float length;
        P at(P center,float distance) const
        {
            return {center.X+distance*direction.X,center.Y+distance*direction.Y};
        }
    };
    static constexpr V axes[]={X,Y,Z};
    array<AxisHandle,3> handles(V pos) const
    {
        array<AxisHandle,3> result{};
        auto a=pos-eye;
        double depth=max(.08,a.dot(forward));
        for(int i=0;i<3;i++){
            V v=axes[i]-a*(axes[i].dot(forward)/depth);
            double x=v.dot(right),y=-v.dot(up);
            double slope=hypot(x,y);
            auto &h=result[i];
            h.length=80;
            h.slope=slope;
            if(slope>=.15)h.direction={float(x/slope),float(y/slope)};
        }
        for(int i=0;i<3;i++){
            auto &h=result[i];
            if(h.slope<.15){
                // End-on axes have no reliable screen tangent. A short,
                // dashed drag tab occupies the gap opposite the other two.
                auto &b=result[(i+1)%3].direction;
                auto &c=result[(i+2)%3].direction;
                float n=max(.001f,hypotf(b.X+c.X,b.Y+c.Y));
                h.direction={-(b.X+c.X)/n,-(b.Y+c.Y)/n};
                h.length=51;
            }
            for(int j=0;j<i;j++){
                P d=result[j].direction;
                if(h.direction.X*d.X+h.direction.Y*d.Y>.955f)
                    h.length=46;
            }
        }
        return result;
    }
    int pickAxis(V pos,int x,int y) const
    {
        P center;
        if(!moveGizmo || !project(pos,center))return 0;
        float dx=x-center.X,dy=y-center.Y;
        if(hypotf(dx,dy)<=10)return 7;
        auto arrows=handles(pos);
        int hit=0;
        float best=9;
        for(int i=0;i<3;i++){
            auto &h=arrows[i];
            float t=dx*h.direction.X+dy*h.direction.Y;
            float offset=abs(dx*h.direction.Y-dy*h.direction.X);
            if(hypotf(t-h.length-12,offset)<=12)return 1<<i;
            if(t>8 && t<=h.length && offset<best){best=offset;hit=1<<i;}
        }
        return hit;
    }
    V axisDrag(V original,int axisMask,double dx,double dy) const
    {
        int i=axisMask==1?0:axisMask==2?1:2;
        auto h=handles(original)[i];
        double travel=(h.direction.X*dx+h.direction.Y*dy)/focal;
        double depth=max(.08,(original-eye).dot(forward));
        double scale=h.slope<.15?1.:max(.15,h.slope-travel*axes[i].dot(forward));
        return axes[i]*(depth*travel/scale);
    }
#include "store_preview.inl"
    void render(Document &d, int w, int h)
    {
        // Use the shorter dimension for both projection and hit testing.
        lens=min(1.,double(w)/max(1,h));
        renderFrame([&]{
        auto &rig=*d.model.native;
        bool isolated=mode==Placement && levelIndex>=0 && levelIndex<int(rig.levels.size());
        rig.isolatedLevel=isolated?levelIndex:-1;
        rig.draw(gpu, *d.vehicle, eye, false, 1e8, visible[Wheel]);
        rig.isolatedLevel=-1;
        unsupported=false;
        if(isolated && guest && siteIndex>=0){
            auto &l=rig.levels.at(levelIndex);
            auto &s=l.stations.at(siteIndex);
            auto &vehicle=*guest->vehicle;
            auto &model=*guest->model.native;
            vehicle.body.attitude=Q::rotation(Z*(-s.heading*degree));
            auto p=s.point;
            if(!s.catapult.empty())p=p-vehicle.body.attitude.rotate(model.launchBar);
            double clearance=0;
            for(auto &a:vehicle.spec.wheels)clearance=max(clearance,a.radius-a.mount.z);
            p.z=rig.floorAt(l,p.x,p.y).value_or(p.z)+clearance;
            for(auto &wheel:vehicle.spec.wheels){
                auto at=p+vehicle.body.attitude.rotate(wheel.mount);
                if(!rig.floorAt(l,at.x,at.y)){unsupported=true;break;}
            }
            model.draw(gpu,vehicle,eye-p,false,1e8,true);
        }
        if (mode == Hierarchy && selectedNode >= 0)
        {
            for (auto &batch : gpu.meshes)
                for (int i = batch.node; i >= 0; i = d.model.native->nodes.at(i).parent)
                    if (i == selectedNode)
                    {
                        batch.transform.y.w = -1;
                        break;
                    }
        }
        previewStores(d);
        }, w,h);
    }
    // Reconstruct a body point from the same reversed-Z depth used by the mesh shader.
    V surface(int x, int y)
    {
        if (!gpu.depth || x < 0 || y < 0 || x >= width || y >= height)
            throw runtime_error("Click inside the rendered vehicle.");
        auto desc = gpu.depth->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
        UINT64 bytes;
        gpu.dev->GetCopyableFootprints(&desc, 0, 1, 0, &layout, nullptr, nullptr, &bytes);
        auto depth = gpu.buffer(bytes, true);
        D3D12_TEXTURE_COPY_LOCATION to = {depth.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        to.PlacedFootprint = layout;
        D3D12_TEXTURE_COPY_LOCATION from = {gpu.depth.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        gpu.begin();
        gpu.barrier(gpu.depth.Get(), D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_COPY_SOURCE);
        gpu.list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
        gpu.barrier(gpu.depth.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        gpu.finish();
        BYTE *data;
        DX(depth->Map(0, nullptr, (void **)&data));
        float z;
        memcpy(&z, data + layout.Offset + size_t(y) * layout.Footprint.RowPitch + x * sizeof(float), sizeof(float));
        depth->Unmap(0, nullptr);
        if (z <= 0)
            throw runtime_error("No opaque surface under the pointer.");
        return eye +
               (forward + right * ((x + .5 - width * .5) / focal) + up * ((height * .5 - y - .5) / focal)) * (.08 / z);
    }
    // Intersect the submitted triangles using the current batch transforms, including moving nodes and instanced tires.
    int pickMesh(Document &doc, int x, int y, int previous)
    {
        auto ray = (forward + right * ((x + .5 - width * .5) / focal) + up * ((height * .5 - y - .5) / focal)).unit();
        map<int, double> hits;
        for (auto &m : gpu.meshes)
        {
            if (m.node < 0)
                continue;
            auto unpack = [](XMFLOAT4 v) { return V{v.x, v.z, v.y}; };
            auto &t = m.transform;
            V o = unpack(t.origin), a = unpack(t.x), b = unpack(t.y), c = unpack(t.z);
            auto point = [&](UINT i) {
                auto &v = doc.triangles.at(i);
                return o + a * v.x + b * v.y + c * v.z;
            };
            for (UINT i = m.first; i < m.first + m.count; i += 3)
            {
                V p = point(i), e = point(i + 1) - p, f = point(i + 2) - p, h = ray.cross(f);
                double det = e.dot(h);
                if (abs(det) < 1e-13)
                    continue;
                double u = -p.dot(h) / det;
                if (u < 0 || u > 1)
                    continue;
                V q = e.cross(p);
                double v = ray.dot(q) / det;
                if (v < 0 || u + v > 1)
                    continue;
                double z = f.dot(q) / det;
                if (z * ray.dot(forward) > .08 && (!hits.count(m.node) || z < hits[m.node]))
                    hits[m.node] = z;
            }
        }
        vector<pair<double, int>> sorted;
        for (auto [id, z] : hits)
            sorted.emplace_back(z, id);
        sort(sorted.begin(), sorted.end());
        for (size_t j = 1; j < sorted.size(); j++)
            if (sorted[j - 1].second == previous)
                return sorted[j].second;
        return sorted.empty() ? -1 : sorted.front().second;
    }
    int pick(Document &doc, int x, int y, int previous)
    {
        int hit = -1;
        float best = 16;
        for (int j = 1; j <= int(doc.items.size()); ++j)
        {
            int i = (previous + j) % int(doc.items.size());
            auto &a = doc.items[i];
            P p;
            if (a.type<Types && visible[a.type] && !a.unresolved && project(a.pos, p))
            {
                float dist = hypotf(p.X - x, p.Y - y);
                if (dist < best)
                {
                    hit = i;
                    best = dist;
                }
            }
        }
        return hit;
    }
    void paint(HDC dc, Document &doc, int selected, int constraint,int left=0,int top=0)
    {
        gd::Bitmap image(width, height, width * 4, PixelFormat32bppRGB, pixels.data());
        gd::Graphics g(&image);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        gd::Font font(L"Segoe UI", 13, gd::FontStyleBold, gd::UnitPixel);
        auto label = [&](wstring msg, float x, float y, DWORD col) {
            gd::SolidBrush brush(Color(255, (col >> 16) & 255, (col >> 8) & 255, col & 255)),
                bg(Color(212, 13, 23, 35));
            gd::RectF r;
            g.MeasureString(msg.c_str(), -1, &font, P(x, y), &r);
            r.Inflate(4, 2);
            g.FillRectangle(&bg, r);
            g.DrawString(msg.c_str(), -1, &font, P(x, y), &brush);
        };
        auto line = [&](V a, V b, DWORD color, float size = 1.6f, bool arrow = false) {
            P p, q;
            if (!project(a, p) || !project(b, q))
                return;
            gd::Pen pen(Color(0xff000000 | color), size);
            if (arrow)
                pen.SetEndCap(gd::LineCapArrowAnchor);
            g.DrawLine(&pen, p, q);
        };
        if(unsupported)label(L"Check wheel support at the edge",18,45,0xffca65);
        if(mode==Placement && levelIndex>=0){
            auto &l=doc.model.native->levels.at(levelIndex);
            for(int i=0;i<int(l.stations.size());i++){
                auto &s=l.stations[i];
                double a=-s.heading*degree;
                auto color=i==siteIndex?0xffca65:0x6ef1d5;
                line(s.point,s.point+V{cos(a),sin(a),0}*8,color,3,true);
                P p;
                if(project(s.point,p))label(wide(s.name),p.X,p.Y+5,color);
            }
        }
        if (mode == Components)
            for (int pass = 0; pass < 2; pass++)
                for (int i = 0; i < int(doc.items.size()); i++)
                {
                    auto &a = doc.items[i];
                    if (a.type>=Types || !visible[a.type] || a.unresolved || pass != (i == selected))
                        continue;
                    auto p = a.pos;
                    P s;
                    if (!project(p, s))
                        continue;
                    DWORD c = palette[a.type];
                    double unit = clamp(radius * .115, .18, 2.);
                    auto q = a.rotation();
                    V f = q.rotate(X), l = q.rotate(Y), u = q.rotate(Z);
                    auto ring = [&](V at, V h, V v) {
                        V last = at + h;
                        for (int k = 1; k <= 32; k++)
                        {
                            double t = k * pi / 16;
                            V next = at + h * cos(t) + v * sin(t);
                            line(last, next, c);
                            last = next;
                        }
                    };
                    auto quad = [&](V at, V h, V v, bool cone) {
                        V points[] = {at - h - v, at + h - v, at + h + v, at - h + v};
                        P screen[4];
                        bool ok = true;
                        for (int k = 0; k < 4; k++)
                        {
                            line(points[k], points[(k + 1) % 4], c, pass ? 2.5f : 1.5f);
                            if (cone)
                                line(p, points[k], c);
                            ok &= project(points[k], screen[k]);
                        }
                        if (ok)
                        {
                            gd::SolidBrush fill(Color((pass ? 0x52000000 : 0x27000000) | c));
                            g.FillPolygon(&fill, screen, 4);
                        }
                    };
                    if (a.type == Wheel)
                    {
                        auto &w = doc.vehicle->spec.wheels.at(a.index);
                        if (pass)
                        {
                            ring(p, f * w.radius, u * w.radius);
                            line(p, p + l * w.radius, c, 2, true);
                        }
                    }
                    else if (a.type == Foil)
                    {
                        double span = number(a.node, L"@Width", 1) * ft, chord = number(a.node, L"@Chord", 1) * ft;
                        quad(p, l * (span * .5), f * (chord * .5), false);
                        line(p, p + u * unit, c, 2, true);
                    }
                    else if (a.type == Jet)
                    {
                        double r = number(a.node, L"@Diameter", 1) * ft * .5;
                        ring(p, l * r, u * r);
                        line(p, p + f * unit, c, 3, true);
                        line(p + l * r, p - f * unit + l * (r * .6), c);
                        line(p - l * r, p - f * unit - l * (r * .6), c);
                    }
                    else if (a.type == Contact)
                    {
                        ring(p, f * (unit * .22), l * (unit * .22));
                        line(p, p + u * (unit * .56), c, 2, true);
                    }
                    else if (a.type == Seat)
                    {
                        ring(p + u * (unit * .18), l * (unit * .16), u * (unit * .16));
                        line(p, p - u * unit * .48, c, 3);
                        line(p - u * unit * .48, p - u * unit * .48 + f * unit * .35, c, 3);
                        line(p, p + f * unit * .7, c, 2, true);
                    }
                    else if (a.type == Light)
                    {
                        ring(p, l * (unit * .13), u * (unit * .13));
                        line(p, p + f * unit, c, 2, true);
                        double r =
                            tan(clamp(number(a.node, L"Illumination/@OuterConeDeg", 25), 1., 85.) * degree) * unit;
                        ring(p + f * unit, l * r, u * r);
                        line(p, p + f * unit + l * r, c);
                        line(p, p + f * unit - l * r, c);
                        auto verts = a.node->selectNodes(L"Vertices/Vector3");
                        for (long j = 1; j < verts->length; j++)
                        {
                            V v = body(xyz(verts->item[j])) + p - body(xyz(verts->item[0]));
                            ring(v, l * (unit * .08), u * (unit * .08));
                        }
                    }
                    else
                    {
                        double r = unit * .5 / max(.1, number(a.node, L"Zoom", 1));
                        quad(p + f * unit, l * (r * number(a.node, L"AspectRatio", 1)), u * r, true);
                    }
                    gd::SolidBrush dot(Color(0xff000000 | c));
                    gd::Pen edge(Color(0xff101826), 1.6f);
                    g.FillEllipse(&dot, s.X - 5, s.Y - 5, 10.f, 10.f);
                    g.DrawEllipse(&edge, s.X - 5, s.Y - 5, 10.f, 10.f);
                }
        if((mode==Definition || mode==Components) && selected>=0 && selected<int(doc.items.size())){
            auto &item=doc.items[selected];
            P p;
            if(!item.unresolved && project(item.pos,p)){
                DWORD c=item.type<Types?palette[item.type]:0x53e0c9;
                if(moveGizmo){
                    auto arrows=handles(item.pos);
                    for(int pass=0;pass<2;pass++)for(int i=0;i<3;i++){
                        auto &h=arrows[i];
                        if((h.length<80)!=bool(pass))continue;
                        int flag=1<<i;
                        bool active=constraint && constraint!=7;
                        bool hot=active ? (constraint&flag)!=0 : hoverAxis==flag;
                        DWORD color=hot?0xffdf77:active?0x84909e:rgb[i];
                        auto end=h.at(p,h.length),start=h.at(p,9);
                        gd::Pen border(Color(235,13,23,35),hot?7.f:5.f);
                        gd::Pen shaft(Color(0xff000000|color),hot?4.f:3.f);
                        if(h.slope<.15)shaft.SetDashStyle(gd::DashStyleDash);
                        border.SetEndCap(gd::LineCapArrowAnchor);
                        shaft.SetEndCap(gd::LineCapArrowAnchor);
                        g.DrawLine(&border,start,end);
                        g.DrawLine(&shaft,start,end);
                        auto tip=h.at(p,h.length+12);
                        label(wstring(1,L"XYZ"[i]),tip.X-6,tip.Y-8,color);
                    }
                }
                // High-contrast overlay stays visible even inside an opaque hull.
                gd::SolidBrush halo(Color(230,13,23,35));
                gd::SolidBrush dot(Color(0xff000000|c));
                gd::Pen ring(Color(moveGizmo && hoverAxis==7?0xffffdf77:0xfff3faff),2.f);
                g.FillEllipse(&halo,p.X-10,p.Y-10,20.f,20.f);
                g.DrawEllipse(&ring,p.X-8,p.Y-8,16.f,16.f);
                g.FillEllipse(&dot,p.X-4,p.Y-4,8.f,8.f);
                if(moveGizmo)label(item.label,18,45,c);
                else label(item.label,p.X+12,p.Y+12,c);
            }
        }
        wstring title = mode == Hierarchy    ? to_wstring(doc.model.native->nodes.size()) + L" nodes"
                        : mode == Components ? to_wstring(count_if(doc.items.begin(),doc.items.end(),[](auto &a){
                            return a.type<Types;
                        })) + L" stations"
                        : mode == Commands   ? L"Commands"
                        : mode == Placement ? L"Placement  /  metres"
                        : mode == Definition ? L"Vehicle tree"
                                             : L"Control preview";
        if (mode == Hierarchy && selectedNode >= 0)
            title = wide(doc.model.native->nodes.at(selectedNode).name);
        label(doc.file.filename().wstring() + L"    /    " + title, 18, 17, 0xe6edf6);
        auto hint=width<540?L"MMB orbit    Shift pan    Wheel zoom":L"MMB orbit    Shift pan    Ctrl lift    Wheel zoom    WASD QE fly    F frame";
        if(moveGizmo)hint=width<540?L"Drag an axis or centre    Esc cancel":L"Move    Drag an axis or centre    X forward    Y left    Z up    Esc cancel";
        label(hint, 18, float(height - 36),
              0xaec6df);
        gd::Graphics dest(dc);
        dest.DrawImage(&image,left,top);
    }
};
} // namespace studio
