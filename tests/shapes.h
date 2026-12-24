// Closed solids shared by the polyhedron tests. Faces turn counter-clockwise seen from outside.
#ifndef PMTOOL_SHAPES_H
#define PMTOOL_SHAPES_H

#include <algorithm>
#include <utility>
#include <vector>
#include "test_runner.h"

typedef std::vector<std::vector<int>> Faces;

// Vertical walls and lids over a polygon given counter-clockwise. `first` rotates the lids, which
// changes how they are cut into triangles.
inline Faces prism(const std::vector<std::pair<int, int>>& base, int z0, int z1, int first = 0)
{
    int n = base.size();
    std::vector<int> low, high;
    for (auto& p : base)
    {
        low.push_back(addPoint(p.first, p.second, z0));
        high.push_back(addPoint(p.first, p.second, z1));
    }
    Faces faces;
    for (int i = 0; i < n; i++)
        faces.push_back({low[i], low[(i + 1) % n], high[(i + 1) % n], high[i]});
    std::rotate(low.begin(), low.begin() + first, low.end());
    std::rotate(high.begin(), high.begin() + first, high.end());
    std::reverse(low.begin(), low.end());
    faces.push_back(low);
    faces.push_back(high);
    return faces;
}

inline Faces box(int a, int b) { return prism({{a, a}, {b, a}, {b, b}, {a, b}}, a, b); }

inline void append(Faces& faces, const Faces& more) { faces.insert(faces.end(), more.begin(), more.end()); }

inline Faces turned(Faces faces)
{
    for (auto& face : faces)
        std::reverse(face.begin(), face.end());
    return faces;
}

// A 9 x 9 x 3 block with a 3 x 3 hole through its middle
inline Faces donut()
{
    int p[4][4];            // corners of the square and of its hole, below and above
    int xy[4][4][2] = {{{0, 0}, {9, 0}, {9, 9}, {0, 9}}, {{3, 3}, {6, 3}, {6, 6}, {3, 6}}};
    for (int ring = 0; ring < 4; ring++)
        for (int i = 0; i < 4; i++)
            p[ring][i] = addPoint(xy[ring % 2][i][0], xy[ring % 2][i][1], ring < 2 ? 0 : 3);
    Faces faces;
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) % 4;
        faces.push_back({p[0][i], p[0][j], p[2][j], p[2][i]});      // outer wall
        faces.push_back({p[1][j], p[1][i], p[3][i], p[3][j]});      // wall of the hole
        faces.push_back({p[2][i], p[2][j], p[3][j], p[3][i]});      // above
        faces.push_back({p[0][j], p[0][i], p[1][i], p[1][j]});      // below
    }
    return faces;
}

#endif //PMTOOL_SHAPES_H
