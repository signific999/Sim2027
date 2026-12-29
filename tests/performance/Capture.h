#pragma once
#include "src/world/world.h"

void dump(GPU &g, Resource target, string name, ostream *strip = nullptr, bool full = false);
void checkPlanetNight(GPU &g, Resource target, World &w);
void checkPlanetShadows(GPU &g, Resource target, World &w, Camera c);
void checkPlanetSoil(GPU &g, Resource target, World &w, Camera c);
void runwaySweep(GPU &g, World &w);
void benchmark(GPU &g, World &w);
void stereoBenchmark(GPU &g, World &world);
void terrainSweep(GPU &g, World &w);
