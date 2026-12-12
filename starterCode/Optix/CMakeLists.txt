set(OPTIX_ROOT $ENV{HOME}/Dev/Optix/NVIDIA-OptiX-SDK-9.1.0-linux64-x86_64 )


include_directories(${OPTIX_ROOT}/include)

find_package(CUDAToolkit REQUIRED)


add_library(optixPrograms OBJECT programs.cu)
set_property(TARGET optixPrograms PROPERTY CUDA_OPTIX_COMPILATION ON)
set_property(TARGET optixPrograms PROPERTY CUDA_ARCHITECTURES 86)

add_executable(OptixRayTracer main.cpp)
target_compile_definitions(OptixRayTracer PRIVATE OPTIXIR_PATH="$<TARGET_OBJECTS:optixPrograms>")
target_link_libraries(OptixRayTracer PRIVATE CUDA::cudart)

add_dependencies(OptixRayTracer optixPrograms)