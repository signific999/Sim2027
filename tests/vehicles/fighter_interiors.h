#pragma once
#include "src/vehicles/pcfs.h"

namespace pilot
{
// Both fixtures append near and reduced layers after their original three meshes.
// The F-16 retains the combined airframe, whereas the Eagle swaps its interior.
inline void checkCockpitLayers(const fleet::Rig &rig, const std::string &aircraft, double mainFeet,
                               double detailFeet, double middleFeet, double outerFeet)
{
    auto visible = [&](int mesh, double metres, double zoom) {
        return std::any_of(rig.batches.begin(), rig.batches.end(), [&](const auto &batch) {
            return batch.mesh == mesh && batch.inRange(metres, zoom);
        });
    };
    if (rig.bodyCount != 5 || rig.wheelMesh.empty() || rig.wheelMesh.front() != rig.bodyCount)
        throw std::runtime_error(aircraft + " unexpected wheel mesh after cockpit layers");
    for (const auto &seat : rig.views)
        if (!visible(3, seat.eye.length(), 1) || !visible(3, seat.vr.length(), 1))
            throw std::runtime_error(aircraft + " near detail missing at an operator position");
    for (double zoom : {1., 2.})
        for (double feet : {0., detailFeet, detailFeet + .01, middleFeet, middleFeet + .01,
                            outerFeet, outerFeet + .01})
        {
            double distance = feet * .3048 * zoom;
            if (visible(3, distance, zoom) != (feet <= detailFeet) ||
                visible(4, distance, zoom) != (feet > middleFeet && feet <= outerFeet) ||
                visible(0, distance, zoom) != (feet <= mainFeet))
                throw std::runtime_error(aircraft + " cockpit visibility at " + std::to_string(feet) + " ft");
        }
}
}
