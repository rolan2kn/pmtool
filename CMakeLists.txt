cmake_minimum_required(VERSION 3.10)
project(pmtool)

set(CMAKE_CXX_STANDARD 11)

# Everything except main(), so that the application and the tests build the same code.
add_library(pmtool_core STATIC
        src/utils.h
        src/HalfEdge.cpp src/HalfEdge.h
        src/Polygon.cpp src/Polygon.h
        src/Point.cpp src/Point.h
        src/Vector3D.cpp src/Vector3D.h
        src/PointRepository.cpp src/PointRepository.h
        src/PointDataGenerator.cpp src/PointDataGenerator.h
        src/TestCaseGenerator.cpp src/TestCaseGenerator.h
        src/Polyhedron.cpp src/Polyhedron.h
        src/SimplePolytopeCheckingHelper.cpp src/SimplePolytopeCheckingHelper.h
        src/avl.cpp src/avl.h
        src/BoundingSphere.cpp src/BoundingSphere.h
        src/PolyhedronGenerator.cpp src/PolyhedronGenerator.h
        src/Matrix.cpp src/Matrix.h
        src/triangulation.cpp src/triangulation.h
        src/vertex_avl_tree.cpp src/vertex_avl_tree.h
        src/TriangulationTestCaseGenerator.cpp src/TriangulationTestCaseGenerator.h
        src/DrawTriangulation.cpp src/DrawTriangulation.h
        src/HalfEdgeTestCaseGenerator.cpp src/HalfEdgeTestCaseGenerator.h
        src/simplices_package/Simplex.cpp src/simplices_package/Simplex.h
        src/simplices_package/SimplexRepository.cpp src/simplices_package/SimplexRepository.h
        src/simplices_package/Filtration.cpp src/simplices_package/Filtration.h
        src/simplices_package/SimplicialComplexBuilder.cpp src/simplices_package/SimplicialComplexBuilder.h
        src/simplices_package/SweepHiperPlane.cpp src/simplices_package/SweepHiperPlane.h
        src/simplices_package/CoverSphereTree.cpp src/simplices_package/CoverSphereTree.h
        src/simplices_package/KnnClassificator.cpp src/simplices_package/KnnClassificator.h
        src/simplices_package/SphereDraw.cpp src/simplices_package/SphereDraw.h
        src/simplices_package/SimplexTree.cpp src/simplices_package/SimplexTree.h
        src/testing_simplices/CoverSphereTreeTestCaseGenerator.cpp src/testing_simplices/CoverSphereTreeTestCaseGenerator.h
        src/testing_simplices/SystemInformation.cpp src/testing_simplices/SystemInformation.h
        src/testing_simplices/SimplexTreeTestCaseGenerator.cpp src/testing_simplices/SimplexTreeTestCaseGenerator.h
        src/testing_simplices/SCBuilderTestCaseGenerator.cpp src/testing_simplices/SCBuilderTestCaseGenerator.h
        src/testing_simplices/SweepHiperPlaneTestCaseGenerator.cpp src/testing_simplices/SweepHiperPlaneTestCaseGenerator.h)
target_link_libraries(pmtool_core -lglut -lGL -lGLU)

add_executable(pmtool main.cpp)
target_link_libraries(pmtool pmtool_core)

# Tests: run with ctest
enable_testing()
function(add_test_program program)
    add_executable(${program} tests/${program}.cpp)
    target_link_libraries(${program} pmtool_core)
    foreach(name ${ARGN})
        add_test(NAME ${name} COMMAND ${program} ${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT 60)
    endforeach()
endfunction()

add_test_program(delaunay_tests random_points point_on_edge duplicates grid menu_actions mouse_clicks
        graham_scan gift_wrapping quick_hull)
add_test_program(polygon_tests simple_polygon_shapes simple_polygon_random)
add_test_program(sphere_tests sphere_two_points sphere_three_points sphere_four_points sphere_center_of_mass
        sphere_destructor sphere_point_cloud polyhedron_contains)
