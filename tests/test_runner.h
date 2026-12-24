// Small shared runner: each test is a named function, so ctest can run them one by one
// and a crash in one test does not hide the others.
#ifndef PMTOOL_TEST_RUNNER_H
#define PMTOOL_TEST_RUNNER_H

#include <functional>
#include <iostream>
#include <map>
#include <string>
#include "../src/PointRepository.h"

typedef std::map<std::string, std::function<void()>> Tests;

static int failures = 0;

static void check(bool condition, const std::string& what)
{
    if (condition)
        return;
    if (++failures <= 10)
        std::cerr << "  failed: " << what << std::endl;
}

static int addPoint(int x, int y, int z = 0)
{
    PointRepository::instance()->add(new POINT(x, y, z));
    return PointRepository::instance()->getPointCount() - 1;
}

static int runTests(const Tests& tests, int argc, char** argv)
{
    if (argc > 1 && tests.count(argv[1]) == 0)
    {
        std::cerr << "unknown test: " << argv[1] << std::endl;
        return 2;
    }

    for (auto& test : tests)
    {
        if (argc > 1 && test.first != argv[1])
            continue;
        int before = failures;
        PointRepository::instance()->clear();
        test.second();
        std::cerr << (failures == before ? "ok    " : "FAILED ") << test.first << std::endl;
    }
    return failures == 0 ? 0 : 1;
}

#endif //PMTOOL_TEST_RUNNER_H
