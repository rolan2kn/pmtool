// Bounding spheres: every point must be covered, and the radius must be the smallest possible
// up to the rounding of the center, which is stored as a point with integer coordinates.
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>
#include "test_runner.h"
#include "../src/BoundingSphere.h"
#include "../src/Polyhedron.h"

namespace {

const double ROUNDING = std::sqrt(3.0) / 2 + 0.01;      // farthest a point can move when rounded

struct Vec { double x, y, z; };
Vec at(int i) { POINT* p = PointRepository::instance()->getPoint(i); return {double(p->x), double(p->y), double(p->z)}; }
Vec minus(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double distance(Vec a, Vec b) { return std::sqrt(dot(minus(a, b), minus(a, b))); }

void checkCovers(BoundingSphereTree& sphere, const std::vector<int>& points, const std::string& what)
{
    check(PointRepository::instance()->getPoint(sphere.getCenter()) != nullptr, what + ": valid center");
    if (PointRepository::instance()->getPoint(sphere.getCenter()) == nullptr)
        return;
    for (int p : points)
        check(distance(at(sphere.getCenter()), at(p)) <= sphere.getRadius() + 1e-3, what + ": covers every point");
}

void checkSphere(BoundingSphereTree& sphere, const std::vector<int>& points, Vec center, double radius, const std::string& what)
{
    checkCovers(sphere, points, what);
    if (PointRepository::instance()->getPoint(sphere.getCenter()) == nullptr)
        return;
    check(distance(at(sphere.getCenter()), center) < 1e-6, what + ": center");
    check(std::fabs(sphere.getRadius() - radius) < 1e-2, what + ": radius");
}

void testTwoPoints()
{
    int a = addPoint(0, 0), b = addPoint(10, 0);
    BoundingSphereTree sphere(a, b);
    checkSphere(sphere, {a, b}, {5, 0, 0}, 5, "two points");
    int c = addPoint(7, 0);
    BoundingSphereTree odd(a, c);           // the exact center, 3.5, cannot be stored
    checkCovers(odd, {a, c}, "two points at an odd distance");
    check(odd.getRadius() <= 3.5 + ROUNDING, "two points at an odd distance: radius");
}

void testThreePoints()
{
    int a = addPoint(0, 0), b = addPoint(10, 0), c = addPoint(0, 10);
    BoundingSphereTree sphere(a, b, c);
    checkSphere(sphere, {a, b, c}, {5, 5, 0}, std::sqrt(50.0), "three points");
    int d = addPoint(20, 0);
    BoundingSphereTree line(a, b, d);
    checkCovers(line, {a, b, d}, "three points on a line");
}

void testFourPoints()
{
    int a = addPoint(0, 0, 0), b = addPoint(10, 0, 0), c = addPoint(0, 10, 0), d = addPoint(0, 0, 10);
    BoundingSphereTree sphere(a, b, c, d);
    checkSphere(sphere, {a, b, c, d}, {5, 5, 5}, std::sqrt(75.0), "four points");
    int e = addPoint(10, 10, 0);
    BoundingSphereTree flat(a, b, c, e);
    checkCovers(flat, {a, b, c, e}, "four points on a plane");
}

void testCenterOfMass()
{
    std::vector<int> points = {addPoint(0, 0), addPoint(10, 0), addPoint(0, 10), addPoint(10, 10)};
    BoundingSphereTree* sphere = BoundingSphereTree().smallCircumSphere(points, points.size());
    checkSphere(*sphere, points, {5, 5, 0}, std::sqrt(50.0), "sphere around the center of mass");
    delete sphere;
    sphere = BoundingSphereTree().smallCircumSphere(std::vector<int>(), 0);
    check(sphere->getRadius() < 0, "no points give an empty sphere");
    delete sphere;
}

void testDestructor()
{
    int a = addPoint(0, 0), b = addPoint(9, 0), c = addPoint(0, 9), d = addPoint(0, 0, 9);
    void* memory = std::malloc(sizeof(BoundingSphereTree));
    for (int count = 1; count <= 4; count++)
    {
        std::memset(memory, 0x55, sizeof(BoundingSphereTree));      // reused memory is not zero
        BoundingSphereTree* sphere = nullptr;
        if (count == 1) sphere = new (memory) BoundingSphereTree(a);
        if (count == 2) sphere = new (memory) BoundingSphereTree(a, b);
        if (count == 3) sphere = new (memory) BoundingSphereTree(a, b, c);
        if (count == 4) sphere = new (memory) BoundingSphereTree(a, b, c, d);
        check(sphere->isLeaf(), "a new sphere has no children");
        sphere->~BoundingSphereTree();
    }
    std::free(memory);
}

// Center of the smallest sphere with all the given points (2 to 4) on its surface
bool circumcenter(const std::vector<Vec>& p, Vec& center)
{
    int n = p.size() - 1;
    double m[3][4];
    for (int i = 0; i < n; i++)
    {
        for (int j = 0; j < n; j++)
            m[i][j] = 2 * dot(minus(p[i + 1], p[0]), minus(p[j + 1], p[0]));
        m[i][3] = dot(minus(p[i + 1], p[0]), minus(p[i + 1], p[0]));
    }
    for (int i = 0; i < n; i++)
    {
        int best = i;
        for (int r = i; r < n; r++)
            if (std::fabs(m[r][i]) > std::fabs(m[best][i])) best = r;
        if (std::fabs(m[best][i]) < 1e-7) return false;
        std::swap(m[i], m[best]);
        for (int r = 0; r < n; r++)
        {
            if (r == i) continue;
            double f = m[r][i] / m[i][i];
            for (int c = 0; c < 4; c++) m[r][c] -= f * m[i][c];
        }
    }
    center = p[0];
    for (int i = 0; i < n; i++)
    {
        Vec v = minus(p[i + 1], p[0]);
        double f = m[i][3] / m[i][i];
        center = {center.x + f * v.x, center.y + f * v.y, center.z + f * v.z};
    }
    return true;
}

// Tries every set of 2 to 4 points: the smallest enclosing sphere is one of those circumspheres
double smallestRadius(const std::vector<int>& points)
{
    int n = points.size();
    double best = 1e30;
    for (int mask = 1; mask < (1 << n); mask++)
    {
        std::vector<Vec> chosen;
        for (int i = 0; i < n; i++)
            if (mask >> i & 1) chosen.push_back(at(points[i]));
        Vec center;
        if (chosen.size() < 2 || chosen.size() > 4 || !circumcenter(chosen, center)) continue;
        double radius = 0;
        for (int p : points) radius = std::max(radius, distance(center, at(p)));
        best = std::min(best, radius);
    }
    return best;
}

void testPointCloud()
{
    std::mt19937 random(3);
    for (int trial = 0; trial < 400; trial++)
    {
        PointRepository::instance()->clear();
        int n = 2 + random() % 8, range = trial % 3 ? 200 : 5;
        std::vector<int> points;
        for (int i = 0; i < n; i++)
            points.push_back(addPoint(random() % range, random() % range, trial % 2 ? random() % range : 0));
        double best = smallestRadius(points);
        if (best > 1e29) continue;          // every point is the same
        BoundingSphereTree* sphere = BoundingSphereTree().buildFromPointCloud(&points);
        checkCovers(*sphere, points, "point cloud");
        check(sphere->getRadius() <= best + ROUNDING, "point cloud: smallest radius");
        delete sphere;
    }
    std::vector<int> many;
    for (int i = 0; i < 5000; i++)
        many.push_back(addPoint(random() % 500, random() % 500, random() % 500));
    BoundingSphereTree* sphere = BoundingSphereTree().buildFromPointCloud(&many);
    checkCovers(*sphere, many, "5000 points");
    delete sphere;
}

void addCube(Polyhedron& cube, int origin, int side)
{
    for (int i = 0; i < 8; i++)
        cube.addVertex(addPoint(origin + (i & 1 ? side : 0), origin + (i & 2 ? side : 0), origin + (i & 4 ? side : 0)));
}

void testContains()
{
    Polyhedron big, small, far;
    addCube(big, 0, 100);
    addCube(small, 40, 10);
    addCube(far, 500, 10);
    check(big.contains(small), "a big cube contains a small one in its middle");
    check(!small.contains(big), "the small cube does not contain the big one");
    check(!big.contains(far), "a cube does not contain a distant one");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["sphere_two_points"] = testTwoPoints;
    tests["sphere_three_points"] = testThreePoints;
    tests["sphere_four_points"] = testFourPoints;
    tests["sphere_center_of_mass"] = testCenterOfMass;
    tests["sphere_destructor"] = testDestructor;
    tests["sphere_point_cloud"] = testPointCloud;
    tests["polyhedron_contains"] = testContains;
    return runTests(tests, argc, argv);
}
