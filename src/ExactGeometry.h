// Geometry of flat polygons in space with exact integer arithmetic, used by Polyhedron.

#ifndef PMTOOL_EXACTGEOMETRY_H
#define PMTOOL_EXACTGEOMETRY_H

#include <functional>
#include <vector>

namespace exact {

// Products of several coordinates do not fit in an int. With 128 bits the longest one, in
// Piece::crosses(), is exact for coordinates up to about a million.
typedef __int128 Int;

struct Vec
{
    Int x, y, z;
};

Vec cross(const Vec& a, const Vec& b);
Int dot(const Vec& a, const Vec& b);
Vec subtract(const Vec& a, const Vec& b);
bool isZero(const Vec& a);

// Both receive corners relative to the query point, so the query point is always the origin
bool faceHasOrigin(const std::vector<Vec>& face);
long double getSolidAngle(const Vec& a, const Vec& b, const Vec& c);

/**
 * A flat polygon, not necessarily convex. Corners are identified by index as well as by position:
 * two pieces of a surface may meet at the corners and edges that they share, and nowhere else.
 */
struct Piece
{
    std::vector<int> indices;
    std::vector<Vec> corners;
    Vec normal;                 // as long as twice the area
    Vec low, high;              // bounding box

    Piece(const std::vector<int>& indices, const std::function<Vec(int)>& position);

    bool isFlat() const;
    bool isSimple() const;      // it has area and its border does not touch itself
    bool crosses(const Piece& other) const;

private:
    // Position in the plane, seen along the axis where the polygon looks largest
    Int Vec::*u;
    Int Vec::*v;

    int getTurn(const Vec& a, const Vec& b, const Vec& point, Int scale) const;
    bool isOnEdge(int edge, const Vec& point, Int scale) const;
    bool hasPoint(const Vec& point, Int scale) const;
    bool hasIndex(int index) const;
    bool hasEdge(int a, int b) const;
    bool isCrossedByEdge(int a, int b, const Vec& p, const Vec& q) const;
};

}

#endif //PMTOOL_EXACTGEOMETRY_H
