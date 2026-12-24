# 3D convex hull: design

How `Polyhedron::getConvexHull()` works, and why it is written this way.

- Code: `Polyhedron::incremental()` and its helpers in [`src/Polyhedron.cpp`](../src/Polyhedron.cpp), exact arithmetic in [`src/ExactGeometry.cpp`](../src/ExactGeometry.cpp)
- Tests: [`tests/hull_tests.cpp`](../tests/hull_tests.cpp)

## What it does

The convex hull of a set of points is the smallest convex solid that has all of them inside.

```cpp
Polyhedron cloud;
for (int index : pointIndices)          // indices of PointRepository
    cloud.addVertex(index);

Polyhedron* hull = cloud.getConvexHull();
if (hull == nullptr)
    // all the points are on one plane: there is no solid
delete hull;                            // the caller owns the result
```

| | |
|---|---|
| Input | The vertices of the polyhedron. Its faces are ignored, so it works on a loose cloud of points and on a finished solid. |
| Result | A new `Polyhedron`. The original does not change, and no points are added to `PointRepository`. |
| Faces | Triangles, counter-clockwise seen from outside. A cube gives 12 triangles, not 6 squares. |
| Vertices | Only the real corners. Points inside, on a face or on an edge are left out. |
| No solid | `nullptr` if there are fewer than four points, or all of them are in one place, on a line or on a plane. |
| Ignored input | Vertices whose index is not in `PointRepository`. |

## The algorithm

It is incremental: start with a small hull and add the other points one at a time.

```mermaid
flowchart TD
    A[Points] --> B{Four points that are<br/>not on one plane?}
    B -- no --> N[nullptr]
    B -- yes --> C[Tetrahedron]
    C --> D[Next point]
    D --> E{Does it see any face<br/>from the front?}
    E -- "no: it is inside" --> G{More points?}
    E -- yes --> F[Remove those faces and join<br/>the border of the hole to the point]
    F --> G
    G -- yes --> D
    G -- no --> H{Is every vertex<br/>a real corner?}
    H -- "no: keep only the corners" --> C
    H -- yes --> I[buildFromFaces]
```

### 1. The first tetrahedron

`getFirstTetrahedron()` goes through the list once and picks:

1. the first point, `a`;
2. the next one that is somewhere else, `b`;
3. the next one that is not on the line `a b`, `c`;
4. the next one that is not on the plane `a b c`, `d`.

If one of them does not exist, the cloud has no volume and there is no hull. No point before the chosen one needs to be checked again: it was skipped because it is on the same place, line or plane.

If `d` is in front of `a b c`, then `b` and `c` are swapped, so that all four faces look outwards.

### 2. Adding a point

Each face keeps its normal, which points outwards. For a new point `p`:

```
side(face, p) = normal · (p − corner)       > 0  p is in front: it sees the face
                                            = 0  p is on the plane of the face
                                            < 0  p is behind
```

- If `p` sees no face, it is inside the hull or on its surface. Nothing changes.
- Otherwise, the faces that it sees cannot be part of the new hull. They are removed, which leaves one hole.
- The border of the hole is closed with one triangle from each of its edges to `p`.

### 3. Finding the border

The three directed edges of every removed face go into a set. Two neighboring faces cross their common edge in opposite directions, so:

- if both `P→Q` and `Q→P` are in the set, the edge was between two removed faces and disappears;
- if only `P→Q` is there, the edge is on the border, and the new triangle is `(P, Q, p)`.

The new triangle uses `P→Q` in the same direction as the face it replaces. That is why it also looks outwards, and why it fits with the neighbor that stays. It is the same rule that `buildFromFaces` uses to decide whether a surface is closed.

### 4. Leaving only the real corners

A point that was a corner when it was added can end in the middle of an edge or of a face. With the points 0, 1 and 2 on a line, 1 is a corner until 2 arrives.

`getHullCorners()` counts the different planes that meet at each vertex:

| Planes | The point is |
|---|---|
| 1 | in the middle of a face |
| 2 | in the middle of an edge |
| 3 or more | a real corner |

If any vertex is not a real corner, the hull is computed again from the corners alone. Every point is then a corner of the final solid, so none can be left in the middle of anything.

### 5. The result

The triangles go through `buildFromFaces`, which links the half-edges and checks that the surface is closed.

## Special positions

With integer coordinates it is common to have many points on one plane, so these cases are not rare.

**A point on the plane of a face, outside the face.** The face stays (`side = 0` is not "sees"). The point sees the face on the other side of some edge, and the new triangle continues the plane. This is how the side of a cube ends as two triangles.

Why not remove those faces too? The border could then have an edge in line with the point, and its triangle would have no area. When they stay, that cannot happen: if `p` is in line with an edge, it is on the planes of both faces of that edge, so both stay and the edge is not on the border.

