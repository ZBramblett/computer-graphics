set(OPTIX_ROOT $ENV{HOME}/Dev/Optix/NVIDIA-OptiX-SDK-9.1.0-linux64-x86_64 )


set(OPTIX_SDK   ${OPTIX_ROOT}/SDK)
set(OPTIX_BUILD ${OPTIX_ROOT}/build)

include_directories(${OPTIX_ROOT}/include)

find_package(CUDAToolkit REQUIRED)


add_library(optixPrograms OBJECT programs.cu)
set_property(TARGET optixPrograms PROPERTY CUDA_OPTIX_COMPILATION ON)
set_property(TARGET optixPrograms PROPERTY CUDA_ARCHITECTURES 86)
target_include_directories(optixPrograms PRIVATE ${OPTIX_SDK})  # <sutil/vec_math.h>

add_executable(OptixRayTracer main.cpp OptixRenderer.cpp)
target_compile_definitions(OptixRayTracer PRIVATE OPTIXIR_PATH="$<TARGET_OBJECTS:optixPrograms>")
target_link_libraries(OptixRayTracer PRIVATE CUDA::cudart renderlib)

# sutil (SDK helper library: CUDAOutputBuffer, GLDisplay, etc.)
target_include_directories(OptixRayTracer PRIVATE
  ${OPTIX_SDK}           # <sutil/...>
  ${OPTIX_SDK}/support   # <glad/glad.h>
  ${OPTIX_BUILD}         # sampleConfig.h
)
target_link_libraries(OptixRayTracer PRIVATE
  ${OPTIX_BUILD}/lib/libsutil_7_sdk.so
  ${OPTIX_BUILD}/lib/libglad.so
  ${OPTIX_BUILD}/lib/libglfw.so
  glm::glm
)

add_dependencies(OptixRayTracer optixPrograms)