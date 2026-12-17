IF(BUILD_EXAMPLE)
    FIND_PACKAGE(spdlog REQUIRED)

    ADD_EXECUTABLE(example main.cpp)
    TARGET_LINK_LIBRARIES(
        example
        PRIVATE TypeSafeMessageParser::TypeSafeMessageParser
                project_options
                project_warnings
                spdlog::spdlog_header_only)

    TARGET_INCLUDE_DIRECTORIES(example PRIVATE ${CMAKE_BINARY_DIR}/generated)
ENDIF()
