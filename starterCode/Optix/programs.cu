#include <optix.h>
//Raygeneration
extern "C" __global__ void __raygen__rg()
{

  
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