IF(BUILD_EXAMPLE)
    ADD_EXECUTABLE(example main.cpp)
    TARGET_LINK_LIBRARIES(
        example
        PRIVATE TypeSafeMessageParser::TypeSafeMessageParser
                project_options
                project_warnings)

    TARGET_INCLUDE_DIRECTORIES(example PRIVATE ${CMAKE_BINARY_DIR}/generated)

    ADD_EXECUTABLE(sensor_example sensor_example.cpp)
    TARGET_LINK_LIBRARIES(sensor_example PRIVATE
        TypeSafeMessageParser::TypeSafeMessageParser
        project_options
        project_warnings)
ENDIF()
