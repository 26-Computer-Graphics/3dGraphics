#pragma once

#include "Geometry.h"

namespace Primitives
{
    void makeBox(TriMesh &mesh, float w, float h, float d);
    void makeCylinder(TriMesh &mesh, float radius, float height, int segments);
    void makeWedgeCylinder(TriMesh &mesh, float radius, float lowHeight, float slopeDeg, int segments);
    void makeRingArc(TriMesh &mesh, float innerR, float outerR, float depth,
                     float startDeg, float endDeg, int segments);
    void makeSphere(TriMesh &mesh, float radius, int sectors, int stacks);
}
