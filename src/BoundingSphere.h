//
// Created by rolo on 29-08-18.
//

#ifndef PMTOOL_BOUNDINGSPHERE_H
#define PMTOOL_BOUNDINGSPHERE_H


#include "Point.h"
#include <vector>

using namespace std;

class BoundingSphereTree {
private:
    // Centers are stored as points of PointRepository, which have integer coordinates. The exact
    // center is rounded and the radius measured from the rounded one, so every point stays covered.
    void setCenter(double x, double y, double z, const vector<int>& points);

    float radius;

    const float radiusEpsilon = 1e-4f;   // NOTE: To avoid numerical inaccuracies

    int center;
    BoundingSphereTree* childs[4];         // for future use, for fast computation of operations between bounding sphere trees
public:
    BoundingSphereTree(float _radius, int _center);
    BoundingSphereTree();
    BoundingSphereTree(const BoundingSphereTree &bS);
    BoundingSphereTree(int pointO);
    BoundingSphereTree(int pointO, int pointA);
    BoundingSphereTree(int pO, int pA,  int pB);
    BoundingSphereTree(int pO, int pA, int pB, int pC);
    ~BoundingSphereTree();
    BoundingSphereTree* buildFromPointCloud(vector<int> *points);
    bool isLeaf();
    inline float getRadius() {return radius;}
    inline int getCenter() {return center;}
    bool hasInside(BoundingSphereTree* bso);
    bool intersects(BoundingSphereTree* bso);
    int distanceToPoint(int point);
    BoundingSphereTree* miniCircumSphere(vector<int> P, unsigned int p);

    BoundingSphereTree* smallCircumSphere(vector<int> P, unsigned int p);

    BoundingSphereTree& operator=(const BoundingSphereTree &bS);
};


#endif //PMTOOL_BOUNDINGSPHERE_H
