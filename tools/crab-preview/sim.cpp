// Host-side simulator: renders CrabFace states without hardware.
#define private public
#include "CrabFace.h"
#undef private
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main(int argc, char **argv) {
    int stateIdx = argc > 1 ? atoi(argv[1]) : 0;
    float secs = argc > 2 ? atof(argv[2]) : 3.0f;
    float tilt = argc > 3 ? atof(argv[3]) : 0.0f;
    CrabFace f;
    ImuSample s{}; s.orientation[0] = -1; s.orientation[1] = tilt; s.accel[0] = -1000;
    f.feedImu(s);
    f.enterState(static_cast<CrabFace::State>(stateIdx), 99.0f);
    printf("[");
    int n = (int)(secs / 0.05f);
    for (int i = 0; i < n; ++i) {
        f.feedImu(s);
        FaceFrame fr = f.getFrame(50000);
        printf(i ? ",[" : "[");
        for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) {
            // crab writes pixels[row][col]
            Color c = fr.pixels[y][x];
            printf("%s[%.1f,%.1f,%.1f]", (y||x)?",":"", c.r, c.g, c.b);
        }
        printf("]");
    }
    printf("]\n");
}
