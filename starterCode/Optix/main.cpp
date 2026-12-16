#include <optix.h>
#include <optix_function_table_definition.h>
#include <optix_stubs.h>

#include <cuda_runtime.h>

#include <sutil/CUDAOutputBuffer.h>
#include <sutil/Exception.h>
#include <sutil/GLDisplay.h>
#include <sutil/sutil.h>

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "OptixRenderer.h"
#include "OptixSceneLoader.h"
#include "SceneParser_JSON.h"
#include "PerspectiveCamera.h"

#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>


float3 toFloat3(const vec3 &v) { return make_float3(v.x(), v.y(), v.z()); }
float3 toFloat3(const glm::vec3 &v) { return make_float3(v.x, v.y, v.z); }
glm::vec3 toGlm(const vec3 &v) { return glm::vec3(v.x(), v.y(), v.z()); }

void updateCamera(GLFWwindow *window, float deltaTime, glm::vec3 &m_pos, glm::vec3 &m_U, glm::vec3 &m_V, glm::vec3 &m_W)
{
  float moveRatePerFrame = 5.0f * deltaTime;

  if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
    m_pos = m_pos - m_W * moveRatePerFrame;
  } else if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
    m_pos = m_pos - m_U * moveRatePerFrame;
  } else if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
    m_pos = m_pos + m_W * moveRatePerFrame;
  } else if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
    m_pos = m_pos + m_U * moveRatePerFrame;
  } else if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
    m_pos = m_pos + m_V * moveRatePerFrame;
  } else if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) {
    m_pos = m_pos - m_V * moveRatePerFrame;
  }

  float turnRatePerFrame = 1.2f * deltaTime;
  glm::vec3 worldUp(0.0f, 1.0f, 0.0f);

  // turns left and right
  if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
    m_W = glm::mat3(glm::rotate(glm::mat4(1.0f), turnRatePerFrame, worldUp)) * m_W;
  }
  if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
    m_W = glm::mat3(glm::rotate(glm::mat4(1.0f), -turnRatePerFrame, worldUp)) * m_W;
  }

  // looks up and down, stops before straight up or down
  if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
    glm::vec3 newW = glm::mat3(glm::rotate(glm::mat4(1.0f), turnRatePerFrame, m_U)) * m_W;
    if (std::abs(newW.y) < 0.99f) {
      m_W = newW;
    }
  }
  if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
    glm::vec3 newW = glm::mat3(glm::rotate(glm::mat4(1.0f), -turnRatePerFrame, m_U)) * m_W;
    if (std::abs(newW.y) < 0.99f) {
      m_W = newW;
    }
  }

  // rebuilds the camera axes
  m_W = glm::normalize(m_W);
  m_U = glm::normalize(glm::cross(worldUp, m_W));
  m_V = glm::cross(m_W, m_U);
}

void launchSubframe( sutil::CUDAOutputBuffer<uchar4>& output_buffer, RendererState& state )
{
    // Launch
    uchar4* result_buffer_data = output_buffer.map();
    state.params.image         = result_buffer_data;
    CUDA_CHECK( cudaMemcpyAsync(
                reinterpret_cast<void*>( state.d_params ),
                &state.params, sizeof( Params ),
                cudaMemcpyHostToDevice, state.stream
                ) );

    OPTIX_CHECK( optixLaunch(
                state.pipeline,
                state.stream,
                state.d_params,
                sizeof( Params ),
                &state.sbt,
                state.params.image_width,   // launch width
                state.params.image_height,  // launch height
                1                           // launch depth
                ) );
    output_buffer.unmap();
    CUDA_SYNC_CHECK();
}

