//
// Created by rolo on 30-08-18.
//

#include "PolyhedronGenerator.h"
#include <cmath>
#include <map>
#include <set>

namespace {

typedef vector<vector<int>> FaceList;

const double PI = acos(-1.0);
const int MAX_RADIUS = 1000000;         // Polyhedron::isSimple is exact up to here

struct Direction
{
    double x, y, z;
};

double dot(const Direction& a, const Direction& b)
{
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Direction cross(const Direction& a, const Direction& b)
{
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}

// a*s + b*t
Direction combine(const Direction& a, double s, const Direction& b, double t)
{
    return {a.x*s + b.x*t, a.y*s + b.y*t, a.z*s + b.z*t};
}

Direction normalize(const Direction& a)
{
    double length = sqrt(dot(a, a));
    return {a.x/length, a.y/length, a.z/length};
}

/**
 * Where the centers of the copies go. There are only three ways to spread copies evenly so that each
 * one touches 3, 4 or 5 others: 20, 6 or 12 of them, at the corners of a dodecahedron, an octahedron
 * or an icosahedron. With 6 neighbors they would cover a plane, and not a sphere.
 */
vector<Direction> getCenters(int neighbors)
{
    const double golden = (1 + sqrt(5.0))/2;
    vector<Direction> centers;

    // Corners (0, +-a, +-b) and the ones that result from moving the zero to y and to z
    double a = (neighbors == 3) ? 1/golden : (neighbors == 4) ? 0 : 1;
    double b = (neighbors == 4) ? 1 : golden;
    for (int i = 0; i < 4; i++)
    {
        if (a == 0 && (i & 1))          // +0 and -0 are the same corner
            continue;
        double p = (i & 1) ? -a : a, q = (i & 2) ? -b : b;
        centers.push_back(normalize({0, p, q}));
        centers.push_back(normalize({q, 0, p}));
        centers.push_back(normalize({p, q, 0}));
    }

    if (neighbors == 3)                 // a dodecahedron also has the corners of a cube
    {
        for (int i = 0; i < 8; i++)
            centers.push_back(normalize({(i & 1) ? -1.0 : 1.0, (i & 2) ? -1.0 : 1.0, (i & 4) ? -1.0 : 1.0}));
    }
    return centers;
}

// Copies that touch at a corner compute it separately, so it must be found to be shared
int getCornerIndex(vector<Direction>& corners, const Direction& corner)
{
    for (size_t i = 0; i < corners.size(); i++)
    {
        if (dot(corners[i], corner) > 1 - 1e-9)
            return i;
    }
    corners.push_back(corner);
    return corners.size()-1;
}

/**
 * Adds one copy of the base around each center, just large enough to touch its neighbors.
 *
 * The middle point between two neighbors is where they touch. By vertices, it is a corner of both.
 * By edges, it is the middle of a common edge, and the corners are half a side away from it.
 */
void addCopies(int sides, int neighbors, bool byEdges, vector<Direction>& corners, FaceList& faces)
{
    vector<Direction> centers = getCenters(neighbors);
    for (const Direction& center: centers)
    {
        const Direction* nearest = nullptr;
        for (const Direction& other: centers)
        {
            if (&other != &center && (nearest == nullptr || dot(center, other) > dot(center, *nearest)))
                nearest = &other;
        }

        // u points to the neighbor and v is 90 degrees counter-clockwise, seen from outside
        double cosine = dot(center, *nearest);
        Direction u = normalize(combine(*nearest, 1, center, -cosine));
        Direction v = cross(center, u);

        double middle = acos(cosine)/2;
        double size = byEdges ? atan(tan(middle)/cos(PI/sides)) : middle;       // from the center to a corner
        double start = byEdges ? PI/sides : 0;

        vector<int> face;
        for (int i = 0; i < sides; i++)
        {
            double angle = start + 2*PI*i/sides;
            Direction side = combine(u, cos(angle), v, sin(angle));
            face.push_back(getCornerIndex(corners, combine(center, cos(size), side, sin(size))));
        }
        faces.push_back(face);
    }
}

/**
 * An edge of a copy without another copy on the other side belongs to a gap, which crosses it in the
 * opposite direction. At its end the gap continues along the next copy, and it always comes back to
 * where it started.
 */
void addGaps(FaceList& faces)
{
    map<pair<int, int>, int> copyOf;            // (P, Q) -> copy that has the edge from P to Q
    for (size_t f = 0; f < faces.size(); f++)
    {
        for (size_t i = 0; i < faces[f].size(); i++)
            copyOf[make_pair(faces[f][i], faces[f][(i+1) % faces[f].size()])] = f;
    }

    map<int, vector<pair<int, int>>> arriving;  // Q -> the open edges P->Q, as (P, copy)
    for (auto& item: copyOf)
    {
        int p = item.first.first, q = item.first.second;
        if (copyOf.count(make_pair(q, p)) == 0)
            arriving[q].push_back(make_pair(p, item.second));
    }

    set<pair<int, int>> done;
    for (auto& item: arriving)
    {
        for (const pair<int, int>& open: item.second)
        {
            int from = item.first, to = open.first, copy = open.second;     // the gap goes from Q to P
            vector<int> gap;
            while (done.insert(make_pair(from, to)).second)
            {
                gap.push_back(from);
                // The copy that was just followed also has an open edge that arrives here when they
                // touch by vertices. It belongs to the gap on its other side.
                for (const pair<int, int>& next: arriving[to])
                {
                    if (next.second != copy)
                    {
                        from = to;
                        to = next.first;
                        copy = next.second;
                        break;
                    }
                }
            }
            if (!gap.empty())
                faces.push_back(gap);
        }
    }
}

POINT toPoint(const Direction& corner, int radius)
{
    return POINT(lround(corner.x*radius), lround(corner.y*radius), lround(corner.z*radius));
}

/**
 * Two copies on opposite sides of the sphere, with the band between them cut into squares. The lids
 * are horizontal, so they stay flat after rounding.
 */
bool addPrism(int radius, int sides, vector<Direction>& corners, FaceList& faces)
{
    // Half of a side is lid*sin(PI/sides), and it is also half of the height because the walls are
    // squares. The corners are on the sphere, so lid^2 + height^2 = 1.
    double sine = sin(PI/sides), lid = 1/sqrt(1 + sine*sine), height = lid*sine;

    vector<int> low, high;
    vector<POINT> ring;
    for (int i = 0; i < sides; i++)
    {
        double angle = 2*PI*i/sides;
        Direction corner = {lid*cos(angle), lid*sin(angle), -height};

        // With too many sides for the radius, rounded corners fall in line or in the same place.
        // It is seen after a few corners, before creating millions of them.
        ring.push_back(toPoint(corner, radius));
        if (i >= 2)
        {
            const POINT &a = ring[i-2], &b = ring[i-1], &c = ring[i];
            if (((long long)b.x - a.x)*((long long)c.y - b.y) <= ((long long)b.y - a.y)*((long long)c.x - b.x))
                return false;
        }

        low.push_back(corners.size());
        corners.push_back(corner);
        high.push_back(corners.size());
        corners.push_back({corner.x, corner.y, height});
    }

    for (int i = 0; i < sides; i++)
    {
        int j = (i+1) % sides;
        faces.push_back({low[i], low[j], high[j], high[i]});
    }
    faces.push_back(high);
    faces.push_back(vector<int>(low.rbegin(), low.rend()));
    return true;
}

// Rounding did not make faces cross, and no corner fell in line with others or inside the solid
bool isWellRounded(Polyhedron* solid)
{
    if (!solid->isSimple())
        return false;

    Polyhedron* hull = solid->getConvexHull();
    bool allCorners = hull != nullptr && hull->getPointCount() == solid->getPointCount();
    delete hull;
    return allCorners;
}

}

/**
 * All the corners are on the sphere, so their positions come directly from where the copies touch.
 *
 * Each copy touches one neighbor per side with 3, 4 or 5 sides. With 6, 8 or 10 sides joined by
 * edges, it touches one every two sides, and the other sides are the border of the gaps. The number
 * must be even for that. Any other base cannot be spread evenly over the sphere.
 */
Polyhedron* PolyhedronGenerator::generateOnSphere(int radius, int sides, Joint joint)
{
    if (sides < 3 || radius < 1 || radius > MAX_RADIUS || (joint == VERTICES && sides > 5))
        return nullptr;

    vector<Direction> corners;
    FaceList faces;
    if (sides <= 5 || sides == 6 || sides == 8 || sides == 10)
    {
        addCopies(sides, sides <= 5 ? sides : sides/2, joint == EDGES, corners, faces);
        addGaps(faces);
    }
    else if (!addPrism(radius, sides, corners, faces))
        return nullptr;

    PointRepository* repository = PointRepository::instance();
    int first = repository->getPointCount();
    for (const Direction& corner: corners)
        repository->add(new POINT(toPoint(corner, radius)));
    for (vector<int>& face: faces)
    {
        for (int& index: face)
            index += first;
    }

    Polyhedron* solid = new Polyhedron();
    if (solid->buildFromFaces(faces) && isWellRounded(solid))
        return solid;

    delete solid;
    for (int i = repository->getPointCount()-1; i >= first; i--)
    {
        delete repository->getPoint(i);         // remove() does not delete the point
        repository->remove(i);
    }
    return nullptr;
}
