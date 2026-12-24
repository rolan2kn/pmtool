//
// Created by rkindela on 19-07-18.
//

#include "Polyhedron.h"
#include "ExactGeometry.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <set>

using namespace exact;

namespace {

Vec toVec(int pointIndex)
{
    POINT* p = PointRepository::instance()->getPoint(pointIndex);
    return {p->x, p->y, p->z};
}

vector<int> getCorners(const Face* face)
{
    vector<int> corners;
    HalfEdge* cursor = face->edge;
    if (cursor == nullptr)
        return corners;
    do {
        corners.push_back(cursor->vertex->pointIndex);
        cursor = cursor->next;
    } while (cursor != face->edge);

    return corners;
}

/**
 * The surface as flat pieces. A flat face is one piece. A face whose points are not on one plane is
 * the triangles that join its first point to the others, the same ones that inside() uses.
 */
vector<Piece> getPieces(const vector<Face*>& faces)
{
    vector<Piece> pieces;
    for (const Face* face: faces)
    {
        Piece whole(getCorners(face), toVec);
        if (whole.isFlat())
        {
            pieces.push_back(whole);
            continue;
        }
        for (size_t i = 1; i+1 < whole.indices.size(); i++)
            pieces.push_back(Piece({whole.indices[0], whole.indices[i], whole.indices[i+1]}, toVec));
    }
    return pieces;
}

// Triangle of a hull under construction, counter-clockwise seen from outside
struct HullFace
{
    int a, b, c;
    Vec corner, normal;

    HullFace(int _a, int _b, int _c): a(_a), b(_b), c(_c), corner(toVec(_a))
    {
        normal = cross(subtract(toVec(b), corner), subtract(toVec(c), corner));
    }

    // Positive in front of the face (outside), 0 on its plane
    Int getSide(const Vec& point) const
    {
        return dot(normal, subtract(point, corner));
    }
};

// Four points that are not on one plane, as the faces of a tetrahedron. Empty if there are none.
vector<HullFace> getFirstTetrahedron(const vector<int>& cloud)
{
    size_t i = 1, count = cloud.size();
    if (count < 4)
        return {};

    int a = cloud[0];
    Vec origin = toVec(a);
    while (i < count && isZero(subtract(toVec(cloud[i]), origin)))
        i++;
    if (i == count)                 // all in the same place
        return {};
    int b = cloud[i];

    while (i < count && isZero(HullFace(a, b, cloud[i]).normal))
        i++;
    if (i == count)                 // all on a line
        return {};
    int c = cloud[i];

    HullFace base(a, b, c);
    while (i < count && base.getSide(toVec(cloud[i])) == 0)
        i++;
    if (i == count)                 // all on a plane
        return {};
    int d = cloud[i];

    if (base.getSide(toVec(d)) > 0)     // the base must look away from the fourth point
        swap(b, c);
    return {HullFace(a, b, c), HullFace(a, d, b), HullFace(b, d, c), HullFace(c, d, a)};
}

vector<HullFace> getHullFaces(const vector<int>& cloud)
{
    vector<HullFace> hull = getFirstTetrahedron(cloud);
    if (hull.empty())
        return hull;

    for (int index: cloud)
    {
        // A face whose plane goes through the point stays. Removing it could leave a border in line
        // with the point, and that would create a triangle without area.
        Vec point = toVec(index);
        set<pair<int, int>> removedEdges;
        for (size_t i = 0; i < hull.size();)
        {
            const HullFace& face = hull[i];
            if (face.getSide(point) <= 0)
            {
                i++;
                continue;
            }
            removedEdges.insert({make_pair(face.a, face.b), make_pair(face.b, face.c), make_pair(face.c, face.a)});
            hull[i] = hull.back();      // the order of the faces does not matter
            hull.pop_back();
        }

        // An edge between two removed faces is there in both directions. The others are the border.
        for (const pair<int, int>& edge: removedEdges)
        {
            if (removedEdges.count(make_pair(edge.second, edge.first)) == 0)
                hull.push_back(HullFace(edge.first, edge.second, index));
        }
    }
    return hull;
}

/**
 * The points where at least three planes of the hull meet. With two planes the point is in the
 * middle of an edge, and with one it is in the middle of a face.
 */
vector<int> getHullCorners(const vector<HullFace>& hull)
{
    map<int, vector<const HullFace*>> planes;       // one face for each different plane at the point
    for (const HullFace& face: hull)
    {
        for (int index: {face.a, face.b, face.c})
        {
            bool repeated = false;
            for (const HullFace* other: planes[index])
                repeated = repeated || (other->getSide(toVec(face.a)) == 0 && other->getSide(toVec(face.b)) == 0 &&
                                        other->getSide(toVec(face.c)) == 0);
            if (!repeated)
                planes[index].push_back(&face);
        }
    }

    vector<int> corners;
    for (auto& item: planes)
    {
        if (item.second.size() >= 3)
            corners.push_back(item.first);
    }
    return corners;
}

}

