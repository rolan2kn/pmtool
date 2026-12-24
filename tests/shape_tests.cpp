// Polyhedron::isConvex and Polyhedron::isSimple.
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
#include "shapes.h"
#include "test_runner.h"
#include "../src/Polyhedron.h"

namespace {

void checkShape(const Faces& faces, bool simple, bool convex, const std::string& what)
{
    for (int side = 0; side < 2; side++)        // clockwise faces give the same answers
    {
        std::string name = what + (side ? " (clockwise)" : "");
        Polyhedron solid;
        check(solid.buildFromFaces(side ? turned(faces) : faces), name + ": is built");
        int points = PointRepository::instance()->getPointCount();
        check(solid.isSimple() == simple, name + (simple ? ": is simple" : ": is not simple"));
        check(solid.isConvex() == convex, name + (convex ? ": is convex" : ": is not convex"));
        check(PointRepository::instance()->getPointCount() == points, name + ": no points are left behind");
    }
}

// A box whose lid is four triangles that meet at a point of any height
Faces boxWithTip(int z)
{
    Faces faces = box(0, 6);
    std::vector<int> lid = faces.back();
    faces.pop_back();
    int tip = addPoint(3, 3, z);
    for (int i = 0; i < 4; i++)
        faces.push_back({lid[i], lid[(i + 1) % 4], tip});
    return faces;
}

void testKnownShapes()
{
    addPoint(77, 77, 77);       // point indices are not positions in the solid
    checkShape(box(0, 6), true, true, "cube");
    checkShape(box(0, 1), true, true, "cube of side 1");        // its center is not an integer point
    int a = addPoint(0, 0, 0), b = addPoint(6, 0, 0), c = addPoint(0, 6, 0), d = addPoint(0, 0, 6);
    checkShape({{a, c, b}, {a, b, d}, {b, c, d}, {a, d, c}}, true, true, "tetrahedron");

    checkShape(boxWithTip(9), true, true, "box with a roof");
    checkShape(boxWithTip(6), true, true, "box with its lid in four pieces");
    checkShape(boxWithTip(5), true, false, "box with a small dent");
    checkShape(boxWithTip(1), true, false, "box with a deep dent");

    for (int first = 0; first < 6; first++)
        checkShape(prism({{0, 0}, {6, 0}, {6, 2}, {2, 2}, {2, 6}, {0, 6}}, 0, 4, first), true, false, "L shape");
    for (int first = 0; first < 8; first++)
        checkShape(prism({{0, 0}, {6, 0}, {6, 6}, {4, 6}, {4, 2}, {2, 2}, {2, 6}, {0, 6}}, 0, 4, first), true, false, "U shape");
    checkShape(prism({{0, 0}, {3, 0}, {6, 0}, {6, 6}, {0, 6}}, 0, 6), true, true, "box with a corner in the middle of an edge");

    std::vector<std::pair<int, int>> circle;
    for (int i = 0; i < 200; i++)
        circle.push_back({int(std::lround(1e5 * std::cos(i * 0.0314159265))), int(std::lround(1e5 * std::sin(i * 0.0314159265)))});
    checkShape(prism(circle, 0, 1000), true, true, "prism with 200 sides");

    Polyhedron empty;
    check(!empty.isSimple() && !empty.isConvex(), "an empty polyhedron is neither simple nor convex");
}

void testHolesAndPieces()
{
    checkShape(donut(), false, false, "donut");

    Faces two = box(0, 3);
    append(two, box(5, 8));
    checkShape(two, false, false, "two cubes");

    Faces same = box(0, 3);
    append(same, box(0, 3));
    checkShape(same, false, false, "the same cube twice");

    Faces hollow = box(0, 9);
    append(hollow, turned(box(3, 6)));
    checkShape(hollow, false, false, "cube with an empty center");

    Faces joined = box(0, 3), other = box(3, 6);        // both use the point (3,3,3)
    int mine = joined.back()[2], theirs = other[0][0];
    for (auto& face : other)
        for (int& p : face)
            if (p == theirs) p = mine;
    append(joined, other);
    checkShape(joined, false, false, "two cubes joined at a corner");
}

void testCrossings()
{
    checkShape(boxWithTip(-3), false, false, "a dent that comes out of the other side");
    checkShape(boxWithTip(0), false, false, "a dent that touches the other side");

    Faces pulled = box(0, 6);           // split the faces around the corner, so that all stay flat
    std::vector<int> lid = pulled.back();
    Faces triangles;
    for (auto& f : pulled)
    {
        int k = std::find(f.begin(), f.end(), lid[2]) - f.begin();
        if (k == 4) { triangles.push_back(f); continue; }
        triangles.push_back({f[k], f[(k + 1) % 4], f[(k + 3) % 4]});
        triangles.push_back({f[(k + 1) % 4], f[(k + 2) % 4], f[(k + 3) % 4]});
    }
    checkShape(triangles, true, true, "cube with split faces");
    POINT* corner = PointRepository::instance()->getPoint(lid[2]);
    corner->x = corner->y = corner->z = 3;
    checkShape(triangles, true, false, "cube with a corner pushed in");
    corner->x = corner->y = corner->z = -4;
    checkShape(triangles, false, false, "cube with a corner pulled through the opposite one");

    checkShape(prism({{0, 0}, {6, 6}, {6, 0}, {0, 6}}, 0, 4), false, false, "prism over a bowtie");
    checkShape(prism({{0, 0}, {6, 0}, {6, 6}, {3, 0}, {0, 6}}, 0, 4), false, false, "prism that touches itself");
    checkShape(prism({{0, 0}, {6, 0}, {6, 6}, {3, 6}, {3, 2}, {3, 6}, {0, 6}}, 0, 4), false, false, "U shape without a gap");

    int a = addPoint(0, 0, 0), b = addPoint(6, 0, 0), c = addPoint(0, 6, 0);
    checkShape({{a, b, c}, {c, b, a}}, false, false, "a triangle and its back");
    int d = addPoint(6, 6, 0);
    checkShape({{a, c, b}, {b, c, d}, {a, b, d}, {a, d, c}}, false, false, "a flat tetrahedron");

    // Two squares that share opposite corners and cross along the diagonal. No edge touches the
    // other square except at the shared corners.
    int p = addPoint(0, 0, 0), q = addPoint(10, 0, 0);
    int e = addPoint(5, -5, 0), f = addPoint(5, 5, 0), g = addPoint(5, 0, 5), h = addPoint(5, 0, -5);
    checkShape({{p, e, q, f}, {p, g, q, h}, {f, q, g}, {p, f, g}, {e, p, h}, {q, e, h}}, false, false,
               "faces that cross along a diagonal");
}

void testBentFaces()
{
    // The lid is cut from its first point, so where the list starts decides between a ridge and a valley
    for (int first = 0; first < 4; first++)
    {
        Faces faces = box(0, 6);
        std::vector<int>& lid = faces.back();
        PointRepository::instance()->getPoint(lid[2])->z = 9;
        std::rotate(lid.begin(), lid.begin() + first, lid.end());
        Polyhedron solid;
        check(solid.buildFromFaces(faces) && solid.isSimple(), "bent lid: is simple");
        check(solid.isConvex() == (first % 2 == 0), "bent lid: convex only when folded as a ridge");
    }
}

typedef __int128 Int;
struct Vec { Int x, y, z; };
Vec at(int i) { POINT* p = PointRepository::instance()->getPoint(i); return {p->x, p->y, p->z}; }
Int volume(int a, int b, int c, int d)
{
    Vec o = at(a), u = at(b), v = at(c), w = at(d);
    u = {u.x - o.x, u.y - o.y, u.z - o.z}; v = {v.x - o.x, v.y - o.y, v.z - o.z}; w = {w.x - o.x, w.y - o.y, w.z - o.z};
    return u.x * (v.y * w.z - v.z * w.y) - u.y * (v.x * w.z - v.z * w.x) + u.z * (v.x * w.y - v.y * w.x);
}
int sign(Int v) { return (v > 0) - (v < 0); }

// Cubes with triangles as faces and their corners moved at random. Without four corners on a plane
// there are simple independent answers: an edge goes through a triangle or not, and a solid is
// convex when it is as large as the hull of its corners.
void testRandomShapes()
{
    std::mt19937 random(21);
    int simple = 0, crossed = 0, convex = 0;
    for (int trial = 0; trial < 6000; trial++)
    {
        PointRepository::instance()->clear();
        int size = trial % 3 == 0 ? 1000000 : 1000, noise = size * (1 + trial % 10) / 6;
        int p[8];
        for (int i = 0; i < 8; i++)
        {
            auto move = [&] { return int(random() % (2 * noise + 1)) - noise; };
            p[i] = addPoint((i & 1 ? size : 0) + move(), (i & 2 ? size : 0) + move(), (i & 4 ? size : 0) + move());
        }
        bool flat = false;
        for (int a = 0; a < 8; a++) for (int b = a + 1; b < 8; b++) for (int c = b + 1; c < 8; c++) for (int d = c + 1; d < 8; d++)
            flat = flat || volume(p[a], p[b], p[c], p[d]) == 0;
        if (flat) continue;

        Faces squares = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}, faces;
        for (auto& s : squares)
        {
            int k = random() % 4;
            // Half of the shapes fold every face outwards, or almost none of them would be convex
            if (trial % 2 && volume(p[s[k]], p[s[(k + 1) % 4]], p[s[(k + 2) % 4]], p[s[(k + 3) % 4]]) > 0) k = (k + 1) % 4;
            faces.push_back({p[s[k]], p[s[(k + 1) % 4]], p[s[(k + 2) % 4]]});
            faces.push_back({p[s[k]], p[s[(k + 2) % 4]], p[s[(k + 3) % 4]]});
        }

        bool crosses = false;
        for (auto& e : faces) for (int i = 0; i < 3; i++) for (auto& t : faces)
        {
            int a = e[i], b = e[(i + 1) % 3];
            if (std::count(t.begin(), t.end(), a) || std::count(t.begin(), t.end(), b)) continue;
            int s0 = sign(volume(a, b, t[0], t[1])), s1 = sign(volume(a, b, t[1], t[2])), s2 = sign(volume(a, b, t[2], t[0]));
            if (s0 == s1 && s1 == s2 && sign(volume(a, t[0], t[1], t[2])) != sign(volume(b, t[0], t[1], t[2]))) crosses = true;
        }
        Int own = 0, hull = 0;
        for (auto& t : faces) own += volume(p[0], t[0], t[1], t[2]);
        for (int a = 0; a < 8; a++) for (int b = a + 1; b < 8; b++) for (int c = b + 1; c < 8; c++)
        {
            int above = 0, below = 0;
            for (int d = 0; d < 8; d++)
                if (d != a && d != b && d != c) (volume(p[a], p[b], p[c], p[d]) > 0 ? above : below)++;
            if (above == 0 || below == 0) { Int v = volume(p[0], p[a], p[b], p[c]); hull += v < 0 ? -v : v; }
        }
        bool full = !crosses && (own < 0 ? -own : own) == hull;
        (crosses ? crossed : simple)++;
        convex += full;

        Polyhedron solid;
        check(solid.buildFromFaces(faces), "random shape: is built");
        check(solid.isSimple() == !crosses, crosses ? "random shape: is not simple" : "random shape: is simple");
        check(solid.isConvex() == full, full ? "random shape: is convex" : "random shape: is not convex");
    }
    check(simple > 500 && crossed > 500 && convex > 50, "the random shapes cover every answer");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["shape_known"] = testKnownShapes;
    tests["shape_holes_and_pieces"] = testHolesAndPieces;
    tests["shape_crossings"] = testCrossings;
    tests["shape_bent_faces"] = testBentFaces;
    tests["shape_random"] = testRandomShapes;
    return runTests(tests, argc, argv);
}
