// Polygon::isSimple against known shapes and against a brute-force check of every pair of edges.
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>
#include "test_runner.h"
#include "../src/Polygon.h"

namespace {

typedef long long Int;
typedef std::vector<std::pair<int, int>> Shape;

Int orient(std::pair<int, int> a, std::pair<int, int> b, std::pair<int, int> c)
{
    Int d = Int(b.first - a.first) * (c.second - a.second) - Int(b.second - a.second) * (c.first - a.first);
    return (d > 0) - (d < 0);
}

bool onSegment(std::pair<int, int> a, std::pair<int, int> b, std::pair<int, int> p)
{
    return orient(a, b, p) == 0 && std::min(a.first, b.first) <= p.first && p.first <= std::max(a.first, b.first) &&
           std::min(a.second, b.second) <= p.second && p.second <= std::max(a.second, b.second);
}

bool touch(std::pair<int, int> a, std::pair<int, int> b, std::pair<int, int> c, std::pair<int, int> d)
{
    if (onSegment(a, b, c) || onSegment(a, b, d) || onSegment(c, d, a) || onSegment(c, d, b))
        return true;
    return orient(a, b, c) * orient(a, b, d) < 0 && orient(c, d, a) * orient(c, d, b) < 0;
}

bool simpleByBruteForce(const Shape& s)
{
    int n = s.size();
    for (int i = 0; i < n; i++)
    {
        auto a = s[i], b = s[(i + 1) % n], c = s[(i + 2) % n];
        if (a == b || onSegment(a, b, c) || onSegment(b, c, a))     // empty edge, or folded back on itself
            return false;
        for (int j = i + 2; j < n; j++)
            if ((j + 1) % n != i && touch(a, b, s[j], s[(j + 1) % n]))
                return false;
    }
    return true;
}

// firstIndex > 0 stores other points first, so that point indices differ from positions in the polygon
bool isSimple(const Shape& shape, int firstIndex)
{
    PointRepository::instance()->clear();
    for (int i = 0; i < firstIndex; i++)
        addPoint(900 - 31 * i, 17 * i - 400);
    std::vector<int> indices;
    for (auto& p : shape)
        indices.push_back(addPoint(p.first, p.second));
    Polygon polygon;
    polygon.buildFromPoints(indices);
    return polygon.isSimple();
}

void testKnownShapes()
{
    for (int first : {0, 3})
    {
        std::string where = first ? " (indices from 3)" : " (indices from 0)";
        check(isSimple({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, first), "a square is simple" + where);
        check(isSimple({{0, 10}, {10, 10}, {10, 0}, {0, 0}}, first), "a clockwise square is simple" + where);
        check(isSimple({{0, 0}, {10, 0}, {10, 4}, {4, 4}, {4, 10}, {0, 10}}, first), "an L is simple" + where);
        check(!isSimple({{0, 0}, {10, 10}, {10, 0}, {0, 10}}, first), "a bowtie is not simple" + where);
        check(!isSimple({{0, 10}, {6, -8}, {-10, 3}, {10, 4}, {-6, -8}}, first), "a pentagram is not simple" + where);
        check(!isSimple({{0, 0}, {10, 0}, {5, 0}}, first), "a folded line is not simple" + where);
    }
}

void testAgainstBruteForce()
{
    std::mt19937 random(7);
    int simple = 0, crossed = 0;
    for (int trial = 0; trial < 20000; trial++)
    {
        int n = 3 + random() % 8, range = 3 + random() % 20;     // small ranges give many touching edges
        Shape shape;
        for (int i = 0; i < n; i++)
            shape.push_back({int(random() % range), int(random() % range)});
        bool expected = simpleByBruteForce(shape);
        (expected ? simple : crossed)++;
        if (isSimple(shape, trial % 4) != expected)
        {
            std::string text = expected ? "should be simple:" : "should not be simple:";
            for (auto& p : shape)
                text += " (" + std::to_string(p.first) + "," + std::to_string(p.second) + ")";
            check(false, text);
        }
    }
    for (int trial = 0; trial < 300; trial++)                    // larger polygons, simple by construction
    {
        int n = 20 + random() % 40;
        Shape shape;
        for (int i = 0; i < n; i++)
        {
            double angle = 2 * 3.14159265358979 * i / n, radius = 200 + random() % 700;
            shape.push_back({int(radius * std::cos(angle)), int(radius * std::sin(angle))});
        }
        check(isSimple(shape, trial % 4) == simpleByBruteForce(shape), "star-shaped polygon");
    }
    check(simple > 1000 && crossed > 1000, "the random shapes cover both answers");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["simple_polygon_shapes"] = testKnownShapes;
    tests["simple_polygon_random"] = testAgainstBruteForce;
    return runTests(tests, argc, argv);
}
