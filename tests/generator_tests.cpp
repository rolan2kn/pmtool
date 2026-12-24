// PolyhedronGenerator::generateOnSphere: the solids have the expected faces, all regular except for
// rounding, and a solid that cannot be made leaves nothing behind.
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <vector>
#include "shapes.h"
#include "test_runner.h"
#include "../src/PolyhedronGenerator.h"

namespace {

typedef std::unique_ptr<Polyhedron> Solid;
typedef std::map<int, int> Kinds;       // sides of a face -> number of faces

const PolyhedronGenerator::Joint EDGES = PolyhedronGenerator::EDGES, VERTICES = PolyhedronGenerator::VERTICES;

struct Expected
{
    int sides;
    PolyhedronGenerator::Joint joint;
    int corners;
    Kinds kinds;
    bool flat;          // the faces stay on a plane after rounding
};

std::vector<Expected> table()
{
    std::vector<Expected> rows = {
        {3, EDGES, 12, {{3, 20}}, true},             {4, EDGES, 8, {{4, 6}}, true},
        {5, EDGES, 20, {{5, 12}}, false},            {6, EDGES, 60, {{5, 12}, {6, 20}}, false},
        {8, EDGES, 24, {{3, 8}, {8, 6}}, true},      {10, EDGES, 60, {{3, 20}, {10, 12}}, false},
        {3, VERTICES, 30, {{3, 20}, {5, 12}}, false}, {4, VERTICES, 12, {{3, 8}, {4, 6}}, true},
        {5, VERTICES, 30, {{3, 20}, {5, 12}}, false}};
    for (int n : {7, 9, 11, 12, 13, 20, 50})
        rows.push_back({n, EDGES, 2 * n, {{4, n}, {n, 2}}, true});
    return rows;
}

std::string nameOf(int radius, int sides, PolyhedronGenerator::Joint joint)
{
    return std::to_string(sides) + " sides by " + (joint == EDGES ? "edges" : "vertices") + ", radius " + std::to_string(radius);
}

Solid make(int radius, int sides, PolyhedronGenerator::Joint joint)
{
    PolyhedronGenerator generator;
    return Solid(generator.generateOnSphere(radius, sides, joint));
}

std::vector<POINT*> cornersOf(const Face* face)
{
    std::vector<POINT*> corners;
    HalfEdge* e = face->edge;
    do {
        corners.push_back(PointRepository::instance()->getPoint(e->vertex->pointIndex));
        e = e->next;
    } while (e != face->edge);
    return corners;
}

double distance(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }

void checkSolid(Polyhedron& solid, int radius, const Expected& row, const std::string& what)
{
    check(solid.getPointCount() == row.corners, what + ": corners");
    Kinds kinds;
    double shortest = 1e18, longest = 0;
    for (int f = 0; f < solid.getFaceCount(); f++)
    {
        std::vector<POINT*> c = cornersOf(solid.getFace(f));
        int n = c.size();
        kinds[n]++;
        double x = 0, y = 0, z = 0;
        for (POINT* p : c) { x += double(p->x) / n; y += double(p->y) / n; z += double(p->z) / n; }
        double nearest = 1e18, farthest = 0;
        for (int i = 0; i < n; i++)
        {
            POINT *a = c[i], *b = c[(i + 1) % n];
            double side = distance(double(a->x) - b->x, double(a->y) - b->y, double(a->z) - b->z);
            double reach = distance(a->x - x, a->y - y, a->z - z);
            shortest = std::min(shortest, side); longest = std::max(longest, side);
            nearest = std::min(nearest, reach); farthest = std::max(farthest, reach);
        }
        check(farthest - nearest < 4, what + ": the faces are regular");
    }
    check(kinds == row.kinds, what + ": number of faces of each kind");
    check(longest - shortest < 4, what + ": all the sides are equal");     // rounding moves each end less than 1

    std::set<std::vector<int>> places;
    for (int i = 0; i < solid.getPointCount(); i++)
    {
        POINT* p = PointRepository::instance()->getPoint(solid.getVertex(i)->pointIndex);
        check(std::abs(distance(p->x, p->y, p->z) - radius) < 1, what + ": the corners are on the sphere");
        places.insert({p->x, p->y, p->z});
    }
    check(int(places.size()) == row.corners, what + ": every corner is in a different place");

    check(volume6(solid) > 0, what + ": the faces turn counter-clockwise");
    check(solid.isSimple(), what + ": is simple");
    Solid hull(solid.getConvexHull());
    check(hull && hull->getPointCount() == row.corners, what + ": the hull keeps all the corners");
    if (row.flat)
        check(solid.isConvex(), what + ": is convex");
}

void testTable()
{
    addPoint(77, 77, 77);           // the new points are not the first ones of the repository
    for (const Expected& row : table())
        for (int radius : {1000, 1234, 50000, 1000000})
        {
            std::string what = nameOf(radius, row.sides, row.joint);
            int before = PointRepository::instance()->getPointCount();
            Solid solid = make(radius, row.sides, row.joint);
            check(solid != nullptr, what + ": is made");
            if (!solid)
                continue;
            check(PointRepository::instance()->getPointCount() == before + row.corners, what + ": adds only its corners");
            checkSolid(*solid, radius, row, what);
            check(solid->inside(addPoint(0, 0, 0)), what + ": the center is inside");
        }
}

void testDefaultJoint()
{
    PolyhedronGenerator generator;
    Solid solid(generator.generateOnSphere(1000, 4));
    check(solid && solid->getFaceCount() == 6, "the copies are joined by edges unless told otherwise");
}

void testCutInTetrahedra()
{
    for (const Expected& row : table())
    {
        Solid solid = make(1000, row.sides, row.joint);
        Solid hull(solid ? solid->getConvexHull() : nullptr);
        std::string what = nameOf(1000, row.sides, row.joint);
        check(hull && hull->isConvex(), what + ": the hull is convex even with bent faces");
        std::vector<Polyhedron*> pieces = hull ? hull->triangulate() : std::vector<Polyhedron*>();
        check(!pieces.empty(), what + ": the hull can be cut into tetrahedra");
        for (Polyhedron* piece : pieces)
            delete piece;
    }
}

// Rounding spoils small solids. Each one is either right or not made at all.
void testSmallRadius()
{
    for (const Expected& row : table())
    {
        int made = 0;
        for (int radius = 1; radius <= 300; radius++)
        {
            PointRepository::instance()->clear();
            Solid solid = make(radius, row.sides, row.joint);
            std::string what = nameOf(radius, row.sides, row.joint);
            if (solid)
            {
                made++;
                checkSolid(*solid, radius, row, what);
            }
            else
                check(PointRepository::instance()->getPointCount() == 0, what + ": no points are left behind");
        }
        check(made > 0, nameOf(300, row.sides, row.joint) + ": is made for some small radius");
    }
}

void testImpossible()
{
    int own = addPoint(1, 2, 3);
    auto checkNone = [&](int radius, int sides, PolyhedronGenerator::Joint joint) {
        Solid solid = make(radius, sides, joint);
        check(solid == nullptr, nameOf(radius, sides, joint) + ": is not made");
        POINT* p = PointRepository::instance()->getPoint(own);
        check(PointRepository::instance()->getPointCount() == 1 && p->x == 1 && p->y == 2 && p->z == 3,
              nameOf(radius, sides, joint) + ": the repository does not change");
    };
    for (auto joint : {EDGES, VERTICES})
    {
        for (int sides : {-2147483647 - 1, -4, 0, 1, 2})
            checkNone(1000, sides, joint);
        for (int radius : {-2147483647 - 1, -1000, 0, 1000001, 2147483647})
            for (int sides : {3, 4, 6, 7})
                checkNone(radius, sides, joint);
        checkNone(10, 100, joint);
        checkNone(1000, 2147483647, joint);
        checkNone(1000000, 2147483647, joint);
    }
    for (int sides = 6; sides <= 20; sides++)
        checkNone(1000, sides, VERTICES);
    checkNone(1, 6, EDGES);
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["generator_table"] = testTable;
    tests["generator_default_joint"] = testDefaultJoint;
    tests["generator_cut_in_tetrahedra"] = testCutInTetrahedra;
    tests["generator_small_radius"] = testSmallRadius;
    tests["generator_impossible"] = testImpossible;
    return runTests(tests, argc, argv);
}
