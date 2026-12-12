#include <optix.h>
#include "Params.h"

extern "C" {
__constant__ Params params;
}

//Raygeneration
extern "C" __global__ void __raygen__rg()
{
  // Lookup our location within the launch grid
  const uint3 idx = optixGetLaunchIndex();
  const uint3 dim = optixGetLaunchDimensions();

  // Map our launch idx to a screen location and create a ray from the camera
  // location through the screen
  float3 ray_origin, ray_direction;
//   computeRay(idx, dim, ray_origin, ray_direction); not using rn

  // Trace the ray against our scene hierarchy
//   unsigned int p0, p1, p2;
//   optixTrace(
//     params.handle,
//     ray_origin,
//     ray_direction,
//     0.0f,// Min intersection distance
//     1e16f,// Max intersection distance
//     0.0f,// rayTime -- used for motion blur
//     OptixVisibilityMask(255),// Specify always visible
//     OPTIX_RAY_FLAG_NONE,
//     0,// SBT offset   -- See SBT discussion
//     RAY_TYPE_COUNT,// SBT stride   -- See SBT discussion
//     0,// missSBTIndex -- See SBT discussion
//     p0,
//     p1,
//     p2);
//   float3 result;
//   result.x = __uint_as_float(p0);
//   result.y = __uint_as_float(p1);
//   result.z = __uint_as_float(p2);

  // Record results in our output raster
  //making a gradient
  float fraction1 = float(idx.x) / (dim.x - 1);
  float fraction2 = float(idx.y) / (dim.y - 1);
  float red = 255.0f * fraction1;
  float green = 255.0f * fraction2;

  params.image[idx.y * params.image_width + idx.x] = make_uchar4(red, green, 64.0, 255.0);
}
//What to do on miss
extern "C" __global__ void __miss__radiance()
{

}

extern "C" __global__ void __miss__shadow()
{

}
//What to do on a hit
extern "C" __global__ void __closesthit__triangle()
{

}

extern "C" __global__ void __closesthit__sphere()
{

}

extern "C" __global__ void __closesthit__shadow()
{

}