Polyhedron::Polyhedron():faces(), vertexes(), edges()
{

}

vector<int>* Polyhedron::getLink(int point)
{
    Vertex* v = this->getVertex(point);
    vector<Vertex*>* link = v->getLink();

    std::vector<Vertex*>::iterator begin = link->begin();
    std::vector<Vertex*>::iterator end = link->end();

    vector<int>* linkIndexes = new vector<int>();

    for(auto i = begin; i != end; ++i)
    {
        linkIndexes->push_back((*i)->pointIndex);
    }

    delete link;

    return linkIndexes;
}

Polyhedron::~Polyhedron()
{
    this->clear();
}

void Polyhedron::clear()
{
    for (Face* face: faces)
        delete face;
    for (HalfEdge* edge: edges)
        delete edge;
    for (Vertex* vertex: vertexes)
        delete vertex;

    faces.clear();
    edges.clear();
    vertexes.clear();
}

/**
 * A surface is closed when every edge has exactly two faces, one on each side. Two faces that turn
 * the same way cross their common edge in opposite directions, so each directed edge P->Q must
 * appear once and Q->P must appear too. That single rule finds holes (Q->P is missing), and flipped
 * faces or edges with more than two faces (P->Q is repeated).
 *
 * Everything is checked before creating anything, so a rejected shape leaves nothing to undo.
 */
bool Polyhedron::buildFromFaces(const vector<vector<int>>& faceList)
{
    this->clear();

    map<pair<int, int>, HalfEdge*> directedEdges;       // (P, Q) -> half-edge from P to Q

    for (const vector<int>& points: faceList)
    {
        int count = points.size();
        if (count < 3 || set<int>(points.begin(), points.end()).size() != points.size())
            return false;

        for (int i = 0; i < count; i++)
        {
            if (PointRepository::instance()->getPoint(points[i]) == nullptr)
                return false;

            pair<int, int> edge(points[i], points[(i+1) % count]);
            if (!directedEdges.insert(make_pair(edge, nullptr)).second)
                return false;
        }
    }

    for (auto& item: directedEdges)
    {
        if (directedEdges.count(make_pair(item.first.second, item.first.first)) == 0)
            return false;
    }

    map<int, Vertex*> vertexOfPoint;

    for (const vector<int>& points: faceList)
    {
        Face* face = new Face();
        faces.push_back(face);

        HalfEdge* cursor = face->buildFromPoints(points);
        for (size_t i = 0; i < points.size(); i++)
        {
            // Face creates its own vertices. Here all the faces around a point share one, so that
            // vertexes has each corner of the solid only once.
            Vertex*& shared = vertexOfPoint[points[i]];
            if (shared == nullptr)
            {
                shared = cursor->vertex;
                vertexes.push_back(shared);
            }
            else
            {
                delete cursor->vertex;
                cursor->vertex = shared;
            }

            edges.push_back(cursor);
            directedEdges[make_pair(points[i], points[(i+1) % points.size()])] = cursor;
            cursor = cursor->next;
        }
    }

    for (auto& item: directedEdges)
        item.second->pair = directedEdges[make_pair(item.first.second, item.first.first)];

    return !faces.empty();
}

