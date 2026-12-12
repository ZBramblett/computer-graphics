#include <optix.h>
#include <optix_function_table_definition.h>
#include <optix_stubs.h>

#include <cuda_runtime.h>

#include <sutil/CUDAOutputBuffer.h>
#include <sutil/Exception.h>
#include <sutil/sutil.h>

#include "OptixRenderer.h"

#include <iostream>


int main(){
  int         width  = 1024;
  int         height =  768;

  try
  {
    RendererState state;

    // Setup stages (same order as optixPathTracer's main)
    createContext( state );
    buildAccel( state );
    createModule( state );
    createProgramGroups( state );
    createPipeline( state );
    createSBT( state );

    sutil::CUDAOutputBuffer<uchar4> output_buffer( sutil::CUDAOutputBufferType::CUDA_DEVICE, width, height );

    // launch
    {
        CUDA_CHECK( cudaStreamCreate( &state.stream ) );

        state.params.image        = output_buffer.map();
        state.params.image_width  = width;
        state.params.image_height = height;
        state.params.handle       = state.iasHandle;

        CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &state.d_params ), sizeof( Params ) ) );
        CUDA_CHECK( cudaMemcpy(
                    reinterpret_cast<void*>( state.d_params ),
                    &state.params, sizeof( state.params ),
                    cudaMemcpyHostToDevice
                    ) );

        OPTIX_CHECK( optixLaunch( state.pipeline, state.stream, state.d_params, sizeof( Params ), &state.sbt, width, height, /*depth=*/1 ) );
        CUDA_SYNC_CHECK();

        output_buffer.unmap();
        CUDA_CHECK( cudaFree( reinterpret_cast<void*>( state.d_params ) ) );
    }

    // Display results
    {
        sutil::ImageBuffer buffer;
        buffer.data         = output_buffer.getHostPointer();
        buffer.width        = width;
        buffer.height       = height;
        buffer.pixel_format = sutil::BufferImageFormat::UNSIGNED_BYTE4;
        sutil::displayBufferWindow( "OptixRayTracer", buffer );
    }

    cleanupState( state );
  }
  catch( std::exception& e )
  {
    std::cerr << "Caught exception: " << e.what() << "\n";
    return 1;
  }

  std::cout << "Success!" << std::endl;
  return 0;
}
