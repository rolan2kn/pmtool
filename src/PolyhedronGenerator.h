//
// Created by rolo on 30-08-18.
//

#ifndef PMTOOL_POLYHEDRONGENERATOR_H
#define PMTOOL_POLYHEDRONGENERATOR_H

#include "PointRepository.h"
#include "utils.h"
#include "PointDataGenerator.h"
#include "Polyhedron.h"

class PolyhedronGenerator : public PointDataGenerator
{
public:
    // How the copies of the base polygon touch each other
    enum Joint { EDGES, VERTICES };

    PolyhedronGenerator(int max = 100): PointDataGenerator(max, 3) {}
    Polyhedron* generatePlatonicSolid();
    Polyhedron* generateTruncatePolyhedron();

    // Spreads copies of a regular polygon over a sphere until they touch, and closes the gaps with
    // other regular polygons. When the copies cannot be spread evenly, the result is a prism.
    // Adds its corners to PointRepository, rounded, so faces with more than three sides may bend a
    // little: use getConvexHull() of the result if it has to be exactly convex.
    // Returns nullptr if the solid does not exist, or if rounding spoils it because the radius is
    // too small. The radius is limited to 1,000,000. The caller deletes the result.
    Polyhedron* generateOnSphere(int radius, int sides, Joint joint = EDGES);
};


#endif //PMTOOL_POLYHEDRONGENERATOR_H