void displaySubframe( sutil::CUDAOutputBuffer<uchar4>& output_buffer, sutil::GLDisplay& gl_display, GLFWwindow* window )
{
    // Display
    int framebuf_res_x = 0;  // The display's resolution (could be HDPI res)
    int framebuf_res_y = 0;  //
    glfwGetFramebufferSize( window, &framebuf_res_x, &framebuf_res_y );
    gl_display.display(
            output_buffer.width(),
            output_buffer.height(),
            framebuf_res_x,
            framebuf_res_y,
            output_buffer.getPBO()
            );
}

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

    CUDA_CHECK( cudaStreamCreate( &state.stream ) );
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &state.d_params ), sizeof( Params ) ) );

    state.params.image_width  = width;
    state.params.image_height = height;
    state.params.handle       = state.iasHandle;
    state.params.numLights    = scene.lights.size();
    CUDA_CHECK( cudaMalloc( reinterpret_cast<void**>( &state.params.lights ), sizeof( PointLight ) * scene.lights.size() ) );
    CUDA_CHECK( cudaMemcpy( state.params.lights, scene.lights.data(), sizeof(PointLight ) * scene.lights.size(), cudaMemcpyHostToDevice ) );

    // setup Camera
    vec3 viewDir(scene.camera.viewDir.x, scene.camera.viewDir.y, scene.camera.viewDir.z);
    vec3 origin(scene.camera.position.x, scene.camera.position.y, scene.camera.position.z);
    auto pCam = std::make_shared<PerspectiveCamera>(viewDir, origin, height, width, scene.camera.imagePlaneWidth, scene.camera.focalLength);

    state.params.cam_left        = pCam->getLeft();
    state.params.cam_right       = pCam->getRight();
    state.params.cam_bottom      = pCam->getBottom();
    state.params.cam_top         = pCam->getTop();
    state.params.cam_focalLength = pCam->getFocalLength();

    // seed local copies from the camera; m_pos changes with keyboard movement
    glm::vec3 m_pos = toGlm(pCam->getOrigin());
    glm::vec3 m_U = toGlm(pCam->getU());
    glm::vec3 m_V = toGlm(pCam->getV());
    glm::vec3 m_W = toGlm(pCam->getW());

    GLFWwindow* window = sutil::initUI( "OptixRayTracer", width, height );

    //
    // Render loop
    //
    {
        sutil::CUDAOutputBuffer<uchar4> output_buffer(
                sutil::CUDAOutputBufferType::GL_INTEROP,
                width,
                height
                );

        output_buffer.setStream( state.stream );
        sutil::GLDisplay gl_display;

        std::chrono::duration<double> state_update_time( 0.0 );
        std::chrono::duration<double> render_time( 0.0 );
        std::chrono::duration<double> display_time( 0.0 );

        double lastTime = glfwGetTime();
        
        //set spin speed
        float spinSpeed = .5f;
        bool spinLights = false;
        bool lWasDown = false;

        do
        {
            auto t0 = std::chrono::steady_clock::now();
            glfwPollEvents();

            double currentTime = glfwGetTime();
            float deltaTime = currentTime - lastTime;
            lastTime = currentTime;

            updateCamera(window, deltaTime, m_pos, m_U, m_V, m_W);
            state.params.cam_eye = toFloat3(m_pos);
            state.params.cam_u   = toFloat3(m_U);
            state.params.cam_v   = toFloat3(m_V);
            state.params.cam_w   = toFloat3(m_W);
            auto t1 = std::chrono::steady_clock::now();
            state_update_time += t1 - t0;
            t0 = t1;


            //toggle for light spin
            bool lDown = glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS;
            if (lDown && !lWasDown) {
              spinLights = !spinLights;
            }

            // light spin
            float angle = spinSpeed * deltaTime;
            if (spinLights){
              for (PointLight &light : scene.lights) {
                float x = light.position.x;
                float z = light.position.z;
                light.position.x = x * cos(angle) - z * sin(angle);
                light.position.z = x * sin(angle) + z * cos(angle);
              }
              CUDA_CHECK(cudaMemcpy(state.params.lights, scene.lights.data(), sizeof(PointLight) * scene.lights.size(), cudaMemcpyHostToDevice));
            }

            launchSubframe(output_buffer, state);
            t1 = std::chrono::steady_clock::now();
            render_time += t1 - t0;
            t0 = t1;

            displaySubframe( output_buffer, gl_display, window );
            t1 = std::chrono::steady_clock::now();
            display_time += t1 - t0;

            sutil::displayStats( state_update_time, render_time, display_time );

            glfwSwapBuffers( window );

            lWasDown = lDown;
        } while( !glfwWindowShouldClose( window ) );
        CUDA_SYNC_CHECK();
    }

    sutil::cleanupUI( window );
    CUDA_CHECK( cudaFree( reinterpret_cast<void*>( state.d_params ) ) );
    CUDA_CHECK( cudaFree( state.params.lights));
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
