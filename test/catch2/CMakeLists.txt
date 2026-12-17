FIND_PACKAGE(Catch2 REQUIRED)


INCLUDE(CTest)
INCLUDE(Catch)

# Add a file containing a set of constexpr tests
ADD_EXECUTABLE(tests tests.cpp scaled_tests.cpp variable_length_tests.cpp)
TARGET_LINK_LIBRARIES(tests PRIVATE TypeSafeMessageParser::TypeSafeMessageParser project_options project_warnings Catch2::Catch2WithMain)

CATCH_DISCOVER_TESTS(
        tests
        TEST_PREFIX
        "tests."
        REPORTER
        JUnit
        OUTPUT_DIR
        .
        OUTPUT_PREFIX
        "tests."
        OUTPUT_SUFFIX
        .xml)
