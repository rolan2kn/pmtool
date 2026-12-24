// Polyhedron::buildFromFaces: closed solids are linked correctly, anything else is rejected.
#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <set>
#include <vector>
#include "test_runner.h"
#include "../src/Polyhedron.h"

namespace {

typedef std::vector<std::vector<int>> Faces;

// All the shapes list their faces counter-clockwise seen from outside
Faces tetrahedron()
{
    int a = addPoint(0, 0, 0), b = addPoint(10, 0, 0), c = addPoint(0, 10, 0), d = addPoint(0, 0, 10);
    return {{a, c, b}, {a, b, d}, {b, c, d}, {a, d, c}};
}

Faces cube(int origin = 0)
{
    int p[8];
    for (int i = 0; i < 8; i++)
        p[i] = addPoint(origin + (i & 1 ? 10 : 0), origin + (i & 2 ? 10 : 0), origin + (i & 4 ? 10 : 0));
    return {{p[0], p[2], p[3], p[1]}, {p[4], p[5], p[7], p[6]}, {p[0], p[1], p[5], p[4]},
            {p[2], p[6], p[7], p[3]}, {p[0], p[4], p[6], p[2]}, {p[1], p[3], p[7], p[5]}};
}

// A ring of 6 blocks with a square section
Faces donut()
{
    const int around = 6, section = 4;
    int p[around][section];
    for (int i = 0; i < around; i++)
        for (int j = 0; j < section; j++)
        {
            double angle = 2 * 3.14159265358979 * i / around, radius = (j == 0 || j == 3) ? 200 : 100;
            p[i][j] = addPoint(std::lround(radius * std::cos(angle)), std::lround(radius * std::sin(angle)), j < 2 ? 50 : 0);
        }
    Faces faces;
    for (int i = 0; i < around; i++)
        for (int j = 0; j < section; j++)
        {
            int i2 = (i + 1) % around, j2 = (j + 1) % section;
            faces.push_back({p[i][j], p[i2][j], p[i2][j2], p[i][j2]});
        }
    return faces;
}

void checkEmpty(const Polyhedron& solid, const std::string& what)
{
    check(solid.getFaceCount() == 0 && solid.getEdgeCount() == 0 && solid.getPointCount() == 0, what + ": stays empty");
    check(solid.getFace(0) == nullptr && solid.getEdge(0) == nullptr && solid.getVertex(0) == nullptr,
          what + ": there is no first element");
}

void checkRejected(const Faces& faces, const std::string& what)
{
    Polyhedron solid;
    check(!solid.buildFromFaces(faces), what + ": is rejected");
    checkEmpty(solid, what);
}

void checkBuilt(const Faces& faces, const std::string& what)
{
    Polyhedron solid;
    check(solid.buildFromFaces(faces), what + ": is accepted");

    std::map<int, int> facesAround;
    int corners = 0;
    for (auto& face : faces)
        for (int point : face)
        {
            facesAround[point]++;
            corners++;
        }
    check(solid.getFaceCount() == int(faces.size()), what + ": faces");
    check(solid.getEdgeCount() == corners, what + ": half-edges");
    check(solid.getPointCount() == int(facesAround.size()), what + ": one vertex per point");
    if (solid.getFaceCount() != int(faces.size()))
        return;

    for (size_t f = 0; f < faces.size(); f++)
    {
        std::vector<int>* indices = solid.getFace(f)->getVertexesIndices();
        check(*indices == faces[f], what + ": the face keeps its points in order");
        delete indices;
    }

    std::set<Vertex*> known;
    for (int i = 0; i < solid.getPointCount(); i++)
        known.insert(solid.getVertex(i));
    for (int i = 0; i < solid.getEdgeCount(); i++)
    {
        HalfEdge* e = solid.getEdge(i);
        check(e->pair != nullptr, what + ": every half-edge has a pair");
        if (e->pair == nullptr)
            return;
        check(e->pair->pair == e && e->pair->face != e->face, what + ": pairs point to each other");
        check(e->vertex == e->pair->next->vertex && e->next->vertex == e->pair->vertex, what + ": a pair runs the other way");
        check(known.count(e->vertex) == 1, what + ": half-edges use the vertices of the solid");
    }

    // Walking around a vertex uses next and pair together
    for (int i = 0; i < solid.getPointCount(); i++)
    {
        Vertex* v = solid.getVertex(i);
        check(v->edge != nullptr && v->edge->vertex == v, what + ": a vertex knows an edge that leaves it");
        std::vector<Face*>* around = v->getAdjacentFaces();
        check(int(around->size()) == facesAround[v->pointIndex], what + ": faces around a vertex");
        delete around;
    }
}

void testClosedSolids()
{
    checkBuilt(tetrahedron(), "tetrahedron");
    checkBuilt(cube(), "cube");                 // its points are not the first ones of the repository
    checkBuilt(donut(), "donut");
    Faces two = cube(), other = cube(50);
    two.insert(two.end(), other.begin(), other.end());
    checkBuilt(two, "two separate cubes");
}

void testOpenShapes()
{
    checkRejected({}, "no faces");
    checkRejected({cube()[0]}, "a single face");

    std::mt19937 random(4);
    for (const Faces& solid : {tetrahedron(), cube(), donut()})
        for (size_t f = 0; f < solid.size(); f++)
        {
            Faces hole = solid;
            hole.erase(hole.begin() + f);
            checkRejected(hole, "a missing face");

            Faces flipped = solid;
            std::reverse(flipped[f].begin(), flipped[f].end());
            checkRejected(flipped, "a face that points the other way");

            Faces repeated = solid;
            repeated.push_back(solid[random() % solid.size()]);
            checkRejected(repeated, "a repeated face");
        }

    Faces box = cube();
    int fin = addPoint(-5, -5, -5);
    box.push_back({box[0][0], box[0][1], fin});
    checkRejected(box, "an edge shared by three faces");
}

void testBadFaces()
{
    Faces box = cube();
    int points = PointRepository::instance()->getPointCount();

    Faces unknown = box;
    for (auto& face : unknown)
        for (int& point : face)
            if (point == box[0][0]) point = points;
    checkRejected(unknown, "a point that does not exist");

    Faces negative = box;
    for (auto& face : negative)
        for (int& point : face)
            if (point == box[0][0]) point = -1;
    checkRejected(negative, "a negative point index");

    Faces twoPoints = box;
    twoPoints.push_back({box[0][0], box[0][3]});        // closed edge by edge, but not a face
    checkRejected(twoPoints, "a face with two points");
    twoPoints.push_back({});
    checkRejected(twoPoints, "a face without points");

    int a = box[0][0], b = box[0][1], c = box[0][2], d = box[1][0], e = box[1][1];
    checkRejected({{a, b, c, a, d, e}, {c, b, a, e, d, a}}, "a face that visits a point twice");
}

void testRebuild()
{
    Polyhedron solid;
    Faces box = cube(), pyramid = tetrahedron();
    check(solid.buildFromFaces(box) && solid.buildFromFaces(pyramid), "both solids are accepted");
    check(solid.getFaceCount() == 4 && solid.getEdgeCount() == 12 && solid.getPointCount() == 4, "the second replaces the first");

    box.pop_back();
    check(!solid.buildFromFaces(box), "an open box is rejected");
    checkEmpty(solid, "after a rejected shape");
}

}

int main(int argc, char** argv)
{
    Tests tests;
    tests["polyhedron_closed_solids"] = testClosedSolids;
    tests["polyhedron_open_shapes"] = testOpenShapes;
    tests["polyhedron_bad_faces"] = testBadFaces;
    tests["polyhedron_rebuild"] = testRebuild;
    return runTests(tests, argc, argv);
}
