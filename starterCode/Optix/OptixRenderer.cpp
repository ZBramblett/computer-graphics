#include "OptixRenderer.h"

#include <optix_stubs.h>
#include <sutil/Exception.h>
#include <sutil/vec_math.h>

#include <array>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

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

// Builds every acceleration structure: one GAS per primitive type, then the IAS over them
void buildAccel( RendererState& state )
{
    buildTriangleGas( state );
    buildSphereGas( state );
    buildIas( state );
}

// Builds the triangle GAS (from optixTriangle.cpp "accel handling")
void buildTriangleGas( RendererState& state )
{
    // Use default options for simplicity.  In a real use case we would want to
    // enable compaction, etc
    OptixAccelBuildOptions accel_options = {};
    accel_options.buildFlags = OPTIX_BUILD_FLAG_NONE;
    accel_options.operation  = OPTIX_BUILD_OPERATION_BUILD;

    // Triangle build input: simple list of three vertices
    const std::array<float3, 3> vertices =
    { {
          { -0.5f, -0.5f, 0.0f },
          {  0.5f, -0.5f, 0.0f },
          {  0.0f,  0.5f, 0.0f }
    } };

    const size_t vertices_size = sizeof( float3 )*vertices.size();
    CUdeviceptr d_vertices=0;
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &d_vertices ), vertices_size ) );
    CUDA_CHECK( cudaMemcpy(
                reinterpret_cast<void*>( d_vertices ),
                vertices.data(),
                vertices_size,
                cudaMemcpyHostToDevice
                ) );

    // Our build input is a simple list of non-indexed triangle vertices
    const uint32_t triangle_input_flags[1] = { OPTIX_GEOMETRY_FLAG_NONE };
    OptixBuildInput triangle_input = {};
    triangle_input.type                        = OPTIX_BUILD_INPUT_TYPE_TRIANGLES;
    triangle_input.triangleArray.vertexFormat  = OPTIX_VERTEX_FORMAT_FLOAT3;
    triangle_input.triangleArray.numVertices   = static_cast<uint32_t>( vertices.size() );
    triangle_input.triangleArray.vertexBuffers = &d_vertices;
    triangle_input.triangleArray.flags         = triangle_input_flags;
    triangle_input.triangleArray.numSbtRecords = 1;

    OptixAccelBufferSizes gas_buffer_sizes;
    OPTIX_CHECK( optixAccelComputeMemoryUsage(
                state.context,
                &accel_options,
                &triangle_input,
                1, // Number of build inputs
                &gas_buffer_sizes
                ) );
    CUdeviceptr d_temp_buffer_gas;
    CUDA_CHECK( cudaMalloc(
                reinterpret_cast<void**>( &d_temp_buffer_gas ),
                gas_buffer_sizes.tempSizeInBytes
                ) );
    CUDA_CHECK( cudaMalloc(
                reinterpret_cast<void**>( &state.d_triangleGasOutputBuffer ),
                gas_buffer_sizes.outputSizeInBytes
                ) );

    OPTIX_CHECK( optixAccelBuild(
                state.context,
                0,                  // CUDA stream
                &accel_options,
                &triangle_input,
                1,                  // num build inputs
                d_temp_buffer_gas,
                gas_buffer_sizes.tempSizeInBytes,
                state.d_triangleGasOutputBuffer,
                gas_buffer_sizes.outputSizeInBytes,
                &state.triangleGasHandle,
                nullptr,            // emitted property list
                0                   // num emitted properties
                ) );

    // We can now free the scratch space buffer used during build and the vertex
    // inputs, since they are not needed by our trivial shading method
    CUDA_CHECK( cudaFree( reinterpret_cast<void*>( d_temp_buffer_gas ) ) );
    CUDA_CHECK( cudaFree( reinterpret_cast<void*>( d_vertices        ) ) );
    std::cout << "Triangle GAS built" << std::endl;
}

