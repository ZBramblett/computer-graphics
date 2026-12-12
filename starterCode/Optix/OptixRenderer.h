#pragma once
#include <optix.h>
#include <cuda_runtime.h>
#include "Params.h"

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

  OptixModule module       = nullptr;
  OptixModule sphereModule = nullptr;
  OptixPipelineCompileOptions pipelineCompileOptions = {};
  OptixPipeline pipeline = nullptr;

  OptixProgramGroup raygenGroup   = nullptr;
  OptixProgramGroup missGroups[2] = {};
  OptixProgramGroup hitGroups[4]  = {};

  CUstream stream = 0;
  Params params = {};
  CUdeviceptr d_params = 0;

  OptixShaderBindingTable sbt = {};
};

// Setup stages, called in this order (same order as optixPathTracer's main)
void createContext(RendererState &state);
void createModule(RendererState &state);
void createProgramGroups(RendererState &state);
void createPipeline(RendererState &state);
void createSBT(RendererState &state);
void cleanupState(RendererState &state);
