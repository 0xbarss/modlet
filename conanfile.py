from conan import ConanFile
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy, get, collect_libs
from conan.tools.scm import Version
import os

required_conan_version = ">=2.0"


class ModletConan(ConanFile):
    name = "modlet"
    version = "0.3.0"
    license = "MIT"
    url = "https://github.com/0xbarss/modlet"
    homepage = "https://github.com/0xbarss/modlet"
    description = (
        "An allocation-free Modbus RTU/TCP library in C99. The core has no "
        "malloc, no global mutable state, and no I/O; protocol framing and "
        "POSIX host ports sit at the edges."
    )
    topics = ("modbus", "rtu", "tcp", "embedded", "c99", "allocation-free")

    settings = "os", "compiler", "build_type", "arch"
    options = {
        "shared": [True, False],
        "fPIC": [True, False],
        "enable_client": [True, False],
        "enable_server": [True, False],
        "enable_rtu": [True, False],
        "enable_tcp": [True, False],
        "enable_file_records": [True, False],
        "enable_device_id": [True, False],
        "crc_mode": ["bitwise", "nibble", "table"],
        "werror": [True, False],
        "lto": [True, False],
        "build_examples": [True, False],
        "build_benchmarks": [True, False],
        "fuzz": [True, False],
        "arm_compile_check": [True, False],
        "sanitize": [True, False],
    }
    default_options = {
        "shared": False,
        "fPIC": True,
        "enable_client": True,
        "enable_server": True,
        "enable_rtu": True,
        "enable_tcp": True,
        "enable_file_records": True,
        "enable_device_id": True,
        "crc_mode": "nibble",
        "werror": False,
        "lto": False,
        "build_examples": False,
        "build_benchmarks": False,
        "fuzz": False,
        "arm_compile_check": False,
        "sanitize": False,
    }

    exports_sources = "CMakeLists.txt", "cmake/*", "include/*", "src/*", "LICENSE", "README.md", "CHANGELOG.md", "docs/concepts/architecture.md", "docs/reference/api.md", "docs/benchmarks/README.md", "docs/reference/compatibility.md", "docs/decisions.md", "docs/reference/protocol.md", "docs/releases.md", "docs/guides/testing.md", "docs/getting-started/quickstart.md", "docs/troubleshooting.md", "docs/README.md"

    def config_options(self):
        if self.settings.os == "Windows":
            del self.options.fPIC

    def configure(self):
        if self.options.shared:
            del self.options.fPIC

    def layout(self):
        cmake_layout(self)

    def requirements(self):
        pass  # modlet has no external dependencies

    def build_requirements(self):
        self.tool_requires("cmake/3.27.1")

    def source(self):
        # Source is the local repo when using conan create in the project folder
        pass

    def generate(self):
        tc = CMakeToolchain(self)
        tc.variables["MODLET_ENABLE_CLIENT"] = "ON" if self.options.enable_client else "OFF"
        tc.variables["MODLET_ENABLE_SERVER"] = "ON" if self.options.enable_server else "OFF"
        tc.variables["MODLET_ENABLE_RTU"] = "ON" if self.options.enable_rtu else "OFF"
        tc.variables["MODLET_ENABLE_TCP"] = "ON" if self.options.enable_tcp else "OFF"
        tc.variables["MODLET_ENABLE_FILE_RECORDS"] = "ON" if self.options.enable_file_records else "OFF"
        tc.variables["MODLET_ENABLE_DEVICE_ID"] = "ON" if self.options.enable_device_id else "OFF"
        tc.variables["MODLET_CRC_MODE"] = self.options.crc_mode
        tc.variables["MODLET_WERROR"] = "ON" if self.options.werror else "OFF"
        tc.variables["MODLET_LTO"] = "ON" if self.options.lto else "OFF"
        tc.variables["MODLET_BUILD_EXAMPLES"] = "ON" if self.options.build_examples else "OFF"
        tc.variables["MODLET_BUILD_BENCHMARKS"] = "ON" if self.options.build_benchmarks else "OFF"
        tc.variables["MODLET_FUZZ"] = "ON" if self.options.fuzz else "OFF"
        tc.variables["MODLET_ARM_COMPILE_CHECK"] = "ON" if self.options.arm_compile_check else "OFF"
        tc.variables["MODLET_SANITIZE"] = "ON" if self.options.sanitize else "OFF"
        tc.variables["BUILD_TESTING"] = "OFF"
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        copy(self, "LICENSE", dst=os.path.join(self.package_folder, "licenses"), src=self.source_folder)
        cmake = CMake(self)
        cmake.install()

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "modlet")
        self.cpp_info.set_property("cmake_target_name", "modlet::modlet")

        # Core library
        self.cpp_info.libs = collect_libs(self)
        self.cpp_info.includedirs = ["include"]

        # POSIX adapter library (separate target)
        self.cpp_info.set_property("cmake_find_package_name", "modlet")
        self.cpp_info.set_property("cmake_find_package_multi_name", "modlet")

        # Define compile definitions for consumers
        if not self.options.enable_client:
            self.cpp_info.defines.append("MODLET_ENABLE_CLIENT=0")
        if not self.options.enable_server:
            self.cpp_info.defines.append("MODLET_ENABLE_SERVER=0")
        if not self.options.enable_rtu:
            self.cpp_info.defines.append("MODLET_ENABLE_RTU=0")
        if not self.options.enable_tcp:
            self.cpp_info.defines.append("MODLET_ENABLE_TCP=0")
        if not self.options.enable_file_records:
            self.cpp_info.defines.append("MODLET_ENABLE_FILE_RECORDS=0")
        if not self.options.enable_device_id:
            self.cpp_info.defines.append("MODLET_ENABLE_DEVICE_ID=0")

        if self.settings.os in ("Linux", "FreeBSD"):
            self.cpp_info.system_libs.extend(["m", "pthread", "rt"])