// Builds the sphere GAS, with compaction (from optixSphere.cpp "accel handling")
void buildSphereGas( RendererState& state )
{
    OptixAccelBuildOptions accel_options = {};
    accel_options.buildFlags = OPTIX_BUILD_FLAG_ALLOW_COMPACTION | OPTIX_BUILD_FLAG_ALLOW_RANDOM_VERTEX_ACCESS;
    accel_options.operation  = OPTIX_BUILD_OPERATION_BUILD;

    // sphere build input

    float3 sphereVertex = make_float3( 0.f, 0.f, 0.f );
    float  sphereRadius = 1.5f;

    CUdeviceptr d_vertex_buffer;
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &d_vertex_buffer ), sizeof( float3 ) ) );
    CUDA_CHECK( cudaMemcpy( reinterpret_cast<void*>( d_vertex_buffer ), &sphereVertex,
                            sizeof( float3 ), cudaMemcpyHostToDevice ) );

    CUdeviceptr d_radius_buffer;
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &d_radius_buffer ), sizeof( float ) ) );
    CUDA_CHECK( cudaMemcpy( reinterpret_cast<void*>( d_radius_buffer ), &sphereRadius, sizeof( float ),
                            cudaMemcpyHostToDevice ) );

    OptixBuildInput sphere_input = {};

    sphere_input.type                      = OPTIX_BUILD_INPUT_TYPE_SPHERES;
    sphere_input.sphereArray.vertexBuffers = &d_vertex_buffer;
    sphere_input.sphereArray.numVertices   = 1;
    sphere_input.sphereArray.radiusBuffers = &d_radius_buffer;

    uint32_t sphere_input_flags[1]         = {OPTIX_GEOMETRY_FLAG_NONE};
    sphere_input.sphereArray.flags         = sphere_input_flags;
    sphere_input.sphereArray.numSbtRecords = 1;

    OptixAccelBufferSizes gas_buffer_sizes;
    OPTIX_CHECK( optixAccelComputeMemoryUsage( state.context, &accel_options, &sphere_input, 1, &gas_buffer_sizes ) );
    CUdeviceptr d_temp_buffer_gas;
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &d_temp_buffer_gas ), gas_buffer_sizes.tempSizeInBytes ) );

    // non-compacted output
    CUdeviceptr d_buffer_temp_output_gas_and_compacted_size;
    size_t      compactedSizeOffset = roundUp<size_t>( gas_buffer_sizes.outputSizeInBytes, 8ull );
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &d_buffer_temp_output_gas_and_compacted_size ),
                            compactedSizeOffset + 8 ) );

    OptixAccelEmitDesc emitProperty = {};
    emitProperty.type               = OPTIX_PROPERTY_TYPE_COMPACTED_SIZE;
    emitProperty.result = ( CUdeviceptr )( (char*)d_buffer_temp_output_gas_and_compacted_size + compactedSizeOffset );

    OPTIX_CHECK( optixAccelBuild( state.context,
                                  0,  // CUDA stream
                                  &accel_options, &sphere_input,
                                  1,  // num build inputs
                                  d_temp_buffer_gas, gas_buffer_sizes.tempSizeInBytes,
                                  d_buffer_temp_output_gas_and_compacted_size, gas_buffer_sizes.outputSizeInBytes, &state.sphereGasHandle,
                                  &emitProperty,  // emitted property list
                                  1               // num emitted properties
                                  ) );

    state.d_sphereGasOutputBuffer = d_buffer_temp_output_gas_and_compacted_size;

    CUDA_CHECK( cudaFree( (void*)d_temp_buffer_gas ) );
    CUDA_CHECK( cudaFree( (void*)d_vertex_buffer ) );
    CUDA_CHECK( cudaFree( (void*)d_radius_buffer ) );

    size_t compacted_gas_size;
    CUDA_CHECK( cudaMemcpy( &compacted_gas_size, (void*)emitProperty.result, sizeof( size_t ), cudaMemcpyDeviceToHost ) );

    if( compacted_gas_size < gas_buffer_sizes.outputSizeInBytes )
    {
        CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &state.d_sphereGasOutputBuffer ), compacted_gas_size ) );

        // use handle as input and output
        OPTIX_CHECK( optixAccelCompact( state.context, 0, state.sphereGasHandle, state.d_sphereGasOutputBuffer, compacted_gas_size, &state.sphereGasHandle ) );

        CUDA_CHECK( cudaFree( (void*)d_buffer_temp_output_gas_and_compacted_size ) );
    }
    else
    {
        state.d_sphereGasOutputBuffer = d_buffer_temp_output_gas_and_compacted_size;
    }
    std::cout << "Sphere GAS built" << std::endl;
}

