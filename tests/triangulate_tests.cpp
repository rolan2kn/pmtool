// Polyhedron::triangulate. The tetrahedra must fill the solid without overlaps, which is checked
// with their volumes and with how their faces fit together.
#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <set>
#include <vector>
#include "shapes.h"
#include "test_runner.h"
#include "../src/Polyhedron.h"

namespace {

typedef std::vector<std::unique_ptr<Polyhedron>> Pieces;
typedef std::array<int, 3> Triangle;

Pieces cut(Polyhedron& solid)
{
    Pieces pieces;
    for (Polyhedron* piece : solid.triangulate())
        pieces.emplace_back(piece);
    return pieces;
}

// The same triangle in the same direction always starts at its lowest index
Triangle ordered(Triangle t)
{
    std::rotate(t.begin(), std::min_element(t.begin(), t.end()), t.end());
    return t;
}

// Whether the triangle is on the surface of a convex solid: all the corners are on one side of it
bool isOnSurface(const Triangle& t, const Polyhedron& solid)
{
    auto at = [](int i) { return PointRepository::instance()->getPoint(i); };
    POINT *a = at(t[0]), *b = at(t[1]), *c = at(t[2]);
    Int ux = Int(b->x) - a->x, uy = Int(b->y) - a->y, uz = Int(b->z) - a->z;
    Int vx = Int(c->x) - a->x, vy = Int(c->y) - a->y, vz = Int(c->z) - a->z;
    bool above = false, below = false;
    for (int i = 0; i < solid.getPointCount(); i++)
    {
        POINT* p = at(solid.getVertex(i)->pointIndex);
        Int side = (uy * vz - uz * vy) * (Int(p->x) - a->x) + (uz * vx - ux * vz) * (Int(p->y) - a->y) +
                   (ux * vy - uy * vx) * (Int(p->z) - a->z);
        above = above || side > 0;
        below = below || side < 0;
    }
    return !(above && below);
}

void checkCut(Polyhedron& solid, const std::string& what)
{
    int points = PointRepository::instance()->getPointCount(), faces = solid.getFaceCount(), corners = solid.getPointCount();
    std::set<int> own;
    for (int i = 0; i < corners; i++)
        own.insert(solid.getVertex(i)->pointIndex);

    Pieces pieces = cut(solid);
    check(!pieces.empty(), what + ": is cut");
    check(PointRepository::instance()->getPointCount() == points, what + ": no points are left behind");
    check(solid.getFaceCount() == faces && solid.getPointCount() == corners, what + ": the solid does not change");

    Int total = 0;
    std::set<Triangle> sides;
    for (auto& piece : pieces)
    {
        check(piece->getPointCount() == 4 && piece->getFaceCount() == 4 && piece->getEdgeCount() == 12, what + ": the pieces are tetrahedra");
        check(volume6(*piece) > 0, what + ": every piece has volume and turns counter-clockwise");
        total += volume6(*piece);
        for (int i = 0; i < piece->getPointCount(); i++)
            check(own.count(piece->getVertex(i)->pointIndex) == 1, what + ": the pieces use the points of the solid");
        for (int f = 0; f < piece->getFaceCount(); f++)
        {
            HalfEdge* e = piece->getFace(f)->edge;
            Triangle t = {{e->vertex->pointIndex, e->next->vertex->pointIndex, e->next->next->vertex->pointIndex}};
            check(sides.insert(ordered(t)).second, what + ": two pieces are not on the same side of a triangle");
        }
    }
    Int volume = volume6(solid);
    check(total == (volume < 0 ? -volume : volume), what + ": the pieces fill the solid");
    for (const Triangle& t : sides)
        check(sides.count(ordered({{t[2], t[1], t[0]}})) == 1 || isOnSurface(t, solid), what + ": the pieces fit face to face");
}

void checkFaces(const Faces& faces, const std::string& what, int count = 0)
{
    for (int side = 0; side < 2; side++)
    {
        std::string name = what + (side ? " (clockwise)" : "");
        Polyhedron solid;
        check(solid.buildFromFaces(side ? turned(faces) : faces), name + ": is built");
        checkCut(solid, name);
        check(count == 0 || int(cut(solid).size()) == count, name + ": number of pieces");
    }
}

void testConvexSolids()
{
    addPoint(77, 77, 77);       // point indices are not positions in the solid
    int a = addPoint(0, 0, 0), b = addPoint(6, 0, 0), c = addPoint(0, 6, 0), d = addPoint(0, 0, 6);
    checkFaces({{a, c, b}, {a, b, d}, {b, c, d}, {a, d, c}}, "tetrahedron", 1);
    checkFaces(box(0, 6), "cube", 6);
    checkFaces(box(0, 1), "cube of side 1", 6);

    int p = addPoint(0, 0, 0), q = addPoint(4, 0, 0), r = addPoint(4, 4, 0), s = addPoint(0, 4, 0), top = addPoint(1, 1, 5);
    checkFaces({{p, s, r, q}, {p, q, top}, {q, r, top}, {r, s, top}, {s, p, top}}, "pyramid", 2);

    for (int first = 0; first < 6; first++)
        checkFaces(prism({{2, 0}, {4, 0}, {6, 3}, {4, 6}, {2, 6}, {0, 3}}, 0, 5, first), "prism with six sides");
}

// Points in the middle of edges and faces, where a careless cut gives pieces without volume
void testPointsInLine()
{
    for (int first = 0; first < 6; first++)
        checkFaces(prism({{0, 0}, {3, 0}, {6, 0}, {6, 6}, {3, 6}, {0, 6}}, 0, 6, first), "box with points on its edges", 6);

    Faces lid = box(0, 6);
    std::vector<int> top = lid.back();
    lid.pop_back();
    int middle = addPoint(3, 3, 6);
    for (int i = 0; i < 4; i++)
        lid.push_back({top[i], top[(i + 1) % 4], middle});
    for (size_t first = 0; first < lid.size(); first++)     // so that every vertex is the first one of the solid
    {
        std::rotate(lid.begin(), lid.begin() + 1, lid.end());
        for (auto& face : lid)
            std::rotate(face.begin(), face.begin() + 1, face.end());
        checkFaces(lid, "box with a point in the middle of its lid", 6);
    }
}

void testNotConvex()
{
    auto checkNone = [](const Faces& faces, const std::string& what) {
        Polyhedron solid;
        check(solid.buildFromFaces(faces), what + ": is built");
        check(cut(solid).empty(), what + ": is not cut");
    };
    checkNone(prism({{0, 0}, {6, 0}, {6, 2}, {2, 2}, {2, 6}, {0, 6}}, 0, 4), "L shape");
    checkNone(donut(), "donut");
    Faces two = box(0, 3);
    append(two, box(5, 8));
    checkNone(two, "two cubes");

    Polyhedron empty, cloud;
    check(cut(empty).empty(), "an empty polyhedron is not cut");
    for (int i = 0; i < 8; i++)
        cloud.addVertex(addPoint(i & 1, i & 2, i & 4));
    check(cut(cloud).empty(), "points without faces are not cut");
}

void testRandomHulls()
{
    std::mt19937 random(31);
    int solids = 0;
    for (int trial = 0; trial < 600; trial++)
    {
        PointRepository::instance()->clear();
        int ranges[] = {1, 2, 4, 1000, 100000};
        int range = ranges[trial % 5], count = 4 + random() % 30;
        Polyhedron cloud;
        for (int i = 0; i < count; i++)
        {
            int c[3];
            for (int& k : c) k = int(random() % (2 * range + 1)) - range;
            cloud.addVertex(addPoint(c[0], c[1], c[2]));
        }
        std::unique_ptr<Polyhedron> hull(cloud.getConvexHull());
        if (hull == nullptr)
            continue;
        solids++;
        checkCut(*hull, "random solid, coordinates up to " + std::to_string(range));
    }
    check(solids > 500, "most random clouds have a hull");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["triangulate_convex"] = testConvexSolids;
    tests["triangulate_points_in_line"] = testPointsInLine;
    tests["triangulate_not_convex"] = testNotConvex;
    tests["triangulate_random_hulls"] = testRandomHulls;
    return runTests(tests, argc, argv);
}
