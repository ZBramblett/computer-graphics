#include <cuda_runtime.h>
#include "Exception.h"
#include "optix_stubs.h"
#include <optix_function_table_definition.h>

#include <iostream>



int main(){
  OptixDeviceContext context = nullptr;
  cudaFree(0);
  OPTIX_CHECK(optixInit());
  CUcontext cuCtx = 0;
  OPTIX_CHECK(optixDeviceContextCreate(cuCtx, 0, &context));

  std::cout << "Success!" << std::endl;

  return 0;
}


