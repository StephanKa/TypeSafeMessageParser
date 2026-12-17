FIND_PACKAGE(Catch2 REQUIRED)

ADD_EXECUTABLE(benchmarks benchmarks.cpp)
TARGET_LINK_LIBRARIES(benchmarks PRIVATE project_options project_warnings Catch2::Catch2WithMain)
TARGET_INCLUDE_DIRECTORIES(benchmarks PRIVATE ${PROJECT_SOURCE_DIR}/src/include)
TARGET_COMPILE_DEFINITIONS(benchmarks PRIVATE CATCH_CONFIG_ENABLE_BENCHMARKING)

# Catch2's TEST_CASE registration triggers C4868 for benchmark name/tag literals.
SET_SOURCE_FILES_PROPERTIES(benchmarks.cpp PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/wd4868>")
