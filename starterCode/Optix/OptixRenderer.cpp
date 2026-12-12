#include "OptixRenderer.h"

#include <optix_stubs.h>
#include <sutil/Exception.h>

#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>

// Prints OptiX's own warnings/errors to the terminal (from optixPathTracer.cpp)
static void context_log_cb( unsigned int level, const char* tag, const char* message, void* /*cbdata */ )
{
    std::cerr << "[" << std::setw( 2 ) << level << "][" << std::setw( 12 ) << tag << "]: " << message << "\n";
}

// Connects the program to the GPU and OptiX drivers
void createContext( RendererState& state )
{
    // Initialize CUDA
    CUDA_CHECK( cudaFree( 0 ) );

    OptixDeviceContext context;
    CUcontext          cu_ctx = 0;  // zero means take the current context
    OPTIX_CHECK( optixInit() );
    OptixDeviceContextOptions options = {};
    options.logCallbackFunction       = &context_log_cb;
    options.logCallbackLevel          = 4;
#ifdef DEBUG
    // This may incur significant performance cost and should only be done during development.
    options.validationMode = OPTIX_DEVICE_CONTEXT_VALIDATION_MODE_ALL;
#endif
    OPTIX_CHECK( optixDeviceContextCreate( cu_ctx, &options, &context ) );

    state.context = context;
}

