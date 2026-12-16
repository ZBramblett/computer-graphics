#include <optix.h>
#include <sutil/cuda/helpers.h>
#include <sutil/vec_math.h>
#include "Params.h"

extern "C" {
__constant__ Params params;
}

// Write a color into the payload
static __forceinline__ __device__ void setPayload( float3 p )
{
    optixSetPayload_0( __float_as_uint( p.x ) );
    optixSetPayload_1( __float_as_uint( p.y ) );
    optixSetPayload_2( __float_as_uint( p.z ) );
}

// Camera ray through a pixel
static __forceinline__ __device__ void computeRay( uint3 idx, uint3 dim, float3& origin, float3& direction )
{
    // Pixel position on the image plane
    const float u = params.cam_left   + ( params.cam_right - params.cam_left   ) * idx.x / dim.x;
    const float v = params.cam_bottom + ( params.cam_top   - params.cam_bottom ) * idx.y / dim.y;

    origin    = params.cam_eye;
    direction = normalize( -params.cam_focalLength * params.cam_w + u * params.cam_u + v * params.cam_v );
}

// Normal shader: map the normal from [-1,1] to [0,1]
static __forceinline__ __device__ float3 normalShade( float3 normal )
{
    return ( normal + make_float3( 1.0f ) ) * 0.5f;
}

static __forceinline__ __device__ bool shadowRaygen( float3 hitpoint, float3 lightDir, float lightDist)
{
    unsigned int occluded = 0;
    optixTrace(
      params.handle,
      hitpoint,
      lightDir,
      0.0001f,// Min intersection distance (we make small for no self intersection stuff)
      lightDist,// Max intersection distance
      0.0f,// rayTime -- used for motion blur
      OptixVisibilityMask(255),// Specify always visible
      OPTIX_RAY_FLAG_TERMINATE_ON_FIRST_HIT,
      RAY_TYPE_SHADOW,// SBT offset
      RAY_TYPE_COUNT,// SBT stride
      RAY_TYPE_SHADOW,// missSBTIndex
      occluded);
      return occluded != 0;
}

// Lambertian shader boyyy
static __forceinline__ __device__ float3 lambertian(const Material &mat, float3 hitpoint, float3 normal)
{
    if( dot( normal, optixGetWorldRayDirection()) > 0.0f )
        normal = -normal;

    float3 result = make_float3( 0.0f );

    for( unsigned int i = 0; i < params.numLights; i++){
        const PointLight& light = params.lights[i];
        float3 lightDir = normalize( light.position - hitpoint );
        float lightDis = length(light.position - hitpoint);
        //light attenuation added for my final render
        float atten = 1 / (1 + 0.2f * pow(lightDis, 2));
        if (shadowRaygen(hitpoint, lightDir, lightDis)){
            continue;
        }
        float diff = fmaxf( 0.0f, dot( lightDir, normal ) );
        result += light.intensity * atten * diff * mat.diffuse;
    }
    return result;
}

// Blinn-Phong shader!
static __forceinline__ __device__ float3 blinnPhong(const Material &mat, float3 hitpoint, float3 normal)
{
  if (dot(normal, optixGetWorldRayDirection()) > 0.0f)
    normal = -normal;

  float3 viewDir = normalize(-optixGetWorldRayDirection());
  float3 result = make_float3(0.0f);

  for (unsigned int i = 0; i < params.numLights; i++) {
    const PointLight &light = params.lights[i];
    float3 lightDir = normalize(light.position - hitpoint);
    float lightDis = length(light.position - hitpoint);
    if (shadowRaygen(hitpoint, lightDir, lightDis)) {
      continue;
    }
    //light attenuation added for my final render
    float atten = 1 / (1 + 0.2f * pow(lightDis, 2));
    float diff = fmaxf(0.0f, dot(lightDir, normal));
    float3 halfVec = normalize(lightDir + viewDir);
    float blinnLighting = pow(fmaxf(0.0f, dot(normal, halfVec)), mat.phongExp);
    result += light.intensity * atten * (diff * mat.diffuse + mat.specular * blinnLighting);
  }
  return result;
}

//Shade function that takes in the material to determine what shader to use
static __forceinline__ __device__ float3 shade( const Material& mat, float3 hitPoint, float3 normal){
    switch( mat.shadeType ){
        case BLINNPHONG: return blinnPhong(mat, hitPoint, normal);
        // case MIRROR:     return mirror();
        default:         return lambertian(mat, hitPoint, normal);
    }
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
    computeRay( idx, dim, ray_origin, ray_direction );

    // Trace the ray against our scene hierarchy
    unsigned int p0, p1, p2;
    optixTrace(
            params.handle,
            ray_origin,
            ray_direction,
            0.0f,                // Min intersection distance
            1e16f,               // Max intersection distance
            0.0f,                // rayTime -- used for motion blur
            OptixVisibilityMask( 255 ), // Specify always visible
            OPTIX_RAY_FLAG_NONE,
            RAY_TYPE_RADIANCE,   // SBT offset
            RAY_TYPE_COUNT,      // SBT stride
            RAY_TYPE_RADIANCE,   // missSBTIndex
            p0, p1, p2 );
    float3 result;
    result.x = __uint_as_float( p0 );
    result.y = __uint_as_float( p1 );
    result.z = __uint_as_float( p2 );

    // Record results in our output raster
    // result = result / (1.0f + result); //tone mapping (Commented out because it looked kinda bad lol)
    params.image[idx.y * params.image_width + idx.x] = sutil::make_color( result );
}

//What to do on miss
extern "C" __global__ void __miss__radiance()
{
    MissData* miss_data  = reinterpret_cast<MissData*>( optixGetSbtDataPointer() );
    setPayload( miss_data->bg_color );
}

extern "C" __global__ void __miss__shadow()
{

}

//What to do on a hit
extern "C" __global__ void __closesthit__triangle()
{
    // Triangle vertices, then the face normal
    float3 v[3];
    optixGetTriangleVertexData( v );
    const float3 normal = normalize( cross( v[1] - v[0], v[2] - v[0] ) );

    const float3 hitPoint = optixGetWorldRayOrigin() + optixGetRayTmax() * optixGetWorldRayDirection();
    const HitGroupData * hitData = reinterpret_cast<HitGroupData*>(optixGetSbtDataPointer() );
    const Material& mat = hitData->materials[ hitData->materialIndex[optixGetPrimitiveIndex()]];

    setPayload( shade(mat, hitPoint, normal) );
}

extern "C" __global__ void __closesthit__sphere()
{
    float  t_hit = optixGetRayTmax();

    const float3 ray_orig = optixGetWorldRayOrigin();
    const float3 ray_dir  = optixGetWorldRayDirection();

    float4 q;
    // sphere center (q.x, q.y, q.z), sphere radius q.w
    optixGetSphereData( &q );

    float3 world_raypos = ray_orig + t_hit * ray_dir;
    float3 obj_raypos   = optixTransformPointFromWorldToObjectSpace( world_raypos );
    float3 obj_normal   = ( obj_raypos - make_float3( q ) ) / q.w;
    float3 world_normal = normalize( optixTransformNormalFromObjectToWorldSpace( obj_normal ) );

    const HitGroupData *hitData = reinterpret_cast < HitGroupData *> (optixGetSbtDataPointer());
    const Material &mat = hitData->materials[hitData->materialIndex[optixGetPrimitiveIndex()]];

    setPayload( shade(mat, world_raypos, world_normal) );
}

extern "C" __global__ void __closesthit__shadow()
{
    optixSetPayload_0(1);
}


