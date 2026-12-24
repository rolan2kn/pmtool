//
// Created by rolo on 29-08-18.
//

#include "BoundingSphere.h"
#include <algorithm>
#include <cmath>
#include <random>
#include "PointRepository.h"

namespace {

struct Ball
{
    double x, y, z, squareRadius;       // squareRadius < 0 is an empty ball

    double squareDistance(const POINT& p) const
    {
        return (p.x-x)*(p.x-x) + (p.y-y)*(p.y-y) + (p.z-z)*(p.z-z);
    }
    // The tolerance keeps rounding errors from treating a point on the surface as an outside one
    bool hasInside(const POINT& p) const
    {
        return squareDistance(p) <= squareRadius + 1e-7*(1 + squareRadius);
    }
};

/**
 * Smallest ball with up to four points on its surface.
 *
 * With q0 as origin and v_i = q_i - q0, the center is a combination of the v_i that satisfies
 * 2 * center . v_i = v_i . v_i. Working with combinations gives the right center for two points in
 * a line and three in a plane too. A point that adds no new direction (repeated, or aligned with
 * the previous ones) has no such ball and is skipped.
 */
Ball circumscribedBall(const vector<POINT>& q)
{
    if (q.empty())
        return {0, 0, 0, -1};

    double axis[3][3], cx = 0, cy = 0, cz = 0;      // orthogonal directions found so far
    int dimension = 0;

    for (size_t i = 1; i < q.size(); i++)
    {
        double v[3] = {double(q[i].x) - q[0].x, double(q[i].y) - q[0].y, double(q[i].z) - q[0].z};
        double square = v[0]*v[0] + v[1]*v[1] + v[2]*v[2];
        double w[3] = {v[0], v[1], v[2]};
        for (int d = 0; d < dimension; d++)
        {
            double* a = axis[d];
            double f = (w[0]*a[0] + w[1]*a[1] + w[2]*a[2]) / (a[0]*a[0] + a[1]*a[1] + a[2]*a[2]);
            for (int k = 0; k < 3; k++)
                w[k] -= f*a[k];
        }
        double rest = w[0]*w[0] + w[1]*w[1] + w[2]*w[2];
        if (dimension == 3 || rest <= 1e-12*square || rest == 0)
            continue;

        // Move along the new direction only: distances to the previous points stay equal
        double f = (square/2 - (cx*v[0] + cy*v[1] + cz*v[2])) / rest;
        cx += f*w[0];
        cy += f*w[1];
        cz += f*w[2];
        for (int k = 0; k < 3; k++)
            axis[dimension][k] = w[k];
        dimension++;
    }
    return {q[0].x + cx, q[0].y + cy, q[0].z + cz, cx*cx + cy*cy + cz*cz};
}

/**
 * Welzl's algorithm: smallest ball around the first `count` points with `surface` on its surface.
 * A point outside the ball of the previous ones must be on the surface of the new ball. That fixes
 * one more point per level, so the recursion is never deeper than four.
 */
Ball smallestBall(const vector<POINT>& points, size_t count, vector<POINT>& surface)
{
    Ball ball = circumscribedBall(surface);
    if (surface.size() == 4)
        return ball;

    for (size_t i = 0; i < count; i++)
    {
        if (ball.squareRadius >= 0 && ball.hasInside(points[i]))
            continue;
        surface.push_back(points[i]);
        ball = smallestBall(points, i, surface);
        surface.pop_back();
    }
    return ball;
}

vector<POINT> getPoints(const vector<int>& indices)
{
    vector<POINT> points;
    for (int index: indices)
    {
        POINT* p = PointRepository::instance()->getPoint(index);
        if (p != nullptr)
            points.push_back(*p);
    }
    return points;
}

}

BoundingSphereTree::BoundingSphereTree(float _radius, int _center)
: radius(_radius), center(_center)
{
    for (int i = 0; i < 4; i++)
        this->childs[i] = nullptr;
}

BoundingSphereTree::BoundingSphereTree() : radius(-1), center(-1)
{
    for (int i = 0; i < 4; i++)
        this->childs[i] = nullptr;
}

BoundingSphereTree::BoundingSphereTree(const BoundingSphereTree &bS) : radius(bS.radius), center(bS.center)
{
    for (int i = 0; i < 4; i++)
        this->childs[i] = bS.childs[i];
}

BoundingSphereTree::BoundingSphereTree(int pointO) : BoundingSphereTree()
{
    radius = 0 + radiusEpsilon;
    center = pointO;
}

BoundingSphereTree::BoundingSphereTree(int pointO, int pointA) : BoundingSphereTree()
{
    vector<int> points = {pointO, pointA};
    Ball ball = circumscribedBall(getPoints(points));
    setCenter(ball.x, ball.y, ball.z, points);
}

BoundingSphereTree::BoundingSphereTree(int pO, int pA,  int pB) : BoundingSphereTree()
{
    vector<int> points = {pO, pA, pB};
    Ball ball = circumscribedBall(getPoints(points));
    setCenter(ball.x, ball.y, ball.z, points);
}

