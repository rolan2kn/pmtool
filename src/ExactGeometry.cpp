#include "ExactGeometry.h"
#include <algorithm>
#include <cmath>

using namespace std;

namespace exact {

static int sign(Int value)
{
    return (value > 0) - (value < 0);
}

Vec cross(const Vec& a, const Vec& b)
{
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}

Int dot(const Vec& a, const Vec& b)
{
    return a.x*b.x + a.y*b.y + a.z*b.z;
}

Vec subtract(const Vec& a, const Vec& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

static bool isZero(const Vec& a)
{
    return a.x == 0 && a.y == 0 && a.z == 0;
}

// Twice the area vector of the polygon: unlike the cross product of the first two edges, it is right
// for a polygon with a notch or with three points in line
static Vec getNormal(const vector<Vec>& corners)
{
    Vec normal = {0, 0, 0};
    for (size_t i = 1; i+1 < corners.size(); i++)
    {
        Vec c = cross(subtract(corners[i], corners[0]), subtract(corners[i+1], corners[0]));
        normal = {normal.x + c.x, normal.y + c.y, normal.z + c.z};
    }
    return normal;
}

static bool isFlat(const vector<Vec>& corners, const Vec& normal)
{
    for (const Vec& corner: corners)
    {
        if (dot(normal, subtract(corner, corners[0])) != 0)
            return false;
    }
    return true;
}

// Coordinates to see the polygon in 2D, along the axis where it looks largest
static void getProjection(const Vec& normal, Int Vec::*& u, Int Vec::*& v)
{
    Int nx = normal.x < 0 ? -normal.x : normal.x;
    Int ny = normal.y < 0 ? -normal.y : normal.y;
    Int nz = normal.z < 0 ? -normal.z : normal.z;
    u = &Vec::x;
    v = &Vec::y;
    if (nx >= ny && nx >= nz)
        u = &Vec::z;
    else if (ny >= nz)
        v = &Vec::z;
}

// The origin is between a and b when they point in opposite directions
static bool segmentHasOrigin(const Vec& a, const Vec& b)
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

    Vec normal = getNormal(face);
    if (!isFlat(face, normal))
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

    // This is the 2D problem: count the edges crossed by a ray. It is exact here, and the points on
    // an edge were found above.
    Int Vec::*u, Vec::*v;
    getProjection(normal, u, v);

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

Piece::Piece(const vector<int>& _indices, const function<Vec(int)>& position): indices(_indices)
{
    for (int index: indices)
        corners.push_back(position(index));

    normal = getNormal(corners);
    getProjection(normal, u, v);

    low = high = corners.empty() ? Vec{0, 0, 0} : corners[0];
    for (const Vec& c: corners)
    {
        low = {min(low.x, c.x), min(low.y, c.y), min(low.z, c.z)};
        high = {max(high.x, c.x), max(high.y, c.y), max(high.z, c.z)};
    }
}

bool Piece::isFlat() const
{
    return exact::isFlat(corners, normal);
}

/**
 * The next three receive the point multiplied by `scale`. The point where an edge goes through a
 * plane is a fraction, and keeping its divisor apart makes the answers exact.
 */

// Side of the point from the line a->b, seen in the projection
int Piece::getTurn(const Vec& a, const Vec& b, const Vec& point, Int scale) const
{
    return sign((b.*u - a.*u) * (point.*v - a.*v*scale) - (b.*v - a.*v) * (point.*u - a.*u*scale));
}

bool Piece::isOnEdge(int edge, const Vec& point, Int scale) const
{
    const Vec &a = corners[edge], &b = corners[(edge+1) % corners.size()];
    return getTurn(a, b, point, scale) == 0 &&
           min(a.*u, b.*u)*scale <= point.*u && point.*u <= max(a.*u, b.*u)*scale &&
           min(a.*v, b.*v)*scale <= point.*v && point.*v <= max(a.*v, b.*v)*scale;
}

// The point must be on the plane of the piece. The border counts.
bool Piece::hasPoint(const Vec& point, Int scale) const
{
    bool inside = false;
    for (size_t i = 0; i < corners.size(); i++)
    {
        if (isOnEdge(i, point, scale))
            return true;
        const Vec &a = corners[i], &b = corners[(i+1) % corners.size()];
        bool up = b.*v*scale > point.*v;
        if ((a.*v*scale > point.*v) != up && (getTurn(a, b, point, scale) > 0) == up)
            inside = !inside;
    }
    return inside;
}

bool Piece::hasIndex(int index) const
{
    return find(indices.begin(), indices.end(), index) != indices.end();
}

bool Piece::hasEdge(int a, int b) const
{
    int count = indices.size();
    for (int i = 0; i < count; i++)
    {
        int c = indices[i], d = indices[(i+1) % count];
        if ((a == c && b == d) || (a == d && b == c))
            return true;
    }
    return false;
}

bool Piece::isSimple() const
{
    if (isZero(normal))
        return false;

    int count = corners.size();
    for (int i = 0; i < count; i++)
    {
        const Vec &a = corners[i], &b = corners[(i+1) % count], &c = corners[(i+2) % count];
        if (isZero(subtract(a, b)) || isOnEdge(i, c, 1) || isOnEdge((i+1) % count, a, 1))   // folded back
            return false;

        for (int j = i+2; j < count; j++)
        {
            if ((j+1) % count == i)
                continue;
            const Vec &d = corners[j], &e = corners[(j+1) % count];
            if (isOnEdge(i, d, 1) || isOnEdge(i, e, 1) || isOnEdge(j, a, 1) || isOnEdge(j, b, 1))
                return false;
            if (getTurn(a, b, d, 1) != getTurn(a, b, e, 1) && getTurn(d, e, a, 1) != getTurn(d, e, b, 1))
                return false;
        }
    }
    return true;
}

/**
 * Whether the edge from a to b, at positions p and q, touches this piece anywhere apart from the
 * corners and edges that both share.
 */
bool Piece::isCrossedByEdge(int a, int b, const Vec& p, const Vec& q) const
{
    if (hasEdge(a, b))
        return false;

    Int dp = dot(normal, subtract(p, corners[0])), dq = dot(normal, subtract(q, corners[0]));
    if (sign(dp)*sign(dq) > 0)
        return false;

    if (dp == 0 && !hasIndex(a) && hasPoint(p, 1))
        return true;
    if (dq == 0 && !hasIndex(b) && hasPoint(q, 1))
        return true;

    if (dp != 0 && dq != 0)         // it goes through the plane between p and q
    {
        Int scale = dp - dq;
        Vec point = {q.x*dp - p.x*dq, q.y*dp - p.y*dq, q.z*dp - p.z*dq};
        if (scale < 0)
        {
            scale = -scale;
            point = {-point.x, -point.y, -point.z};
        }
        return hasPoint(point, scale);
    }
    if (dp != 0 || dq != 0)         // only one end is on the plane, and it was checked above
        return false;

    // The edge is on the plane. If it neither crosses the border nor goes over a corner, then it is
    // all inside or all outside, and its middle point tells which.
    int count = corners.size();
    Int length = dot(subtract(q, p), subtract(q, p));
    for (int i = 0; i < count; i++)
    {
        const Vec &c = corners[i], &d = corners[(i+1) % count];
        Int along = dot(subtract(c, p), subtract(q, p));
        if (getTurn(p, q, c, 1) == 0 && along > 0 && along < length)
            return true;
        if (getTurn(p, q, c, 1)*getTurn(p, q, d, 1) < 0 && getTurn(c, d, p, 1)*getTurn(c, d, q, 1) < 0)
            return true;
    }
    return hasPoint({p.x + q.x, p.y + q.y, p.z + q.z}, 2);
}

/**
 * Whether two pieces touch anywhere apart from the corners and edges that they share.
 *
 * If two flat polygons touch, then an edge of one of them touches the other, so it is enough to
 * check edges. The exceptions are the contacts that end at shared corners, at the end.
 */
bool Piece::crosses(const Piece& other) const
{
    if (low.x > other.high.x || other.low.x > high.x || low.y > other.high.y || other.low.y > high.y ||
        low.z > other.high.z || other.low.z > high.z)
        return false;

    int count = indices.size(), otherCount = other.indices.size();
    vector<int> shared;
    bool sameCorners = count == otherCount;
    for (int i = 0; i < count; i++)
    {
        int next = (i+1) % count;
        if (other.isCrossedByEdge(indices[i], indices[next], corners[i], corners[next]))
            return true;
        if (other.hasIndex(indices[i]))
            shared.push_back(i);
        sameCorners = sameCorners && other.hasEdge(indices[i], indices[next]);
    }
    if (sameCorners)                // the same polygon twice: all its edges are shared
        return true;

    for (int i = 0; i < otherCount; i++)
    {
        int next = (i+1) % otherCount;
        if (isCrossedByEdge(other.indices[i], other.indices[next], other.corners[i], other.corners[next]))
            return true;
    }

    // Two polygons can cross along the line between two shared corners. No edge shows it.
    for (size_t i = 0; i < shared.size(); i++)
    {
        for (size_t j = i+1; j < shared.size(); j++)
        {
            int a = indices[shared[i]], b = indices[shared[j]];
            const Vec &p = corners[shared[i]], &q = corners[shared[j]];
            if (hasEdge(a, b) && other.hasEdge(a, b))
                continue;

            bool cornerBetween = false;     // then the parts on each side of it are checked instead
            for (int k: shared)
            {
                Int along = dot(subtract(corners[k], p), subtract(q, p));
                cornerBetween = cornerBetween || (isZero(cross(subtract(corners[k], p), subtract(q, p))) &&
                                                  along > 0 && along < dot(subtract(q, p), subtract(q, p)));
            }
            Vec middle = {p.x + q.x, p.y + q.y, p.z + q.z};
            if (!cornerBetween && hasPoint(middle, 2) && other.hasPoint(middle, 2))
                return true;
        }
    }
    return false;
}

}
