#include "src/world/streaming/Residency.h"

int main()
{
    using scenery::residency;
    if (!residency(-112, 40, false, false).utah) return 1;
    if (residency(-117, 40, false, false).utah || !residency(-117, 40, true, false).utah) return 2;
    if (residency(-118, 40, true, false).utah) return 3;
    if (!residency(-158, 21, false, false).hawaii) return 4;
    if (!residency(179, 25, false, false).hawaii) return 5;
    if (residency(-150, 24, false, false).hawaii || !residency(-150, 24, false, true).hawaii) return 6;
    if (residency(-149, 24, false, true).hawaii || residency(-158, 35, false, true).hawaii) return 7;
    return 0;
}
