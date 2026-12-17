FIND_PACKAGE(Catch2 REQUIRED)


INCLUDE(CTest)
INCLUDE(Catch)

# Add a file containing a set of constexpr tests
ADD_EXECUTABLE(tests tests.cpp scaled_tests.cpp variable_length_tests.cpp)
TARGET_LINK_LIBRARIES(tests PRIVATE TypeSafeMessageParser::TypeSafeMessageParser project_options project_warnings Catch2::Catch2WithMain)

# MSVC reports C4868 in Catch2 expression decomposition and registry instantiations.
SET_SOURCE_FILES_PROPERTIES(tests.cpp PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/wd4868>")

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