**The hole is always one piece without islands.** Seen from `p`, the removed faces cover a convex outline, and each direction inside it meets them once. The planes of those faces do not go through `p`, so none is seen edge-on. The border is therefore a single loop.

**Two points in the same place.** The second one never sees a face, because the hull already contains that place. Only one of the two indices is in the result: which one depends on the order.

**Several ways to cut a flat side.** The corners do not depend on the order of the points, but the triangles do: a square has two diagonals.

## Exact arithmetic

Every decision is the sign of a `side`, computed with 128-bit integers. There is no tolerance to choose, and nothing is rounded.

For any `int` coordinates:

| Value | Bits needed, at most |
|---|---|
| Difference of two coordinates | 32 |
| Component of a normal: two products of differences | 65 |
| `side`: three products of a normal and a difference | 99 |

This fits in the 127 bits available, so the hull is exact for the whole range of `int`. `__int128` is an extension of GCC and Clang; Visual C++ does not have it.

The functions that check a hull have smaller ranges. `isConvex` calls `isSimple`, which is exact for coordinates up to about a million.

## Speed

Each point is compared with every face of the current hull, so the time grows with *points × faces*. A hull of triangles with V corners has 2V − 4 faces: a few when most points are inside, and twice as many as points when all are corners, as on a sphere.

Measured once on a laptop (AMD Ryzen 7 3700U, GCC 13, Release build), with coordinates up to 100,000:

| Points | Random in a cube | Random on a sphere |
|---|---|---|
| 1,000 | 0.02 s (69 corners) | 0.16 s (1,000 corners) |
| 5,000 | 0.09 s (108 corners) | 2.8 s (5,000 corners) |
| 10,000 | 0.19 s (126 corners) | 10.5 s (9,998 corners) |

Known faster methods (randomized incremental with a conflict graph, or Quickhull) take *n log n* time for *n* points on average. They need more bookkeeping, and the simple version is enough for clouds of a few thousand points. If this becomes a limit, only `getHullFaces()` has to change.

## Decisions

| Decision | Alternative | Why |
|---|---|---|
| Incremental | Gift wrapping, as in the first draft of this function | Points on one plane are the difficult case of gift wrapping, because several of them are equally good next points. Here they need no special code. |
| Return a `Polyhedron*` | `vector<Face*>*`, as it was declared | A list of faces has no owner for its edges and vertices. The solid can also be checked with `isConvex` and `inside`. |
| Triangles | Join the triangles of a flat side into one face | Three points are always on one plane, and `triangulate` needs triangles. Joining them can be a later step. |
| `nullptr` for flat clouds | An empty polyhedron | It cannot be mistaken for a result. |
| Plain list of triangles while building | Changing the half-edges of a `Polyhedron` | Links are only needed at the end. `buildFromFaces` creates them and checks the result. |
| Two passes for the corners | Removing vertices from the finished hull | Removing a vertex means closing its hole again, which the first part already does. |

`giftWrapping()` and `grahamScan()` are still declared and return `nullptr`. Nothing uses them.

## Tests

A solid must be the hull if it is convex, its corners are input points, and every input point is inside. The tests check those conditions with `isConvex` and `inside`, so they do not need a second hull to compare with.

| Test | What it covers |
|---|---|
| `hull_known` | A 5×5×5 grid, a cube and tetrahedra, with extra points inside, on faces and on edges. Each in 30 orders, with the corners, the number of triangles and the volume. |
| `hull_same_place` | Three copies of every corner of a cube |
| `hull_no_volume` | No points, one, all in one place, on a line, on straight and tilted planes. Also a plane with a single point above it. |
| `hull_solids` | The hull of a donut is the whole block, the donut does not change, and the hull of a hull is itself |
| `hull_big_coordinates` | A 3×3×3 grid at the limits of `int` |
| `hull_random_clouds` | 600 clouds with coordinates from ±1, where almost everything lines up, to ±100,000. Every corner must also be needed: the hull of the other points leaves it out. |

To run them, from the build folder:

```bash
ctest -R hull_ --output-on-failure
```

## Who uses it

`Polyhedron::triangulate()` cuts a convex solid into tetrahedra by joining one corner of its hull to the triangles of the hull that are not on a plane through that corner. It relies on two properties of the result: the faces are triangles, and the vertices are only real corners.

## Possible next step

- **`PolyhedronGenerator`**: its functions are declared but not written. The original idea is to start from a base polygon, generate a polygonal net with it, adding other polygons if the base alone is not enough, and fold the net until it closes. How to do it is still to be discussed. `buildFromFaces` can link the result and tell whether it closed. Points are integers, so a cube folds exactly, but the corners of most other regular solids would be rounded and their faces might not be perfectly flat.
