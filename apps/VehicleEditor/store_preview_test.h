#pragma once
#include "operations.h"
namespace studio
{
inline int storePreviewTest()
{
    ofstream log("build/editor-stores.log");
    try
    {
        auto check = [](bool ok, const char *description) {
            if (!ok)
                throw runtime_error(description);
        };
        Document d;
        d.open("vehicles/F15D/f15c_all.veh");
        auto originalXML = d.xml();
        auto view = make_unique<Viewport>();
        view->reset(d.model.spec.bodyRadius);
        view->mode = Definition;
        view->elevation = -1.25;
        view->yaw = .35;
        view->sunAlt = .6;
        view->distance = 19;
        auto &stores = d.model.native->stores;
        check(stores.size() == 8, "Expected eight F-15D stores");
        vector<V> original;
        for (auto &store : stores)
            original.push_back(store.position);
        auto render = [&](const char *capture) {
            view->render(d, 1280, 800);
            if (capture)
            {
                ofstream file(capture, ios::binary);
                file.write(reinterpret_cast<const char *>(view->pixels.data()), view->pixels.size());
                check(bool(file), "Cannot write store preview capture");
            }
            vector<V> origins;
            for (auto &mesh : view->gpu.meshes)
            {
                auto &v = mesh.transform.origin;
                origins.push_back({v.x, v.z, v.y});
            }
            return origins;
        };
        auto baseline = render("build/editor-stores.bgra");
        auto baselinePixels = view->pixels;
        // Exercise both shared mesh families. Other stations sharing the
        // same model must stay fixed, as must every airframe mesh.
        for (bool radar : {false, true})
        {
            auto it = find_if(d.items.begin(), d.items.end(), [&](auto &item) {
                return item.storeIndex >= 0 && stores.at(item.storeIndex).radar == radar;
            });
            check(it != d.items.end(), "Missing mount to store binding");
            int index = it->storeIndex;
            check((it->pos - original[index]).length() < 1e-6, "Mount axes disagree with simulator");
            V shift{.32, .4, -.25};
            it->pos = it->pos + shift;
            auto updated = render(radar ? "build/editor-stores-moved.bgra" : nullptr);
            check(updated.size() == baseline.size(), "Drag changed mesh population");
            check(view->pixels != baselinePixels, "Moved store did not affect preview pixels");
            check(d.xml() == originalXML, "Drag changed XML before commit");
            size_t moved = 0;
            for (size_t i = 0; i < updated.size(); ++i)
            {
                auto delta = updated[i] - baseline[i];
                if (delta.length() < 1e-5)
                    continue;
                check((delta - shift).length() < 1e-5, "Incorrect world-space translation");
                check(view->gpu.meshes[i].node < 0, "Store leaked into airframe picking");
                ++moved;
            }
            check(moved > 0, "No store mesh followed the handle");
            for (int i = 0; i < int(stores.size()); ++i)
                check((stores[i].position - original[i] - (i == index ? shift : V{})).length() < 1e-6,
                      "Unexpected store position");
            it->pos = original[index];
            auto cancelled = render(nullptr);
            check(cancelled.size() == baseline.size(), "Cancel changed mesh population");
            for (size_t i = 0; i < cancelled.size(); ++i)
                check((cancelled[i] - baseline[i]).length() < 1e-5, "Cancel did not restore the preview");
            log << stores[index].name << " moved " << moved << " batches, cancel restored pose" << endl;
        }
        log << "Store preview passed" << endl;
        return 0;
    }
    catch (...)
    {
        log << fleet::utf8(message().c_str()) << endl;
        return 1;
    }
}
} // namespace studio
