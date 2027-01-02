// The studio suppresses Rig::draw's automatic store pass. Submit it here
// after airframe highlighting, using the uncommitted position during drags.
void previewStores(Document &d)
{
    auto &stores = d.model.native->stores;
    if (stores.empty())
        return;
    for (const auto &item : d.items)
        if (item.storeIndex >= 0)
        {
            auto &store=stores.at(item.storeIndex);
            store.position=item.pos;
            store.orientation=item.rotation();
        }

    const auto first = gpu.meshes.size();
    for (auto &store : stores)
        if (store.attached && store.model)
            store.model->draw(gpu, *d.vehicle, eye - d.vehicle->body.attitude.rotate(store.position),
                              false, 1e8, false, store.orientation);

    // The store meshes use independent node and vertex tables. A pick in
    // the airframe hierarchy must never walk those as airframe triangles.
    for (size_t i = first; i < gpu.meshes.size(); ++i)
        gpu.meshes[i].node = -1;
}
