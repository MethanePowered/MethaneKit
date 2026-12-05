include(MethaneModules)

CPMAddPackage(
    NAME DirectXShaderCompilerBinary
    GITHUB_REPOSITORY MethanePowered/DirectXShaderCompilerBinary
    GIT_TAG 47574872260d347314c9176755c21d8b2c81d009 # last commit from 'update_dxc_v1-9-2602' branch
    VERSION 1.9.2602
)

get_platform_arch_dir(PLATFORM_ARCH_DIR CPP_EXT)
if(APPLE)
    set(PLATFORM_ARCH_DIR MacOS)
elseif(ANDROID)
    # Shaders are compiled on the build host when cross-compiling for Android,
    # so that the host platform binaries of the DirectX Shader Compiler are used
    get_host_platform_arch_dir(PLATFORM_ARCH_DIR)
endif()

set(DXC_BINARY_DIR "${DirectXShaderCompilerBinary_SOURCE_DIR}/binaries/${PLATFORM_ARCH_DIR}/bin" PARENT_SCOPE)