// Builds the IAS: one instance per GAS, with compaction (from optixDynamicGeometry.cpp "Build the IAS")
void buildIas( RendererState& state )
{
    // Identity transforms for now (3x4 row-major)
    const float identity[12] = { 1, 0, 0, 0,
                                 0, 1, 0, 0,
                                 0, 0, 1, 0 };

    std::vector<OptixInstance> instances( 2 );

    for( size_t i = 0; i < instances.size(); ++i )
    {
        memcpy( instances[i].transform, identity, sizeof( float ) * 12 );
        instances[i].visibilityMask = 255;
    }

    // sbtOffset picks the instance's first hit record: triangles use records 0-1, spheres 2-3
    instances[0].traversableHandle = state.triangleGasHandle;
    instances[0].sbtOffset         = 0;
    instances[1].traversableHandle = state.sphereGasHandle;
    instances[1].sbtOffset         = RAY_TYPE_COUNT;

    size_t      instances_size_in_bytes = sizeof( OptixInstance ) * instances.size();
    CUDA_CHECK( cudaMalloc( ( void** )&state.d_instances, instances_size_in_bytes ) );
    CUDA_CHECK( cudaMemcpy( ( void* )state.d_instances, instances.data(), instances_size_in_bytes, cudaMemcpyHostToDevice ) );

    OptixBuildInput ias_instance_input = {};
    ias_instance_input.type = OPTIX_BUILD_INPUT_TYPE_INSTANCES;
    ias_instance_input.instanceArray.instances = state.d_instances;
    ias_instance_input.instanceArray.numInstances = static_cast<int>( instances.size() );

    OptixAccelBuildOptions ias_accel_options = {};
    ias_accel_options.buildFlags = OPTIX_BUILD_FLAG_ALLOW_COMPACTION;
    ias_accel_options.motionOptions.numKeys = 1;
    ias_accel_options.operation = OPTIX_BUILD_OPERATION_BUILD;

    OptixAccelBufferSizes ias_buffer_sizes;
    OPTIX_CHECK( optixAccelComputeMemoryUsage( state.context, &ias_accel_options, &ias_instance_input, 1, &ias_buffer_sizes ) );

    // non-compacted output
    CUdeviceptr d_buffer_temp_output_ias_and_compacted_size;
    size_t      compactedSizeOffset = roundUp<size_t>( ias_buffer_sizes.outputSizeInBytes, 8ull );
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &d_buffer_temp_output_ias_and_compacted_size ), compactedSizeOffset + 8 ) );

    CUdeviceptr d_ias_temp_buffer;
    CUDA_CHECK( cudaMalloc( (void**)&d_ias_temp_buffer, ias_buffer_sizes.tempSizeInBytes ) );

    OptixAccelEmitDesc emitProperty = {};
    emitProperty.type   = OPTIX_PROPERTY_TYPE_COMPACTED_SIZE;
    emitProperty.result = ( CUdeviceptr )( (char*)d_buffer_temp_output_ias_and_compacted_size + compactedSizeOffset );

    OPTIX_CHECK( optixAccelBuild( state.context, 0, &ias_accel_options, &ias_instance_input, 1, d_ias_temp_buffer,
                                  ias_buffer_sizes.tempSizeInBytes, d_buffer_temp_output_ias_and_compacted_size,
                                  ias_buffer_sizes.outputSizeInBytes, &state.iasHandle, &emitProperty, 1 ) );

    CUDA_CHECK( cudaFree( (void*)d_ias_temp_buffer ) );

    // Compress the IAS

    size_t compacted_ias_size;
    CUDA_CHECK( cudaMemcpy( &compacted_ias_size, (void*)emitProperty.result, sizeof( size_t ), cudaMemcpyDeviceToHost ) );

    if( compacted_ias_size < ias_buffer_sizes.outputSizeInBytes )
    {
        CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &state.d_iasOutputBuffer ), compacted_ias_size ) );

        // use handle as input and output
        OPTIX_CHECK( optixAccelCompact( state.context, 0, state.iasHandle, state.d_iasOutputBuffer,
                                        compacted_ias_size, &state.iasHandle ) );

        CUDA_CHECK( cudaFree( (void*)d_buffer_temp_output_ias_and_compacted_size ) );
    }
    else
    {
        state.d_iasOutputBuffer = d_buffer_temp_output_ias_and_compacted_size;
    }
    std::cout << "IAS built" << std::endl;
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
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.d_triangleGasOutputBuffer)));
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.d_sphereGasOutputBuffer)));
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.d_instances)));
  CUDA_CHECK(cudaFree(reinterpret_cast<void *>(state.d_iasOutputBuffer)));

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
