//
// Created by rkindela on 19-07-18.
//

#ifndef PMTOOL_POLYHEDRON_H
#define PMTOOL_POLYHEDRON_H

# include "Polygon.h"
#include <vector>
#include "HalfEdge.h"
#include "BoundingSphere.h"
#include <map>
#include <stack>

using namespace std;

class Polyhedron {
private:
    vector<Face*> faces;
    vector<Vertex*> vertexes;
    vector<HalfEdge*> edges;        // half-edges: every edge of the solid is here twice

    void clear();
public:
    Polyhedron();
    ~Polyhedron();
    // A copy would share the faces, edges and vertices, and both would delete them
    Polyhedron(const Polyhedron&) = delete;
    Polyhedron& operator=(const Polyhedron&) = delete;

    vector<int>* getLink(int point);

    // Each face is the list of its points, as indices of PointRepository, in order around the face.
    // All the faces must turn the same way: counter-clockwise seen from outside.
    // Replaces the current content. If the faces are not a closed solid it returns false and the
    // polyhedron stays empty.
    bool buildFromFaces(const std::vector<std::vector<int>>& faceList);
    void buildFromPoints(std::vector<int> pointcloud);
    int addVertex(int pointIndex);
    int addFace();
    int addEdge(int idxVertex, int idxFace);

    POINT* getPoint(int pos);
    POINT* getPoint(int pos) const;

    int volume(int faceIdx, int pointIdx);

    Face* getFace(int pos);
    Face* getFace(int pos) const;

    Vertex* getVertex(int pos);
    Vertex* getVertex(int pos) const;

    HalfEdge* getEdge(int pos);
    HalfEdge* getEdge(int pos) const;

    int getPointCount() const;
    int getFaceCount() const;
    int getEdgeCount() const;

    bool intersect(const Polyhedron& newPoly);

    bool isRegular();
    // One piece, without holes through it, and with a surface that never touches or crosses itself
    bool isSimple();
    // Simple and without dents. Neither depends on the direction of the faces.
    bool isConvex();
    // npoint is an index of PointRepository. A point on the surface counts as inside.
    bool inside(int npoint);

    bool contains(const Polyhedron& p) const;
    BoundingSphereTree* getBoundingSphere() const;
    float area2();
    // Cuts a convex solid into tetrahedra that fill it and fit face to face, using only its real
    // corners. Returns an empty list if it is not convex. The caller deletes the tetrahedra.
    std::vector<Polyhedron*> triangulate();

    Polyhedron* getDualPolyhedron();
    // The smallest convex solid with all the vertices inside, made of triangles that turn
    // counter-clockwise seen from outside. Its vertices are only the real corners.
    // Returns nullptr if all the points are on one plane. The caller deletes the result.
    Polyhedron* getConvexHull();
    vector<Face*>* giftWrapping();
    vector<Face*>* grahamScan();
    Polyhedron* incremental();

    friend std::ostream& operator<<(std::ostream& os, const Polyhedron* poly);
    friend std::ostream& operator<<(std::ostream& os, const Polyhedron& poly);
};

#endif //PMTOOL_POLYHEDRON_H
