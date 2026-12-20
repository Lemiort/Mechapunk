from conan import ConanFile
from conan.tools.cmake import cmake_layout


class Mechapunk(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps", "CMakeToolchain"

    def requirements(self):
        # The engine brings GLFW, spdlog, GLM, GLAD, gsl-lite and Dear ImGui
        # with it. During development it is the submodule in external/NEE,
        # registered with `conan editable add external/NEE` (see the README).
        self.requires("nee/0.1.0")
        # Saves are JSON, written by the simulation itself.
        self.requires("glaze/8.4.0")
        # The update (decision 14, revised by decision 15): miniz extracts
        # the release's zip and libcurl downloads it in-process - Schannel
        # on Windows, the OS' own TLS, openssl elsewhere; the hash is the
        # tree's own SHA256 because no conan recipe fits it.
        self.requires("miniz/3.0.2")
        self.requires("libcurl/8.24.0")

    def build_requirements(self):
        self.test_requires("gtest/1.14.0")

    def config_options(self):
        # A txt file cannot branch the options per platform: Schannel is
        # Windows' own TLS and the recipe carries it, openssl builds fine
        # everywhere else (it only failed under mingw, which is not where
        # libcurl builds here).
        if self.settings.os == "Windows":
            self.options["libcurl"].with_ssl = "schannel"

    def layout(self):
        cmake_layout(self)
