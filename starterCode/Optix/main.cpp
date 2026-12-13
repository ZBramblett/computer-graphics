#include <optix.h>
#include <optix_function_table_definition.h>
#include <optix_stubs.h>

#include <cuda_runtime.h>

#include <sutil/CUDAOutputBuffer.h>
#include <sutil/Exception.h>
#include <sutil/sutil.h>

#include "OptixRenderer.h"
#include "OptixSceneLoader.h"
#include "SceneParser_JSON.h"
#include "PerspectiveCamera.h"

#include <iostream>
#include <memory>
#include <string>


float3 toFloat3(const vec3 &v) { return make_float3(v.x(), v.y(), v.z()); }

int main(int argc, char* argv[]){
  int         width  = 1024;
  int         height =  768;

  try
  {
    // Load the scene file
    std::string sceneFile = "scenes/sceneData-main/scenes_A/oneSphere.json";
    if (argc > 1) {
      sceneFile = argv[1];
    }

    SceneData scene;
    SceneParser_JSON parser(std::make_shared<OptixSceneLoader>(scene));
    parser.parseFileData(sceneFile);

    std::cout << "Loaded " << sceneFile << ": "
              << scene.sphereCenters.size() << " spheres, "
              << scene.triMaterial.size() << " triangles, "
              << scene.materials.size() - 1 << " materials, "
              << scene.lights.size() << " lights" << std::endl;

    RendererState state;

    // Setup stages (same order as optixPathTracer's main)
    createContext( state );
    buildAccel( state, scene );
    createModule( state );
    createProgramGroups( state );
    createPipeline( state );
    createSBT( state, scene );

    sutil::CUDAOutputBuffer<uchar4> output_buffer( sutil::CUDAOutputBufferType::CUDA_DEVICE, width, height );

    // launch
    {
        CUDA_CHECK( cudaStreamCreate( &state.stream ) );

        state.params.image        = output_buffer.map();
        state.params.image_width  = width;
        state.params.image_height = height;
        state.params.handle       = state.iasHandle;

        // setup Camera
        vec3 viewDir(scene.camera.viewDir.x, scene.camera.viewDir.y, scene.camera.viewDir.z);
        vec3 origin(scene.camera.position.x, scene.camera.position.y, scene.camera.position.z);
        auto pCam = std::make_shared<PerspectiveCamera>(viewDir, origin, height, width, scene.camera.imagePlaneWidth, scene.camera.focalLength);

        // copy the camera into the launch params
        state.params.cam_eye         = toFloat3(pCam->getOrigin());
        state.params.cam_u           = toFloat3(pCam->getU());
        state.params.cam_v           = toFloat3(pCam->getV());
        state.params.cam_w           = toFloat3(pCam->getW());
        state.params.cam_left        = pCam->getLeft();
        state.params.cam_right       = pCam->getRight();
        state.params.cam_bottom      = pCam->getBottom();
        state.params.cam_top         = pCam->getTop();
        state.params.cam_focalLength = pCam->getFocalLength();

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
