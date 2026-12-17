from conan import ConanFile
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout


class TypeSafeMessageParserConan(ConanFile):
    name = 'typesafemessageparser'
    version = '0.0.1'
    description = 'Header-only, compile-time type-safe message parser for C++23'
    license = 'MIT'
    package_type = 'header-library'
    settings = 'os', 'compiler', 'build_type', 'arch'
    generators = 'CMakeDeps'
    exports_sources = 'CMakeLists.txt', 'cmake/*', 'src/CMakeLists.txt', 'src/include/*', 'templates/*'
    default_options = {'spdlog/*:header_only': True}

    def requirements(self):
        self.requires('spdlog/1.17.0')
        self.requires('catch2/3.15.0')

    def layout(self):
        cmake_layout(self)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.variables["CMAKE_CXX_STANDARD"] = 23
        tc.variables["ENABLE_TESTING"] = False
        tc.variables["BUILD_EXAMPLE"] = False
        tc.variables["ENABLE_CONAN_PROVIDER"] = False
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        cmake = CMake(self)
        cmake.install()

    def package_info(self):
        self.cpp_info.bindirs = []
        self.cpp_info.libdirs = []
        self.cpp_info.set_property('cmake_file_name', 'TypeSafeMessageParser')
        self.cpp_info.set_property('cmake_target_name', 'TypeSafeMessageParser::TypeSafeMessageParser')