int Polyhedron::addVertex(int point)
{
    Vertex* v = new Vertex();
    v->pointIndex = point;
    this->vertexes.push_back(v);
    return this->vertexes.size()-1;
}

int Polyhedron::addFace()
{
    Face* f = new Face();
    this->faces.push_back(f);
    return this->faces.size()-1;
}

int Polyhedron::addEdge(int init, int final)
{
    HalfEdge* edge = new HalfEdge();
    this->edges.push_back(edge);
    return edges.size()-1;
}

Vertex* Polyhedron::getVertex(int pos)
{
    if (pos < 0 || pos >= vertexes.size())
        return nullptr;

    return vertexes[pos];
}

Vertex* Polyhedron::getVertex(int pos) const
{
    if (pos < 0 || pos >= vertexes.size())
        return nullptr;

    return vertexes[pos];
}

POINT* Polyhedron::getPoint(int pos)
{
    Vertex* v = this->getVertex(pos);
    if(v == nullptr)
        return nullptr;

    return PointRepository::instance()->getPoint(v->pointIndex);
}

POINT* Polyhedron::getPoint(int pos) const
{
    Vertex* v = this->getVertex(pos);
    if(v == nullptr)
        return nullptr;

    return PointRepository::instance()->getPoint(v->pointIndex);
}

Face* Polyhedron::getFace(int pos)
{
    if(0 > pos || pos >= faces.size())
        return nullptr;
    return faces[pos];
}

Face* Polyhedron::getFace(int pos) const
{
    if(0 > pos || pos >= faces.size())
        return nullptr;
    return faces[pos];
}

HalfEdge* Polyhedron::getEdge(int pos)
{
    if(0 > pos || pos >= edges.size())
        return nullptr;
    return edges[pos];
}

HalfEdge* Polyhedron::getEdge(int pos) const
{
    if(0 > pos || pos >= edges.size())
        return nullptr;
    return edges[pos];
}

int Polyhedron::getPointCount() const
{
    return vertexes.size();
}

int Polyhedron::getFaceCount() const
{
    return faces.size();
}

int Polyhedron::getEdgeCount() const
{
    return edges.size();
}

bool Polyhedron::intersect(const Polyhedron& newPoly)
{
    /**
     *
Idea basica para generalizar el algoritmo de interseccion de poligonos:

	Supongamos que las caras  P y Q
estan orientados ccw y que A y B son los vectores normales de P y Q, respectivamente.

    El algoritmo tiene a A y B "cazandose" uno a otro
respectivamente, ajustando sus velocidades de tal forma
de encontrarse cada vez que P y Q se intersectan.

A y B se representan como vectores y lo clave aqui son las
reglas para avanzar A y B.

La estructura basica del algoritmo es la siguiente:

     Se avanzan las caras P y Q segun condiciones geometricas. y cuando se detecte una interseccion se termina.
     al final es necesario chequear que P no contenga a Q y viceversa
     * */
    if (this->contains(newPoly))
        return true;

    Face* P = faces[0];
    Face* Q = newPoly.faces[0];

    int itP = 0, itQ = 0;

    int n = faces.size(), m = newPoly.faces.size();                  /** indices en P y Q */
    Vector3D *A, *B;            // aristas orientadas en P y Q
    int cross;                  // AxB
    bool bHA, aHB;              // b in H(A), a in H(B)

    /**Inicializacion de variables*/

    do
    {
        /**Calculo de variables claves*/

        A = P->getNormal();
        B = Q->getNormal();

        cross = A->detFromCross(*B); // en 2D AxB = C y C tiene la forma (0,0, Cz), por tanto AxB == Cz
        bHA = P->inLeft(Q); // leftOn
        aHB = Q->inLeft(P); // leftOn

        if (P->areIntersected(Q))
        {
            return true;
        }

        /**Advances Rules*/
        if (cross >= 0)
        {
            if (bHA) {
                P = faces[(++itP)%n];
            }
            else{
                Q = newPoly.faces[(++itQ)%m];
            }
        } else
        {
            if (aHB) {
                Q = newPoly.faces[(++itQ)%m];
            }
            else{
                P = faces[(++itP)%n];
            }
        }
    }
    while((itP < n) || (itQ < m));

    /**Casos especiales*/
    return false;
}

