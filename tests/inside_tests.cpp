// Polyhedron::inside against solids whose answer is known exactly. The points are integer grids, so
// many of them fall on faces, edges and corners, or in line with them.
#include <algorithm>
#include <functional>
#include <random>
#include <vector>
#include "test_runner.h"
#include "../src/Polyhedron.h"

namespace {

typedef std::vector<std::vector<int>> Faces;
typedef std::function<bool(int, int, int)> Expected;

// Vertical walls and lids over a polygon given counter-clockwise. `first` rotates the lids, which
// changes how they are cut into triangles.
Faces prism(const std::vector<std::pair<int, int>>& base, int z0, int z1, int first = 0)
{
    int n = base.size();
    std::vector<int> low, high;
    for (auto& p : base)
    {
        low.push_back(addPoint(p.first, p.second, z0));
        high.push_back(addPoint(p.first, p.second, z1));
    }
    Faces faces;
    for (int i = 0; i < n; i++)
        faces.push_back({low[i], low[(i + 1) % n], high[(i + 1) % n], high[i]});
    std::rotate(low.begin(), low.begin() + first, low.end());
    std::rotate(high.begin(), high.begin() + first, high.end());
    std::reverse(low.begin(), low.end());
    faces.push_back(low);
    faces.push_back(high);
    return faces;
}

Faces box(int a, int b) { return prism({{a, a}, {b, a}, {b, b}, {a, b}}, a, b); }

void append(Faces& faces, const Faces& more) { faces.insert(faces.end(), more.begin(), more.end()); }

Faces turned(Faces faces)
{
    for (auto& face : faces)
        std::reverse(face.begin(), face.end());
    return faces;
}

std::string text(int x, int y, int z)
{
    return " (" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + ")";
}

void checkGrid(const Faces& faces, int from, int to, const Expected& expected, const std::string& what)
{
    for (int side = 0; side < 2; side++)        // the answer does not depend on the direction of the faces
    {
        Polyhedron solid;
        check(solid.buildFromFaces(side ? turned(faces) : faces), what + ": is built");
        for (int x = from; x <= to; x++)
            for (int y = from; y <= to; y++)
                for (int z = from; z <= to; z++)
                    check(solid.inside(addPoint(x, y, z)) == expected(x, y, z), what + text(x, y, z));
    }
}

bool between(int a, int x, int b) { return a <= x && x <= b; }

void testConvex()
{
    addPoint(77, 77, 77);       // point indices are not positions in the solid
    checkGrid(box(0, 6), -3, 9, [](int x, int y, int z) {
        return between(0, x, 6) && between(0, y, 6) && between(0, z, 6); }, "cube");

    int a = addPoint(0, 0, 0), b = addPoint(6, 0, 0), c = addPoint(0, 6, 0), d = addPoint(0, 0, 6);
    checkGrid({{a, c, b}, {a, b, d}, {b, c, d}, {a, d, c}}, -3, 9, [](int x, int y, int z) {
        return x >= 0 && y >= 0 && z >= 0 && x + y + z <= 6; }, "tetrahedron");
}

void testNotConvex()
{
    for (int first = 0; first < 6; first++)
        checkGrid(prism({{0, 0}, {6, 0}, {6, 2}, {2, 2}, {2, 6}, {0, 6}}, 0, 4, first), -2, 8, [](int x, int y, int z) {
            return between(0, z, 4) && ((between(0, x, 6) && between(0, y, 2)) || (between(0, x, 2) && between(0, y, 6)));
        }, "L shape");
    for (int first = 0; first < 8; first++)
        checkGrid(prism({{0, 0}, {6, 0}, {6, 6}, {4, 6}, {4, 2}, {2, 2}, {2, 6}, {0, 6}}, 1, 4, first), -1, 7, [](int x, int y, int z) {
            return between(1, z, 4) && between(0, x, 6) && between(0, y, 6) && !(x > 2 && x < 4 && y > 2);
        }, "U shape");
}

void testDonut()
{
    int p[4][4];            // corners of the square and of its hole, below and above
    int xy[4][4][2] = {{{0, 0}, {9, 0}, {9, 9}, {0, 9}}, {{3, 3}, {6, 3}, {6, 6}, {3, 6}}};
    for (int ring = 0; ring < 4; ring++)
        for (int i = 0; i < 4; i++)
            p[ring][i] = addPoint(xy[ring % 2][i][0], xy[ring % 2][i][1], ring < 2 ? 0 : 3);
    Faces faces;
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) % 4;
        faces.push_back({p[0][i], p[0][j], p[2][j], p[2][i]});      // outer wall
        faces.push_back({p[1][j], p[1][i], p[3][i], p[3][j]});      // wall of the hole
        faces.push_back({p[2][i], p[2][j], p[3][j], p[3][i]});      // above
        faces.push_back({p[0][j], p[0][i], p[1][i], p[1][j]});      // below
    }
    checkGrid(faces, -2, 11, [](int x, int y, int z) {
        return between(0, z, 3) && between(0, x, 9) && between(0, y, 9) && !(x > 3 && x < 6 && y > 3 && y < 6);
    }, "donut");
}

