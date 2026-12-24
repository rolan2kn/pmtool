// Exact checks for a finished triangulation, shared by the tests and benchmarks.
#ifndef PMTOOL_MESH_CHECK_H
#define PMTOOL_MESH_CHECK_H

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "../src/triangulation.h"

namespace meshcheck {

typedef long long Int;
typedef std::pair<int, int> Coord;

inline Coord coord(int index)
{
    POINT* p = PointRepository::instance()->getPoint(index);
    return Coord(p->x, p->y);
}

// > 0 when a, b, c turn counter-clockwise
inline Int orient(Coord a, Coord b, Coord c)
{
    return Int(b.first - a.first) * (c.second - a.second) -
           Int(b.second - a.second) * (c.first - a.first);
}

// true when d is strictly inside the circle through a, b, c (counter-clockwise)
inline bool strictlyInCircle(Coord a, Coord b, Coord c, Coord d)
{
    Int ax = a.first - d.first, ay = a.second - d.second;
    Int bx = b.first - d.first, by = b.second - d.second;
    Int cx = c.first - d.first, cy = c.second - d.second;
    Int a2 = ax * ax + ay * ay, b2 = bx * bx + by * by, c2 = cx * cx + cy * cy;
    return ax * (by * c2 - b2 * cy) - ay * (bx * c2 - b2 * cx) + a2 * (bx * cy - by * cx) > 0;
}

// Returns an empty string for a valid Delaunay mesh, otherwise the first problem found.
// superFirst is the repository index of the first super-triangle corner.
inline std::string findProblem(const Triangulation& t, const std::vector<int>& inserted, int superFirst = 0)
{
    std::set<Coord> used;
    Int area = 0;

    for (int i = 0; i < t.getFacesCount(); i++)
    {
        Face* face = t.getFace(i);
        HalfEdge* e = face->edge;
        Coord v[3];
        for (int k = 0; k < 3; k++, e = e->next)
        {
            if (e == nullptr || e->vertex == nullptr)
                return "half-edge without next or vertex";
            if (e->face != face)
                return "half-edge points to another face";
            v[k] = coord(e->vertex->pointIndex);
            used.insert(v[k]);
        }
        if (e != face->edge)
            return "face does not close after three edges";

        Int faceArea = orient(v[0], v[1], v[2]);
        if (faceArea <= 0)
            return "face is not counter-clockwise";
        area += faceArea;

        for (int k = 0; k < 3; k++, e = e->next)
        {
            HalfEdge* pair = e->pair;
            if (pair == nullptr)
                continue;
            if (pair->pair != e)
                return "pair of the pair is not the same half-edge";
            if (coord(pair->vertex->pointIndex) != coord(e->next->vertex->pointIndex) ||
                coord(pair->next->vertex->pointIndex) != coord(e->vertex->pointIndex))
                return "paired half-edges have different end points";
            if (strictlyInCircle(v[0], v[1], v[2], coord(pair->next->next->vertex->pointIndex)))
                return "edge is not Delaunay";
        }
    }

    if (area != orient(coord(superFirst), coord(superFirst + 1), coord(superFirst + 2)))
        return "faces do not cover the super-triangle exactly";
    for (int index : inserted)
        if (used.count(coord(index)) == 0)
            return "an inserted point is missing from the mesh";
    return "";
}

// Reference convex hull (monotone chain), corners only, counter-clockwise.
inline std::vector<Coord> referenceHull(std::vector<Coord> p)
{
    std::sort(p.begin(), p.end());
    p.erase(std::unique(p.begin(), p.end()), p.end());
    if (p.size() < 3)
        return p;
    std::vector<Coord> h(2 * p.size());
    size_t k = 0;
    for (size_t i = 0; i < p.size(); i++)
    {
        while (k >= 2 && orient(h[k - 2], h[k - 1], p[i]) <= 0) k--;
        h[k++] = p[i];
    }
    for (size_t i = p.size() - 1, lower = k + 1; i-- > 0;)
    {
        while (k >= lower && orient(h[k - 2], h[k - 1], p[i]) <= 0) k--;
        h[k++] = p[i];
    }
    h.resize(k - 1);
    return h;
}

}

#endif