bool Polyhedron::isRegular()
{
    int nedges = edges.size();
    if(nedges == 0)
        return false;
    Vector3D* v = edges[0]->getOrientedVector3D();
    int side = v->squareNorm(), oldside = side;
    for (int i = 1; i < nedges; i++)
    {
        v = edges[i]->getOrientedVector3D();
        side = v->squareNorm();
        if (side != oldside)
            return false;
        oldside = side;
    }
    return true;
}

/**
 * A simple solid has a surface of one piece, without holes through it, that never touches or
 * crosses itself. The first two only depend on how the faces are connected. The last one depends on
 * where they are: pulling a corner through the opposite side changes no connection.
 */
bool Polyhedron::isSimple()
{
    if (faces.empty() || edges.empty())
        return false;
    for (HalfEdge* edge: edges)
    {
        if (edge->pair == nullptr || edge->next == nullptr)     // made with addEdge(), not closed
            return false;
    }

    // One piece: every face can be reached from the first one through its edges
    set<Face*> reached = {faces[0]};
    queue<Face*> pending;
    pending.push(faces[0]);
    while (!pending.empty())
    {
        HalfEdge* first = pending.front()->edge;
        pending.pop();
        HalfEdge* cursor = first;
        do {
            if (reached.insert(cursor->pair->face).second)
                pending.push(cursor->pair->face);
            cursor = cursor->next;
        } while (cursor != first);
    }
    if (reached.size() != faces.size())
        return false;

    // Euler: V - E + F = 2 without holes. Each hole subtracts 2, and each corner where the surface
    // meets itself subtracts 1. Every edge is two half-edges.
    int V = vertexes.size(), E = edges.size()/2, F = faces.size();
    if (V - E + F != 2)
        return false;

    vector<Piece> pieces = getPieces(faces);

    // Cutting bent faces adds edges, and those must not repeat an edge that already exists
    map<pair<int, int>, int> uses;
    for (const Piece& piece: pieces)
    {
        if (!piece.isSimple())
            return false;
        int count = piece.indices.size();
        for (int i = 0; i < count; i++)
        {
            int a = piece.indices[i], b = piece.indices[(i+1) % count];
            if (++uses[make_pair(min(a, b), max(a, b))] > 2)
                return false;
        }
    }

    // Sorted along x, a piece only needs to be compared until the first one that starts after it ends
    sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.low.x < b.low.x; });
    for (size_t i = 0; i < pieces.size(); i++)
    {
        for (size_t j = i+1; j < pieces.size() && pieces[j].low.x <= pieces[i].high.x; j++)
        {
            if (pieces[i].crosses(pieces[j]))
                return false;
        }
    }
    return true;
}

/**
 * A solid is convex when all its vertices are on the same side of the plane of every face, or on
 * it. Checking the vertices and not a center finds small dents, and needs no rounding.
 *
 * Which side it is depends on the direction of the faces, so it only has to be the same for all.
 * isSimple() comes after because a surface that covers the same convex shape twice passes too.
 */
bool Polyhedron::isConvex()
{
    vector<Vec> corners;
    for (Vertex* vertex: vertexes)
        corners.push_back(toVec(vertex->pointIndex));

    bool above = false, below = false;
    for (const Piece& piece: getPieces(faces))
    {
        for (const Vec& corner: corners)
        {
            Int side = dot(piece.normal, subtract(corner, piece.corners[0]));
            above = above || side > 0;
            below = below || side < 0;
            if (above && below)
                return false;
        }
    }
    return this->isSimple();
}

/**
 * Adds the part of the view that every face covers from the point. From inside, the faces cover the
 * whole sphere, 4*pi. From outside, each direction that enters the solid also leaves it, so the
 * fronts and the backs cancel to 0.
 *
 * Why not count the faces crossed by a ray: with integer coordinates the ray often goes through an
 * edge or a corner, and then the count depends on special cases. Here there are none.
 *
 * Only the surface needs its own check, because the sum jumps there. It is done first and with
 * integers, so rounding never decides it.
 */