void testSeveralSurfaces()
{
    Faces two = box(0, 3);
    append(two, box(5, 8));
    checkGrid(two, -1, 9, [](int x, int y, int z) {
        return (between(0, x, 3) && between(0, y, 3) && between(0, z, 3)) ||
               (between(5, x, 8) && between(5, y, 8) && between(5, z, 8)); }, "two cubes");

    Faces hollow = box(0, 9);
    append(hollow, turned(box(3, 6)));
    checkGrid(hollow, -1, 10, [](int x, int y, int z) {
        bool cavity = x > 3 && x < 6 && y > 3 && y < 6 && z > 3 && z < 6;
        return between(0, x, 9) && between(0, y, 9) && between(0, z, 9) && !cavity; }, "cube with an empty center");
}

// A face whose points are not on one plane is the triangles that join its first point to the others
void testBentFace()
{
    Faces bent = box(0, 6);
    int top = bent.back()[2];
    PointRepository::instance()->getPoint(top)->z = 9;
    Faces split = bent;
    std::vector<int> lid = split.back();
    split.pop_back();
    split.push_back({lid[0], lid[1], lid[2]});
    split.push_back({lid[0], lid[2], lid[3]});
    Polyhedron a, b;
    check(a.buildFromFaces(bent) && b.buildFromFaces(split), "bent face: is built");
    int insideCount = 0;
    for (int x = -1; x <= 7; x++)
        for (int y = -1; y <= 7; y++)
            for (int z = -1; z <= 10; z++)
            {
                int p = addPoint(x, y, z);
                bool answer = b.inside(p);
                insideCount += answer;
                check(a.inside(p) == answer, "bent face" + text(x, y, z));
            }
    check(insideCount > 343, "bent face: the raised corner adds points");
}

typedef __int128 Int;
struct Vec { Int x, y, z; };
Vec at(int i) { POINT* p = PointRepository::instance()->getPoint(i); return {p->x, p->y, p->z}; }
int side(int a, int b, int c, int d)
{
    Vec o = at(a), u = at(b), v = at(c), w = at(d);
    u = {u.x - o.x, u.y - o.y, u.z - o.z}; v = {v.x - o.x, v.y - o.y, v.z - o.z}; w = {w.x - o.x, w.y - o.y, w.z - o.z};
    Int volume = u.x * (v.y * w.z - v.z * w.y) - u.y * (v.x * w.z - v.z * w.x) + u.z * (v.x * w.y - v.y * w.x);
    return (volume > 0) - (volume < 0);
}

// Tetrahedra with points right next to their corners, edges and faces
void testRandomTetrahedra()
{
    std::mt19937 random(9);
    int yes = 0, no = 0;
    for (int range : {10, 1000, 100000})
        for (int trial = 0; trial < 400; trial++)
        {
            PointRepository::instance()->clear();
            int p[4];
            auto any = [&] { return int(random() % (2 * range + 1)) - range; };
            for (int& i : p) i = addPoint(any(), any(), any());
            int orientation = side(p[0], p[1], p[2], p[3]);
            if (orientation == 0) continue;
            Polyhedron solid;
            check(solid.buildFromFaces({{p[0], p[2], p[1]}, {p[0], p[1], p[3]}, {p[1], p[2], p[3]}, {p[0], p[3], p[2]}}), "random tetrahedron: is built");
            for (int q = 0; q < 60; q++)
            {
                double w[4], sum = 0;
                for (double& i : w) sum += i = (random() % 3 == 0) ? 0 : random() % 1000;
                if (sum == 0) continue;
                double x = 0, y = 0, z = 0;
                for (int i = 0; i < 4; i++)
                {
                    POINT* c = PointRepository::instance()->getPoint(p[i]);
                    x += c->x * w[i] / sum; y += c->y * w[i] / sum; z += c->z * w[i] / sum;
                }
                int e = addPoint(int(x) + random() % 3 - 1, int(y) + random() % 3 - 1, int(z) + random() % 3 - 1);
                bool expected = side(e, p[1], p[2], p[3]) * orientation >= 0 && side(p[0], e, p[2], p[3]) * orientation >= 0 &&
                                side(p[0], p[1], e, p[3]) * orientation >= 0 && side(p[0], p[1], p[2], e) * orientation >= 0;
                (expected ? yes : no)++;
                check(solid.inside(e) == expected, "random tetrahedron, coordinates up to " + std::to_string(range));
            }
        }
    check(yes > 5000 && no > 5000, "the random points cover both answers");
}

void testNothingToBeInside()
{
    Polyhedron empty, solid;
    int p = addPoint(1, 1, 1);
    check(!empty.inside(p), "nothing is inside an empty polyhedron");
    check(solid.buildFromFaces(box(0, 3)), "cube: is built");
    check(solid.inside(p), "the point is inside the cube");
    check(!solid.inside(-1) && !solid.inside(PointRepository::instance()->getPointCount()), "a point that does not exist is not inside");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["inside_convex"] = testConvex;
    tests["inside_not_convex"] = testNotConvex;
    tests["inside_donut"] = testDonut;
    tests["inside_several_surfaces"] = testSeveralSurfaces;
    tests["inside_bent_face"] = testBentFace;
    tests["inside_random_tetrahedra"] = testRandomTetrahedra;
    tests["inside_nothing"] = testNothingToBeInside;
    return runTests(tests, argc, argv);
}
