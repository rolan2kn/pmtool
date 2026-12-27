# pmtool

## Proyecto Final: Implementación de una biblioteca de gestion de poliedros.
# Autor: Rolando Kindelan Nuñez.

Para compilar y ejecutar el proyecto se puede utilizar CLion, o la terminal. Hacen falta CMake 3.10,
un compilador GCC o Clang, y las bibliotecas GLUT y OpenGL:

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build -j4
    ./build/pmtool

Para ejecutar las pruebas:

    cd build && ctest --output-on-failure

Estan implementadas, entre otras, las clases poliedro, poligono, vector, boundingSphereOcTree y avl.
Muchos algoritmos usan HalfEdge, en las clases poligono y poliedro.

Con un poliedro se puede:

  - construirlo a partir de sus caras, comprobando que sea cerrado (buildFromFaces)
  - saber si un punto esta dentro (inside)
  - saber si es simple o convexo (isSimple, isConvex)
  - calcular la envolvente convexa 3D de sus puntos (getConvexHull)
  - dividirlo en tetraedros, si es convexo (triangulate)

PolyhedronGenerator genera poliedros a partir de un poligono regular colocado sobre una esfera
(generateOnSphere): cubo, icosaedro, dodecaedro, balon de futbol, prismas y otros.

El diseño esta explicado, en ingles, en la carpeta docs:

  - docs/convex-hull-3d.md
  - docs/solids-on-a-sphere.md

Falta implementar la interseccion de poliedros (intersect) y el poliedro dual (getDualPolyhedron).
Ademas, contains solo compara las esferas que envuelven a los dos poliedros.

La interfaz grafica solo muestra triangulaciones en 2D, no poliedros, porque el objetivo era
implementar la clase poliedro.