bool Polyhedron::inside(int npoint)
{
    if (PointRepository::instance()->getPoint(npoint) == nullptr)
        return false;

    long double angle = 0;
    for (Face* face: faces)
    {
        vector<Vec> corners;
        for (int index: getCorners(face))
            corners.push_back(subtract(toVec(index), toVec(npoint)));
        if (corners.empty())            // addFace() creates faces without edges
            continue;

        if (faceHasOrigin(corners))
            return true;

        for (size_t i = 1; i+1 < corners.size(); i++)
            angle += getSolidAngle(corners[0], corners[i], corners[i+1]);
    }

    // 0 or 4*pi, so the limit is in the middle. Negative when the faces are clockwise from outside.
    return fabsl(angle) > 2*acosl(-1.0L);
}

BoundingSphereTree* Polyhedron::getBoundingSphere() const
{

    vector<int> pointCloud;
    int vcount = vertexes.size();
    for( int i = 0; i < vcount; i++)
    {
        pointCloud.push_back(vertexes[i]->pointIndex);
    }

    return BoundingSphereTree().buildFromPointCloud(&pointCloud);
}

bool Polyhedron::contains(const Polyhedron& p) const
{
   // This compares bounding spheres, not the polyhedra: a thin polyhedron can be "contained" by the
   // sphere of another one and still stick out of its faces.
   BoundingSphereTree *outer = this->getBoundingSphere(), *inner = p.getBoundingSphere();
   bool result = outer->hasInside(inner);
   delete outer;
   delete inner;
   return result;
}

float Polyhedron::area2()
{
   int area = 0;
   int faceCount = faces.size();

   for (int i = 0; i < faceCount; i++)
   {
       vector<int>* pointCloud = new vector<int>();
       pointCloud = faces[i]->getVertexesIndices();
       area += PointRepository::instance()->generalArea2(*pointCloud);
       delete pointCloud;
   }

   return area;
}

/**
 * From one corner of a convex solid all the rest can be seen, so joining that corner to every
 * triangle of the surface fills the solid with tetrahedra. The triangles whose plane goes through
 * the corner are left out: their tetrahedra would be flat.
 *
 * The surface is the one of the hull, which for a convex solid is the same solid. Its faces are
 * already triangles, and it has no points in the middle of an edge or of a face.
 *
 * Other solids are not cut because some of them cannot be, unless new points are added (Schonhardt's
 * polyhedron is the smallest one).
 */
std::vector<Polyhedron*> Polyhedron::triangulate()
{
    std::vector<Polyhedron*> tetrahedra;
    if (!this->isConvex())
        return tetrahedra;

    Polyhedron* hull = this->getConvexHull();
    int apex = hull->vertexes[0]->pointIndex;
    for (const Face* face: hull->faces)
    {
        vector<int> t = getCorners(face);
        if (HullFace(t[0], t[1], t[2]).getSide(toVec(apex)) == 0)
            continue;

        Polyhedron* tetrahedron = new Polyhedron();
        tetrahedron->buildFromFaces({{t[0], t[1], t[2]}, {t[0], apex, t[1]}, {t[1], apex, t[2]}, {t[2], apex, t[0]}});
        tetrahedra.push_back(tetrahedron);
    }
    delete hull;
    return tetrahedra;
}

Polyhedron* Polyhedron::getConvexHull()
{
    return this->incremental();
}

/**
 * Starts with a tetrahedron and adds the other points one at a time. A point outside the current
 * hull sees some of its faces from the front. Those are removed, and the hole they leave is closed
 * with triangles from its border to the point. A point that sees no face is inside and changes
 * nothing.
 *
 * Each point is compared with every face, so the time grows with points * faces of the hull.
 */