BoundingSphereTree::BoundingSphereTree(int pO, int pA, int pB, int pC) : BoundingSphereTree()
{
    vector<int> points = {pO, pA, pB, pC};
    Ball ball = circumscribedBall(getPoints(points));
    setCenter(ball.x, ball.y, ball.z, points);
}

void BoundingSphereTree::setCenter(double x, double y, double z, const vector<int>& points)
{
    POINT* rounded = new POINT(lround(x), lround(y), lround(z));
    center = PointRepository::instance()->getPointCount();
    PointRepository::instance()->add(rounded);

    double farthest = 0;
    for (const POINT& p: getPoints(points))
    {
        double dx = double(p.x) - rounded->x, dy = double(p.y) - rounded->y, dz = double(p.z) - rounded->z;
        farthest = std::max(farthest, dx*dx + dy*dy + dz*dz);
    }
    radius = sqrt(farthest) + radiusEpsilon;
}

int BoundingSphereTree::distanceToPoint(int point)
{
    return PointRepository::instance()->squareMagnitude(this->center, point);
}

/**
 * Smallest sphere around the first p points of P
 */
BoundingSphereTree* BoundingSphereTree::miniCircumSphere(vector<int> P, unsigned int p)
{
    if (p < P.size())
        P.resize(p);

    BoundingSphereTree* MB = new BoundingSphereTree();
    vector<POINT> points = getPoints(P), surface;
    if (points.empty())
        return MB;

    // In random order few points fall outside the current ball, which makes the expected time linear.
    // The seed is fixed so that the same points always give the same sphere.
    std::shuffle(points.begin(), points.end(), std::mt19937(1));
    Ball ball = smallestBall(points, points.size(), surface);
    MB->setCenter(ball.x, ball.y, ball.z, P);

    return MB;
}

/**
 * Sphere centered at the center of mass of the first p points: larger than the smallest one, but
 * cheaper to compute.
 */
BoundingSphereTree* BoundingSphereTree::smallCircumSphere(vector<int> P, unsigned int p)
{
    if (p < P.size())
        P.resize(p);
    if (P.empty())
        return new BoundingSphereTree();

    int center = PointRepository::instance()->getCentralPointPosition(P, P.size());
    float radius = -1;

    for (int point: P)
    {
        int d2 = PointRepository::instance()->squareMagnitude(point, center);

        if (d2 > radius)
            radius = d2;
    }

    return new BoundingSphereTree(sqrtf(radius) + radiusEpsilon, center);
}

BoundingSphereTree* BoundingSphereTree::buildFromPointCloud(vector<int> *points)
{
    /**
     * Based on https://gamedev.stackexchange.com/questions/162731/welzl-algorithm-to-find-the-smallest-bounding-sphere
     * */

    return this->miniCircumSphere(*points, points->size());
}

BoundingSphereTree::~BoundingSphereTree()
{
    //todo
    if (this->isLeaf())
        return;

    for (int i = 0; i < 4; i++)
    {
        if (this->childs[i] != nullptr)
            delete this->childs[i];
    }

}

bool BoundingSphereTree::isLeaf()
{
    bool noChild = false;
    int i = 0;
    while(!noChild && i < 4)
    {
        noChild = (this->childs[i] != nullptr); // this check if every child is null
        i++;
    }

    return !noChild;
}

bool BoundingSphereTree::hasInside(BoundingSphereTree* BoundingSphereTree)
{
    /**
     * One sphere with radius R1 y center C1 is inside other sphere with radius R2 y Center C2
     * if and only if:
     *
     * |C2 - C1| + R1 < R2
     *
     * or |C2 - C1| < R2-R1
     *
     * R2-R1 must be positive: squaring it would also accept the larger sphere as the inner one.
     *
     * **/
    if(BoundingSphereTree == nullptr)
        return false;

    float radius_difference = this->radius - BoundingSphereTree->getRadius();

    float centerSquareDistance = PointRepository::instance()->squareMagnitude(this->center, BoundingSphereTree->center);

    return radius_difference > 0 && centerSquareDistance < (radius_difference*radius_difference);
}

bool BoundingSphereTree::intersects(BoundingSphereTree* BoundingSphereTree)
{
    /**
     * One sphere with radius R1 y center C1 intersect other sphere with radius R2 y Center C2
     * if and only if:
     *
     * |C2 - C1| < R2+R1
     * **/
    if(BoundingSphereTree == nullptr)
        return false;


    float centerSquareDistance = PointRepository::instance()->squareMagnitude(this->center, BoundingSphereTree->center);

    float radius_sum = this->radius + BoundingSphereTree->getRadius();

    if (centerSquareDistance < (radius_sum*radius_sum)) // one sphere is content in other
        return true;

    return false;
}

BoundingSphereTree& BoundingSphereTree::operator=(const BoundingSphereTree &bS)
{
    this->radius = bS.radius;
    this->center = bS.center;

    for (int i = 0; i > 4; i++)
        this->childs[i] = bS.childs[i];

    return *this;
}