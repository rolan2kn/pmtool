# Solids on a sphere: design

How `PolyhedronGenerator::generateOnSphere()` builds solids from one regular polygon.

- Code: [`src/PolyhedronGenerator.cpp`](../src/PolyhedronGenerator.cpp)
- Tests: [`tests/generator_tests.cpp`](../tests/generator_tests.cpp)

## The idea

Take a sphere and spread copies of a regular polygon over it until they touch each other. The gaps between them are polygons too. Together they are a closed solid with all its corners on the sphere.

```cpp
PolyhedronGenerator generator;
Polyhedron* football = generator.generateOnSphere(1000, 6);
Polyhedron* other = generator.generateOnSphere(1000, 4, PolyhedronGenerator::VERTICES);
delete football;        // the caller owns the results
delete other;
```

## What it makes

| Sides | Copies | Gaps, joined by edges | Gaps, joined by vertices |
|---|---|---|---|
| 3 | 20 | none: icosahedron | 12 pentagons |
| 4 | 6 | none: cube | 8 triangles |
| 5 | 12 | none: dodecahedron | 20 triangles |
| 6 | 20 | 12 pentagons: football | does not exist |
| 8 | 6 | 8 triangles: cube with its corners cut off | does not exist |
| 10 | 12 | 20 triangles: dodecahedron with its corners cut off | does not exist |
| 7, 9, 11 or more | 2 | a band of squares: prism | does not exist |

With 3 or 5 sides joined by vertices the solid is the same one, 20 triangles and 12 pentagons, built from one kind of face or from the other.

The result is `nullptr` when the solid does not exist, when the radius is not between 1 and 1,000,000, or when it is too small for the shape. Then no points are left in `PointRepository`.

## How it works

**1. Place the copies.** The gaps are only regular if the copies are spread evenly, and each one touches 3, 4 or 5 neighbors. That leaves three ways, with 20, 6 or 12 copies. With 6 neighbors, they would cover a plane instead of a sphere.

- With 3, 4 or 5 sides, a copy touches one neighbor per side.
- With 6, 8 or 10 sides, it touches one every two sides, and the other sides are the border of the gaps. That is why the number must be even.
- From 12 sides, half of the sides are 6 neighbors or more. These, and the odd numbers from 7, become prisms.

**2. Size them.** Two neighbors touch at the middle point between them. By vertices, that point is a corner of both. By edges, it is the middle of their common edge.

**3. Close the gaps.** An edge of a copy with nothing on the other side is the border of a gap. `addGaps()` follows those edges in the opposite direction, going from one copy to the next at each corner, until it comes back to the start. It does not need to know which polygon will come out.

**4. Round and check.** The corners are rounded and added to `PointRepository`. Then:

- `buildFromFaces` checks that the surface is closed;
- `isSimple` checks that V − E + F = 2 and that no faces cross;
- the convex hull must have the same number of corners. If it has fewer, rounding put a corner in line with others, inside the solid, or in the same place as another.

## Rounding

Points are integers, so each corner moves by less than 1 unit. Triangles stay flat, but faces with more sides may bend a little.

| Solid | `isConvex` |
|---|---|
| Icosahedron, cube, cube with its corners cut off, 6 squares + 8 triangles, prisms | `true`: their faces stay flat |
| Dodecahedron, football, and the others with faces of 5 or 10 sides | depends on the radius, and is often `false`: a small bend is enough, because the check is exact |

When a solid has to be exactly convex, for example for `triangulate`, use its hull. It has the same corners, and all its faces are triangles:

```cpp
Polyhedron* convex = football->getConvexHull();
```

The larger the radius, the smaller the bend is compared with the solid. A radius of 5 is already enough to make every solid that is not a prism. Prisms need more as the sides increase: about 100 with 50 sides, and about 500 with 100 sides.

## Decisions

| Decision | Alternative | Why |
|---|---|---|
| Place the polygons on a sphere | Fold a flat net | The corners come directly from the sphere. Folding needs an angle for each edge. |
| Only regular polygons | Any polygon | It is known which solids must come out, so they can be checked. |
| The base decides the solid, with one option for how it is joined | A list with the polygons of each corner | Simpler to use, and there are no lists that cannot close. The cost is that some solids, like the tetrahedron, cannot be asked for. |
| Round, and keep the polygons | Return only triangles | The polygons are the purpose, and the hull gives the triangles when they are needed. |
| Prisms for the other bases | `nullptr` | Every base gives a solid. |

## Tests

| Test | What it covers |
|---|---|
| `generator_table` | Every row of the table and several prisms, with four radii: number of corners and of each kind of face, equal sides, regular faces, corners on the sphere |
| `generator_default_joint` | Edges unless told otherwise |
| `generator_cut_in_tetrahedra` | The hull of every solid is convex and can be cut |
| `generator_small_radius` | Every radius from 1 to 300: the solid is either right or not made at all |
| `generator_impossible` | Wrong sides and radii, including the limits of `int`: `nullptr`, and the repository does not change |
