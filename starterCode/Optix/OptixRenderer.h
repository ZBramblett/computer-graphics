#pragma once
#include <optix.h>
#include <cuda_runtime.h>
#include "Params.h"
#include "OptixSceneLoader.h"

// SBT record: header (filled by optixSbtRecordPackHeader) + our per-record data
template<typename T>
struct SbtRecord
{
  __align__(OPTIX_SBT_RECORD_ALIGNMENT) char header[OPTIX_SBT_RECORD_HEADER_SIZE];
  T data;
};

typedef SbtRecord<RayGenData> RayGenSbtRecord;
typedef SbtRecord<MissData> MissSbtRecord;
typedef SbtRecord<HitGroupData> HitGroupSbtRecord;

// Everything the renderer owns (modeled on PathTracerState in optixPathTracer.cpp)
struct RendererState
{
  OptixDeviceContext context = nullptr;

  // Triangle GAS (acceleration structure) handle + the GPU memory it lives in
  OptixTraversableHandle triangleGasHandle = 0;
  CUdeviceptr d_triangleGasOutputBuffer    = 0;

  // Sphere GAS
  OptixTraversableHandle sphereGasHandle = 0;
  CUdeviceptr d_sphereGasOutputBuffer    = 0;

  // IAS: one instance per GAS. Its handle is what raygen traces against
  OptixTraversableHandle iasHandle = 0;
  CUdeviceptr d_instances          = 0;
  CUdeviceptr d_iasOutputBuffer    = 0;

  OptixModule module       = nullptr;
  OptixModule sphereModule = nullptr;
  OptixPipelineCompileOptions pipelineCompileOptions = {};
  OptixPipeline pipeline = nullptr;

  OptixProgramGroup raygenGroup   = nullptr;
  OptixProgramGroup missGroups[2] = {};
  OptixProgramGroup hitGroups[4]  = {};

  // Material data on the GPU
  CUdeviceptr d_materials      = 0;
  CUdeviceptr d_triMaterial    = 0;
  CUdeviceptr d_sphereMaterial = 0;

  CUstream stream = 0;
  Params params = {};
  CUdeviceptr d_params = 0;

  OptixShaderBindingTable sbt = {};
};

// Setup stages, called in this order (same order as optixPathTracer's main)
void createContext(RendererState &state);
void buildAccel(RendererState &state, const SceneData &scene);  // calls the three below
void buildTriangleGas(RendererState &state, const SceneData &scene);
void buildSphereGas(RendererState &state, const SceneData &scene);
void buildIas(RendererState &state);
void createModule(RendererState &state);
void createProgramGroups(RendererState &state);
void createPipeline(RendererState &state);
void createSBT(RendererState &state, const SceneData &scene);
void cleanupState(RendererState &state);
