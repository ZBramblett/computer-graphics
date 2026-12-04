include_directories(${CMAKE_SOURCE_DIR}/src)

set(RASTERIZER_SOURCES
  GLSL.cpp GLSL.h
  GLShape.cpp GLShape.h
  GLTriangle.cpp GLTriangle.h
  GLSphere.cpp GLSphere.h
  GLTriangleMesh.cpp GLTriangleMesh.h
  GLAtlas.cpp GLAtlas.h
  OBJLoader.cpp OBJLoader.h
)

# rasterizer = clean main.cpp, testRasterizer = old scene in testMain.cpp
add_executable (rasterizer main.cpp ${RASTERIZER_SOURCES}
  imageHelper.h)
add_executable (testRasterizer testMain.cpp ${RASTERIZER_SOURCES})

foreach(TARGET_NAME rasterizer testRasterizer)
  target_link_libraries (${TARGET_NAME} PRIVATE GLEW::GLEW)
  target_link_libraries (${TARGET_NAME} PRIVATE cs4212-util)
  target_link_libraries (${TARGET_NAME} PRIVATE glfw)
  target_link_libraries (${TARGET_NAME} PRIVATE renderlib)

  if(APPLE)
    target_link_libraries(${TARGET_NAME} PRIVATE
        "-framework OpenGL"
        "-framework Cocoa"
        "-framework IOKit"
        "-framework CoreVideo"
    )
  else()
    target_link_libraries(${TARGET_NAME} PRIVATE OpenGL::GL)
  endif()

  target_link_libraries (${TARGET_NAME} PRIVATE PNG::PNG)
  target_link_libraries (${TARGET_NAME} PRIVATE ZLIB::ZLIB)
endforeach()

# Copy every shader into the build folder; re-copies when a source .glsl changes
file(GLOB SHADER_FILES ${CMAKE_CURRENT_SOURCE_DIR}/*.glsl)
foreach(SHADER ${SHADER_FILES})
  get_filename_component(SHADER_NAME ${SHADER} NAME)
  configure_file(${SHADER} ${CMAKE_CURRENT_BINARY_DIR}/${SHADER_NAME} COPYONLY)
endforeach()

