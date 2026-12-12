#include "optix.h"
#include <cuda_runtime.h>
#include "Exception.h"
#include "optix_stubs.h"
#include <optix_function_table_definition.h>

#include <iostream>
#include <fstream>
#include <string>
#include <iterator>



int main(){
  OptixDeviceContext context = nullptr;

  cudaFree(0);
  OPTIX_CHECK(optixInit());
  CUcontext cuCtx = 0;
  OPTIX_CHECK(optixDeviceContextCreate(cuCtx, 0, &context));


  std::ifstream file(OPTIXIR_PATH, std::ios::binary);
  if (!file){
    std::cerr << "Couldn't open" << OPTIXIR_PATH << std::endl;
    return 1;
  }
  std::string optixir((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::cout << "Loaded " << optixir.size() << " bytes" << std::endl;

  // Module compile options
  OptixModuleCompileOptions moduleCompileOptions = {};
  moduleCompileOptions.maxRegisterCount = OPTIX_COMPILE_DEFAULT_MAX_REGISTER_COUNT;
  moduleCompileOptions.optLevel         = OPTIX_COMPILE_OPTIMIZATION_DEFAULT;
  moduleCompileOptions.debugLevel       = OPTIX_COMPILE_DEBUG_LEVEL_MINIMAL;

  // Pipeline compile options
  OptixPipelineCompileOptions pipelineCompileOptions = {};
  pipelineCompileOptions.usesMotionBlur                    = false;
  pipelineCompileOptions.traversableGraphFlags             = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_LEVEL_INSTANCING;
  pipelineCompileOptions.numPayloadValues                  = 3;
  pipelineCompileOptions.numAttributeValues                = 2;
  pipelineCompileOptions.exceptionFlags                    = OPTIX_EXCEPTION_FLAG_NONE;
  pipelineCompileOptions. pipelineLaunchParamsVariableName = "params";
  pipelineCompileOptions.usesPrimitiveTypeFlags            = OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE | OPTIX_PRIMITIVE_TYPE_FLAGS_SPHERE;

  OptixModule module = nullptr; //optix module is some struct we need to fill out with all our stuff made so far
  OPTIX_CHECK_LOG(optixModuleCreate(
    context,
    &moduleCompileOptions,
    &pipelineCompileOptions,
    optixir.c_str(),
    optixir.size(),
    LOG, &LOG_SIZE,
    &module
  ));
  std::cout << "Module created" << std::endl;

  OPTIX_CHECK(optixModuleDestroy(module));
  OPTIX_CHECK(optixDeviceContextDestroy(context));
  
  std::cout << "Success!" << std::endl;

  return 0;
}


