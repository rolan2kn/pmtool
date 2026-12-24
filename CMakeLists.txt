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
        src/ExactGeometry.cpp src/ExactGeometry.h
        src/SimplePolytopeCheckingHelper.cpp src/SimplePolytopeCheckingHelper.h
        src/avl.cpp src/avl.h
        src/BoundingSphere.cpp src/BoundingSphere.h
        src/PolyhedronGenerator.cpp src/PolyhedronGenerator.h
        src/Matrix.cpp src/Matrix.h
        src/triangulation.cpp src/triangulation.h
        src/vertex_avl_tree.cpp src/vertex_avl_tree.h
        src/TriangulationTestCaseGenerator.cpp src/TriangulationTestCaseGenerator.h
        src/DrawTriangulation.cpp src/DrawTriangulation.h
        src/HalfEdgeTestCaseGenerator.cpp src/HalfEdgeTestCaseGenerator.h)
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
add_test_program(polyhedron_tests polyhedron_closed_solids polyhedron_open_shapes polyhedron_bad_faces polyhedron_rebuild)
add_test_program(inside_tests inside_convex inside_not_convex inside_donut inside_several_surfaces inside_bent_face
        inside_random_tetrahedra inside_nothing)
add_test_program(shape_tests shape_known shape_holes_and_pieces shape_crossings shape_bent_faces shape_random)
add_test_program(hull_tests hull_known hull_same_place hull_no_volume hull_solids hull_big_coordinates hull_random_clouds)
add_test_program(triangulate_tests triangulate_convex triangulate_points_in_line triangulate_not_convex triangulate_random_hulls)
add_test_program(generator_tests generator_table generator_default_joint generator_cut_in_tetrahedra
        generator_small_radius generator_impossible)
