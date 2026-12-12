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
  //Code for connecting the program to the GPU and Optix Drivers
  OptixDeviceContext context = nullptr;

  cudaFree(0);
  OPTIX_CHECK(optixInit());
  CUcontext cuCtx = 0;
  OPTIX_CHECK(optixDeviceContextCreate(cuCtx, 0, &context));

  // Reading in our .optixir file
  std::ifstream file(OPTIXIR_PATH, std::ios::binary);
  if (!file){
    std::cerr << "Couldn't open" << OPTIXIR_PATH << std::endl;
    return 1;
  }
  std::string optixir((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::cout << "Loaded " << optixir.size() << " bytes" << std::endl;

  // Module compile options (Settings for finishing compiling things like optimization and debugging)
  OptixModuleCompileOptions moduleCompileOptions = {};
  moduleCompileOptions.maxRegisterCount = OPTIX_COMPILE_DEFAULT_MAX_REGISTER_COUNT;
  moduleCompileOptions.optLevel         = OPTIX_COMPILE_OPTIMIZATION_DEFAULT;
  moduleCompileOptions.debugLevel       = OPTIX_COMPILE_DEBUG_LEVEL_MINIMAL;

  // Pipeline compile options (Settings that affect the whole raytracer)
  OptixPipelineCompileOptions pipelineCompileOptions = {};
  pipelineCompileOptions.usesMotionBlur                    = false;
  pipelineCompileOptions.traversableGraphFlags             = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_LEVEL_INSTANCING;
  pipelineCompileOptions.numPayloadValues                  = 3;
  pipelineCompileOptions.numAttributeValues                = 2;
  pipelineCompileOptions.exceptionFlags                    = OPTIX_EXCEPTION_FLAG_NONE;
  pipelineCompileOptions. pipelineLaunchParamsVariableName = "params";
  pipelineCompileOptions.usesPrimitiveTypeFlags            = OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE | OPTIX_PRIMITIVE_TYPE_FLAGS_SPHERE;

  // This is what is is going to actually compile the code into machine code for the graphics card
  OptixModule module = nullptr; //optix module is some struct we need to hand our compile options to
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

  // Program group options
  OptixProgramGroupOptions programGroupOptions = {};

  // Raygen program group (Basically just says our raygen function is __raygen__rg)
  OptixProgramGroupDesc raygenDesc = {};
  raygenDesc.kind                     = OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
  raygenDesc.raygen.module            = module;
  raygenDesc.raygen.entryFunctionName = "__raygen__rg";

  OptixProgramGroup raygenGroup = nullptr;
  OPTIX_CHECK_LOG(optixProgramGroupCreate(
    context,
    &raygenDesc,
    1,
    &programGroupOptions,
    LOG, &LOG_SIZE,
    &raygenGroup
  ));
  std::cout << "Raygen group created" << std::endl;

  // Miss program groups (define our two miss programs, radiance and shadow then fill the struct)
  OptixProgramGroupDesc missDescs[2] = {};
  missDescs[0].kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
  missDescs[0].miss.module = module;
  missDescs[0].miss.entryFunctionName = "__miss__radiance";

  missDescs[1].kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
  missDescs[1].miss.module = module;
  missDescs[1].miss.entryFunctionName = "__miss__shadow";

  OptixProgramGroup missGroups[2] = {};
  OPTIX_CHECK_LOG(optixProgramGroupCreate(
    context,
    missDescs,
    2,
    &programGroupOptions,
    LOG, &LOG_SIZE,
    missGroups
  ));
  std::cout << "Miss groups created" << std::endl;

  // Built-in sphere intersection module
  OptixBuiltinISOptions sphereISOptions = {};
  sphereISOptions.builtinISModuleType = OPTIX_PRIMITIVE_TYPE_SPHERE;
  sphereISOptions.usesMotionBlur      = false;

  OptixModule sphereModule = nullptr;
  OPTIX_CHECK(optixBuiltinISModuleGet(
    context,
    &moduleCompileOptions,
    &pipelineCompileOptions,
    &sphereISOptions,
    &sphereModule
  ));
  std::cout << "Successfully fetched the Sphere IS module" << std::endl;

  // Hit groups
  OptixProgramGroupDesc hitDescs[4] = {};

  // Triangle radiance
  hitDescs[0].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[0].hitgroup.moduleCH            = module;
  hitDescs[0].hitgroup.entryFunctionNameCH = "__closesthit__triangle";

  // Triangle shadow
  hitDescs[1].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[1].hitgroup.moduleCH            = module;
  hitDescs[1].hitgroup.entryFunctionNameCH = "__closesthit__shadow";

  // Sphere radiance
  hitDescs[2].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[2].hitgroup.moduleCH            = module;
  hitDescs[2].hitgroup.entryFunctionNameCH = "__closesthit__sphere";
  hitDescs[2].hitgroup.moduleIS            = sphereModule;

  // Sphere shadow
  hitDescs[3].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[3].hitgroup.moduleCH            = module;
  hitDescs[3].hitgroup.entryFunctionNameCH = "__closesthit__shadow";
  hitDescs[3].hitgroup.moduleIS            = sphereModule;

  OptixProgramGroup hitGroups[4] = {};
  OPTIX_CHECK_LOG(optixProgramGroupCreate(
    context,
    hitDescs,
    4,
    &programGroupOptions,
    LOG, &LOG_SIZE,
    hitGroups
  ));
  std::cout << "Hit groups created" << std::endl;

  //Pipeline link options
  OptixPipelineLinkOptions pipelineLinkOptions = {};
  pipelineLinkOptions.maxTraceDepth            = 2;
  pipelineLinkOptions.maxTraversableGraphDepth = 2;

  // All the program groups in one list
  OptixProgramGroup programGroups[] = {
    raygenGroup,
    missGroups[0], missGroups[1],
    hitGroups[0], hitGroups[1], hitGroups[2], hitGroups[3]
  };

  OptixPipeline pipeline = nullptr;
  OPTIX_CHECK_LOG(optixPipelineCreate(
    context,
    &pipelineCompileOptions,
    &pipelineLinkOptions,
    programGroups,
    sizeof(programGroups) / sizeof(programGroups[0]),
    LOG, &LOG_SIZE,
    &pipeline
  ));
  std::cout << "Pipeline created" << std::endl;

  //cleanup 
  for (int i = 0; i < 4; i++){
    OPTIX_CHECK(optixProgramGroupDestroy(hitGroups[i]));
  }
  OPTIX_CHECK(optixProgramGroupDestroy(missGroups[0]));
  OPTIX_CHECK(optixProgramGroupDestroy(missGroups[1]));
  OPTIX_CHECK(optixProgramGroupDestroy(raygenGroup));
  OPTIX_CHECK(optixModuleDestroy(module));
  OPTIX_CHECK(optixDeviceContextDestroy(context));
  
  std::cout << "Success!" << std::endl;

  return 0;
}