// Loads the .optixir file and compiles it into a module, then fetches the built in sphere intersection module
void createModule( RendererState& state )
{
  // Reading in our .optixir file
  std::ifstream file(OPTIXIR_PATH, std::ios::binary);
  if (!file){
    throw sutil::Exception("Couldn't open " OPTIXIR_PATH);
  }
  std::string optixir((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::cout << "Loaded " << optixir.size() << " bytes" << std::endl;

  // Module compile options (Settings for finishing compiling things like optimization and debugging)
  OptixModuleCompileOptions moduleCompileOptions = {};
  moduleCompileOptions.maxRegisterCount = OPTIX_COMPILE_DEFAULT_MAX_REGISTER_COUNT;
  moduleCompileOptions.optLevel         = OPTIX_COMPILE_OPTIMIZATION_DEFAULT;
  moduleCompileOptions.debugLevel       = OPTIX_COMPILE_DEBUG_LEVEL_MINIMAL;

  // Pipeline compile options (Settings that affect the whole raytracer)
  OptixPipelineCompileOptions& pipelineCompileOptions = state.pipelineCompileOptions;
  pipelineCompileOptions.usesMotionBlur                    = false;
  pipelineCompileOptions.traversableGraphFlags             = OPTIX_TRAVERSABLE_GRAPH_FLAG_ALLOW_SINGLE_LEVEL_INSTANCING;
  pipelineCompileOptions.numPayloadValues                  = 3;
  pipelineCompileOptions.numAttributeValues                = 2;
  pipelineCompileOptions.exceptionFlags                    = OPTIX_EXCEPTION_FLAG_NONE;
  pipelineCompileOptions.pipelineLaunchParamsVariableName  = "params";
  pipelineCompileOptions.usesPrimitiveTypeFlags            = OPTIX_PRIMITIVE_TYPE_FLAGS_TRIANGLE | OPTIX_PRIMITIVE_TYPE_FLAGS_SPHERE;
  pipelineCompileOptions.pipelineLaunchParamsSizeInBytes   = sizeof(Params);

  // This is what is is going to actually compile the code into machine code for the graphics card
  OPTIX_CHECK_LOG(optixModuleCreate(
    state.context,
    &moduleCompileOptions,
    &pipelineCompileOptions,
    optixir.c_str(),
    optixir.size(),
    LOG, &LOG_SIZE,
    &state.module
  ));
  std::cout << "Module created" << std::endl;

  // Built-in sphere intersection module
  OptixBuiltinISOptions sphereISOptions = {};
  sphereISOptions.builtinISModuleType = OPTIX_PRIMITIVE_TYPE_SPHERE;
  sphereISOptions.usesMotionBlur      = false;

  OPTIX_CHECK(optixBuiltinISModuleGet(
    state.context,
    &moduleCompileOptions,
    &pipelineCompileOptions,
    &sphereISOptions,
    &state.sphereModule
  ));
  std::cout << "Successfully fetched the Sphere IS module" << std::endl;
}

// Tells OptiX which function in the module is which program (raygen, miss, hit)
void createProgramGroups( RendererState& state )
{
  // Program group options
  OptixProgramGroupOptions programGroupOptions = {};

  // Raygen program group (Basically just says our raygen function is __raygen__rg)
  OptixProgramGroupDesc raygenDesc = {};
  raygenDesc.kind                     = OPTIX_PROGRAM_GROUP_KIND_RAYGEN;
  raygenDesc.raygen.module            = state.module;
  raygenDesc.raygen.entryFunctionName = "__raygen__rg";

  OPTIX_CHECK_LOG(optixProgramGroupCreate(
    state.context,
    &raygenDesc,
    1,
    &programGroupOptions,
    LOG, &LOG_SIZE,
    &state.raygenGroup
  ));
  std::cout << "Raygen group created" << std::endl;

  // Miss program groups (define our two miss programs, radiance and shadow then fill the struct)
  OptixProgramGroupDesc missDescs[2] = {};
  missDescs[0].kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
  missDescs[0].miss.module = state.module;
  missDescs[0].miss.entryFunctionName = "__miss__radiance";

  missDescs[1].kind = OPTIX_PROGRAM_GROUP_KIND_MISS;
  missDescs[1].miss.module = state.module;
  missDescs[1].miss.entryFunctionName = "__miss__shadow";

  OPTIX_CHECK_LOG(optixProgramGroupCreate(
    state.context,
    missDescs,
    2,
    &programGroupOptions,
    LOG, &LOG_SIZE,
    state.missGroups
  ));
  std::cout << "Miss groups created" << std::endl;

  // Hit groups
  OptixProgramGroupDesc hitDescs[4] = {};

  // Triangle radiance
  hitDescs[0].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[0].hitgroup.moduleCH            = state.module;
  hitDescs[0].hitgroup.entryFunctionNameCH = "__closesthit__triangle";

  // Triangle shadow
  hitDescs[1].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[1].hitgroup.moduleCH            = state.module;
  hitDescs[1].hitgroup.entryFunctionNameCH = "__closesthit__shadow";

  // Sphere radiance
  hitDescs[2].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[2].hitgroup.moduleCH            = state.module;
  hitDescs[2].hitgroup.entryFunctionNameCH = "__closesthit__sphere";
  hitDescs[2].hitgroup.moduleIS            = state.sphereModule;

  // Sphere shadow
  hitDescs[3].kind                         = OPTIX_PROGRAM_GROUP_KIND_HITGROUP;
  hitDescs[3].hitgroup.moduleCH            = state.module;
  hitDescs[3].hitgroup.entryFunctionNameCH = "__closesthit__shadow";
  hitDescs[3].hitgroup.moduleIS            = state.sphereModule;

  OPTIX_CHECK_LOG(optixProgramGroupCreate(
    state.context,
    hitDescs,
    4,
    &programGroupOptions,
    LOG, &LOG_SIZE,
    state.hitGroups
  ));
  std::cout << "Hit groups created" << std::endl;
}

// Links all the program groups into one pipeline
void createPipeline( RendererState& state )
{
  //Pipeline link options
  OptixPipelineLinkOptions pipelineLinkOptions = {};
  pipelineLinkOptions.maxTraceDepth            = 2;
  pipelineLinkOptions.maxTraversableGraphDepth = 2;

  // All the program groups in one list
  OptixProgramGroup programGroups[] = {
    state.raygenGroup,
    state.missGroups[0], state.missGroups[1],
    state.hitGroups[0], state.hitGroups[1], state.hitGroups[2], state.hitGroups[3]
  };

  OPTIX_CHECK_LOG(optixPipelineCreate(
    state.context,
    &state.pipelineCompileOptions,
    &pipelineLinkOptions,
    programGroups,
    sizeof(programGroups) / sizeof(programGroups[0]),
    LOG, &LOG_SIZE,
    &state.pipeline
  ));
  std::cout << "Pipeline created" << std::endl;
}

// Set up shader binding table
void createSBT( RendererState& state )
{
  OptixShaderBindingTable& sbt = state.sbt;

  CUdeviceptr raygen_record;
  const size_t raygen_record_size = sizeof(RayGenSbtRecord);
  CUDA_CHECK(cudaMalloc(reinterpret_cast<void **>(&raygen_record), raygen_record_size));
  RayGenSbtRecord rg_sbt;
  OPTIX_CHECK(optixSbtRecordPackHeader(state.raygenGroup, &rg_sbt));
  CUDA_CHECK(cudaMemcpy(
    reinterpret_cast<void *>(raygen_record),
    &rg_sbt,
    raygen_record_size,
    cudaMemcpyHostToDevice));

  CUdeviceptr miss_record;
  size_t miss_record_size = sizeof(MissSbtRecord)* 2;
  CUDA_CHECK(cudaMalloc(reinterpret_cast<void **>(&miss_record), miss_record_size));
  MissSbtRecord missSbtRecords[2] = {};
  missSbtRecords[0].data = { 0.3f, 0.1f, 0.2f };
  for (int i = 0; i < 2 ; i++){
    OPTIX_CHECK(optixSbtRecordPackHeader(state.missGroups[i], &missSbtRecords[i]));
  }
  CUDA_CHECK(cudaMemcpy(
    reinterpret_cast<void *>(miss_record),
    missSbtRecords,
    miss_record_size,
    cudaMemcpyHostToDevice));

  CUdeviceptr hitgroup_record;
  size_t hitgroup_record_size = sizeof(HitGroupSbtRecord);
  CUDA_CHECK(cudaMalloc(reinterpret_cast<void **>(&hitgroup_record), hitgroup_record_size * 4));
  HitGroupSbtRecord hgSbtRecords[4] = {};
  for (int i = 0; i < 4; i++){
    OPTIX_CHECK(optixSbtRecordPackHeader(state.hitGroups[i], &hgSbtRecords[i]));
  }
  CUDA_CHECK(cudaMemcpy(
    reinterpret_cast<void *>(hitgroup_record),
    hgSbtRecords,
    hitgroup_record_size * 4,
    cudaMemcpyHostToDevice));

  sbt.raygenRecord = raygen_record;
  sbt.missRecordBase = miss_record;
  sbt.missRecordStrideInBytes = sizeof(MissSbtRecord);
  sbt.missRecordCount = 2;
  sbt.hitgroupRecordBase = hitgroup_record;
  sbt.hitgroupRecordStrideInBytes = sizeof(HitGroupSbtRecord);
  sbt.hitgroupRecordCount = 4;
}

// Frees GPU memory, then destroys OptiX objects in reverse creation order
void cleanupState( RendererState& state )
{
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.sbt.raygenRecord)));
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.sbt.missRecordBase)));
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.sbt.hitgroupRecordBase)));

  OPTIX_CHECK(optixPipelineDestroy(state.pipeline));
  for (int i = 0; i < 4; i++){
    OPTIX_CHECK(optixProgramGroupDestroy(state.hitGroups[i]));
  }
  OPTIX_CHECK(optixProgramGroupDestroy(state.missGroups[0]));
  OPTIX_CHECK(optixProgramGroupDestroy(state.missGroups[1]));
  OPTIX_CHECK(optixProgramGroupDestroy(state.raygenGroup));
  OPTIX_CHECK(optixModuleDestroy(state.module));
  OPTIX_CHECK(optixModuleDestroy(state.sphereModule));
  OPTIX_CHECK(optixDeviceContextDestroy(state.context));
}
