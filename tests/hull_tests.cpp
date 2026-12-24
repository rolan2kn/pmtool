// Polyhedron::getConvexHull. A convex solid whose corners are input points and that has every input
// point inside can only be the hull, so the random clouds need no second implementation.
#include <algorithm>
#include <memory>
#include <random>
#include <set>
#include <vector>
#include "shapes.h"
#include "test_runner.h"
#include "../src/Polyhedron.h"

namespace {

typedef std::unique_ptr<Polyhedron> Hull;
typedef __int128 Int;

Hull hullOf(const std::vector<int>& points)
{
    Polyhedron cloud;
    for (int p : points)
        cloud.addVertex(p);
    return Hull(cloud.getConvexHull());
}

std::set<int> cornersOf(const Polyhedron& solid)
{
    std::set<int> corners;
    for (int i = 0; i < solid.getPointCount(); i++)
        corners.insert(solid.getVertex(i)->pointIndex);
    return corners;
}

// Six times the volume. Positive when the faces turn counter-clockwise seen from outside.
Int volume6(const Polyhedron& solid)
{
    Int total = 0;
    for (int f = 0; f < solid.getFaceCount(); f++)
    {
        Int c[3][3];
        HalfEdge* e = solid.getFace(f)->edge;
        for (int i = 0; i < 3; i++, e = e->next)
        {
            POINT* p = PointRepository::instance()->getPoint(e->vertex->pointIndex);
            c[i][0] = p->x; c[i][1] = p->y; c[i][2] = p->z;
        }
        total += c[0][0] * (c[1][1] * c[2][2] - c[1][2] * c[2][1]) - c[0][1] * (c[1][0] * c[2][2] - c[1][2] * c[2][0]) +
                 c[0][2] * (c[1][0] * c[2][1] - c[1][1] * c[2][0]);
    }
    return total;
}

void checkHull(const std::vector<int>& points, const std::string& what)
{
    int before = PointRepository::instance()->getPointCount();
    Hull hull = hullOf(points);
    check(PointRepository::instance()->getPointCount() == before, what + ": no points are left behind");
    check(hull != nullptr, what + ": has a hull");
    if (hull == nullptr)
        return;

    check(hull->isConvex(), what + ": the hull is convex");
    check(volume6(*hull) > 0, what + ": the faces turn counter-clockwise");
    check(hull->getEdgeCount() == 3 * hull->getFaceCount(), what + ": the faces are triangles");
    for (int p : points)
        check(hull->inside(p), what + ": every point is inside");
    for (int c : cornersOf(*hull))
        check(std::count(points.begin(), points.end(), c) > 0, what + ": the corners are input points");
}

void checkCorners(std::vector<int> points, const std::set<int>& corners, Int volume, const std::string& what)
{
    std::mt19937 random(3);
    for (int order = 0; order < 30; order++)
    {
        checkHull(points, what);
        Hull hull = hullOf(points);
        if (hull == nullptr)
            return;
        check(cornersOf(*hull) == corners, what + ": only the real corners, in any order");
        check(hull->getFaceCount() == 2 * int(corners.size()) - 4, what + ": number of triangles");
        check(volume6(*hull) == volume, what + ": volume");
        std::shuffle(points.begin(), points.end(), random);
    }
}

void testKnownHulls()
{
    addPoint(77, 77, 77);       // in the repository, but not in the cloud
    std::vector<int> grid;
    std::set<int> corners;
    for (int x = 0; x <= 4; x++)
        for (int y = 0; y <= 4; y++)
            for (int z = 0; z <= 4; z++)
            {
                grid.push_back(addPoint(x, y, z));
                if (x % 4 == 0 && y % 4 == 0 && z % 4 == 0) corners.insert(grid.back());
            }
    checkCorners(grid, corners, 6 * 64, "grid of points");
    checkCorners(std::vector<int>(corners.begin(), corners.end()), corners, 6 * 64, "cube");

    int a = addPoint(0, 0, 0), b = addPoint(6, 0, 0), c = addPoint(0, 6, 0), d = addPoint(0, 0, 6);
    checkCorners({a, b, c, d}, {a, b, c, d}, 216, "tetrahedron");
    checkCorners({a, b, c, d, addPoint(1, 1, 1), addPoint(2, 2, 2), addPoint(3, 3, 0), addPoint(3, 0, 0)}, {a, b, c, d}, 216,
                 "tetrahedron with points inside, on a face and on its edges");
    checkCorners({a, a, b, b, c, c, d, d}, {a, b, c, d}, 216, "repeated points");
}

// Same place, different index: either one can be the corner, but not both
void testSamePlace()
{
    std::vector<int> points;
    for (int copy = 0; copy < 3; copy++)
        for (int i = 0; i < 8; i++)
            points.push_back(addPoint(i & 1 ? 5 : 0, i & 2 ? 5 : 0, i & 4 ? 5 : 0));
    std::mt19937 random(8);
    for (int order = 0; order < 50; order++)
    {
        std::shuffle(points.begin(), points.end(), random);
        checkHull(points, "three copies of a cube");
        Hull hull = hullOf(points);
        check(hull && hull->getPointCount() == 8 && hull->getFaceCount() == 12, "three copies of a cube: one hull");
    }
}

void testNoVolume()
{
    check(hullOf({}) == nullptr, "no points: no hull");
    std::vector<int> same, line, plane, tilted;
    for (int i = 0; i < 6; i++)
    {
        same.push_back(addPoint(2, 2, 2));
        line.push_back(addPoint(i, 2 * i, -i));
        for (int j = 0; j < 6; j++)
        {
            plane.push_back(addPoint(i, j, 3));
            tilted.push_back(addPoint(i, j, 2 * i - 3 * j));
        }
    }
    check(hullOf({same[0]}) == nullptr, "one point: no hull");
    check(hullOf(same) == nullptr, "the same place six times: no hull");
    check(hullOf(line) == nullptr, "points on a line: no hull");
    check(hullOf(plane) == nullptr && hullOf(tilted) == nullptr, "points on a plane: no hull");

    plane.push_back(addPoint(2, 2, 4));
    checkHull(plane, "a plane and one point above it");
    Hull hull = hullOf(plane);
    check(hull && hull->getPointCount() == 5, "a plane and one point above it: is a pyramid");
}

void testSolids()
{
    Polyhedron solid;
    check(solid.buildFromFaces(donut()), "donut: is built");
    Hull hull(solid.getConvexHull());
    check(hull && hull->isConvex() && hull->getPointCount() == 8, "the hull of the donut has no hole");
    check(hull && volume6(*hull) == 6 * 9 * 9 * 3, "the hull of the donut is the whole block");
    check(solid.getFaceCount() == 16 && solid.getPointCount() == 16, "the donut does not change");

    if (hull)
    {
        Hull again(hull->getConvexHull());
        check(again && cornersOf(*again) == cornersOf(*hull), "the hull of a hull is itself");
    }
}

void testBigCoordinates()
{
    const int big = 2147483647;
    std::vector<int> points;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            for (int z = -1; z <= 1; z++)
                points.push_back(addPoint(x * big, y * big, z * big));
    std::mt19937 random(2);
    for (int order = 0; order < 30; order++)
    {
        Hull hull = hullOf(points);
        check(hull && hull->getPointCount() == 8 && hull->getFaceCount() == 12, "the largest coordinates: is a cube");
        check(hull && volume6(*hull) == Int(big) * big * big * 48, "the largest coordinates: volume");
        std::shuffle(points.begin(), points.end(), random);
    }
}

void testRandomClouds()
{
    std::mt19937 random(17);
    int hulls = 0;
    for (int trial = 0; trial < 600; trial++)
    {
        PointRepository::instance()->clear();
        int ranges[] = {1, 2, 3, 10, 1000, 100000};
        int range = ranges[trial % 6], count = 4 + random() % 30;
        std::vector<int> points;
        auto any = [&] { return int(random() % (2 * range + 1)) - range; };
        for (int i = 0; i < count; i++)
        {
            int x = any(), y = any(), z = any();
            points.push_back(addPoint(x, y, z));
        }

        Hull hull = hullOf(points);
        if (hull == nullptr)
        {
            // Only right if no four points have volume
            bool flat = true;
            for (int a : points) for (int b : points) for (int c : points)
                flat = flat && PointRepository::instance()->volume6(points[0], a, b, c) == 0;
            check(flat, "random cloud: only flat clouds have no hull");
            continue;
        }
        hulls++;
        checkHull(points, "random cloud, coordinates up to " + std::to_string(range));

        // Without a real corner, the hull of the rest leaves it out
        for (int corner : cornersOf(*hull))
        {
            POINT* place = PointRepository::instance()->getPoint(corner);
            std::vector<int> rest;
            for (int p : points)
            {
                POINT* q = PointRepository::instance()->getPoint(p);
                if (q->x != place->x || q->y != place->y || q->z != place->z) rest.push_back(p);
            }
            Hull smaller = hullOf(rest);
            check(smaller == nullptr || !smaller->inside(corner), "random cloud: every corner is needed");
        }
    }
    check(hulls > 500, "most random clouds have a hull");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["hull_known"] = testKnownHulls;
    tests["hull_same_place"] = testSamePlace;
    tests["hull_no_volume"] = testNoVolume;
    tests["hull_solids"] = testSolids;
    tests["hull_big_coordinates"] = testBigCoordinates;
    tests["hull_random_clouds"] = testRandomClouds;
    return runTests(tests, argc, argv);
}
