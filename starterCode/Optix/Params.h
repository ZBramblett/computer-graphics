#pragma once
#include "optix.h"
#include "vector_types.h"

enum RayType {
  RAY_TYPE_RADIANCE = 0,
  RAY_TYPE_SHADOW   = 1,
  RAY_TYPE_COUNT    = 2
};

enum ShaderType {
  LAMBERTIAN = 0,
  BLINNPHONG = 1,
  MIRROR     = 2
};

// Shared by host and device
struct Material
{
  float3 diffuse;
  float3 specular;
  float  phongExp;
  float  mirrorCoef;
  int    shadeType;
};

struct PointLight
{
  float3 position;
  float3 intensity;
};
struct Params
{
  uchar4 *image;
  unsigned int image_width;
  unsigned int image_height;

  // Camera (copied from PerspectiveCamera)
  float3 cam_eye;
  float3 cam_u, cam_v, cam_w;
  float  cam_left, cam_right, cam_bottom, cam_top;
  float  cam_focalLength;

  PointLight *lights;
  unsigned int numLights;

  OptixTraversableHandle handle;  // the IAS
};





struct RayGenData
{
  // No data needed
};


struct MissData
{
  float3 bg_color;
};


struct HitGroupData
{
  Material *materials;      // All materials
  int      *materialIndex;  // Material index per primitive in this GAS
};