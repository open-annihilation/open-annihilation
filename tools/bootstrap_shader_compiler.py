# SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
# SPDX-License-Identifier: GPL-3.0-only

"""Provide the pinned static libraries that compile graphics packs' shaders.

The platform bootstrap supplies the toolchain and builds each CMake project
in its own prefix with the options below.
"""
from typing import NamedTuple

import bootstrap_sdl


class Library(NamedTuple):
    """Describe one upstream release and the files its build must install."""

    project: str
    version: str
    sha256: str
    options: list
    installed: list

    def source(self, deps):
        """Checks the release archive before unpacking it.

        @param deps the platform bootstrap's archive and source cache
        @return the source folder named by the archive
        """
        deps.mkdir(parents=True, exist_ok=True)
        url = f"https://github.com/KhronosGroup/{self.project}/archive/refs/tags/{self.version}.tar.gz"
        source = deps / f"{self.project}-{self.version}"
        archive = deps / f"{source.name}.tar.gz"
        bootstrap_sdl.fetch_archive(archive, url, self.sha256)
        bootstrap_sdl.extract_source(archive, source)
        return source


# glslang includes SPIR-V generation. The optional optimiser needs a
# separate SPIRV-Tools build. The game accepts GLSL only.
GLSLANG = Library(
    "glslang", "16.6.0", "9c09b901149c729df745057dafa815278aaa101b84d2b6e14f16a42de52f97f2",
    ["-DBUILD_SHARED_LIBS=OFF", "-DBUILD_EXTERNAL=OFF", "-DGLSLANG_TESTS=OFF",
     "-DENABLE_GLSLANG_BINARIES=OFF", "-DENABLE_HLSL=OFF", "-DENABLE_OPT=OFF",
     "-DENABLE_PCH=OFF", "-DENABLE_SPIRV=ON"],
    ["lib/cmake/glslang/glslang-config.cmake", "lib/libglslang.a",
     "lib/libglslang-default-resource-limits.a", "include/glslang/Include/glslang_c_interface.h",
     "include/glslang/Public/resource_limits_c.h"])

# The Metal writer derives from the GLSL writer and needs it even when the
# C interface is only asked for Metal.
SPIRV_CROSS = Library(
    "SPIRV-Cross", "vulkan-sdk-1.4.370.0", "b18cbcbc564ba21853e2d77956de949157cf70cf50928a7f97a5287e70494093",
    ["-DSPIRV_CROSS_STATIC=ON", "-DSPIRV_CROSS_SHARED=OFF", "-DSPIRV_CROSS_CLI=OFF",
     "-DSPIRV_CROSS_ENABLE_TESTS=OFF", "-DSPIRV_CROSS_ENABLE_C_API=ON",
     "-DSPIRV_CROSS_ENABLE_GLSL=ON", "-DSPIRV_CROSS_ENABLE_MSL=ON",
     "-DSPIRV_CROSS_ENABLE_HLSL=OFF", "-DSPIRV_CROSS_ENABLE_CPP=OFF",
     "-DSPIRV_CROSS_ENABLE_REFLECT=OFF", "-DSPIRV_CROSS_ENABLE_UTIL=OFF"],
    ["include/spirv_cross/spirv_cross_c.h", "lib/libspirv-cross-c.a",
     "lib/libspirv-cross-msl.a", "lib/libspirv-cross-glsl.a", "lib/libspirv-cross-core.a"])

LIBRARIES = (GLSLANG, SPIRV_CROSS)
