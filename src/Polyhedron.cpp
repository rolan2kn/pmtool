//
// Created by rkindela on 19-07-18.
//

#include "Polyhedron.h"
#include <cmath>
#include <set>

namespace {

// Products of three coordinates do not fit in an int, and 128 bits never overflow with them
typedef __int128 Int;

struct Vec
{
    Int x, y, z;
};

Vec cross(const Vec& a, const Vec& b)
{
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}

Int dot(const Vec& a, const Vec& b)
{
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Vec minus(const Vec& a, const Vec& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

bool isZero(const Vec& a)
{
    return a.x == 0 && a.y == 0 && a.z == 0;
}

/**
 * The functions below receive the corners of a face relative to the query point, so the query point
 * is always the origin.
 */

// The origin is between a and b when they point in opposite directions
bool segmentHasOrigin(const Vec& a, const Vec& b)
{
    return isZero(cross(a, b)) && dot(a, b) <= 0;
}

bool faceHasOrigin(const vector<Vec>& face)
{
    int count = face.size();
    for (int i = 0; i < count; i++)
    {
        if (segmentHasOrigin(face[i], face[(i+1) % count]))
            return true;
    }

    // Twice the area vector of the face: unlike the cross product of the first two edges, it is
    // right for a face with a notch or with three points in line
    Vec normal = {0, 0, 0};
    for (int i = 0; i < count; i++)
    {
        Vec c = cross(minus(face[i], face[0]), minus(face[(i+1) % count], face[0]));
        normal = {normal.x + c.x, normal.y + c.y, normal.z + c.z};
    }

    bool flat = true;
    for (const Vec& corner: face)
        flat = flat && dot(normal, minus(corner, face[0])) == 0;

    if (!flat)
    {
        // Not on one plane: its surface is the same triangles that getSolidAngle() uses
        for (int i = 1; i+1 < count; i++)
        {
            if (faceHasOrigin({face[0], face[i], face[i+1]}))
                return true;
        }
        return false;
    }

    if (isZero(normal) || dot(normal, face[0]) != 0)        // no area, or the plane misses the origin
        return false;

    // Seen along the axis where the face looks largest, this is the 2D problem: count the edges
    // crossed by a ray. It is exact here, and the points on an edge were found above.
    Int nx = normal.x < 0 ? -normal.x : normal.x;
    Int ny = normal.y < 0 ? -normal.y : normal.y;
    Int nz = normal.z < 0 ? -normal.z : normal.z;
    Int Vec::*u = &Vec::x, Vec::*v = &Vec::y;
    if (nx >= ny && nx >= nz)
        u = &Vec::z;
    else if (ny >= nz)
        v = &Vec::z;

    bool inside = false;
    for (int i = 0; i < count; i++)
    {
        const Vec &a = face[i], &b = face[(i+1) % count];
        if ((a.*v > 0) != (b.*v > 0))
        {
            Int turn = a.*u * (b.*v) - a.*v * (b.*u);
            if ((turn > 0) == (b.*v > a.*v))
                inside = !inside;
        }
    }
    return inside;
}

/**
 * Part of the view that the triangle a, b, c covers from the origin, from -2*pi to 2*pi. The sign
 * tells which side of the triangle is seen. (Van Oosterom and Strackee, 1983)
 */
long double getSolidAngle(const Vec& a, const Vec& b, const Vec& c)
{
    Int volume = dot(a, cross(b, c));
    if (volume == 0)            // seen edge-on: it covers nothing
        return 0;

    long double la = sqrtl(dot(a, a)), lb = sqrtl(dot(b, b)), lc = sqrtl(dot(c, c));
    long double divisor = la*lb*lc + dot(a, b)*lc + dot(a, c)*lb + dot(b, c)*la;
    return 2*atan2l(volume, divisor);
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

bool Polyhedron::isSimple()
{
    //check simplicity of polyhedron using Euler characteristics
    // V - F + E = 2
    return true;
}

bool Polyhedron::isConvex()
{
    int count = vertexes.size();
    int numfaces = faces.size();
    if (numfaces == 0 || count == 0)
        return false;

    POINT* centroid = new POINT();
    for(int i = 0; i<count;i++) // find the centroid of polyhedron
    {
        Vertex* v = vertexes[i];
        POINT* p = PointRepository::instance()->getPoint(v->pointIndex);
        centroid->x += p->x;
        centroid->y += p->y;
        centroid->z += p->z;
    }
    int div = count == 0 ? 1 : count;
    centroid->x /= div;
    centroid->y /= div;
    centroid->z /= div;

    PointRepository::instance()->add(centroid); // add to repository and count is it index because centroid is the last point

    bool sign = true, oldsign = true;
    Face* f = faces[0];                 // as all face is oriented, we just need the first three vertex to check
    int a = f->edge->vertex->pointIndex;
    int b = f->edge->next->vertex->pointIndex;
    int c = f->edge->next->next->vertex->pointIndex;
    int d = count;

    sign = (PointRepository::instance()->volume6(a, b, c, d) >= 0);
    oldsign = sign;
    for(int i = 1; i < numfaces;i++)        // for any face we check the volume orientation all of this will be the same sign
    {
        Face* f = faces[i];                 // as all face is oriented, we just need the first three vertex to check
        int a = f->edge->vertex->pointIndex;
        int b = f->edge->next->vertex->pointIndex;
        int c = f->edge->next->next->vertex->pointIndex;

        sign = PointRepository::instance()->volume6(a, b, c, d) >= 0;
        if (sign != oldsign) {
            PointRepository::instance()->remove(d);
            return false;
        }
        oldsign = sign;
    }
    return true;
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
    POINT* point = PointRepository::instance()->getPoint(npoint);
    if (point == nullptr)
        return false;

    long double angle = 0;
    for (Face* face: faces)
    {
        vector<Vec> corners;
        HalfEdge* cursor = face->edge;
        if (cursor == nullptr)          // addFace() creates faces without edges
            continue;
        do {
            POINT* p = PointRepository::instance()->getPoint(cursor->vertex->pointIndex);
            corners.push_back({Int(p->x) - point->x, Int(p->y) - point->y, Int(p->z) - point->z});
            cursor = cursor->next;
        } while (cursor != face->edge);

        if (faceHasOrigin(corners))
            return true;

        for (size_t i = 1; i+1 < corners.size(); i++)
            angle += getSolidAngle(corners[0], corners[i], corners[i+1]);
    }

    // 0 or 4*pi, so the limit is in the middle. Negative when the faces are clockwise from outside.
    return fabsl(angle) > 2*acosl(-1.0L);
}

int Polyhedron::pointIntersections(int npoint)
{
    /**
     *  1) Draw a horizontal line from npoint to infinity

        1) Count the number of times the line intersects with polyhedron faces.

        2) A point is inside the polyhedron if either count of intersections is odd or
           point lies on a face of polyhedron.  If none of the conditions is true, then
           point lies outside polyhedron
     */
    int nfaces = faces.size();
    if (nfaces == 0)
        return false;

    POINT* point = this->getPoint(npoint);
    PointRepository::instance()->add(new POINT(2147483647, point->y));
    int end = PointRepository::instance()->getPointCount()-1;

    int intersectionsNumber = 0;
    for (int i = 0; i < nfaces; i++)
    {
        Face* f = faces[i];
        if (f->intersectWithSegment(npoint, end))
            ++intersectionsNumber;
    }

    return intersectionsNumber;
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

bool Polyhedron::left(int npoint)
{
    return (pointIntersections(npoint) % 2) == 0;
}

bool Polyhedron::rigth(int npoint)
{
    return pointIntersections(npoint) == 0;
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

std::vector<Polyhedron*> Polyhedron::triangulate()
{
    return std::vector<Polyhedron*>();
}

vector<Face*>* Polyhedron::getConvexHull()
{
    return this->giftWrapping();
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

