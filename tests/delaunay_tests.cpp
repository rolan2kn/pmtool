// Usage: delaunay_tests [test name]. Exits with 1 when any check fails.
#include <functional>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include "mesh_check.h"
#include "../src/DrawTriangulation.h"
#include "../src/Polygon.h"

using meshcheck::Coord;

namespace {

int failures = 0;

void check(bool ok, const std::string& what)
{
    if (ok)
        return;
    ++failures;
    std::cerr << "  FAIL: " << what << std::endl;
}

std::string label(const char* name, int seed)
{
    std::ostringstream os;
    os << name << " (seed " << seed << "): ";
    return os.str();
}

void clearGlobals()
{
    VertexLocator::instance()->reset();
    PointRepository::instance()->clear();
}

// Mesh with only the super-triangle, starting from clean global state.
struct Mesh
{
    Triangulation triangulation;
    std::vector<int> inserted;

    Mesh() : triangulation(MAX_VALUE)
    {
        clearGlobals();
        triangulation.initData();
    }

    bool add(int x, int y)
    {
        int index = PointRepository::instance()->getPointCount();
        PointRepository::instance()->add(new POINT(x, y));
        inserted.push_back(index);
        return triangulation.addPoint(index);
    }

    void expectValid(const std::string& name)
    {
        std::string problem = meshcheck::findProblem(triangulation, inserted);
        check(problem.empty(), name + problem);
    }
};

int randomCoord(std::mt19937& rng, int limit)
{
    return int(rng() % (2 * limit + 1)) - limit;
}

void testRandomPoints()
{
    for (int seed = 0; seed < 60; seed++)
    {
        std::mt19937 rng(seed);
        Mesh mesh;
        for (int i = 0; i < 50; i++)
        {
            mesh.add(randomCoord(rng, MAX_VALUE), randomCoord(rng, MAX_VALUE));
            mesh.expectValid(label("random", seed));
        }
    }
}

void testPointOnEdge()
{
    Mesh shared;
    shared.add(0, 0);
    shared.add(40, 0);
    shared.add(20, 30);
    check(shared.add(20, 0), "point on a shared edge is inserted");
    shared.expectValid("shared edge: ");

    Mesh border;
    check(border.add(0, -10 * MAX_VALUE), "point on the outer border is inserted");
    border.expectValid("outer border: ");
}

void testDuplicates()
{
    Mesh mesh;
    check(mesh.add(3, 4), "new point returns true");
    int faces = mesh.triangulation.getFacesCount();
    check(!mesh.add(3, 4), "duplicate returns false");
    check(mesh.triangulation.getFacesCount() == faces, "duplicate leaves the mesh unchanged");
    check(!mesh.add(50 * MAX_VALUE, 0), "point outside the mesh returns false");
    mesh.inserted.pop_back();
    mesh.expectValid("duplicates: ");

    for (int seed = 0; seed < 40; seed++)
    {
        std::mt19937 rng(seed);
        Mesh crowded;
        std::set<Coord> seen;
        for (int i = 0; i < 100; i++)
        {
            int x = randomCoord(rng, 5), y = randomCoord(rng, 5);
            check(crowded.add(x, y) == seen.insert(Coord(x, y)).second, label("addPoint result", seed));
        }
        crowded.expectValid(label("crowded", seed));
    }
}

void testGrid()
{
    Mesh mesh;
    for (int y = -50; y <= 50; y += 10)
        for (int x = -50; x <= 50; x += 10)
            mesh.add(x, y);
    mesh.expectValid("grid: ");
}

void expectDrawingValid(const DrawTriangulation& drawing, const std::string& name)
{
    std::vector<int> all;
    for (int i = 0; i < PointRepository::instance()->getPointCount(); i++)
        all.push_back(i);
    std::string problem = meshcheck::findProblem(drawing.getTriangulation(), all);
    check(problem.empty(), name + problem);
}

void testMenuActions()
{
    for (int round = 0; round < 10; round++)
    {
        clearGlobals();
        DrawTriangulation drawing(MAX_VALUE, 500, 500);
        for (int step = 0; step < 4; step++)
        {
            int before = PointRepository::instance()->getPointCount();
            if (step % 2 == 0)
                drawing.addPointCloudToTriangulation();
            else
                drawing.addPointGridToTriangulation();
            check(PointRepository::instance()->getPointCount() > before, "clouds and grids can be repeated");
            expectDrawingValid(drawing, label("menu", round));
        }
        drawing.setMode(DrawTriangulation::MANUAL);
        drawing.reset();
        check(!drawing.isManualMode(), "reset leaves manual mode");
        check(PointRepository::instance()->getPointCount() == 3, "reset removes every point");
        drawing.addPointCloudToTriangulation();
        expectDrawingValid(drawing, label("cloud after reset", round));
    }
}

// Projects a mesh point with an independent copy of the camera model and compares pixels.
void testMouseClicks()
{
    const int sizes[][2] = {{500, 500}, {1000, 400}, {400, 1000}, {1919, 1003}};
    for (const auto& size : sizes)
        for (int camera = 0; camera < 4; camera++)
        {
            clearGlobals();
            DrawTriangulation drawing(MAX_VALUE, size[0], size[1]);
            drawing.setWindowSize(size[0], size[1]);
            for (int i = 0; i < 5 && (camera & 1); i++)
                drawing.keyboard('n', 0, 0);
            for (int i = 0; i < 3 && (camera & 2); i++)
            {
                drawing.arrowKeys(GLUT_KEY_RIGHT, 0, 0);
                drawing.arrowKeys(GLUT_KEY_DOWN, 0, 0);
            }
            // pixels per mesh unit: the shorter side shows 200 units at distance 30
            double scale = std::min(size[0], size[1]) / 200.0 * 30 / drawing.getDistance();
            for (int px = 0; px <= size[0]; px += size[0] / 4)
                for (int py = 0; py <= size[1]; py += size[1] / 4)
                {
                    int x, y;
                    check(drawing.windowToMesh(px, py, x, y), "click is converted");
                    double drawnX = size[0] / 2.0 + (x + drawing.getXi()) * scale;
                    double drawnY = size[1] / 2.0 - (y + drawing.getYi()) * scale;
                    // mesh points are integers, so half a unit of rounding is expected
                    double tolerance = 0.5 * scale + 0.01;
                    check(std::abs(drawnX - px) <= tolerance && std::abs(drawnY - py) <= tolerance,
                          label("point is drawn where the click was", camera));
                }
        }
}

typedef Polygon* (Polygon::*HullFunction)(std::vector<int>);

void testHull(HullFunction function)
{
    const int limits[] = {MAX_VALUE, 4};
    for (int limit : limits)                // spread out, then many aligned points
        for (int offset = 0; offset <= 3; offset += 3)      // indices starting at 0 and at 3
            for (int seed = 0; seed < 100; seed++)
            {
                clearGlobals();
                std::mt19937 rng(seed);
                PointRepository* repo = PointRepository::instance();
                for (int i = 0; i < offset; i++)
                    repo->add(new POINT(-1000 + 500 * i, -1000));

                std::vector<int> indices;
                std::vector<Coord> points;
                for (int i = 0; i < 30; i++)        // duplicates are allowed
                {
                    points.push_back(Coord(randomCoord(rng, limit), randomCoord(rng, limit)));
                    indices.push_back(repo->getPointCount());
                    repo->add(new POINT(points.back().first, points.back().second));
                }

                Polygon source;
                Polygon* hull = (source.*function)(indices);
                check(hull != nullptr, label("hull exists", seed));
                if (hull == nullptr)
                    continue;
                std::vector<int>* corners = hull->getHalfEdge()->face->getVertexesIndices();
                std::vector<Coord> actual;
                for (int index : *corners)
                    actual.push_back(meshcheck::coord(index));
                delete corners;
                // rotate to the smallest corner: the same cyclic order means the same orientation
                std::rotate(actual.begin(), std::min_element(actual.begin(), actual.end()), actual.end());
                check(actual == meshcheck::referenceHull(points), label("hull matches reference", seed));
                check(hull->isConvex(), label("hull is convex", seed));
            }

    clearGlobals();
    std::vector<int> aligned;
    for (int i = 0; i < 5; i++)
    {
        PointRepository::instance()->add(new POINT(i, i));
        aligned.push_back(i);
    }
    Polygon source;
    check((source.*function)(aligned) == nullptr, "aligned points have no hull polygon");
}

}

int main(int argc, char** argv)
{
    std::map<std::string, std::function<void()>> tests;
    tests["random_points"] = testRandomPoints;
    tests["point_on_edge"] = testPointOnEdge;
    tests["duplicates"] = testDuplicates;
    tests["grid"] = testGrid;
    tests["menu_actions"] = testMenuActions;
    tests["mouse_clicks"] = testMouseClicks;
    tests["graham_scan"] = [] { testHull(&Polygon::grahamScan); };
    tests["gift_wrapping"] = [] { testHull(&Polygon::giftWrapping); };
    tests["quick_hull"] = [] { testHull(&Polygon::quickHull); };

    if (argc > 1 && tests.count(argv[1]) == 0)
    {
        std::cerr << "unknown test: " << argv[1] << std::endl;
        return 2;
    }

    std::cout.setstate(std::ios::failbit);      // silence the library's trace output
    for (auto& test : tests)
    {
        if (argc > 1 && test.first != argv[1])
            continue;
        int before = failures;
        test.second();
        std::cerr << (failures == before ? "ok    " : "FAILED ") << test.first << std::endl;
    }
    return failures == 0 ? 0 : 1;
}