Polyhedron* Polyhedron::incremental()
{
    vector<int> cloud;
    for (Vertex* vertex: vertexes)
    {
        if (PointRepository::instance()->getPoint(vertex->pointIndex) != nullptr)
            cloud.push_back(vertex->pointIndex);
    }

    vector<HullFace> hull = getHullFaces(cloud);
    vector<int> corners = getHullCorners(hull);

    // A point that was a corner when it was added may end in the middle of a face or of an edge.
    // It does no harm, but then the result would depend on the order of the points. Starting again
    // with only the real corners leaves none of them.
    set<int> used;
    for (const HullFace& face: hull)
        used.insert({face.a, face.b, face.c});
    if (corners.size() < used.size())
        hull = getHullFaces(corners);

    vector<vector<int>> triangles;
    for (const HullFace& face: hull)
        triangles.push_back({face.a, face.b, face.c});

    Polyhedron* result = new Polyhedron();
    if (!result->buildFromFaces(triangles))     // no faces: all the points are on one plane
    {
        delete result;
        return nullptr;
    }
    return result;
}

vector<Face*>* Polyhedron::giftWrapping()
{
    /**
//     *
//    jarvis(S)
//        // S is the set of points
//        pointOnHull = leftmost point in S // which is guaranteed to be part of the CH(S)
//        i = 0
//        repeat
//            P[i] = pointOnHull
//            endpoint = S[0]      // initial endpoint for a candidate edge on the hull
//            for j from 1 to |S|
//                if (endpoint == pointOnHull) or (S[j] is on left of line from P[i] to endpoint)
//                    endpoint = S[j]   // found greater left turn, update endpoint
//            i = i+1
//            pointOnHull = endpoint
//        until endpoint == P[0]      // wrapped around to first hull point
//     */
//
//    int cloudSize = vertexes.size();
//
//    if (cloudSize < 3)
//        return nullptr;
//
//    std::vector<int> pointcloud;
//
//    map<int, Vertex*> vertexPoint; // we create this hash table to access quickly to points
//    for (int i = 0; i < cloudSize;i++) //we found the vertex with this point
//    {
//        vertexPoint.insert(std::make_pair(vertexes[i]->pointIndex, vertexes[i]));
//        pointcloud.push_back(vertexes[i]->pointIndex);
//    }
//
//    int idx = PointRepository::instance()->getLowerMostXCoord(pointcloud);
//
//    int pointOnHull = pointcloud[idx];
//
//    int i = 0, endpoint = 0;
//    std::vector<Face*> inhull;
//    std::stack<HalfEdge*> Q;
//
//    Vertex* vfirst = vertexPoint[pointOnHull];  // we get the most left vertex
//    HalfEdge* hullFace = vfirst->edge;      // and ask him for its edge, this edge belongs to hull
//
//    Q.push(hullFace);
//
//
//    while(!Q.empty())
//    {
//        HalfEdge* e = Q.top();
//        Q.pop();
//
//        Face* f = e->face;
//        int a = f->edge->vertex->pointIndex;
//        int b = f->edge->next->vertex->pointIndex;
//        int c = f->edge->next->next->vertex->pointIndex;
//
//        for (int j = 0; j < cloudSize; j++)
//        {
//            if (PointRepository::instance()->volume6(a, b, c, pointcloud[j]) > 0)
//            {
//                c = pointcloud[j];
//            }
//        }
//    }
//    do
//    {
//        // Add current point to result
//        int hullsize = inhull.size();
//        if (pointOnHull != inhull[hullsize-1]) {
//            inhull.push_back(pointOnHull);
//        }
//        endpoint = pointcloud[0];
//
//        for (int j = 0; j < cloudSize; j++)
//        {
//            if (endpoint == pointOnHull || PointRepository::instance()->area2(inhull[i], endpoint, pointcloud[j]) > 0)
//            {
//                endpoint = pointcloud[j];
//            }
//        }
//
//        ++i;
//        pointOnHull = endpoint;
//
//    } while (i < cloudSize && endpoint != inhull[0]);  // While we don't come to first point
//
//    polygon->buildFromPoints(inhull);
//
//    return polygon;
    return nullptr;
}
vector<Face*>* Polyhedron::grahamScan()
{
    return nullptr;
}

std::ostream& operator<<(std::ostream& os, const Polyhedron* poly)
{
    return os;
}

std::ostream& operator<<(std::ostream& os, const Polyhedron& poly)
{
    return os;
}

