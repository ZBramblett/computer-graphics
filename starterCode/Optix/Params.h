#pragma once
#include "optix.h"
#include "vector_types.h"

enum RayType {
  RAY_TYPE_RADIANCE = 0,
  RAY_TYPE_SHADOW   = 1,
  RAY_TYPE_COUNT    = 2
};

struct Params
{
  uchar4 *image;
  unsigned int image_width;
  unsigned int image_height;


  //Don't have a camera yet, add back later
//   float3 cam_eye;
//   float3 cam_u, cam_v, cam_w;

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
  // No data needed
};