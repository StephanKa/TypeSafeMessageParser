get_filename_component(SOURCE_PATH "${CURRENT_PORT_DIR}/../.." ABSOLUTE)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DBUILD_EXAMPLE=OFF
        -DENABLE_TESTING=OFF
        -DENABLE_FUZZING=OFF
        -DENABLE_CONAN_PROVIDER=OFF
        -DENABLE_SPHINX=OFF
        -DENABLE_DOXYGEN=OFF
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(
    PACKAGE_NAME TypeSafeMessageParser
    CONFIG_PATH lib/cmake/TypeSafeMessageParser
)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
